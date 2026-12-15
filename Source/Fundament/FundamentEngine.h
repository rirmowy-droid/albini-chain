#pragma once
// Silnik Fundamentu: mono, wywoływany z procesora wtyczki i z testów offline.

#include "FundamentDSP.h"
#include <memory>

namespace fundament
{
struct Params
{
    float inGain = 0, lowCut = 30, comp = 0.25f, clank = 0, audible = 0.35f;
    int wahMode = 0; float wahPos = 0.5f, fuzz = 0, boost = 0;
    float split = 35, diLvl = -60;
    float clLvl = 0; int clAmp = 0; float clDrive = 0.25f, clBass = 0, clMid = 0, clTreble = 0; int clCab = Cab8x10; bool clLowOnly = false;
    float dtLvl = -60; int dtAmp = 0; float dtDrive = 0.5f; int grunt = 1, attack = 1; float dtTone = 0; int dtCab = Cab4x10;
    float eq[4] = { 0, 0, 0, 0 };
    float outGain = 0;
};

class Engine
{
public:
    static constexpr int osFactorLog2 = 2;   // 4x

    void prepare (double rate, int maxBlock)
    {
        fs = rate; maxN = juce::jmax (16, maxBlock);
        auto mk = [] { return std::make_unique<juce::dsp::Oversampling<float>> (1, osFactorLog2,
                         juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true); };
        osFuzz = mk(); osClean = mk(); osDirty = mk();
        for (auto* o : { osFuzz.get(), osClean.get(), osDirty.get() }) o->initProcessing ((size_t) maxN);

        const double hi = fs * (1 << osFactorLog2);
        fuzz.prepare (hi); clean.prepare (hi); dirty.prepare (hi);
        comp.prepare (fs); wah.prepare (fs); clankF.prepare (fs); aud.prepare (fs); eq.prepare (fs);
        cabClean.type = -1; cabDirty.type = -1;
        ampLatency = (int) std::lround (osClean->getLatencyInSamples());
        fuzzLatency = (int) std::lround (osFuzz->getLatencyInSamples());
        diDelay.prepare (ampLatency + 8); diDelay.setDelay (ampLatency);

        juce::dsp::ProcessSpec mono { fs, (juce::uint32) maxN, 1 };
        convClean.prepare (mono); convDirty.prepare (mono);

        main.setSize (1, maxN); pathA.setSize (1, maxN); pathB.setSize (1, maxN); pathC.setSize (1, maxN);
        for (auto* s : { &gIn, &gDi, &gCl, &gDt, &gOut }) s->reset (fs, 0.03);
        cfgLowCut = cfgSplit = -1;
        reset();
    }

    void reset()
    {
        for (auto& b : lowCut) b.reset();
        comp.reset(); wah.reset(); fuzz.reset(); clean.reset(); dirty.reset();
        cabClean.reset(); cabDirty.reset(); xoDi.reset(); xoCl.reset(); xoDt.reset(); diDelay.reset();
        for (auto* o : { osFuzz.get(), osClean.get(), osDirty.get() }) if (o) o->reset();
        convClean.reset(); convDirty.reset();
    }

    int getLatency() const { return fuzzLatency + ampLatency; }

    /** IR ładowane z wątku wiadomości (Convolution sama przenosi je bezpiecznie do audio). */
    void setPathIR (bool cleanPath, juce::AudioBuffer<float>&& ir, double irRate)
    {
        auto& c = cleanPath ? convClean : convDirty;
        c.loadImpulseResponse (std::move (ir), irRate, juce::dsp::Convolution::Stereo::no,
                               juce::dsp::Convolution::Trim::yes, juce::dsp::Convolution::Normalise::yes);
        (cleanPath ? irReadyClean : irReadyDirty).store (true);
    }
    void clearPathIR (bool cleanPath) { (cleanPath ? irReadyClean : irReadyDirty).store (false); }

