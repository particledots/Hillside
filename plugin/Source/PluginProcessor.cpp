#include "PluginProcessor.h"
#include "PluginEditor.h"

HillsideProcessor::HillsideProcessor()
    : AudioProcessor (BusesProperties()),   // a MIDI effect: no audio buses
      apvts (*this, nullptr, "Hillside", HsParams::createLayout())
{
    manualParam = apvts.getRawParameterValue (HsParams::manualGate);
    retrigParam = apvts.getRawParameterValue (HsParams::retrigger);
    events.reserve (8192);
    out.ensureSize (65536);
    engine.prepare (48000.0);
}

bool HillsideProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet().isDisabled() && layouts.getMainInputChannelSet().isDisabled();
}

// Logic may call these when it stops, resets or rebuilds the plugin. A MIDI effect cannot send MIDI from here, so the
// next block starts by sending the envelope to rest (0 on every output that is not already at 0).
void HillsideProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);      // at rest, everything sent afresh
    out.ensureSize (65536);
    pendingRest = true;
}
void HillsideProcessor::releaseResources() { pendingRest = true; }
void HillsideProcessor::reset()            { pendingRest = true; }

void HillsideProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)          { process (m, b.getNumSamples()); }
void HillsideProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m)         { process (m, b.getNumSamples()); }
void HillsideProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)  { processBypassed (m, b.getNumSamples()); }
void HillsideProcessor::processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { processBypassed (m, b.getNumSamples()); }

// The whole MIDI path. Every incoming event passes on unchanged at its own sample; the notes are also read for the gate
// (velocity 0 counts as a release; All Notes Off / All Sound Off release that channel's keys). The engine adds its CC.
// Controllers are read too, on any channel: in Hold mode the chosen one is the input.
void HillsideProcessor::process (juce::MidiBuffer& midi, int numSamples)
{
    const double now = clock();
    if (lastCall >= 0.0 && now - lastCall > kGapMs) pendingRest = true;
    lastCall = now;
    wasBypassed = false;

    if (pendingRest.exchange (false)) engine.panic();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            const bool playing = pos->getIsPlaying();
            if (wasPlaying && ! playing) engine.panic();   // transport stop: rest at the first stopped block
            wasPlaying = playing;
        }

    const auto settings = HsParams::read (apvts);
    engine.setSettings (settings);

    out.clear();
    events.clear();
    const int last = juce::jmax (0, numSamples - 1);
    int keyCount = 0, ccCount = 0;   // counted apart, so a flood of controllers can never crowd out a note's release
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit (0, last, meta.samplePosition);
        out.addEvent (m, at);
        if (m.isController() && ! m.isAllNotesOff() && ! m.isAllSoundOff())
        {
            const int number = m.getControllerNumber(), value = m.getControllerValue();
            if (settings.hold && number == settings.holdCc && ccCount < 4000)
            {
                events.push_back ({ at, hillside::InputEvent::controller, 0, (std::uint8_t) number, (std::uint8_t) value });
                ++ccCount;
            }
            else
                engine.rememberController (number, value);
            continue;
        }
        if (keyCount >= 4000 || ! (m.isNoteOnOrOff() || m.isAllNotesOff() || m.isAllSoundOff())) continue;
        ++keyCount;
        const auto ch = (std::uint8_t) juce::jlimit (0, 15, m.getChannel() - 1);
        if (m.isNoteOn())
            events.push_back ({ at, hillside::InputEvent::noteOn, ch, (std::uint8_t) m.getNoteNumber() });
        else if (m.isNoteOff())   // includes velocity 0
            events.push_back ({ at, hillside::InputEvent::noteOff, ch, (std::uint8_t) m.getNoteNumber() });
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            events.push_back ({ at, hillside::InputEvent::allNotesOff, ch, 0 });
    }

    sink.out = &out;
    sink.last = last;
    engine.render (numSamples, events.data(), (int) events.size(), manualParam->load() >= 0.5f, sink,
                   retrigParam->load() >= 0.5f);
    midi.swapWith (out);
    publish();
}

// Bypassed: incoming MIDI passes untouched and the keys are not read. The envelope goes to rest once (0 sent).
void HillsideProcessor::processBypassed (juce::MidiBuffer& midi, int numSamples)
{
    lastCall = clock();
    if (! wasBypassed) engine.panic();
    wasBypassed = true;
    pendingRest = false;
    engine.setSettings (HsParams::read (apvts));
    sink.out = &midi;
    sink.last = juce::jmax (0, numSamples - 1);
    engine.flushOnly (numSamples, sink);
    publish();
}

void HillsideProcessor::publish()
{
    display.linear.store ((float) engine.linearOut());
    display.shaped.store ((float) engine.shapedOut());
    display.progress.store ((float) engine.progressNow());
    display.stage.store ((int) engine.stageNow());
    display.holdInput.store (engine.holdOn() ? (float) engine.holdInput() : 0.0f);
    if (engine.stageNow() == hillside::Stage::attack)     display.holdRose.store (true);
    else if (engine.stageNow() == hillside::Stage::decay) display.holdRose.store (false);
    display.gate.store (engine.gate());
    for (int i = 0; i < hillside::kNumSmoothOutputs; ++i) display.sent[i].store (engine.ccStream().lastSent (i));
    for (int k = 0; k < hillside::kNumPulseOutputs; ++k)
    {
        display.pulseOn[k].store (engine.pulses().isOn (k));
        display.pulseStarts[k].store (engine.pulses().starts (k));
    }
    display.blocks.fetch_add (1);
}

void HillsideProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void HillsideProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            // The Gate and Retrigger buttons are momentary: a project never opens with one held.
            for (const char* id : { HsParams::manualGate, HsParams::retrigger })
                if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (0.0f);
        }
}

juce::AudioProcessorEditor* HillsideProcessor::createEditor() { return new HillsideEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HillsideProcessor(); }
