#pragma once
// Fundament - basowy tor wzmacniaczy (DSP, mono).
// Kolejność: wejście -> low cut -> kompresor -> klekot -> kaczka -> fuzz -> boost
//            -> [DI | czysty wzmacniacz + kolumna | brudny wzmacniacz + kolumna] -> EQ -> wyjście.
// Strojenie pod E standard / drop D (najniższa nuta ~36,7 Hz).

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <array>
#include <atomic>
#include <vector>

namespace fundament
{
constexpr float kPi = 3.14159265358979f;

inline bool same (float a, float b) { return std::abs (a - b) < 1e-6f; }

inline float dbToGain (float db) { return db <= -59.5f ? 0.0f : std::pow (10.0f, db / 20.0f); }

//==============================================================================
/** Biquad RBJ, transponowana postać II. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (double b0_, double b1_, double b2_, double a0, double a1_, double a2_)
    {
        b0 = (float) (b0_ / a0); b1 = (float) (b1_ / a0); b2 = (float) (b2_ / a0);
        a1 = (float) (a1_ / a0); a2 = (float) (a2_ / a0);
    }

    static double clampF (double fs, double f) { return juce::jlimit (5.0, fs * 0.45, f); }

    void lowPass (double fs, double f, double q)
    {
        f = clampF (fs, f);
        const double w = 2 * juce::MathConstants<double>::pi * f / fs, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void highPass (double fs, double f, double q)
    {
        f = clampF (fs, f);
        const double w = 2 * juce::MathConstants<double>::pi * f / fs, c = std::cos (w), a = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void peak (double fs, double f, double q, double db)
    {
        f = clampF (fs, f);
        const double A = std::pow (10.0, db / 40), w = 2 * juce::MathConstants<double>::pi * f / fs;
        const double c = std::cos (w), a = std::sin (w) / (2 * q);
        set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }
    void lowShelf (double fs, double f, double db, double s = 0.8)
    {
        f = clampF (fs, f);
        const double A = std::pow (10.0, db / 40), w = 2 * juce::MathConstants<double>::pi * f / fs;
        const double c = std::cos (w), sn = std::sin (w);
        const double a = sn / 2 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), r = 2 * std::sqrt (A) * a;
        set (A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
             (A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
    void highShelf (double fs, double f, double db, double s = 0.8)
    {
        f = clampF (fs, f);
        const double A = std::pow (10.0, db / 40), w = 2 * juce::MathConstants<double>::pi * f / fs;
        const double c = std::cos (w), sn = std::sin (w);
        const double a = sn / 2 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), r = 2 * std::sqrt (A) * a;
        set (A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r),
             (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
    }
};

/** Filtr Linkwitz-Riley 4. rzędu (dwa Butterworthy) - dół i góra sumują się płasko. */
struct LR4
{
    Biquad lp[2], hp[2];
    void set (double fs, double f)
    {
        for (auto& b : lp) b.lowPass (fs, f, 0.70710678);
        for (auto& b : hp) b.highPass (fs, f, 0.70710678);
    }
    void reset() { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); }
    float low (float x)  { return lp[1].process (lp[0].process (x)); }
    float high (float x) { return hp[1].process (hp[0].process (x)); }
};

//==============================================================================
/** Kompresor w stylu dbx 160: szybki detektor RMS, twarde kolano 4:1, auto-makeup. */
struct Compressor
{
    float env = 0, gr = 1, aAtt = 0, aRel = 0, aRms = 0;
    float amount = 0;

    void prepare (double fs)
    {
        aRms = (float) std::exp (-1.0 / (0.008 * fs));
        aAtt = (float) std::exp (-1.0 / (0.004 * fs));
        aRel = (float) std::exp (-1.0 / (0.120 * fs));
        reset();
    }
    void reset() { env = 0; gr = 1; }

    inline float process (float x)
    {
        if (amount <= 0.001f) return x;
        env = aRms * env + (1 - aRms) * x * x;
        const float lvl = 10.0f * std::log10 (env + 1e-12f);           // dBFS RMS
        const float thr = -6.0f - 30.0f * amount;
        const float ratio = 2.0f + 6.0f * amount;
        float target = 0;
        if (lvl > thr) target = (thr + (lvl - thr) / ratio) - lvl;        // dB (<0)
        const float tg = dbToGain (target);
        gr = tg < gr ? aAtt * gr + (1 - aAtt) * tg : aRel * gr + (1 - aRel) * tg;
        const float makeup = dbToGain (amount * 12.0f);
        return x * gr * makeup;
    }
};

