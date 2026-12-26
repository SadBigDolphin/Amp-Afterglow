#include "Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace glow
{
Processor::Processor() : AudioProcessor(BusesProperties()
    .withInput("Input",AudioChannelSet::stereo(),true)
    .withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"Afterglow",layout())
{
    for(int i=0;i<count;++i) raw[i]=state.getRawParameterValue(specs[i].id);
}

void Processor::change(int key,float amount)
{
    auto* p=state.getParameter(specs[key].id);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(amount));
    p->endChangeGesture();
}

void Processor::applyPreset(int index)
{
    if(!isPositiveAndBelow(index,(int)std::size(patches))) return;
    const auto& p=patches[index];
    Values v;
    for(int j=0;j<count;++j) v[j]=specs[j].initial;
    v[aChannel]=p.a; v[aGain]=p.gainA; v[aCab]=p.cabA;
    v[bChannel]=p.b; v[bGain]=p.gainB; v[bCab]=p.cabB;
    v[blend]=p.balance; v[mass]=p.weight; v[density]=p.drive; v[velvet]=p.soft;
    v[clarity]=p.detail; v[roomType]=p.space; v[room]=p.wet; v[route]=p.routing;
    if(index>0)
    {
        v[endBlend]=p.routing==2?50.f:std::max(68.f,v[blend]);
        v[endGainA]=std::min(92.f,v[aGain]+19);
        v[endGainB]=std::min(94.f,v[bGain]+31);
        v[endMass]=std::min(90.f,v[mass]+21);
        v[endDensity]=std::min(94.f,v[density]+31);
        v[endRoom]=std::min(78.f,v[room]+17);
        v[endClarity]=v[clarity]*.82f;
        v[endVelvet]=v[velvet]*.92f;
        for(int s:{0,stride})
        {
            int h=(int)v[s+aChannel];
            v[s+aBass]=shape((float)h,48,51,53,43);
            v[s+aMid]=shape((float)h,50,48,54,58);
            v[s+aChime]=shape((float)h,62,58,45,43);
            v[s+aBloom]=shape((float)h,19,58,63,37);
            v[s+aMic1]=h==0?3.f:0.f;
            v[s+aMic2]=h==3?1.f:2.f;
            v[s+aMix]=h==3?40.f:56.f;
        }
    }
    for(int j=route;j<count;++j) if(j!=gate && j!=oversampling) change(j,v[j]);
    patch=index;
}

bool Processor::isBusesLayoutSupported(const BusesLayout& b) const
{
    auto s=b.getMainOutputChannelSet();
    return s==b.getMainInputChannelSet() && (s==AudioChannelSet::mono() || s==AudioChannelSet::stereo());
}

Values Processor::targets() const
{
    Values v;
    for(int i=0;i<count;++i)
    {
        float x=value(i);
        if(!std::isfinite(x)) x=specs[i].initial;
        x=jlimit(specs[i].lo,specs[i].hi,x);
        // Canonicalise APVTS defaults and host-normalised values to the
        // same tenth-percent ticks before interpolating the two scenes.
        v[i]=specs[i].hi==100 ? std::round(x*10.f)/1000.f:x;
    }
    for(auto k:{input,output,gate}) v[k]=Decibels::decibelsToGain(v[k]);
    return v;
}

void Processor::acceptIR()
{
    if(auto* ir=mailbox.consume())
    {
        supplied=ir->rate>0;
        if(supplied)
        {
            if(external.getCurrentIRSize()<=1) settle=roundToInt(rate*.065f);
            external.loadImpulseResponse(std::move(ir->samples),ir->rate,
                Conv::Stereo::yes,Conv::Trim::no,Conv::Normalise::yes);
        }
    }
}

void Processor::prepareToPlay(double sr,int size)
{
    rate=(float)sr;
    capacity=jlimit(64,1024,size);
    curves.resize(capacity);
    for(auto* b:{&signal,&direct}) b->setSize(2,capacity);
    for(auto& r:rigs) r.prepare(rate,capacity);
    space.prepare(rate);
    acceptIR();
    external.prepare({sr,(uint32)capacity,2});
    settle=0; irFade.reset(sr,.025);
    const int latency=roundToInt(rigs[0].os.getLatencyInSamples());
    dry.setSize(2,latency);
    setLatencySamples(latency);
    for(auto& ramp:ramps) ramp.reset(sr,.021);
    reset();
}

