#pragma once
#include <JuceHeader.h>
#include "Loudness.h"
#include "OcarinaPresets.h"
#include "Extras.h"
#include <array>
#include <cmath>

// OCARINA GALAXIES by Hazel Bandz
// Original physical-model-style synthesis. No samples, no multisampling, no SFZ.
// Ocarina: Helmholtz vessel flute - pure sine + filtered triangle fundamental,
// octave-up oscillator 5-10%, gentle saturation (clay/wood body), pink-noise
// breath layer through bandpass near note frequency with faster chiff attack,
// breath-driven pitch drift (dip then settle), delayed vibrato 5-6 Hz /
// 10-20 cents + volume swell, legato portamento 30-60 ms, EQ cut <200 Hz and
// bell cut 2.5-4 kHz, hall reverb 2.5-4 s with 20-40 ms pre-delay, lowpassed tail.
// Saxophone: reed model - sawtooth + resonant lowpass + breath noise + growl/subtone.

struct Voice {
    bool active=false, releasing=false;
    int note=60, type=0, layer=0;
    float velocity=0.8f, phase=0, phaseTri=0, phaseOct=0, phaseSaw=0, phaseLayer=0;
    double freq=440, targetFreq=440, glideCoeff=0.001;
    float env=0, breathEnv=0, age=0, vibPhase=0, flutterPhase=0;
    float noiseLP=0, noiseBP=0, pink[3]={0,0,0};
    float lpState=0, hpState=0, bellState=0;
    void start(int n,float vel,int t,int lay,double glideMs,double sr){
        note=n; velocity=vel; type=t; layer=lay; active=true; releasing=false;
        targetFreq=juce::MidiMessage::getMidiNoteInHertz(n);
        if(env<0.01f) freq=targetFreq; // legato keeps old freq -> portamento
        glideCoeff=1.0-std::exp(-1.0/(sr*glideMs*0.001));
        age=0; breathEnv=0;
    }
    void stop(){ releasing=true; }
};

class OcarinaGalaxiesProcessor : public juce::AudioProcessor {
public:
    OcarinaGalaxiesProcessor();
    ~OcarinaGalaxiesProcessor() override = default;
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "OCARINA GALAXIES"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return ocarina::kNumPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int i) override { loadPreset(i); }
    const juce::String getProgramName(int i) override {
        return (i>=0&&i<ocarina::kNumPresets)?ocarina::kPresets[i].name:""; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    int currentPreset=0;
    juce::String currentName="Soprano Ceramic Pure";
    int currentType=0, currentLayer=0;
    bool animationEnabled=false; int animationStyle=0, synthQuality=0, animationQuality=0;
    juce::StringArray favourites, locks;
    OneShotLayer oneShot; bool autoPlay=false, muted=false; float uiScale=0.40f; int transformCount=0;
    void vary(float amount, juce::int64 seed, bool fromPreset);
    void transformCore(){ ++transformCount; vary(0.15f, (juce::int64)transformCount*7919+currentName.hashCode64(), true); }
    void mutate(){ vary(0.08f, juce::Random::getSystemRandom().nextInt64(), false); }
    void loadPreset(int index);
    void loadGenerated(long long index);
    float param(const char* id){ return *apvts.getRawParameterValue(id); }
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::array<Voice,32> voices;
    double sampleRate=44100; float pitchBend=0, modWheel=0; bool sustain=false;
    // chorus + ping-pong delay
    std::vector<float> chorusBuf, delayL, delayR; int chorusPos=0, delayPos=0; float chorusPhase=0;
    // Schroeder reverb with pre-delay
    std::vector<float> preDelay; int prePos=0;
    struct Comb{ std::vector<float> b; int p=0; float lp=0; };
    struct Allpass{ std::vector<float> b; int p=0; };
    std::array<Comb,8> combs; std::array<Allpass,4> allpasses;
    float renderVoice(Voice& v);
    Loudness loud; prosound::Reverb rvb; AutoArp arp; bool held[128]={}; float base[12]={};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OcarinaGalaxiesProcessor)
};