//==============================================================================
/** Kaczka: rezonansowy filtr SVF (TPT), ręczna albo sterowana obwiednią (auto). */
struct Wah
{
    double fs = 48000;
    float ic1 = 0, ic2 = 0, env = 0, aA = 0, aR = 0, posSm = 0.5f, aPos = 0;
    int mode = 0;          // 0 wył., 1 ręczna, 2 auto
    float pos = 0.5f;      // ręczna pozycja albo czułość auto

    void prepare (double rate)
    {
        fs = rate;
        aA = (float) std::exp (-1.0 / (0.004 * fs));
        aR = (float) std::exp (-1.0 / (0.150 * fs));
        aPos = (float) std::exp (-1.0 / (0.010 * fs));
        reset();
    }
    void reset() { ic1 = ic2 = env = 0; posSm = pos; }

    inline float process (float x)
    {
        if (mode == 0) return x;
        float p;
        if (mode == 1) p = pos;
        else
        {
            const float ax = std::abs (x);
            env = ax > env ? aA * env + (1 - aA) * ax : aR * env + (1 - aR) * ax;
            p = juce::jlimit (0.0f, 1.0f, env * (1.0f + 12.0f * pos));
        }
        posSm = aPos * posSm + (1 - aPos) * p;
        const float f = 220.0f * std::pow (10.0f, posSm * 1.0f);          // 220 Hz .. 2,2 kHz
        const float g = std::tan (kPi * juce::jmin (f, (float) fs * 0.45f) / (float) fs);
        const float k = 1.0f / 5.0f;                                       // Q = 5
        const float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        // jak klasyczna kaczka: pasmo z rezonansem + odrobina dołu, żeby bas nie znikał
        return 0.5f * v1 + 0.5f * v2;       // szczyt ok. +8 dB, dół ok. -6 dB
    }
};

//==============================================================================
/** Fuzz w stylu Big Muffa: dwa stopnie obcinania na diodach, tonestack z dołkiem w środku,
    plus czysty dół (poniżej ~110 Hz) domieszany, żeby fundament nie znikał. Pracuje w nadpróbkowaniu. */
struct Fuzz
{
    double fs = 48000;
    Biquad hpIn, hpMid, lpMid, toneLp, toneHp, dryLp, dryLp2, lpOut;
    float amount = 0;

    void prepare (double rate)
    {
        fs = rate;
        hpIn.highPass (fs, 90, 0.7);
        hpMid.highPass (fs, 110, 0.7);
        lpMid.lowPass (fs, 5000, 0.7);
        toneLp.lowPass (fs, 450, 0.7);
        toneHp.highPass (fs, 1100, 0.7);
        dryLp.lowPass (fs, 110, 0.7); dryLp2.lowPass (fs, 110, 0.7);
        lpOut.lowPass (fs, 6500, 0.7);
        reset();
    }
    void reset() { for (auto* b : { &hpIn, &hpMid, &lpMid, &toneLp, &toneHp, &dryLp, &dryLp2, &lpOut }) b->reset(); }

    static inline float diode (float x) { return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f); }

    inline float process (float x)
    {
        if (amount <= 0.001f) return x;
        const float g = 8.0f + 120.0f * amount * amount;
        float y = hpIn.process (x);
        y = diode (y * g);
        y = lpMid.process (hpMid.process (y));
        y = diode (y * 6.0f);
        y = 0.5f * toneLp.process (y) + 0.5f * toneHp.process (y);          // dołek ~800 Hz
        y = lpOut.process (y) * 0.55f;
        const float dry = dryLp2.process (dryLp.process (x));
        const float wet = juce::jmin (1.0f, amount * 4.0f);                  // płynne wejście efektu
        return (1 - wet) * x + wet * (y + 0.9f * dry);
    }
};

//==============================================================================
/** Kolumny głośnikowe jako filtry (bez IR). Każda: do dwóch równoległych łańcuchów biquadów. */
enum CabType { CabNone = 0, Cab8x10, Cab4x10, Cab1x15, Cab4x15Horn, Cab4x12, Cab1x15plus4x12, Cab4x15plus4x12, CabIRA, CabIRB, NumCabs };

using Names = std::vector<const char*>;   // UTF-8

