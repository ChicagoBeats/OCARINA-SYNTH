#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class GalaxyKeyboard : public juce::MidiKeyboardComponent {
public:
    GalaxyKeyboard(juce::MidiKeyboardState& s)
        : MidiKeyboardComponent(s,juce::MidiKeyboardComponent::horizontalKeyboard){
        setAvailableRange(24,96); setOctaveForMiddleC(4);
    }
    void drawWhiteNote(int n,juce::Graphics& g,juce::Rectangle<float> a,
                       bool down,bool over,juce::Colour line,juce::Colour text) override{
        auto r=down?a.withTrimmedTop(4.f):a;
        g.setColour(down?juce::Colour(0xff2a6cff):juce::Colours::white); g.fillRect(r);
        g.setColour(line); g.drawRect(r);
        if(down){ g.setColour(juce::Colour(0xffff2a4d)); g.drawRect(r,2.f); }
        if(n%12==0){ g.setColour(text); g.setFont(11.f);
            g.drawText("C"+juce::String(n/12-1),r.removeFromBottom(16.f),
                       juce::Justification::centred); }
        juce::ignoreUnused(over);
    }
    void drawBlackNote(int,juce::Graphics& g,juce::Rectangle<float> a,
                       bool down,bool,juce::Colour) override{
        auto r=down?a.withTrimmedTop(3.f):a;
        g.setColour(down?juce::Colour(0xffff2a4d):juce::Colours::black); g.fillRect(r);
        if(down){ g.setColour(juce::Colour(0xff2a6cff)); g.drawRect(r,2.f); }
    }
};

class OcarinaGalaxiesEditor : public juce::AudioProcessorEditor,
                              public juce::Timer, public juce::ListBoxModel {
public:
    explicit OcarinaGalaxiesEditor(OcarinaGalaxiesProcessor&);
    ~OcarinaGalaxiesEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    int getNumRows() override;
    void paintListBoxItem(int,juce::Graphics&,int,int,bool) override;
    void listBoxItemClicked(int,const juce::MouseEvent&) override;
    void selectedRowsChanged(int) override;
private:
    OcarinaGalaxiesProcessor& proc;
    juce::Label title, display, catLabel, presetLabel;
    juce::TextEditor search, genBox;
    juce::TextButton prevBtn{"<"}, nextBtn{">"}, favBtn{"♥"}, randomBtn{"Random"},
                     goBtn{"Go"}, starBtn{"☆"}, optionsBtn{"Options"};
    juce::ListBox catList, presetList;
    GalaxyKeyboard keyboard;
    struct Knob{ juce::Slider s; juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::TextButton mainB{"MAIN"},editB{"EDIT"},shotB{"1-SHOT"},catDice{"Cat Dice"},pageB{"Next >"},transformB{"Transform"},
        mutateB{"Mutate"},muteB{"Mute"},autoB{"Auto OFF"},aliveB{"Alive OFF"};
    juce::ComboBox sizeBox; std::unique_ptr<ParamPage> editPage,shotPage; int pageStart=0;
    struct CatModel : juce::ListBoxModel {
        OcarinaGalaxiesEditor& e; explicit CatModel(OcarinaGalaxiesEditor& x):e(x){}
        int getNumRows() override { return (int)e.cats.size(); }
        void paintListBoxItem(int r,juce::Graphics& g,int w,int h,bool s) override { e.paintCategory(r,g,w,h,s); }
        void listBoxItemClicked(int r,const juce::MouseEvent&) override { e.chooseCategory(r); }
    } catModel{*this};
    void paintCategory(int,juce::Graphics&,int,int,bool); void chooseCategory(int); void setView(int); void syncButtons();
    std::vector<std::string> cats;
    std::vector<int> shown; int currentCat=0; bool showingCats=true;
    float animTime=0;
    void rebuildPresets(); void loadShown(int row); void showOptions();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OcarinaGalaxiesEditor)
};
