#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout OcarinaGalaxiesProcessor::layout(){
    using P=juce::AudioParameterFloat;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> ps;
    auto add=[&](const char* id,const char* name,float def){
        ps.push_back(std::make_unique<P>(juce::ParameterID{id,1},name,
            juce::NormalisableRange<float>(0.f,1.f,0.001f),def)); };
    add("breath","Breath",0.5f); add("vibrato","Vibrato",0.55f);
    add("scoop","Scoop",0.45f); add("flutter","Flutter",0.15f);
    add("tone","Tone",0.6f); add("air","Air",0.5f);
    add("glide","Glide",0.4f); add("reverb","Reverb",0.65f);
    add("chorus","Chorus",0.15f); add("delay","Delay",0.2f);
    add("octaveMix","Octave Mix",0.07f); add("saturation","Saturation",0.15f);
    add("volume","Volume",0.8f); add("loudness","Loudness",0.667f); add("oneVol","One-Shot Vol",0.6f); add("onePitch","One-Shot Pitch",0.5f);
    ps.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"oneLoop",1},"One-Shot Loop",false));
    return {ps.begin(),ps.end()};
}
OcarinaGalaxiesProcessor::OcarinaGalaxiesProcessor()
 : AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
   apvts(*this,nullptr,"PARAMS",layout()) { loadPreset(0); }

void OcarinaGalaxiesProcessor::loadPreset(int i){
    if(i<0||i>=ocarina::kNumPresets) return;
    currentPreset=i; auto&p=ocarina::kPresets[i];
    currentName=p.name; currentType=p.type; currentLayer=p.layer;
    auto set=[&](const char* id,float v){
        if(auto* par=apvts.getParameter(id)) par->setValueNotifyingHost(par->convertTo0to1(v)); };
    set("breath",p.breath); set("vibrato",p.vibrato); set("scoop",p.scoop);
    set("flutter",p.flutter); set("tone",p.tone); set("air",p.air);
    set("glide",p.glide); set("reverb",p.reverb); set("chorus",p.chorus);
    set("delay",p.delay); set("octaveMix",p.octaveMix); set("saturation",p.saturation);
    transformCount=0; const char* ids[]={"breath","vibrato","scoop","flutter","tone","air","glide","reverb","chorus","delay","octaveMix","saturation"};
    for(int k=0;k<12;k++) base[k]=param(ids[k]);
}
void OcarinaGalaxiesProcessor::vary(float amount,juce::int64 seed,bool fromPreset){
    juce::Random r(seed); const char* ids[]={"breath","vibrato","scoop","flutter","tone","air","glide","reverb","chorus","delay","octaveMix","saturation"};
    for(int k=0;k<12;k++) if(auto* p=apvts.getParameter(ids[k])){
        const float from=fromPreset?base[k]:param(ids[k]);
        p->setValueNotifyingHost(juce::jlimit(0.0f,0.85f,from+(r.nextFloat()*2.0f-1.0f)*amount)); }
}
void OcarinaGalaxiesProcessor::loadGenerated(long long index){
    auto g=ocarina::generate(index);
    currentPreset=-1; transformCount=0; currentName=juce::String(g.name); currentType=g.preset.type; currentLayer=g.preset.layer;
    auto set=[&](const char* id,float v){
        if(auto* par=apvts.getParameter(id)) par->setValueNotifyingHost(par->convertTo0to1(v)); };
    set("breath",g.preset.breath); set("vibrato",g.preset.vibrato); set("scoop",g.preset.scoop);
    set("flutter",g.preset.flutter); set("tone",g.preset.tone); set("air",g.preset.air);
    set("glide",g.preset.glide); set("reverb",g.preset.reverb); set("chorus",g.preset.chorus);
    set("delay",g.preset.delay); set("octaveMix",g.preset.octaveMix); set("saturation",g.preset.saturation);
    const char* ids[]={"breath","vibrato","scoop","flutter","tone","air","glide","reverb","chorus","delay","octaveMix","saturation"};
    for(int k=0;k<12;k++) base[k]=param(ids[k]);
}
void OcarinaGalaxiesProcessor::prepareToPlay(double sr,int){
    sampleRate=sr; keyboardState.reset(); loud.prepare(sr); setLatencySamples(loud.latency());
    { juce::Reverb::Parameters rp; rp.wetLevel=0.f; rp.dryLevel=0.f; rvb.setSampleRate(sr); rvb.setParameters(rp); rvb.reset(); }
    chorusBuf.assign((size_t)(sr*0.05),0.f); chorusPos=0;
    delayL.assign((size_t)(sr*1.0),0.f); delayR.assign((size_t)(sr*1.0),0.f); delayPos=0;
    preDelay.assign((size_t)(sr*0.04),0.f); prePos=0; // 40 ms pre-delay max
    const int combMs[8]={29,31,37,41,43,47,53,59};
    for(int i=0;i<8;i++){ combs[i].b.assign((size_t)(sr*combMs[i]/1000.0),0.f); combs[i].p=0; combs[i].lp=0; }
    const int apMs[4]={5,3,2,1};
    for(int i=0;i<4;i++){ allpasses[i].b.assign((size_t)(sr*apMs[i]/1000.0),0.f); allpasses[i].p=0; }
}
static float whiteNoise(){ static uint32_t s=22222; s^=s<<13; s^=s>>17; s^=s<<5;
    return (float)(s&0xFFFFFF)/(float)0x800000-1.f; }