inline Names cabNames()
{
    return { "brak (DI)", "8x10 zamknięta", "4x10", "1x15", "4x15 z rogiem", "4x12 gitarowa",
             "1x15 + 4x12", "4x15 + 4x12", "IR A", "IR B" };
}

struct CabSim
{
    static constexpr int N = 6;
    Biquad a[N], b[N];
    int na = 0, nb = 0;
    float mixB = 0, gainA = 1, gainB = 1;
    int type = -1;

    void reset() { for (auto& f : a) f.reset(); for (auto& f : b) f.reset(); }

    static void lp4 (Biquad* f, int& n, double fs, double fc)
    {
        f[n++].lowPass (fs, fc, 0.5412);
        f[n++].lowPass (fs, fc, 1.3066);
    }

    static void build (int t, Biquad* f, int& n, double fs)
    {
        n = 0;
        switch (t)
        {
            case Cab8x10:
                f[n++].highPass (fs, 48, 0.95);
                f[n++].peak (fs, 95, 1.0, 2.5);
                f[n++].peak (fs, 1800, 1.4, 2.5);
                lp4 (f, n, fs, 4600);
                break;
            case Cab4x10:
                f[n++].highPass (fs, 58, 0.85);
                f[n++].peak (fs, 2600, 1.2, 3.0);
                f[n++].peak (fs, 400, 1.0, -1.5);
                lp4 (f, n, fs, 5600);
                break;
            case Cab1x15:
                f[n++].highPass (fs, 42, 1.0);
                f[n++].peak (fs, 75, 1.1, 3.0);
                f[n++].peak (fs, 850, 1.0, -3.5);
                lp4 (f, n, fs, 2400);
                break;
            case Cab4x15Horn:   // łańcuch główny; róg dochodzi w łańcuchu B
                f[n++].highPass (fs, 40, 1.05);
                f[n++].peak (fs, 110, 1.0, 1.5);
                lp4 (f, n, fs, 3000);
                break;
            case Cab4x12:
                f[n++].highPass (fs, 88, 0.8);
                f[n++].peak (fs, 115, 1.6, 4.0);
                f[n++].peak (fs, 520, 0.9, -4.5);
                f[n++].peak (fs, 2800, 1.2, 4.0);
                lp4 (f, n, fs, 5400);
                break;
            default: break;
        }
    }

    void configure (int t, double fs)
    {
        if (t == type) return;
        type = t;
        na = nb = 0; mixB = 0; gainA = gainB = 1;
        switch (t)
        {
            case CabNone:
                a[na++].lowPass (fs, 12000, 0.707);
                break;
            case Cab4x15Horn:
                build (Cab4x15Horn, a, na, fs);
                nb = 0;
                b[nb++].highPass (fs, 3200, 0.707); b[nb++].highPass (fs, 3200, 0.707);
                b[nb++].lowPass (fs, 9000, 0.707);
                mixB = 0.35f; gainA = 1.0f;
                break;
            case Cab1x15plus4x12:
                build (Cab1x15, a, na, fs); build (Cab4x12, b, nb, fs);
                gainA = 0.6f; gainB = 0.55f; mixB = 1.0f;
                break;
            case Cab4x15plus4x12:
                build (Cab4x15Horn, a, na, fs); build (Cab4x12, b, nb, fs);
                gainA = 0.6f; gainB = 0.6f; mixB = 1.0f;
                break;
            default:
                build (t, a, na, fs);
                break;
        }
        reset();
    }

    inline float process (float x)
    {
        float ya = x;
        for (int i = 0; i < na; ++i) ya = a[i].process (ya);
        if (nb == 0) return ya * gainA;
        float yb = x;
        for (int i = 0; i < nb; ++i) yb = b[i].process (yb);
        return ya * gainA + mixB * gainB * yb;
    }
};

//==============================================================================
/** Czysty wzmacniacz (pracuje w nadpróbkowaniu): przedwzmacniacz, tonestack, końcówka z „sagiem”. */
enum CleanAmp { AmpTube810 = 0, AmpTubeBassman, AmpSolidBright, AmpTubeMesa, NumCleanAmps };
inline Names cleanAmpNames() { return { "Lampa klasyczna", "Lampa Bassman", "Tranzystor jasny", "Lampa Mesa" }; }

