#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout ClaveProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto u8 = [] (const char* t) { return String (CharPointer_UTF8 (t)); };
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "memory", 1 }, u8 ("Mem\xc3\xb3ria"),
        StringArray { "Curta (5 s)", u8 ("M\xc3\xa9" "dia (15 s)"), "Longa (60 s)" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Escala",
        StringArray { "Natural", u8 ("Pentat\xc3\xb4nica"), "Blues", u8 ("Harm\xc3\xb4nica"),
                      u8 ("D\xc3\xb3rico / Mixol\xc3\xad" "dio"), u8 ("Fr\xc3\xadgio / L\xc3\xad" "dio") }, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "hold", 1 }, "Travar", false));
    return { p.begin(), p.end() };
}

ClaveProcessor::ClaveProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Meia Noite Clave - analise"),
      apvts (*this, nullptr, "MeiaNoiteClave", createLayout())
{
    memoryParam = apvts.getRawParameterValue ("memory");
    holdParam = apvts.getRawParameterValue ("hold");
}

ClaveProcessor::~ClaveProcessor()
{
    stopThread (2000);
}

bool ClaveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ClaveProcessor::prepareToPlay (double sampleRate, int)
{
    stopThread (2000);
    analyzer.prepare (sampleRate);
    startThread (juce::Thread::Priority::low);
}

void ClaveProcessor::releaseResources()
{
    stopThread (2000);
}

void ClaveProcessor::run()
{
    while (! threadShouldExit())
    {
        analyzer.memoryMode = (int) memoryParam->load();
        analyzer.hold = holdParam->load() > 0.5f;
        while (! threadShouldExit() && analyzer.analyzeIfReady()) {}
        wait (25);
    }
}

template <typename T>
void ClaveProcessor::processInternal (juce::AudioBuffer<T>& buffer)
{
    // So mede: o audio passa intacto (bit a bit)
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (ch <= 0 || n <= 0) return;

    const T* l = buffer.getReadPointer (0);
    const T* r = ch > 1 ? buffer.getReadPointer (1) : l;
    analyzer.pushStereo (l, r, n);
}

void ClaveProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { processInternal (b); }
void ClaveProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) { processInternal (b); }

void ClaveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ClaveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ClaveProcessor::createEditor() { return new ClaveEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClaveProcessor(); }
