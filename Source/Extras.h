#pragma once
#include <JuceHeader.h>
#include <memory>
#include <vector>
#include <cmath>
// Shared 1-SHOT layer, auto/arp sequencer and EDIT / 1-SHOT pages.
struct OneShotLayer {
    juce::AudioBuffer<float> data; juce::SpinLock lock; juce::String path;
    double rate = 44100.0, pos = 0.0, ratio = 1.0; float gain = 0.0f; bool held = false, playing = false; int note = -1;
    bool load(const juce::File& f) {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f));
        if (r == nullptr || r->lengthInSamples < 2) return false;
        const int n = (int) juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64) (r->sampleRate * 30.0));
        juce::AudioBuffer<float> tmp(1, n); r->read(&tmp, 0, n, 0, true, false);
        { const juce::SpinLock::ScopedLockType sl(lock); std::swap(data, tmp); rate = r->sampleRate; playing = false; }
        path = f.getFullPathName(); return true;
    }
    void midi(const juce::MidiMessage& m) {
        if (m.isNoteOn()) { note = m.getNoteNumber(); ratio = std::pow(2.0, (note - 60) / 12.0); pos = 0; held = playing = true; }
        else if (m.isNoteOff() && m.getNoteNumber() == note) held = false;
    }
    // caller holds lock
    float next(double hostRate, float semis, bool loop) {
        const int n = data.getNumSamples();
        if (!playing || n < 2) return 0.0f;
        gain += ((held ? 1.0f : 0.0f) - gain) * 0.003f;
        if (!held && gain < 0.001f) { playing = false; return 0.0f; }
        if (pos >= n - 1) { if (!loop) { playing = false; return 0.0f; } pos = 0; }
        const int i = (int) pos; const float fr = (float) (pos - i);
        const float a = data.getSample(0, i), b = data.getSample(0, i + 1);
        const float edge = juce::jmin(1.0f, (float) juce::jmin(pos, n - 1 - pos) / 256.0f);
        pos += ratio * std::pow(2.0, semis / 12.0) * rate / hostRate;
        return (a + (b - a) * fr) * gain * edge;
    }
};
// Auto-play and arpeggiator, working on the incoming MIDI (block accurate).
struct AutoArp {
    bool held[128] = {}; double count = 1.0e12; int step = 0, last = -1; bool wasArp = false;
    void process(juce::MidiBuffer& midi, int numSamples, double sr, bool autoOn, bool arpOn, float speed) {
        juce::MidiBuffer out;
        if (arpOn != wasArp) { for (int n = 0; n < 128; ++n) if (held[n]) out.addEvent(juce::MidiMessage::noteOff(1, n), 0); wasArp = arpOn; }
        for (const auto meta : midi) {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) held[m.getNoteNumber()] = true;
            if (m.isNoteOff()) held[m.getNoteNumber()] = false;
            if (!(arpOn && m.isNoteOnOrOff())) out.addEvent(m, meta.samplePosition);
        }
        std::vector<int>::size_type total = 0; int notes[128];
        for (int n = 0; n < 128; ++n) if (held[n]) notes[total++] = n;
        const bool arp = arpOn && total > 0, demo = autoOn && total == 0;
        count += numSamples;
        const double interval = sr * (demo ? 1.2 : 0.45 - 0.35 * speed);
        if (!arp && !demo) { if (last >= 0) out.addEvent(juce::MidiMessage::noteOff(1, last), 0); last = -1; count = 1.0e12; }
        else if (count >= interval) {
            count = 0;
            if (last >= 0) out.addEvent(juce::MidiMessage::noteOff(1, last), 0);
            static const int demoNotes[8] = { 60, 63, 67, 70, 72, 70, 67, 63 };
            last = demo ? demoNotes[step % 8] : notes[(size_t) step % total];
            ++step;
            out.addEvent(juce::MidiMessage::noteOn(1, last, 0.7f), 0);
        }
        midi.swapWith(out);
    }
};
inline void randomizeParams(juce::AudioProcessorValueTreeState& apvts, const juce::StringArray& ids) {
    auto& r = juce::Random::getSystemRandom();
    for (const auto& id : ids)
        if (auto* p = apvts.getParameter(id)) {
            if (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr || id == "loudness") continue;
            const bool level = id.containsIgnoreCase("vol") || id == "output";
            p->setValueNotifyingHost(level ? 0.55f + r.nextFloat() * 0.3f : 0.05f + r.nextFloat() * 0.8f);
        }
}
struct PageSection { juce::String name; juce::StringArray ids; };
class ParamPage : public juce::Component {
public:
    ParamPage(juce::AudioProcessorValueTreeState& state, std::vector<PageSection> secs, juce::StringArray& lockList,
              OneShotLayer* shot, juce::Colour backColour)
        : apvts(state), sections(std::move(secs)), locks(lockList), back(backColour) {
        for (size_t s = 0; s < sections.size(); ++s) {
            auto* d = dice.add(new juce::TextButton("Dice " + sections[s].name));
            d->onClick = [this, s] { if (!locks.contains(sections[s].name)) randomizeParams(apvts, sections[s].ids); };
            auto* l = padlocks.add(new juce::ToggleButton("Lock"));
            l->setToggleState(locks.contains(sections[s].name), juce::dontSendNotification);
            l->onClick = [this, s, l] { if (l->getToggleState()) locks.addIfNotAlreadyThere(sections[s].name); else locks.removeString(sections[s].name); };
            addAndMakeVisible(d); addAndMakeVisible(l);
            for (const auto& id : sections[s].ids) addControl(id);
        }
        all.onClick = [this] { for (const auto& s : sections) if (!locks.contains(s.name)) randomizeParams(apvts, s.ids); };
        addAndMakeVisible(all);
        if (shot != nullptr) {
            status.setText(shot->path.isEmpty() ? "No file loaded (WAV / AIFF / FLAC / OGG / MP3)" : juce::File(shot->path).getFileName(), juce::dontSendNotification);
            load.onClick = [this, shot] {
                chooser = std::make_unique<juce::FileChooser>("Load one-shot", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
                chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [this, shot](const juce::FileChooser& fc) {
                        const auto f = fc.getResult();
                        if (f.existsAsFile()) status.setText(shot->load(f) ? f.getFileName() : "Could not read that file", juce::dontSendNotification);
                    });
            };
            addAndMakeVisible(load); addAndMakeVisible(status);
        }
    }
    void paint(juce::Graphics& g) override { g.fillAll(back); }
    void resized() override {
        auto r = getLocalBounds().reduced(8);
        auto top = r.removeFromTop(36);
        all.setBounds(top.removeFromLeft(220));
        load.setBounds(top.removeFromLeft(220)); status.setBounds(top);
        const int rowH = r.getHeight() / juce::jmax(3, (int) sections.size());
        size_t c = 0;
        for (int s = 0; s < (int) sections.size(); ++s) {
            auto row = r.removeFromTop(rowH);
            auto head = row.removeFromLeft(170);
            dice[s]->setBounds(head.removeFromTop(juce::jmin(34, rowH / 2)).reduced(2));
            padlocks[s]->setBounds(head.removeFromTop(26));
            for (int i = 0; i < sections[(size_t) s].ids.size(); ++i, ++c) {
                auto cell = row.removeFromLeft(150);
                labels[(int) c]->setBounds(cell.removeFromTop(18));
                controls[c]->setBounds(cell.reduced(4));
            }
        }
    }
private:
    void addControl(const juce::String& id) {
        auto* p = apvts.getParameter(id);
        jassert(p != nullptr);
        auto* l = labels.add(new juce::Label({}, p != nullptr ? p->getName(64) : id));
        l->setJustificationType(juce::Justification::centred); addAndMakeVisible(l);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p)) {
            auto box = std::make_unique<juce::ComboBox>(); box->addItemList(choice->choices, 1);
            links.push_back(std::make_shared<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, id, *box));
            controls.push_back(std::move(box));
        } else if (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr) {
            auto b = std::make_unique<juce::ToggleButton>("On");
            links.push_back(std::make_shared<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, id, *b));
            controls.push_back(std::move(b));
        } else {
            auto s = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            links.push_back(std::make_shared<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, id, *s));
            controls.push_back(std::move(s));
        }
        addAndMakeVisible(*controls.back());
    }
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<PageSection> sections; juce::StringArray& locks; juce::Colour back;
    juce::OwnedArray<juce::TextButton> dice; juce::OwnedArray<juce::ToggleButton> padlocks; juce::OwnedArray<juce::Label> labels;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::shared_ptr<void>> links; // destroyed before controls
    juce::TextButton all{"Randomize Everything"}, load{"Load One-Shot..."}; juce::Label status;
    std::unique_ptr<juce::FileChooser> chooser;
};