float OcarinaGalaxiesProcessor::renderVoice(Voice& v){
    float breath=param("breath"), vib=param("vibrato"), scoop=param("scoop"),
          flutter=param("flutter"), tone=param("tone"), air=param("air");
    float dt=1.f/(float)sampleRate; v.age+=dt;
    // legato portamento 30-60 ms (glide param maps into that range)
    v.freq+=(v.targetFreq-v.freq)*v.glideCoeff;
    // breath-driven pitch drift: dip cents at attack, settle into tune
    float dip=-scoop*35.f*std::exp(-v.age*6.f); // cents
    // delayed vibrato 5-6 Hz, 10-20 cents, swells in after ~0.35 s
    float vibAmt=vib*(0.4f+modWheel)*juce::jmin(1.f,juce::jmax(0.f,(v.age-0.35f)*1.5f));
    v.vibPhase+=dt*(5.f+vib*1.f);
    float vibCents=std::sin(v.vibPhase*juce::MathConstants<float>::twoPi)*20.f*vibAmt;
    float flutterAmt=flutter;
    v.flutterPhase+=dt*11.f;
    float flutterPitch=std::sin(v.flutterPhase*juce::MathConstants<float>::twoPi)*12.f*flutterAmt;
    double cents=dip+vibCents+flutterPitch+pitchBend*200.f;
    double f=v.freq*std::pow(2.0,cents/1200.0);
    // envelopes: breath chiff attacks faster than tone
    float target=v.releasing?0.f:1.f;
    float rate=v.releasing?dt*3.5f:dt*9.f;
    v.env+=(target-v.env)*juce::jmin(1.f,rate);
    v.breathEnv+=(target-v.breathEnv)*juce::jmin(1.f,dt*(v.releasing?8.f:28.f));
    if(v.releasing&&v.env<0.001f){ v.active=false; return 0.f; }
    float vibVol=1.f+std::sin(v.vibPhase*juce::MathConstants<float>::twoPi)*0.12f*vibAmt;
    float flutterVol=1.f-(0.5f+0.5f*std::sin(v.flutterPhase*juce::MathConstants<float>::twoPi))*0.45f*flutterAmt;
    float out=0;
    // pink-ish noise (Paul Kellet approximation)
    float w=whiteNoise();
    v.pink[0]=0.997f*v.pink[0]+0.029591f*w;
    v.pink[1]=0.985f*v.pink[1]+0.032534f*w;
    v.pink[2]=0.950f*v.pink[2]+0.048056f*w;
    float pink=(v.pink[0]+v.pink[1]+v.pink[2]+w*0.05f)*3.5f;
    if(v.type==1){
        // SAXOPHONE reed: sawtooth + resonant lowpass + breath + growl/subtone
        v.phaseSaw+=(float)(f/sampleRate); if(v.phaseSaw>=1) v.phaseSaw-=1;
        float saw=2.f*v.phaseSaw-1.f;
        float cut=600.f+tone*3800.f*breath;
        float a=juce::jmin(1.f,(float)(2*juce::MathConstants<double>::pi*cut/sampleRate));
        v.lpState+=a*(saw-v.lpState);
        float growl=1.f+std::sin(v.age*juce::MathConstants<float>::twoPi*32.f)*0.25f*flutter;
        float subtone=std::sin(v.phase*juce::MathConstants<float>::twoPi)*0.3f*(1.f-tone);
        v.phase+=(float)(f/sampleRate); if(v.phase>=1) v.phase-=1;
        out=(v.lpState*0.8f+subtone)*growl+pink*air*0.12f*v.breathEnv;
    } else {
        // OCARINA Helmholtz vessel: sine + filtered triangle + octave 5-10%
        v.phase+=(float)(f/sampleRate); if(v.phase>=1) v.phase-=1;
        v.phaseTri+=(float)(f/sampleRate); if(v.phaseTri>=1) v.phaseTri-=1;
        v.phaseOct+=(float)(2*f/sampleRate); if(v.phaseOct>=1) v.phaseOct-=1;
        float sine=std::sin(v.phase*juce::MathConstants<float>::twoPi);
        float tri=2.f*std::abs(2.f*v.phaseTri-1.f)-1.f;
        float oct=std::sin(v.phaseOct*juce::MathConstants<float>::twoPi);
        float body=sine*0.78f+tri*0.22f*tone+oct*param("octaveMix");
        body=std::tanh(body*(1.f+param("saturation")*1.6f)); // clay/wood body
        // breath layer: pink noise bandpass near note frequency
        float bpA=juce::jmin(1.f,(float)(2*juce::MathConstants<double>::pi*f/sampleRate));
        v.noiseLP+=bpA*(pink-v.noiseLP);
        v.noiseBP+=bpA*((pink-v.noiseLP)-v.noiseBP);
        float chiff=v.noiseBP*air*breath*0.55f*v.breathEnv;
        out=body+chiff;
        // layered voice underneath
        if(v.type==2&&v.layer>0){
            double lf=f*(v.layer==1?2.0:v.layer==6?0.5:1.0);
            v.phaseLayer+=(float)(lf/sampleRate); if(v.phaseLayer>=1) v.phaseLayer-=1;
            float lay=std::sin(v.phaseLayer*juce::MathConstants<float>::twoPi);
            if(v.layer==5) lay*=std::exp(-v.age*2.5f); // harp/bells decay
            out+=lay*0.28f;
        }
    }
    // EQ: highpass ~200 Hz, gentle bell cut 2.5-4 kHz (one-pole approximations)
    float hpA=(float)(2*juce::MathConstants<double>::pi*200.0/sampleRate);
    v.hpState+=hpA*(out-v.hpState); out=out-v.hpState*0.85f;
    float bellA=(float)(2*juce::MathConstants<double>::pi*3200.0/sampleRate);
    v.bellState+=juce::jmin(1.f,bellA)*(out-v.bellState);
    out-= (out-v.bellState)*0.18f;
    return out*v.env*v.velocity*vibVol*flutterVol;
}
void OcarinaGalaxiesProcessor::processBlock(juce::AudioBuffer<float>& buf,juce::MidiBuffer& midi){
    juce::ScopedNoDenormals noDenormals;
    keyboardState.processNextMidiBuffer(midi,0,buf.getNumSamples(),true);
    arp.process(midi,buf.getNumSamples(),sampleRate,autoPlay,false,0.5f);
    for(auto meta:midi){
        auto m=meta.getMessage();
        oneShot.midi(m);
        if(m.isNoteOnOrOff()) held[m.getNoteNumber()]=m.isNoteOn();
        if(m.isNoteOn()){
            // monophonic legato: reuse sounding voice for glide, else free voice
            Voice* v=nullptr;
            for(auto&x:voices) if(x.active&&!x.releasing){ v=&x; break; }
            if(!v) for(auto&x:voices) if(!x.active){ v=&x; break; }
            if(!v) v=&voices[0];
            double glideMs=30.0+param("glide")*30.0; // 30-60 ms
            v->start(m.getNoteNumber(),m.getFloatVelocity(),currentType,currentLayer,glideMs,sampleRate);
        } else if(m.isNoteOff()){
            if(!sustain) for(auto&x:voices) if(x.active&&x.note==m.getNoteNumber()) x.stop();
        } else if(m.isPitchWheel()) pitchBend=(m.getPitchWheelValue()-8192)/8192.f;
        else if(m.isController()&&m.getControllerNumber()==1) modWheel=m.getControllerValue()/127.f;
        else if(m.isController()&&m.getControllerNumber()==64){
            sustain=m.getControllerValue()>=64;
            if(!sustain) for(auto&x:voices) if(!held[x.note]) x.stop();
        }
    }
    int maxVoices=synthQuality==0?8:synthQuality==1?16:synthQuality==2?24:32;
    float rev=param("reverb"), cho=param("chorus"), dly=param("delay"), vol=param("volume");
    auto* L=buf.getWritePointer(0); auto* R=buf.getNumChannels()>1?buf.getWritePointer(1):L;
    const float oneVol=param("oneVol"), semis=(param("onePitch")-0.5f)*24.0f; const bool loop=param("oneLoop")>0.5f;
    const juce::SpinLock::ScopedTryLockType shotLock(oneShot.lock);
    const float boost=Loudness::gainFromDb(param("loudness")*18.0f);
    { juce::Reverb::Parameters rp; rp.roomSize=0.7f+0.2f*rev; rp.damping=0.45f; rp.wetLevel=rev*0.18f; rp.dryLevel=0.f; rp.width=1.f; rvb.setParameters(rp); }
    for(int i=0;i<buf.getNumSamples();i++){
        float s=0; int used=0;
        for(auto&v:voices){ if(v.active&&used<maxVoices){ s+=renderVoice(v); used++; } }
        if(shotLock.isLocked()) s+=oneShot.next(sampleRate,semis,loop)*oneVol;
        s*=0.5f*vol;
        float wetL=s, wetR=s;
        // chorus
        if(cho>0.001f&&!chorusBuf.empty()){
            chorusPhase+=1.f/(float)sampleRate*0.6f;
            int d=(int)((0.012f+0.008f*std::sin(chorusPhase*juce::MathConstants<float>::twoPi))*sampleRate);
            int rp=(chorusPos-d+(int)chorusBuf.size())%(int)chorusBuf.size();
            float c=chorusBuf[(size_t)rp];
            chorusBuf[(size_t)chorusPos]=s; chorusPos=(chorusPos+1)%(int)chorusBuf.size();
            wetL+=c*cho*0.5f; wetR+=c*cho*0.35f;
        }
        // ping-pong delay ~375 ms
        if(dly>0.001f&&!delayL.empty()){
            int d=(int)(sampleRate*0.375); int rp=(delayPos-d+(int)delayL.size())%(int)delayL.size();
            float dl=delayL[(size_t)rp], dr=delayR[(size_t)rp];
            delayL[(size_t)delayPos]=s+dr*0.38f; delayR[(size_t)delayPos]=s*0.7f+dl*0.38f;
            delayPos=(delayPos+1)%(int)delayL.size();
            wetL+=dl*dly*0.4f; wetR+=dr*dly*0.4f;
        }
        // hall reverb: 40 ms pre-delay into the shared reverb
        if(rev>0.001f&&!preDelay.empty()){
            float rl=preDelay[(size_t)prePos], rr=rl; preDelay[(size_t)prePos]=s;
            prePos=(prePos+1)%(int)preDelay.size();
            rvb.processStereo(&rl,&rr,1); wetL+=rl; wetR+=rr;
        }
        loud.process(wetL,wetR,muted?0.f:boost);
        L[i]=wetL;
        if(R!=L) R[i]=wetR;
    }
}
juce::AudioProcessorEditor* OcarinaGalaxiesProcessor::createEditor(){
    return new OcarinaGalaxiesEditor(*this); }
