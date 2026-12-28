#include "PluginEditor.h"

OcarinaGalaxiesEditor::OcarinaGalaxiesEditor(OcarinaGalaxiesProcessor& p)
 : AudioProcessorEditor(&p), proc(p), keyboard(p.keyboardState) {
       title.setText("OCARINA GALAXIES  by Hazel Bandz",juce::dontSendNotification);
    title.setFont(juce::Font(26.f,juce::Font::bold));
    title.setColour(juce::Label::textColourId,juce::Colours::white);
    addAndMakeVisible(title);
    display.setFont(juce::Font(20.f,juce::Font::bold));
    display.setColour(juce::Label::textColourId,juce::Colour(0xff9fd0ff));
    display.setText(proc.currentName,juce::dontSendNotification);
    addAndMakeVisible(display);
    catLabel.setText("CATEGORIES",juce::dontSendNotification);
    presetLabel.setText("PRESETS",juce::dontSendNotification);
    for(auto*l:{&catLabel,&presetLabel}){
        l->setColour(juce::Label::textColourId,juce::Colours::white);
        l->setFont(juce::Font(15.f,juce::Font::bold)); addAndMakeVisible(l); }
    search.setTextToShowWhenEmpty("Search presets...",juce::Colours::grey);
    search.onTextChange=[this]{ pageStart=0; rebuildPresets(); };
    addAndMakeVisible(search);
    genBox.setTextToShowWhenEmpty("Endless #",juce::Colours::grey);
    addAndMakeVisible(genBox);
    cats=ocarina::categories();
    catList.setModel(&catModel); presetList.setModel(this);
    catList.setRowHeight(26); presetList.setRowHeight(26);
    addAndMakeVisible(catList); addAndMakeVisible(presetList);
    auto btn=[&](juce::TextButton& b,std::function<void()> fn){
        b.onClick=fn; addAndMakeVisible(b); };
    btn(prevBtn,[this]{ if(!shown.empty()){ int r=presetList.getSelectedRow();
        loadShown(r<=0?(int)shown.size()-1:r-1);} });
    btn(nextBtn,[this]{ if(!shown.empty()){ int r=presetList.getSelectedRow();
        loadShown(r+1>=(int)shown.size()?0:r+1);} });
    btn(favBtn,[this]{
        if(proc.favourites.contains(proc.currentName))
            proc.favourites.removeString(proc.currentName);
        else proc.favourites.add(proc.currentName);
        presetList.repaint(); });
    btn(randomBtn,[this]{ auto r=juce::Random::getSystemRandom();
        proc.loadGenerated((r.nextInt64()&0x7fffffffffffLL)%ocarina::kGeneratorSpace);
        display.setText(proc.currentName,juce::dontSendNotification); });
    btn(goBtn,[this]{ auto t=genBox.getText().trim();
        if(t.isNotEmpty()){ proc.loadGenerated(t.getLargeIntValue());
            display.setText(proc.currentName,juce::dontSendNotification); } });
    starBtn.setButtonText(juce::String::charToString(proc.animationEnabled?0x2605:0x2606));
    btn(starBtn,[this]{ proc.animationEnabled=!proc.animationEnabled;
        starBtn.setButtonText(juce::String::charToString(proc.animationEnabled?0x2605:0x2606));
        syncButtons();
        if(proc.animationEnabled) startTimerHz(30); else { stopTimer(); repaint(); } });
    btn(optionsBtn,[this]{ showOptions(); });
    const char* ids[]={"breath","vibrato","scoop","flutter","tone","air","glide",
                       "reverb","chorus","delay","octaveMix","saturation","volume"};
    const char* names[]={"Breath","Vibrato","Scoop","Flutter","Tone","Air","Glide",
                         "Reverb","Chorus","Delay","Octave","Saturation","Volume"};
    for(int i=0;i<13;i++){
        auto k=std::make_unique<Knob>();
        k->s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,64,18);
        k->l.setText(names[i],juce::dontSendNotification);
        k->l.setJustificationType(juce::Justification::centred);
        k->l.setColour(juce::Label::textColourId,juce::Colours::white);
        k->att=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            proc.apvts,ids[i],k->s);
        addAndMakeVisible(k->s); addAndMakeVisible(k->l);
        knobs.push_back(std::move(k));
    }
    addAndMakeVisible(keyboard);
    favBtn.setButtonText(juce::String::charToString(0x2665));
    for(auto*b:{&mainB,&editB,&shotB,&catDice,&pageB,&transformB,&mutateB,&muteB,&autoB,&aliveB}) addAndMakeVisible(b);
    mainB.onClick=[this]{ setView(0); }; editB.onClick=[this]{ setView(1); }; shotB.onClick=[this]{ setView(2); };
    catDice.onClick=[this]{
        const juce::String cat=(proc.currentPreset>=0)?juce::String(ocarina::kPresets[proc.currentPreset].category):juce::String(cats[(size_t)currentCat]);
        juce::Array<int> pool; for(int i=0;i<ocarina::kNumPresets;i++) if(cat==ocarina::kPresets[i].category) pool.add(i);
        if(!pool.isEmpty()){ proc.loadPreset(pool[juce::Random::getSystemRandom().nextInt(pool.size())]);
            display.setText(proc.currentName,juce::dontSendNotification); } };
    pageB.onClick=[this]{ pageStart+=400; rebuildPresets(); presetList.scrollToEnsureRowIsOnscreen(0); loadShown(0); };
    transformB.onClick=[this]{ proc.transformCore(); display.setText(proc.currentName+"  Transform "+juce::String(proc.transformCount),juce::dontSendNotification); };
    mutateB.onClick=[this]{ proc.mutate(); };
    muteB.onClick=[this]{ proc.muted=!proc.muted; syncButtons(); };
    autoB.onClick=[this]{ proc.autoPlay=!proc.autoPlay; syncButtons(); };
    aliveB.onClick=[this]{ starBtn.triggerClick(); };
    const int sizes[]={25,40,50,75,100,125,150,175,200};
    for(int v:sizes) sizeBox.addItem(juce::String(v)+"%",v);
    sizeBox.setSelectedId(juce::roundToInt(proc.uiScale*100.f),juce::dontSendNotification);
    sizeBox.onChange=[this]{ proc.uiScale=sizeBox.getSelectedId()/100.f;
        setSize(juce::roundToInt(1536*proc.uiScale),juce::roundToInt(1152*proc.uiScale)); };
    addAndMakeVisible(sizeBox);
    const juce::Colour back(0xfa070c22);
    editPage=std::make_unique<ParamPage>(proc.apvts,std::vector<PageSection>{{"Breath",{"breath","air","scoop","flutter"}},{"Tone",{"tone","octaveMix","saturation","glide","vibrato"}},{"FX",{"reverb","chorus","delay"}},{"Output",{"volume","loudness"}}},proc.locks,nullptr,back);
    shotPage=std::make_unique<ParamPage>(proc.apvts,std::vector<PageSection>{{"1-Shot",{"oneVol","onePitch","oneLoop","volume"}}},proc.locks,&proc.oneShot,back);
    addChildComponent(*editPage); addChildComponent(*shotPage);
    rebuildPresets(); syncButtons();
    // size last so every child gets laid out
    setResizable(true,true); setResizeLimits(384,288,3072,2304); getConstrainer()->setFixedAspectRatio(4.0/3.0);
    setSize(juce::roundToInt(1536*proc.uiScale),juce::roundToInt(1152*proc.uiScale));
    if(proc.animationEnabled) startTimerHz(30); // default OFF: no timer, zero CPU
}
OcarinaGalaxiesEditor::~OcarinaGalaxiesEditor(){ stopTimer(); }
void OcarinaGalaxiesEditor::showOptions(){
    juce::PopupMenu m;
    m.addItem(1,"Animations On",true,proc.animationEnabled);
    const char* styles[]={"Starfield Flow","Water Ripple","Nebula Drift","Galaxy Spiral","Aurora Waves"};
    juce::PopupMenu sm;
    for(int i=0;i<5;i++) sm.addItem(10+i,styles[i],true,proc.animationStyle==i);
    m.addSubMenu("Animation Style",sm);
    juce::PopupMenu qm; const char* q[]={"Low","Medium","High","Ultra"};
    for(int i=0;i<4;i++) qm.addItem(20+i,q[i],true,proc.synthQuality==i);
    m.addSubMenu("Synth Quality",qm);
    juce::PopupMenu aq;
    for(int i=0;i<4;i++) aq.addItem(30+i,q[i],true,proc.animationQuality==i);
    m.addSubMenu("Animation Quality",aq);
    m.addItem(40,"Battery Saver (Low + animations off)");
    m.addItem(41,"Balanced"); m.addItem(42,"Max Quality");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&optionsBtn),
      [this](int r){
        if(r==1){ proc.animationEnabled=!proc.animationEnabled;
            starBtn.setButtonText(juce::String::charToString(proc.animationEnabled?0x2605:0x2606));
            if(proc.animationEnabled) startTimerHz(30); else { stopTimer(); repaint(); } }
        else if(r>=10&&r<15){ proc.animationStyle=r-10; proc.animationEnabled=true;
            starBtn.setButtonText(juce::String::charToString(0x2605)); startTimerHz(30); }
        else if(r>=20&&r<24) proc.synthQuality=r-20;
        else if(r>=30&&r<34) proc.animationQuality=r-30;
        else if(r==40){ proc.synthQuality=0; proc.animationQuality=0;
            proc.animationEnabled=false; starBtn.setButtonText(juce::String::charToString(0x2606)); stopTimer(); repaint(); }
        else if(r==41){ proc.synthQuality=1; proc.animationQuality=1;
            proc.animationEnabled=true; starBtn.setButtonText(juce::String::charToString(0x2605)); startTimerHz(30); }
        else if(r==42){ proc.synthQuality=3; proc.animationQuality=3;
            proc.animationEnabled=true; starBtn.setButtonText(juce::String::charToString(0x2605)); startTimerHz(30); }
        syncButtons();
      });
}
void OcarinaGalaxiesEditor::rebuildPresets(){
    shown.clear();
    auto q=search.getText().trim().toLowerCase();
    for(int i=0;i<ocarina::kNumPresets;i++){
        auto&p=ocarina::kPresets[i];
        if(q.isNotEmpty()){
            if(!juce::String(p.name).toLowerCase().contains(q)
               &&!juce::String(p.category).toLowerCase().contains(q)) continue;
        } else if(cats[(size_t)currentCat]!=p.category) continue;
        shown.push_back(i);
    }
    if(pageStart>=(int)shown.size()) pageStart=0; // list shows max 400; Next gives a fresh list
    if(!shown.empty()) shown=std::vector<int>(shown.begin()+pageStart,shown.begin()+juce::jmin((int)shown.size(),pageStart+400));
    presetList.updateContent(); presetList.repaint();
    catList.updateContent(); catList.repaint();
}
void OcarinaGalaxiesEditor::loadShown(int row){
    if(row<0||row>=(int)shown.size()) return;
    proc.loadPreset(shown[(size_t)row]);
    display.setText(proc.currentName,juce::dontSendNotification);
    presetList.selectRow(row); presetList.repaint();
}
int OcarinaGalaxiesEditor::getNumRows(){ return (int)shown.size(); }
void OcarinaGalaxiesEditor::paintCategory(int row,juce::Graphics& g,int w,int h,bool){
    if(row<0||row>=(int)cats.size()) return;
    g.fillAll(row==currentCat?juce::Colour(0xff1a4dff):juce::Colour(0xff0a1028));
    g.setColour(juce::Colours::white); g.setFont(16.f);
    int count=0; for(auto&p:ocarina::kPresets) if(cats[(size_t)row]==p.category) count++;
    g.drawText(cats[(size_t)row],8,0,w-60,h,juce::Justification::centredLeft);
    g.drawText(juce::String(count),w-55,0,48,h,juce::Justification::centredRight);
}
void OcarinaGalaxiesEditor::chooseCategory(int row){
    if(row<0||row>=(int)cats.size()) return;
    currentCat=row; pageStart=0; search.setText({},false); rebuildPresets();
}
void OcarinaGalaxiesEditor::paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool sel){
    if(row<0||row>=(int)shown.size()) return;
    g.fillAll(sel?juce::Colour(0xff1a4dff):juce::Colour(0xff0a1028));
    g.setColour(juce::Colours::white); g.setFont(16.f);
    auto&p=ocarina::kPresets[shown[(size_t)row]];
    g.drawText(juce::String(pageStart+row+1)+"  "+p.name,8,0,w-40,h,juce::Justification::centredLeft);
    if(proc.favourites.contains(p.name)){ g.setColour(juce::Colour(0xffff2a4d));
        g.drawText(juce::String::charToString(0x2665),w-32,0,28,h,juce::Justification::centred); }
}
void OcarinaGalaxiesEditor::listBoxItemClicked(int row,const juce::MouseEvent&){ loadShown(row); }
void OcarinaGalaxiesEditor::setView(int v){ editPage->setVisible(v==1); shotPage->setVisible(v==2); }
void OcarinaGalaxiesEditor::syncButtons(){
    muteB.setButtonText(proc.muted?"Muted":"Mute");
    autoB.setButtonText(proc.autoPlay?"Auto ON":"Auto OFF");
    aliveB.setButtonText(proc.animationEnabled?"Alive ON":"Alive OFF");
}
void OcarinaGalaxiesEditor::selectedRowsChanged(int){}
void OcarinaGalaxiesEditor::timerCallback(){ animTime+=0.033f; repaint(); }
void OcarinaGalaxiesEditor::paint(juce::Graphics& g){
    g.fillAll(juce::Colour(0xff050818));
    g.addTransform(juce::AffineTransform::scale(getWidth()/1200.0f));
    const int cw=1200, chh=900;
    if(proc.animationEnabled){
        // skin-only animation behind browser/controls; capped seeded particles
        int n=proc.animationQuality==0?120:proc.animationQuality==1?260:
              proc.animationQuality==2?500:900;
        juce::Random rng(12345);
        for(int i=0;i<n;i++){
            float x=rng.nextFloat(), y=rng.nextFloat();
            float speed=0.01f+rng.nextFloat()*0.05f;
            float xx=std::fmod(x+animTime*speed,1.f);
            float tw=0.4f+0.6f*std::abs(std::sin(animTime*2.f+i));
            if(proc.animationStyle==1){ // water ripple rings from centre
                float r=std::fmod(animTime*0.15f+i*0.07f,1.f)*1200*0.7f;
                g.setColour(juce::Colour(0xff2a6cff).withAlpha(0.12f*(1.f-r/900.f)));
                g.drawEllipse(cw/2.f-r,chh/2.f-r*0.6f,r*2,r*1.2f,2.f);
                if(i>14) break; continue;
            }
            g.setColour((i%7==0?juce::Colour(0xffff2a4d):juce::Colours::white)
                        .withAlpha(0.7f*tw));
            g.fillEllipse(xx*cw,y*chh,2.f,2.f);
        }
    }
    g.setColour(juce::Colour(0xff2a6cff)); g.drawRect(0,0,cw,chh,3);
}
void OcarinaGalaxiesEditor::resized(){
    auto a=juce::Rectangle<int>(0,0,1200,900).reduced(14);
    for(auto* child:getChildren()) if(dynamic_cast<juce::ResizableCornerComponent*>(child)==nullptr)
        child->setTransform(juce::AffineTransform::scale(getWidth()/1200.0f));
    auto top=a.removeFromTop(46);
    title.setBounds(top.removeFromLeft(560));
    starBtn.setBounds(top.removeFromRight(48));
    optionsBtn.setBounds(top.removeFromRight(92));
    auto disp=a.removeFromTop(40);
    prevBtn.setBounds(disp.removeFromLeft(44));
    nextBtn.setBounds(disp.removeFromLeft(44));
    favBtn.setBounds(disp.removeFromRight(48));
    randomBtn.setBounds(disp.removeFromRight(92));
    goBtn.setBounds(disp.removeFromRight(52));
    genBox.setBounds(disp.removeFromRight(150));
    display.setBounds(disp);
    auto bar=a.removeFromTop(34);
    for(auto*b:{&mainB,&editB,&shotB,&catDice,&pageB,&autoB,&aliveB}) b->setBounds(bar.removeFromLeft(100)); // Auto next to Alive
    sizeBox.setBounds(bar.removeFromRight(100));
    if(editPage!=nullptr){ const juce::Rectangle<int> pa(14,a.getY(),1172,500); editPage->setBounds(pa); shotPage->setBounds(pa); }
    search.setBounds(a.removeFromTop(34));
    auto labels=a.removeFromTop(24);
    catLabel.setBounds(labels.removeFromLeft(320));
    presetLabel.setBounds(labels);
    auto browser=a.removeFromTop(300);
    catList.setBounds(browser.removeFromLeft(320));
    presetList.setBounds(browser);
    auto knobRow=a.removeFromTop(118);
    int kw=knobRow.getWidth()/13;
    for(auto&k:knobs){
        auto cell=knobRow.removeFromLeft(kw);
        k->l.setBounds(cell.removeFromTop(20));
        k->s.setBounds(cell);
    }
    auto actions=a.removeFromTop(64);
    auto col=actions.removeFromRight(240);
    transformB.setBounds(col.removeFromTop(32)); // Transform above Mutate / Mute
    mutateB.setBounds(col.removeFromLeft(120)); muteB.setBounds(col);
    keyboard.setBounds(a); keyboard.setKeyWidth(keyboard.getWidth()/43.f);
}