void Processor::reset()
{
    if(!capacity) return;
    const auto start=targets();
    for(int j=0;j<count;++j) ramps[j].setCurrentAndTargetValue(start[j]);
    for(auto& f:front) { f={}; f.prepare(rate); }
    dry.clear(); cursor=0;
    rigs[0].reset((int)start[aCab]); rigs[1].reset((int)start[bCab]);
    space.reset(); external.reset();
    irFade.setCurrentAndTargetValue(supplied && !settle && external.getCurrentIRSize()>1 ? 1.f:0.f);
    inputPeak=outputPeak=0.f;
}

void Processor::processBlock(AudioBuffer<float>& audio,MidiBuffer&) { render(audio,false); }
void Processor::processBlockBypassed(AudioBuffer<float>& audio,MidiBuffer&) { render(audio,true); }
void Processor::render(AudioBuffer<float>& audio,bool forceDry)
{
    ScopedNoDenormals guard;
    if (!capacity || !audio.getNumChannels() || !audio.getNumSamples()) return;
    auto v=targets();
    if (forceDry) v[bypass]=1;
    // A parked rig may contain an arbitrary partial host block. Clear it
    // while inaudible before starting the fade back from single mode.
    if(v[route]>0 && ramps[route].getCurrentValue()==0)
        rigs[1].reset((int)v[bCab]);

    for(int i=0;i<count;++i) ramps[i].setTargetValue(v[i]);
    for(int i=0;i<audio.getNumSamples();i+=capacity)
        processChunk(Block(audio).getSubBlock(i,std::min(capacity,audio.getNumSamples()-i)));
}

void Processor::processChunk(Block block)
{
    const int n=(int)block.getNumSamples(), nc=(int)block.getNumChannels();
    auto portion=[&](AudioBuffer<float>& buf){return Block(buf).getSubsetChannelBlock(0,nc).getSubBlock(0,n);};
    float inMax=0,outMax=0;
    bool runB=ramps[route].getCurrentValue()>0 || ramps[route].isSmoothing();
    for(int i=0;i<n;++i)
    {
        auto& v=curves[i];
        for(int j=0;j<count;++j) v[j]=ramps[j].getNextValue();
        for(int j=0;j<oversampling-endBlend;++j)
        {
            int key=morphKeys[j];
            v[key]=v[crescendo]>=1.f ? v[endBlend+j] : lerpf(v[key],v[endBlend+j],v[crescendo]);
        }
        for(int c=0;c<nc;++c)
        {
            auto& sample=block.getChannelPointer(c)[i];
            if(!std::isfinite(sample)) sample=0;
            float x=jlimit(-20.f,20.f,sample*v[input]);
            inMax=std::max(inMax,std::abs(x));
            signal.setSample(c,i,front[c].run(x,v));
            std::swap(sample,dry.getWritePointer(c)[cursor]);
        }
        if(++cursor==dry.getNumSamples()) cursor=0;
    }
    auto source=portion(signal);
    rigs[0].render(source,curves.data(),0,(int)ramps[aCab].getTargetValue());
    if(runB) rigs[1].render(source,curves.data(),stride,(int)ramps[bCab].getTargetValue());
    for(int c=0;c<nc;++c)
        for(int i=0;i<n;++i)
        {
            const auto& v=curves[i];
            auto mix=[&](float a,float b)
            {
                float both=lerpf(a,b,v[blend]);
                float stereo=nc==1 ? both : c==0 ? a*std::min(1.f,2-2*v[blend]):b*std::min(1.f,2*v[blend]);
                return v[route]<=1 ? lerpf(a,both,v[route]):lerpf(both,stereo,v[route]-1);
            };
            auto cab=mix(rigs[0].cab.getSample(c,i),runB?rigs[1].cab.getSample(c,i):0);
            auto head=mix(rigs[0].head.getSample(c,i),runB?rigs[1].head.getSample(c,i):0);
            direct.setSample(c,i,head);
            signal.setSample(c,i,lerpf(cab,head,std::max(0.f,v[cabinetMode]-1)));
        }
    acceptIR();
    if(supplied || irFade.getCurrentValue()>0)
    {
        auto clean=portion(direct);
        external.process(dsp::ProcessContextReplacing<float>(clean));
    }
    bool loaded=supplied && external.getCurrentIRSize()>1;
    irFade.setTargetValue(loaded && !settle ? 1.f:0.f);
    if(loaded) settle=std::max(0,settle-n);
    for(int i=0;i<n;++i)
    {
        auto& v=curves[i];
        float fade=irFade.getNextValue()*(1-std::abs(v[cabinetMode]-1));
        float pair[2]{};
        for(int c=0;c<nc;++c)
            pair[c]=lerpf(signal.getSample(c,i),direct.getSample(c,i)*2.f,fade);
        if(nc==1) pair[1]=pair[0];
        space.run(pair[0],pair[1],v);
        if(nc==1) pair[0]=(pair[0]+pair[1])*.5f;
        for(int c=0;c<nc;++c)
        {
            auto& sample=block.getChannelPointer(c)[i];
            float x=pair[c]*v[output];
            if(std::abs(x)>.85f) x=std::copysign(.85f+.15f*sat((std::abs(x)-.85f)/.15f),x);
            if(v[bypass]<1) sample=lerpf(x,sample,v[bypass]);
            outMax=std::max(outMax,std::abs(sample));
        }
    }
    inputPeak=std::max(inputPeak.load(),inMax);
    outputPeak=std::max(outputPeak.load(),outMax);
}

