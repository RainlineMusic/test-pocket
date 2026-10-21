#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "UserDefaults.h"

DuckPocketAudioProcessor::DuckPocketAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input",juce::AudioChannelSet::stereo(),true)
        .withInput("Sidechain",juce::AudioChannelSet::stereo(),true)
        .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
      parameters(*this,nullptr,"PARAMETERS",layout())
{
    license->checkOnOpen();
    amount=parameters.getRawParameterValue("amount");
    duration=parameters.getRawParameterValue("duration");
    low=parameters.getRawParameterValue("scLow");
    high=parameters.getRawParameterValue("scHigh");
    bypass=parameters.getRawParameterValue("bypass");
    balance=parameters.getRawParameterValue("msBalance");
    processLow=parameters.getRawParameterValue("processLow");
    processHigh=parameters.getRawParameterValue("processHigh");
    outputGain=parameters.getRawParameterValue("outputGain");
    durationPercent=parameters.getRawParameterValue("durationPercent");
    relativeDuration=parameters.getRawParameterValue("relativeDuration");
    mix=parameters.getRawParameterValue("mix");attack=parameters.getRawParameterValue("attack");legacyAttack=parameters.getRawParameterValue("legacyAttack");
    lookaheadChoice=parameters.getRawParameterValue("lookahead");attackMs=parameters.getRawParameterValue("attackMs");extendedAttack=parameters.getRawParameterValue("extendedAttack");
    sidechainNormalization=parameters.getRawParameterValue("scNormalize");
    // Startup defaults only. A host-provided project state always wins later.
    const auto defaults=pocket::UserDefaults::read();
    auto initialise=[this](const char* id,float value){auto* parameter=parameters.getParameter(id);parameter->setValueNotifyingHost(parameter->convertTo0to1(value));};
    initialise("lookahead",float(defaults.lookahead));
    initialise("relativeDuration",defaults.percentage?1.f:0.f);
    initialise("attackMs",juce::jmin(5.f,float(getLookaheadMs())));
    parameters.addParameterListener("lookahead",this);
    setLatencySamples(pocket::Engine::latencyForRate(preparedRate.load(),float(getLookaheadMs())));
}

DuckPocketAudioProcessor::~DuckPocketAudioProcessor(){parameters.removeParameterListener("lookahead",this);cancelPendingUpdate();}
int DuckPocketAudioProcessor::getLookaheadMs() const noexcept {
    constexpr int values[]{1,5,10,25};
    const float index=lookaheadChoice->load();
    return values[std::isfinite(index)?juce::jlimit(0,3,juce::roundToInt(index)):2];
}
void DuckPocketAudioProcessor::handleAsyncUpdate(){
    setLatencySamples(pocket::Engine::latencyForRate(preparedRate.load(),float(getLookaheadMs())));
}
void DuckPocketAudioProcessor::parameterChanged(const juce::String&,float){
    // State replacement can notify while APVTS holds its state lock. Defer host
    // callbacks until it has finished; menu selection explicitly flushes below.
    triggerAsyncUpdate();
}
void DuckPocketAudioProcessor::selectLookahead(int index){
    auto set=[this](const char* id,float value){auto* p=parameters.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();};
    // Old automation keeps its original 0..5 ms mapping until explicitly opting
    // into a longer horizon. Never reinterpret the existing parameter ID.
    if(index>1&&!usesExtendedAttack()){set("attackMs",attack->load());set("extendedAttack",1.f);}
    constexpr int values[]{1,5,10,25};index=juce::jlimit(0,3,index);
    if(values[index]!=getLookaheadMs())set("legacyAttack",0.f);
    auto& a=attackParameter();const float current=a.convertFrom0to1(a.getValue());
    if(current>values[index]){a.beginChangeGesture();a.setValueNotifyingHost(a.convertTo0to1(float(values[index])));a.endChangeGesture();}
    set("lookahead",float(index));
    pocket::UserDefaults::setLookahead(index);
    if(auto* manager=juce::MessageManager::getInstanceWithoutCreating();manager&&manager->isThisTheMessageThread()){
        cancelPendingUpdate();handleAsyncUpdate();
    }
}

void DuckPocketAudioProcessor::selectDurationMode(bool percentage){
    auto* parameter=parameters.getParameter("relativeDuration");
    parameter->beginChangeGesture();parameter->setValueNotifyingHost(percentage?1.f:0.f);parameter->endChangeGesture();
    pocket::UserDefaults::setPercentage(percentage);
}

static juce::NormalisableRange<float> logHzRange()
{
    return {20.f,20000.f,
        [](float start,float end,float proportion){return start*std::pow(end/start,proportion);},
        [](float start,float end,float value){return std::log(juce::jlimit(start,end,value)/start)/std::log(end/start);},
        [](float start,float end,float value){return juce::jlimit(start,end,value);}};
}