struct CleanAmpModel
{
    double fs = 48000;            // częstotliwość nadpróbkowana
    int model = 0;
    float drive = 0.2f, bass = 0, mid = 0, treble = 0;
    Biquad couple, voice1, voice2, stackLow, stackMid, stackHigh, post, aa;
    float sag = 0, aSag = 0, rSag = 0, bias = 0;
    int cfgModel = -1; float cfgB = 99, cfgM = 99, cfgT = 99;

    void prepare (double rate)
    {
        fs = rate;
        aSag = (float) std::exp (-1.0 / (0.010 * fs));
        rSag = (float) std::exp (-1.0 / (0.200 * fs));
        cfgModel = -1;
        update();
        reset();
    }
    void reset() { for (auto* b : { &couple, &voice1, &voice2, &stackLow, &stackMid, &stackHigh, &post, &aa }) b->reset(); sag = 0; }

    void update()
    {
        if (cfgModel == model && same (cfgB, bass) && same (cfgM, mid) && same (cfgT, treble)) return;
        cfgModel = model; cfgB = bass; cfgM = mid; cfgT = treble;
        couple.highPass (fs, 25, 0.7);
        aa.lowPass (fs, 14000, 0.707);
        switch (model)
        {
            case AmpTube810:     // mięsisty środek, lekki dołek 800
                voice1.peak (fs, 220, 0.8, 2.0); voice2.peak (fs, 800, 1.0, -1.5);
                stackLow.lowShelf (fs, 60, bass); stackMid.peak (fs, 500, 0.7, mid); stackHigh.highShelf (fs, 3500, treble);
                post.peak (fs, 1500, 1.0, 1.0); bias = 0.12f; break;
            case AmpTubeBassman: // wycięty środek jak Fender, jaśniejszy
                voice1.peak (fs, 400, 0.7, -4.0); voice2.highShelf (fs, 2500, 2.0);
                stackLow.lowShelf (fs, 80, bass); stackMid.peak (fs, 600, 0.6, mid); stackHigh.highShelf (fs, 3000, treble);
                post.lowShelf (fs, 90, 1.5); bias = 0.08f; break;
            case AmpSolidBright: // szeroki, czysty, dużo góry (Harris)
                voice1.highShelf (fs, 2000, 3.0); voice2.peak (fs, 120, 1.0, 1.0);
                stackLow.lowShelf (fs, 70, bass); stackMid.peak (fs, 700, 0.7, mid); stackHigh.highShelf (fs, 4000, treble);
                post.setIdentity(); bias = 0.0f; break;
            case AmpTubeMesa:    // agresywny środek pod przester z boostem (Burton)
                voice1.peak (fs, 700, 0.8, 3.5); voice2.highPass (fs, 45, 0.7);
                stackLow.lowShelf (fs, 80, bass); stackMid.peak (fs, 650, 0.7, mid); stackHigh.highShelf (fs, 3200, treble);
                post.peak (fs, 2200, 1.0, 2.0); bias = 0.15f; break;
            default: break;
        }
    }

    inline float triode (float x) const
    {
        // asymetryczna lampa: dodatnia połówka miękka, ujemna twardsza -> parzyste harmoniczne
        const float y = x + bias;
        const float s = y > 0 ? std::tanh (y) : std::tanh (1.4f * y) / 1.4f;
        return s - (bias > 0 ? std::tanh (bias) : 0.0f);
    }

    inline float process (float x)
    {
        const bool solid = model == AmpSolidBright;
        const float g = solid ? 0.8f + 6.0f * drive * drive : 1.0f + 14.0f * drive * drive;
        float y = couple.process (x);
        y = voice2.process (voice1.process (y));
        if (solid)
        {
            // tranzystor: liniowy aż do sufitu, potem twarde-miękkie obcięcie
            const float u = y * g;
            y = u / std::pow (1.0f + std::pow (std::abs (u), 6.0f), 1.0f / 6.0f);
        }
        else
            y = triode (y * g);
        y = stackHigh.process (stackMid.process (stackLow.process (y)));
        // końcówka mocy: kompresja zasilacza
        const float ay = std::abs (y);
        sag = ay > sag ? aSag * sag + (1 - aSag) * ay : rSag * sag + (1 - rSag) * ay;
        const float sagGain = solid ? 1.0f : 1.0f / (1.0f + 0.6f * sag);
        y = std::tanh (y * 1.2f * sagGain) / 1.2f;
        y = post.process (y);
        const float comp = solid ? 1.0f / (0.8f + 0.25f * g) : 1.0f / (0.55f + 0.35f * std::sqrt (g));
        return aa.process (y) * comp * 0.8f;
    }
};