static bool decode(const MemoryBlock& wav,Impulse& ir)
{
    if (!wav.getSize() || wav.getSize()>2*1024*1024) return false;
    std::unique_ptr<AudioFormatReader> reader(WavAudioFormat().createReaderFor(new MemoryInputStream(wav,false),true));
    if (!reader || reader->numChannels<1 || reader->numChannels>2 || reader->sampleRate<8000 ||
        reader->sampleRate>192000 || reader->lengthInSamples<2 || reader->lengthInSamples>reader->sampleRate*.5)
        return false;
    ir.samples.setSize((int)reader->numChannels,(int)reader->lengthInSamples);
    if (!reader->read(&ir.samples,0,ir.samples.getNumSamples(),0,true,true)) return false;
    for (int c=0;c<ir.samples.getNumChannels();++c)
        for (int i=0;i<ir.samples.getNumSamples();++i)
            if (!std::isfinite(ir.samples.getSample(c,i))) return false;
    if (ir.samples.getMagnitude(0,ir.samples.getNumSamples())<1.e-6f) return false;
    ir.rate=reader->sampleRate;
    return true;
}

bool Processor::loadIR(const File& file)
{
    MemoryBlock wav;
    Impulse ir;
    if (file.getSize()>2*1024*1024 || !file.loadFileAsData(wav) || !decode(wav,ir)) return false;
    {
        const ScopedLock guard(irLock);
        state.state.setProperty("ir",wav.toBase64Encoding(),nullptr);
        state.state.setProperty("irName",file.getFileName(),nullptr);
        mailbox.publish(std::move(ir));
    }
    change(cabinetMode,1);
    return true;
}

String Processor::irName() const
{
    const ScopedLock guard(irLock);
    return state.state["irName"].toString();
}

void Processor::getStateInformation(MemoryBlock& data)
{
    const ScopedLock guard(irLock);
    auto tree=state.copyState();
    tree.setProperty("preset",patch.load(),nullptr);
    if (auto xml=tree.createXml()) copyXmlToBinary(*xml,data);
}
void Processor::setStateInformation(const void* data,int size)
{
    auto xml=getXmlFromBinary(data,size);
    if (!xml || !xml->hasTagName("Afterglow")) return;
    auto tree=ValueTree::fromXml(*xml);
    MemoryBlock wav;
    Impulse ir;
    auto encoded=tree["ir"].toString();
    if (!encoded.isEmpty() && (!wav.fromBase64Encoding(encoded) || !decode(wav,ir))) return;
    const ScopedLock guard(irLock);
    for(auto& s:specs)
    {
        auto child=tree.getChildWithProperty("id",s.id);
        if(!child.isValid())
            tree.appendChild(ValueTree("PARAM",{{"id",s.id},{"value",s.id==specs[oversampling].id ? 1.f : s.initial}}),nullptr);
        else if(!std::isfinite((float)child["value"])) return;
    }
    state.replaceState(tree);
    patch=jlimit(0,(int)std::size(patches)-1,(int)tree["preset"]);
    mailbox.publish(std::move(ir));
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new glow::Processor; }