juce::AudioProcessorValueTreeState::ParameterLayout DuckPocketAudioProcessor::layout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<juce::AudioParameterFloat>("amount","Influence",juce::NormalisableRange<float>(0,150,.1f),100.f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>("scLow","Sidechain Low",logHzRange(),20.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("scHigh","Sidechain High",logHzRange(),20000.f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("bypass","Bypass",false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("msBalance","M/S balance",juce::NormalisableRange<float>(-1,1,.001f),0.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("duration","Duration",juce::NormalisableRange<float>(5,2000,1,.35f),2000.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("processLow","Processing Low",logHzRange(),20.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("processHigh","Processing High",logHzRange(),20000.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("outputGain","Output Gain",juce::NormalisableRange<float>(-12.f,6.f,.01f),0.f));
    // Append, never repurpose the old millisecond parameter: host automation
    // stores parameter indices/normalised values independently of our XML.
    p.push_back(std::make_unique<juce::AudioParameterFloat>("durationPercent","Duration Percent",juce::NormalisableRange<float>(1.f,100.f,1.f),100.f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("relativeDuration","Percentage Duration",true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("mix","Mix",juce::NormalisableRange<float>(0.f,100.f,1.f),100.f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("attack","Attack (legacy 5 ms)",juce::NormalisableRange<float>(0.f,5.f,.1f),0.f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("legacyAttack","Legacy Attack",false,juce::AudioParameterBoolAttributes().withAutomatable(false)));
    p.push_back(std::make_unique<juce::AudioParameterChoice>("lookahead","Lookahead",juce::StringArray{"1 ms (low latency)","5 ms","10 ms","25 ms"},2,juce::AudioParameterChoiceAttributes().withAutomatable(false)));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("attackMs","Attack",juce::NormalisableRange<float>(0.f,50.f,.1f),5.f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("extendedAttack","Extended Attack",true,juce::AudioParameterBoolAttributes().withAutomatable(false)));
    p.push_back(std::make_unique<juce::AudioParameterBool>("scNormalize","Sidechain normalization",false,juce::AudioParameterBoolAttributes().withAutomatable(false)));
    return {p.begin(),p.end()};
}

// The six common host rates are converted offline. Decoding/allocation occurs
// only at prepareToPlay, never on a click or inside processBlock.
void DuckPocketAudioProcessor::prepareDuck(double sampleRate)
{
    struct Asset { double rate; const char* data; int size; };
    const Asset assets[]{
        {44100.,BinaryData::Duck44100_wav,BinaryData::Duck44100_wavSize},
        {48000.,BinaryData::Duck48000_wav,BinaryData::Duck48000_wavSize},
        {88200.,BinaryData::Duck88200_wav,BinaryData::Duck88200_wavSize},
        {96000.,BinaryData::Duck96000_wav,BinaryData::Duck96000_wavSize},
        {176400.,BinaryData::Duck176400_wav,BinaryData::Duck176400_wavSize},
        {192000.,BinaryData::Duck192000_wav,BinaryData::Duck192000_wavSize},
    };
    const Asset* chosen=&assets[0];
    for(const auto& asset:assets)if(std::abs(asset.rate-sampleRate)<std::abs(chosen->rate-sampleRate))chosen=&asset;
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(new juce::MemoryInputStream(chosen->data,size_t(chosen->size),false),true));
    duckAudio.setSize(1,0);
    if(reader){
        juce::AudioBuffer<float> source(1,int(reader->lengthInSamples));
        if(reader->read(&source,0,source.getNumSamples(),0,true,false)){
            if(sampleRate==chosen->rate)duckAudio=std::move(source);
            else {
                // Unusual rates: inexpensive linear conversion once at preparation.
                const int count=juce::jmax(1,juce::roundToInt(source.getNumSamples()*sampleRate/chosen->rate));
                duckAudio.setSize(1,count);
                const auto* input=source.getReadPointer(0);auto* output=duckAudio.getWritePointer(0);
                for(int i=0;i<count;++i){const double position=i*chosen->rate/sampleRate;const int a=juce::jmin(source.getNumSamples()-1,int(position)),b=juce::jmin(a+1,source.getNumSamples()-1);output[i]=input[a]+float(position-a)*(input[b]-input[a]);}
            }
        }
    }
    duckPosition=duckAudio.getNumSamples();duckRequested.store(false,std::memory_order_release);
}
void DuckPocketAudioProcessor::mixDuck(juce::AudioBuffer<float>& output)
{
    if(duckRequested.exchange(false,std::memory_order_acq_rel))duckPosition=0;
    const int count=juce::jmin(output.getNumSamples(),duckAudio.getNumSamples()-duckPosition);
    if(count<=0)return;
    for(int channel=0;channel<output.getNumChannels();++channel)output.addFrom(channel,0,duckAudio,0,duckPosition,count);
    duckPosition+=count;
}

void DuckPocketAudioProcessor::prepareToPlay(double sr,int)
{
    preparedRate.store(pocket::Engine::validatedSampleRate(sr));
    prepareDuck(preparedRate.load());
    monitorMix=0.f;
    engine.reset(sr,amount->load()*.01f,float(getLookaheadMs()));
    setLatencySamples(engine.latency());
    decimation=juce::jmax(1,int(pocket::Engine::validatedSampleRate(sr)/2400.0));
    captured=0;
    capture={};
    // Host transport resets DSP; the display timeline stays monotonic so
    // both graph histories survive stop/start and prepareToPlay calls.
}

void DuckPocketAudioProcessor::reset()
{
    duckRequested.store(false,std::memory_order_release);duckPosition=duckAudio.getNumSamples();
    engine.reset(getSampleRate(),amount->load()*.01f,float(getLookaheadMs()));
    setLatencySamples(engine.latency());
    captured=0;
    capture={};
    // Host transport resets DSP; the display timeline stays monotonic so
    // both graph histories survive stop/start and prepareToPlay calls.
}

bool DuckPocketAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    if(l.inputBuses.size()!=2||l.outputBuses.size()!=1)return false;
    auto in=l.getMainInputChannelSet(),out=l.getMainOutputChannelSet(),key=l.getChannelSet(true,1);
    return in==out&&(out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo())
        &&(key.isDisabled()||key==juce::AudioChannelSet::mono()||key==juce::AudioChannelSet::stereo());
}

void DuckPocketAudioProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m)
{
    processAudio(b,m,false);
}

void DuckPocketAudioProcessor::processAudio(juce::AudioBuffer<float>& b,juce::MidiBuffer&,bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    auto main=getBusBuffer(b,true,0);
    auto key=getBusBuffer(b,true,1);
    const int mainChannels=main.getNumChannels();
    const int keyChannels=key.getNumChannels();
    if(mainChannels==0)return;

    displayBypass.store(hostBypass,std::memory_order_relaxed);
    engine.setLookaheadMs(float(getLookaheadMs()));
    const bool activated=isActivated();
    const bool monitoring=activated&&!hostBypass&&bypass->load()<=.5f&&listenSidechain.load(std::memory_order_relaxed);
    const float monitorStep=1.f/float(preparedRate.load()*.005);
    engine.configure(amount->load()*.01f,duration->load(),low->load(),high->load(),
                     !activated||hostBypass||bypass->load()>.5f,balance->load(),
                     processLow->load(),processHigh->load(),activated?outputGain->load():0.f,durationPercent->load(),relativeDuration->load()>.5f,mix->load(),usesExtendedAttack()?attackMs->load():attack->load(),legacyAttack->load()>.5f,sidechainNormalization->load()>.5f);

    auto* mainL=main.getWritePointer(0);
    auto* mainR=mainChannels>1?main.getWritePointer(1):nullptr;
    const auto* keyL=keyChannels>0?key.getReadPointer(0):nullptr;
    const auto* keyR=keyChannels>1?key.getReadPointer(1):keyL;
    const bool show=editorOpen.load(std::memory_order_relaxed);
    const double step=1./pocket::Engine::validatedSampleRate(getSampleRate());

    for(int n=0;n<b.getNumSamples();++n)
    {
        const float l=mainL[n],r=mainR?mainR[n]:l;
        const float kl=keyL?keyL[n]:0.f,kr=keyR?keyR[n]:kl;
        auto v=engine.process({l,r},{kl,kr});
        if(!activated){v.out=v.dry;v.gain=1.f;monitorMix=0.f;}
        monitorMix=juce::jlimit(0.f,1.f,monitorMix+(monitoring?monitorStep:-monitorStep));
        const float monitorL=mainR?v.key[0]:.5f*(v.key[0]+v.key[1]);
        mainL[n]=v.out[0]+monitorMix*(monitorL-v.out[0]);
        if(mainR)mainR[n]=v.out[1]+monitorMix*(v.key[1]-v.out[1]);
        traceTime+=step;

        if(!show){captured=0;continue;}
        const float keyLo=juce::jmin(v.key[0],v.key[1]),keyHi=juce::jmax(v.key[0],v.key[1]);
        const float outLo=juce::jmin(v.out[0],v.out[1]),outHi=juce::jmax(v.out[0],v.out[1]);
        if(!captured)capture={keyLo,keyHi,outLo,outHi,v.gain,traceTime,traceGeneration.load(std::memory_order_relaxed)};
        else {
            capture.keyLo=juce::jmin(capture.keyLo,keyLo); capture.keyHi=juce::jmax(capture.keyHi,keyHi);
            capture.outLo=juce::jmin(capture.outLo,outLo); capture.outHi=juce::jmax(capture.outHi,outHi);
            capture.gain=juce::jmin(capture.gain,v.gain); capture.time=traceTime;
        }
        if(++captured>=decimation){
            int a,s,c,d;fifo.prepareToWrite(1,a,s,c,d);
            if(s){traces[size_t(a)]=capture;fifo.finishedWrite(1);}
            captured=0;
        }
    }
    if(activated)mixDuck(main);
}

bool DuckPocketAudioProcessor::popTrace(PocketTrace& v)
{
    int a,s,b,c;fifo.prepareToRead(1,a,s,b,c);if(!s)return false;
    v=traces[size_t(a)];fifo.finishedRead(1);return true;
}

void DuckPocketAudioProcessor::getStateInformation(juce::MemoryBlock& d)
{
    auto state=parameters.copyState();
    state.setProperty("uiWidth",editorWidth.load(),nullptr);
    state.removeProperty("uiExpanded",nullptr);
    state.setProperty("schemaVersion",6,nullptr);
    if(auto x=state.createXml())copyXmlToBinary(*x,d);
}

void DuckPocketAudioProcessor::setStateInformation(const void* d,int n)
{
    if(auto x=getXmlFromBinary(d,n))if(x->hasTagName(parameters.state.getType())){
        auto state=juce::ValueTree::fromXml(*x);
        // Older projects may contain parameter nodes that have no DSP meaning.
        // Keep every active parameter value while discarding obsolete state.
        for(int i=state.getNumChildren();--i>=0;){
            const auto child=state.getChild(i);
            const auto id=child.getProperty("id").toString();
            if(juce::StringArray{"tolerance","low","high","maxReduction","release","phaseAware","mode","sustain"}.contains(id))
                state.removeChild(i,nullptr);
        }
        editorWidth.store(int(state.getProperty("uiWidth",0)));
        const int schema=int(state.getProperty("schemaVersion",0));
        const bool legacy=schema<2;
        const bool preserveAttack=schema<3&&!state.getChildWithProperty("id","attack").isValid();
        const bool oldAttack=!state.getChildWithProperty("id","attackMs").isValid();
        const bool missingLookahead=!state.getChildWithProperty("id","lookahead").isValid();
        // Version 4 used indices 3/4 for 20/50 ms; both migrate to 25 ms.
        // Migrate before range validation, and retain 5 ms for pre-choice projects.
        if(schema<5&&!missingLookahead){auto choice=state.getChildWithProperty("id","lookahead");if(float(choice.getProperty("value"))>=3.f)choice.setProperty("value",3.f,nullptr);}
        state.removeProperty("uiExpanded",nullptr);
        for(auto* parameter:getParameters()){
            auto* ranged=dynamic_cast<juce::RangedAudioParameter*>(parameter);
            if(ranged==nullptr)continue;
            auto node=state.getChildWithProperty("id",ranged->getParameterID());
            if(!node.isValid()){
                node=juce::ValueTree("PARAM");node.setProperty("id",ranged->getParameterID(),nullptr);
                node.setProperty("value",ranged->convertFrom0to1(ranged->getDefaultValue()),nullptr);state.appendChild(node,nullptr);
            }
            const float value=float(node.getProperty("value"));
            node.setProperty("value",std::isfinite(value)?ranged->getNormalisableRange().snapToLegalValue(juce::jlimit(ranged->getNormalisableRange().start,ranged->getNormalisableRange().end,value)):ranged->convertFrom0to1(ranged->getDefaultValue()),nullptr);
        }
        if(missingLookahead)state.getChildWithProperty("id","lookahead").setProperty("value",1.f,nullptr);
        if(preserveAttack)state.getChildWithProperty("id","legacyAttack").setProperty("value",1.f,nullptr);
        if(oldAttack){state.getChildWithProperty("id","extendedAttack").setProperty("value",0.f,nullptr);state.getChildWithProperty("id","attackMs").setProperty("value",state.getChildWithProperty("id","attack").getProperty("value"),nullptr);}
        if(legacy)state.getChildWithProperty("id","relativeDuration").setProperty("value",0.f,nullptr);
        state.setProperty("schemaVersion",6,nullptr);
        const int horizons[]{1,5,10,25};
        const int horizon=horizons[juce::jlimit(0,3,int(state.getChildWithProperty("id","lookahead").getProperty("value")))];
        auto activeAttack=state.getChildWithProperty("id",float(state.getChildWithProperty("id","extendedAttack").getProperty("value"))>.5f?"attackMs":"attack");
        activeAttack.setProperty("value",juce::jmin(float(horizon),float(activeAttack.getProperty("value"))),nullptr);
        parameters.replaceState(state);
    }
}

juce::AudioProcessorEditor* DuckPocketAudioProcessor::createEditor(){license->checkOnOpen();return new DuckPocketAudioProcessorEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new DuckPocketAudioProcessor();}