    /** data: mono, n <= maxBlock. Przetwarza w miejscu. */
    void process (float* data, int n, const Params& p)
    {
        configure (p);
        gIn.setTargetValue (dbToGain (p.inGain)); gOut.setTargetValue (dbToGain (p.outGain));
        gDi.setTargetValue (dbToGain (p.diLvl)); gCl.setTargetValue (dbToGain (p.clLvl)); gDt.setTargetValue (dbToGain (p.dtLvl));
        const bool split = p.split > 36.0f;
        const float boost = dbToGain (p.boost);

        float* m = main.getWritePointer (0);
        for (int i = 0; i < n; ++i)
        {
            float x = data[i] * gIn.getNextValue();
            x = lowCut[1].process (lowCut[0].process (x));
            x = comp.process (x);
            x = clankF.process (x);
            x = wah.process (x);
            m[i] = x;
        }

        // fuzz (4x) - zawsze przez nadpróbkowanie, żeby opóźnienie było stałe
        {
            juce::dsp::AudioBlock<float> blk (main.getArrayOfWritePointers(), 1, (size_t) n);
            auto up = osFuzz->processSamplesUp (blk);
            float* u = up.getChannelPointer (0);
            for (size_t i = 0; i < up.getNumSamples(); ++i) u[i] = fuzz.process (u[i]);
            osFuzz->processSamplesDown (blk);
        }
        for (int i = 0; i < n; ++i) m[i] *= boost;

        float* a = pathA.getWritePointer (0);
        float* b = pathB.getWritePointer (0);
        float* c = pathC.getWritePointer (0);
        for (int i = 0; i < n; ++i)
        {
            const float x = m[i];
            a[i] = split ? xoDi.low (x) : x;                                  // DI: dół
            b[i] = (split && p.clLowOnly) ? xoCl.low (x) : x;                 // czysty
            c[i] = split ? xoDt.high (x) : x;                                 // brudny: góra
        }

        runAmp (*osClean, pathB, n, [this] (float s) { return clean.process (s); });
        runAmp (*osDirty, pathC, n, [this] (float s) { return dirty.process (s); });

        runCab (cabClean, convClean, irReadyClean, p.clCab, b, n, pathB);
        runCab (cabDirty, convDirty, irReadyDirty, p.dtCab, c, n, pathC);

        for (int i = 0; i < n; ++i)
        {
            float y = diDelay.process (a[i]) * gDi.getNextValue() + b[i] * gCl.getNextValue() + c[i] * gDt.getNextValue();
            y = aud.process (y);
            y = eq.process (y);
            y *= gOut.getNextValue();
            // bezpiecznik: miękkie obcięcie powyżej ok. -1 dBFS
            const float ay = std::abs (y);
            if (ay > 0.89f) y = std::copysign (0.89f + 0.1f * std::tanh ((ay - 0.89f) * 10.0f), y);
            data[i] = std::isfinite (y) ? y : 0.0f;
        }
    }

private:
    template <typename Fn>
    void runAmp (juce::dsp::Oversampling<float>& os, juce::AudioBuffer<float>& buf, int n, Fn&& fn)
    {
        juce::dsp::AudioBlock<float> blk (buf.getArrayOfWritePointers(), 1, (size_t) n);
        auto up = os.processSamplesUp (blk);
        float* u = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i) u[i] = fn (u[i]);
        os.processSamplesDown (blk);
    }

    void runCab (CabSim& sim, juce::dsp::Convolution& conv, const std::atomic<bool>& irReady, int cab, float* d, int n, juce::AudioBuffer<float>& buf)
    {
        if (cab == CabIRA || cab == CabIRB)
        {
            if (! irReady.load()) return;                                             // brak IR: płasko
            juce::dsp::AudioBlock<float> blk (buf.getArrayOfWritePointers(), 1, (size_t) n);
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            conv.process (ctx);
            return;
        }
        sim.configure (cab, fs);
        for (int i = 0; i < n; ++i) d[i] = sim.process (d[i]);
    }

    void configure (const Params& p)
    {
        if (! same (cfgLowCut, p.lowCut))
        {
            cfgLowCut = p.lowCut;
            lowCut[0].highPass (fs, p.lowCut, 0.5412); lowCut[1].highPass (fs, p.lowCut, 1.3066);
        }
        if (! same (cfgSplit, p.split))
        {
            cfgSplit = p.split;
            const double f = juce::jmax (40.0, (double) p.split);
            xoDi.set (fs, f); xoCl.set (fs, f); xoDt.set (fs, f);
        }
        comp.amount = p.comp;
        clankF.db = p.clank; clankF.update();
        wah.mode = p.wahMode; wah.pos = p.wahPos;
        fuzz.amount = p.fuzz;
        clean.model = p.clAmp; clean.drive = p.clDrive; clean.bass = p.clBass; clean.mid = p.clMid; clean.treble = p.clTreble; clean.update();
        dirty.model = p.dtAmp; dirty.drive = p.dtDrive; dirty.grunt = p.grunt; dirty.attack = p.attack; dirty.tone = p.dtTone; dirty.update();
        aud.amount = p.audible; aud.update();
        for (int i = 0; i < 4; ++i) eq.g[i] = p.eq[i];
        eq.update();
    }

    double fs = 48000; int maxN = 512;
    std::unique_ptr<juce::dsp::Oversampling<float>> osFuzz, osClean, osDirty;
    int ampLatency = 0, fuzzLatency = 0;
    Biquad lowCut[2]; float cfgLowCut = -1, cfgSplit = -1;
    Compressor comp; Clank clankF; Wah wah; Fuzz fuzz;
    CleanAmpModel clean; DirtyAmpModel dirty;
    CabSim cabClean, cabDirty;
    juce::dsp::Convolution convClean, convDirty;
    std::atomic<bool> irReadyClean { false }, irReadyDirty { false };
    LR4 xoDi, xoCl, xoDt;
    DelayLine diDelay;
    Audibility aud; PostEQ eq;
    juce::AudioBuffer<float> main, pathA, pathB, pathC;
    juce::SmoothedValue<float> gIn, gDi, gCl, gDt, gOut;
};
} // namespace fundament