void OcarinaGalaxiesProcessor::getStateInformation(juce::MemoryBlock& dest){
    auto state=apvts.copyState();
    state.setProperty("preset",currentPreset,nullptr);
    state.setProperty("presetName",currentName,nullptr);
    state.setProperty("anim",animationEnabled,nullptr);
    state.setProperty("animStyle",animationStyle,nullptr);
    state.setProperty("synthQuality",synthQuality,nullptr);
    state.setProperty("animQuality",animationQuality,nullptr);
    state.setProperty("favourites",favourites.joinIntoString("|"),nullptr);
    state.setProperty("type",currentType,nullptr); state.setProperty("layer",currentLayer,nullptr);
    state.setProperty("locks",locks.joinIntoString("|"),nullptr); state.setProperty("uiScale",uiScale,nullptr);
    state.setProperty("shot",oneShot.path,nullptr);
    juce::MemoryOutputStream mos(dest,false); state.writeToStream(mos);
}
void OcarinaGalaxiesProcessor::setStateInformation(const void* data,int size){
    auto state=juce::ValueTree::readFromData(data,(size_t)size);
    if(state.isValid()){
        apvts.replaceState(state);
        animationEnabled=(bool)state.getProperty("anim",false);
        animationStyle=(int)state.getProperty("animStyle",0);
        synthQuality=(int)state.getProperty("synthQuality",0);
        animationQuality=(int)state.getProperty("animQuality",0);
        favourites=juce::StringArray::fromTokens(state.getProperty("favourites","").toString(),"|","");
        int p=(int)state.getProperty("preset",0);
        currentPreset=(p>=0&&p<ocarina::kNumPresets)?p:-1;
        currentName=state.getProperty("presetName",currentName).toString();
        currentType=(int)state.getProperty("type",0); currentLayer=(int)state.getProperty("layer",0);
        locks=juce::StringArray::fromTokens(state.getProperty("locks","").toString(),"|","");
        uiScale=(float)state.getProperty("uiScale",0.40f);
        const char* ids[]={"breath","vibrato","scoop","flutter","tone","air","glide","reverb","chorus","delay","octaveMix","saturation"};
        for(int k=0;k<12;k++) base[k]=param(ids[k]);
        const auto path=state.getProperty("shot","").toString();
        if(juce::File::isAbsolutePath(path)) oneShot.load(juce::File(path));
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){
    return new OcarinaGalaxiesProcessor(); }
