#include "FundamentProcessor.h"
#include "FundamentEditor.h"

using namespace fundament;

static juce::String fmt (float v, const juce::String& unit, int decimals = 1)
{
    return juce::String (v, decimals) + (unit.isNotEmpty() ? " " + unit : juce::String());
}

juce::AudioProcessorValueTreeState::ParameterLayout FundamentProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& d : paramDefs())
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.choices.size() > 0)
        {
            juce::StringArray ch;
            for (auto* c : d.choices) ch.add (juce::String::fromUTF8 (c));
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, juce::String::fromUTF8 (d.name), ch, (int) d.def));
            continue;
        }
        const juce::String id (d.id), unit (d.unit);
        auto toText = [id, unit] (float v, int)
        {
            if (id.endsWith ("_lvl") && v <= -59.5f) return juce::String::fromUTF8 ("wył.");
            if (id == "split" && v <= 36.0f) return juce::String::fromUTF8 ("pełne");
            if (id == "dt_tone") return juce::String (juce::roundToInt (v * 100));
            if (unit.isEmpty()) return juce::String (juce::roundToInt (v * 100)) + "%";
            return fmt (v, unit, unit == "Hz" ? 0 : 1);
        };
        juce::NormalisableRange<float> range (d.min, d.max, d.step);
        if (id == "split") range.setSkewForCentre (120.0f);
        if (id.endsWith ("_lvl")) range.setSkewForCentre (-12.0f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid, juce::String::fromUTF8 (d.name), range, d.def,
                        juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    }
    return layout;
}

FundamentProcessor::FundamentProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FUNDAMENT", createLayout())
{
    for (auto& d : paramDefs()) raw.push_back (apvts.getRawParameterValue (d.id));
    formats.registerBasicFormats();
    startTimerHz (8);
}

FundamentProcessor::~FundamentProcessor() { stopTimer(); }

bool FundamentProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void FundamentProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (32, samplesPerBlock);
    engine.prepare (sampleRate, maxBlock);
    mono.setSize (1, maxBlock);
    setLatencySamples (engine.getLatency());
    loadedVersion[0] = loadedVersion[1] = -1;
    loadedForPath[0] = loadedForPath[1] = -1;
    prepared = true;
    refreshPathIRs (true);
}

void FundamentProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels(), n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);

    Params p;
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i) setParam (p, defs[i].id, raw[i]->load());

    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - start);
        float* m = mono.getWritePointer (0);
        for (int i = 0; i < len; ++i)
        {
            float s = 0;
            for (int ch = 0; ch < numIn; ++ch) s += buffer.getSample (ch, start + i);
            m[i] = numIn > 1 ? s / (float) numIn : s;
        }
        engine.process (m, len, p);
        for (int ch = 0; ch < numOut; ++ch) buffer.copyFrom (ch, start, m, len);
    }
}

const juce::String FundamentProcessor::getProgramName (int index)
{
    const auto& ps = presets();
    return juce::isPositiveAndBelow (index, (int) ps.size()) ? juce::String::fromUTF8 (ps[(size_t) index].name) : juce::String();
}

void FundamentProcessor::applyPreset (int index)
{
    const auto& ps = presets();
    if (! juce::isPositiveAndBelow (index, (int) ps.size())) return;
    currentPreset = index;
    const auto& pr = ps[(size_t) index];
    for (auto& d : paramDefs())
    {
        float v = d.def;
        for (auto& kv : pr.values) if (std::strcmp (kv.first, d.id) == 0) v = kv.second;
        if (auto* prm = apvts.getParameter (d.id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
}

//==============================================================================
bool FundamentProcessor::loadIR (int slot, const juce::File& file)
{
    slot &= 1;
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 16) return false;
    const int len = (int) std::min (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 0.5));
    juce::AudioBuffer<float> b ((int) reader->numChannels, len);
    reader->read (&b, 0, len, 0, true, true);
    irData[slot].setSize (1, len);
    irData[slot].copyFrom (0, 0, b, 0, 0, len);   // pierwszy kanał
    irRate[slot] = reader->sampleRate;
    irFile[slot] = file;
    irValid[slot] = true;
    ++irVersion[slot];
    refreshPathIRs (false);
    return true;
}

void FundamentProcessor::clearIR (int slot)
{
    slot &= 1;
    irValid[slot] = false; irFile[slot] = juce::File(); ++irVersion[slot];
    refreshPathIRs (false);
}

void FundamentProcessor::timerCallback() { refreshPathIRs (false); }

void FundamentProcessor::refreshPathIRs (bool force)
{
    if (! prepared) return;
    for (int path = 0; path < 2; ++path)
    {
        const int cab = (int) apvts.getRawParameterValue (path == 0 ? "cl_cab" : "dt_cab")->load();
        const int slot = cab == CabIRA ? 0 : cab == CabIRB ? 1 : -1;
        if (slot < 0) continue;
        if (! force && loadedForPath[path] == slot && loadedVersion[path] == irVersion[slot]) continue;
        loadedForPath[path] = slot; loadedVersion[path] = irVersion[slot];
        if (irValid[slot])
        {
            juce::AudioBuffer<float> copy (irData[slot]);
            engine.setPathIR (path == 0, std::move (copy), irRate[slot]);
        }
        else
            engine.clearPathIR (path == 0);
    }
}

//==============================================================================
void FundamentProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("irA", irFile[0].getFullPathName(), nullptr);
    state.setProperty ("irB", irFile[1].getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void FundamentProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid()) return;
        apvts.replaceState (state);
        currentPreset = (int) state.getProperty ("preset", 0);
        for (int s = 0; s < 2; ++s)
        {
            const juce::File f (state.getProperty (s == 0 ? "irA" : "irB").toString());
            if (f.existsAsFile()) loadIR (s, f); else clearIR (s);
        }
    }
}

juce::AudioProcessorEditor* FundamentProcessor::createEditor() { return new FundamentEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FundamentProcessor(); }