//==============================================================================
/** Brudny wzmacniacz (nadpróbkowanie): kostka CMOS, Plexi Bass, stack gitarowy.
    Grunt i Attack kształtują to, co wchodzi w obcinanie. */
enum DirtyAmp { DirtCMOS = 0, DirtPlexi, DirtGuitarStack, NumDirtyAmps };
inline Names dirtyAmpNames() { return { "Kostka CMOS", "Plexi Bass", "Stack gitarowy" }; }
inline Names gruntNames()  { return { "Cienki", "Surowy", "Gruby" }; }
inline Names attackNames() { return { "Ciemny", "Płaski", "Ostry" }; }

struct DirtyAmpModel
{
    double fs = 48000;
    int model = 0, grunt = 1, attack = 1;
    float drive = 0.5f, tone = 0;     // tone: -1 ciemno .. +1 jasno
    Biquad gHp, gLow, aShelf, v1, v2, v3, interHp, interLp, post1, post2, toneF, aa;
    int cfg[4] = { -1, -1, -1, -1 }; float cfgTone = 99;

    void prepare (double rate) { fs = rate; cfg[0] = -1; update(); reset(); }
    void reset() { for (auto* b : { &gHp, &gLow, &aShelf, &v1, &v2, &v3, &interHp, &interLp, &post1, &post2, &toneF, &aa }) b->reset(); }

    void update()
    {
        if (cfg[0] == model && cfg[1] == grunt && cfg[2] == attack && same (cfgTone, tone)) return;
        cfg[0] = model; cfg[1] = grunt; cfg[2] = attack; cfgTone = tone;
        // Grunt: ile dołu idzie w przester
        switch (grunt)
        {
            case 0:  gHp.highPass (fs, 220, 0.7); gLow.setIdentity(); break;     // cienki
            case 2:  gHp.highPass (fs, 45, 0.7);  gLow.lowShelf (fs, 110, 6.0); break; // gruby
            default: gHp.highPass (fs, 120, 0.7); gLow.setIdentity(); break;     // surowy
        }
        // Attack: ile góry idzie w przester
        aShelf.highShelf (fs, 2500, attack == 0 ? -6.0 : attack == 2 ? 6.0 : 0.0);
        toneF.highShelf (fs, 1800, 7.0 * tone);
        aa.lowPass (fs, 12000, 0.707);
        switch (model)
        {
            case DirtCMOS:
                v1.peak (fs, 900, 0.7, 3.0); v2.setIdentity(); v3.setIdentity();
                interHp.highPass (fs, 30, 0.7); interLp.lowPass (fs, 9000, 0.707);
                post1.peak (fs, 500, 0.8, -2.0); post2.lowPass (fs, 7500, 0.707); break;
            case DirtPlexi:   // Super Bass: środek do przodu, prezencja
                v1.peak (fs, 650, 0.7, 5.0); v2.highShelf (fs, 2200, 3.0); v3.lowShelf (fs, 90, -3.0);
                interHp.highPass (fs, 60, 0.7); interLp.lowPass (fs, 6500, 0.707);
                post1.peak (fs, 3000, 1.0, 3.0); post2.lowPass (fs, 7000, 0.707); break;
            case DirtGuitarStack:
                v1.highPass (fs, 140, 0.7); v2.peak (fs, 1200, 0.8, 4.0); v3.setIdentity();
                interHp.highPass (fs, 90, 0.7); interLp.lowPass (fs, 7000, 0.707);
                post1.peak (fs, 700, 0.9, -2.5); post2.lowPass (fs, 8000, 0.707); break;
            default: break;
        }
    }

    inline float process (float x)
    {
        float y = gLow.process (gHp.process (x));
        y = aShelf.process (y);
        y = v3.process (v2.process (v1.process (y)));
        float out;
        switch (model)
        {
            case DirtCMOS:
            {
                const float g = 2.0f + 60.0f * drive * drive;
                const float u = y * g + 0.05f;
                out = (std::tanh (u) - std::tanh (0.05f)) ;
                out = interLp.process (interHp.process (out));
                out *= 1.0f / (0.5f + 0.06f * std::sqrt (g));
                break;
            }
            case DirtPlexi:
            {
                const float g = 2.0f + 40.0f * drive * drive;
                float u = std::tanh (y * g + 0.1f) - std::tanh (0.1f);
                u = interLp.process (interHp.process (u));
                // końcówka EL34
                u = std::tanh (u * (1.5f + 3.0f * drive));
                out = u * 0.9f;
                break;
            }
            default:
            {
                const float g = 4.0f + 90.0f * drive * drive;
                float u = std::tanh (y * g);
                u = interLp.process (interHp.process (u));
                u = std::tanh (u * (2.0f + 4.0f * drive));
                out = u * 0.85f;
                break;
            }
        }
        out = post2.process (post1.process (out));
        out = toneF.process (out);
        return aa.process (out) * 0.45f;
    }
};

//==============================================================================
/** Klekot (struny o progi): pasmo 2-4 kHz + półka. */
struct Clank
{
    Biquad p, s; float db = 0, cfg = -99; double fs = 48000;
    void prepare (double rate) { fs = rate; cfg = -99; update(); p.reset(); s.reset(); }
    void update() { if (same (cfg, db)) return; cfg = db; p.peak (fs, 2800, 1.1, db); s.highShelf (fs, 5000, db * 0.4); }
    float process (float x) { return db < 0.05f ? x : s.process (p.process (x)); }
};

/** Korektor końcowy: Bas 80 Hz, Niskie środki 500 Hz, Wysokie środki 2,5 kHz, Góra 5 kHz. */
struct PostEQ
{
    Biquad f[4]; float g[4] = { 0, 0, 0, 0 }, cfg[4] = { 99, 99, 99, 99 }; double fs = 48000;
    void prepare (double rate) { fs = rate; cfg[0] = 99; update(); for (auto& b : f) b.reset(); }
    void update()
    {
        if (same (cfg[0], g[0]) && same (cfg[1], g[1]) && same (cfg[2], g[2]) && same (cfg[3], g[3])) return;
        for (int i = 0; i < 4; ++i) cfg[i] = g[i];
        f[0].lowShelf (fs, 80, g[0]); f[1].peak (fs, 500, 0.9, g[1]);
        f[2].peak (fs, 2500, 1.0, g[2]); f[3].highShelf (fs, 5000, g[3]);
    }
    float process (float x) { for (auto& b : f) x = b.process (x); return x; }
};

/** Słyszalność: z dołu (poniżej ~160 Hz) robi harmoniczne w paśmie 200 Hz - 1,5 kHz
    (ucho „dopowiada” sobie podstawę, więc bas słychać nawet na słuchawkach i laptopie)
    plus delikatne podbicie przebicia ~1,2 kHz. Nie zmienia samego dołu. */
struct Audibility
{
    Biquad lp1, lp2, bpHp, bpLp, bpHp2, pres; float amount = 0, cfg = -1; double fs = 48000;
    void prepare (double rate)
    {
        fs = rate; cfg = -1;
        lp1.lowPass (fs, 160, 0.707); lp2.lowPass (fs, 160, 0.707);
        bpHp.highPass (fs, 200, 0.707); bpHp2.highPass (fs, 200, 0.707); bpLp.lowPass (fs, 1500, 0.707);
        update();
        for (auto* b : { &lp1, &lp2, &bpHp, &bpLp, &bpHp2, &pres }) b->reset();
    }
    void update() { if (same (cfg, amount)) return; cfg = amount; pres.peak (fs, 1200, 0.8, 4.0 * amount); }
    float process (float x)
    {
        if (amount <= 0.001f) return x;
        const float lo = lp2.process (lp1.process (x));
        const float h = std::tanh (4.0f * lo) + 0.6f * std::tanh (6.0f * lo * lo);   // nieparzyste + parzyste
        const float harm = bpLp.process (bpHp2.process (bpHp.process (h)));
        return pres.process (x) + amount * 0.45f * harm;
    }
};

/** Prosta linia opóźniająca (wyrównanie toru DI z torami nadpróbkowanymi). */
struct DelayLine
{
    std::vector<float> buf; int w = 0, d = 0;
    void prepare (int maxSamples) { buf.assign ((size_t) juce::jmax (1, maxSamples + 1), 0.0f); w = 0; }
    void setDelay (int samples) { d = juce::jlimit (0, (int) buf.size() - 1, samples); }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); }
    float process (float x)
    {
        buf[(size_t) w] = x;
        int r = w - d; if (r < 0) r += (int) buf.size();
        const float y = buf[(size_t) r];
        if (++w >= (int) buf.size()) w = 0;
        return y;
    }
};

} // namespace fundament
