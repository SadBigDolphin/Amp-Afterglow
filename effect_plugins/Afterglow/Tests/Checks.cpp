#include "../Source/Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

using namespace juce;
using glow::Processor;
static void check(bool valid, String message)
{
    if (!valid) throw std::runtime_error(message.toStdString());
}

static void manifest(Processor& p, File file)
{
    auto doc=JSON::parse(file);
    auto* list=doc["parameters"].getArray();
    check(doc["plugin"].toString()==p.getName() && doc["version"].toString()==JucePlugin_VersionString &&
          list && list->size()==p.getParameters().size(),"Manifest");
    StringArray seen;
    for(int i=0;i<list->size();++i)
    {
        const auto& row=list->getReference(i);
        auto* q=p.state.getParameter(row["id"].toString());
        check(q && p.getParameters()[i]==q && q->getName(64)==row["name"].toString() &&
              !seen.contains(q->getName(64)),"Order or name");
        seen.add(q->getName(64));
        auto near=[](float a,float b){ return std::abs(a-b)<.0002f; };
        check(near(q->convertFrom0to1(q->getDefaultValue()),(float)row["default"]),"Default "+seen[i]);
        auto range=q->getNormalisableRange();
        if (auto* texts=row["choices"].getArray())
        {
            check(q->getNumSteps()==texts->size(),"Choices");
            for(int j=0;j<texts->size();++j)
                check(q->getText(q->convertTo0to1((float)j),64)==(*texts)[j].toString(),"Choice "+seen[i]);
        }
        else if (row["type"].toString()=="bool") check(q->isBoolean(),"Toggle");
        else check(near(range.start,row["min"]) && near(range.end,row["max"]) &&
                   near(range.interval,row["step"]) && near(range.skew,row["skew"]) &&
                   q->getLabel()==row["unit"].toString(),"Range "+seen[i]);
        for(float value:{0.f,.5f,1.f})
        {
            const float snapped=range.snapToLegalValue(range.convertFrom0to1(value));
            check(near(q->convertFrom0to1(q->convertTo0to1(snapped)),snapped),"Mapping "+seen[i]);
        }
    }
    std::cout<<"Manifest OK: "<<seen.size()<<std::endl;
}
static void set(Processor& p,const char* id,float value)
{
    auto* q=p.state.getParameter(id);
    check(q!=nullptr,"Parameter");
    q->setValueNotifyingHost(q->convertTo0to1(value));
}

static void exportSpec(File f)
{
    auto obj=[](){return var(new DynamicObject());};
    auto doc=obj();
    auto* root=doc.getDynamicObject();
    root->setProperty("schemaVersion",1);
    root->setProperty("plugin",JucePlugin_Name);
    root->setProperty("version",JucePlugin_VersionString);
    root->setProperty("kind","effect");
    Array<var> list;
    for(auto& s:glow::specs)
    {
        auto entry=obj();
        auto* e=entry.getDynamicObject();
        e->setProperty("id",s.id); e->setProperty("name",s.name);
        e->setProperty("description",s.info);
        e->setProperty("type",s.toggle?"bool":s.options.isEmpty()?"float":"choice");
        e->setProperty("default",s.toggle?var(s.initial>0):var((int)s.initial));
        if(!s.options.isEmpty()) e->setProperty("choices",s.options);
        else if(!s.toggle)
        {
            e->setProperty("min",(int)s.lo); e->setProperty("max",(int)s.hi);
            e->setProperty("step",std::round(s.step*1000)/1000.);
            e->setProperty("skew",1); e->setProperty("unit",s.unit);
        }
        list.add(entry);
    }
    root->setProperty("parameters",list);
    check(f.replaceWithText(JSON::toString(doc)+"\n"),"Manifest write");
}

static void preview(Processor& p,File out)
{
    auto open=[&]{return std::unique_ptr<AudioProcessorEditor>(p.createEditor());};
    auto ui=open();
    auto* panel=ui->getChildComponent(0);
    auto snapshot=[&](String title)
    {
        FileOutputStream stream(out.getChildFile(title+".png"));
        stream.setPosition(0); stream.truncate();
        check(PNGImageFormat().writeImageToStream(ui->createComponentSnapshot(ui->getLocalBounds()),stream),"PNG");
    };
    auto click=[&](String text)
    {
        for(auto* c:panel->getChildren())
            if(auto* b=dynamic_cast<TextButton*>(c); b && b->getName()==text) { b->onClick(); return; }
        check(false,"Missing button "+text);
    };
    check(p.value(glow::oversampling)==0,"Oversampling starts off");
    snapshot("Afterglow");
    click("AMP B"); click("ECLOSION"); click("MICS"); click("II");
    check(p.value(glow::bChannel)==3 && p.value(glow::crescendo)==100,"Head or scene");
    snapshot("Mics");
    int dials=0;
    for(auto* c:panel->getChildren())
        if(auto* s=dynamic_cast<Slider*>(c);s && s->getName().isNotEmpty())
        {
            auto& defs=glow::specs;
            auto def=std::find_if(defs.begin(),defs.end(),[&](auto& d){return s->getName()==d.name;});
            check(def!=defs.end(),"Unknown knob");
            auto* q=p.state.getParameter(def->id);
            s->setValue(s->getMaximum(),sendNotificationSync);
            check(q && q->getValue()>.999f,"Binding "+s->getName());
            s->setValue(s->getDoubleClickReturnValue(),sendNotificationSync);
            check(std::abs(q->getValue()-q->getDefaultValue())<.001f,"Reset "+s->getName());
            ++dials;
        }
    check(dials>38,"Knobs "+String(dials));
    ui.reset();
    set(p,"mass",32.5f);
    ui=open();
    for(auto* c:ui->getChildComponent(0)->getChildren())
        if(auto* s=dynamic_cast<Slider*>(c); s && s->getName()=="Mass")
            check(std::abs(s->getValue()-32.5)<.001,"Reopen");
    ValueTree old("Afterglow");
    old.appendChild(ValueTree("PARAM",{{"id","aGain"},{"value",15.f}}),nullptr);
    MemoryBlock saved;
    AudioProcessor::copyXmlToBinary(*old.createXml(),saved);
    p.setStateInformation(saved.getData(),(int)saved.getSize());
    check(p.value(glow::aGain)==15 && p.value(glow::mass)==52,"Old state");
    p.applyPreset(0);
    check(p.value(glow::oversampling)==1,"Legacy 4x and preset recall");
    set(p,"oversampling",0);
    std::cout<<"UI and old state OK"<<std::endl;
}
static constexpr int rate=48000;
static void writeWave(File f,const AudioBuffer<float>& b)
{
    auto file=f.createOutputStream();
    check(file && file->setPosition(0) && file->truncate().wasOk(),"File");
    std::unique_ptr<OutputStream> stream(std::move(file));
    auto writer=WavAudioFormat().createWriterFor(stream,AudioFormatWriterOptions()
                .withSampleRate(rate).withNumChannels(b.getNumChannels()).withBitsPerSample(24));
    check(writer && writer->writeFromAudioSampleBuffer(b,0,b.getNumSamples()),"WAV");
}

static void response(File out)
{
    Processor p;
    p.prepareToPlay(rate,128);
    MidiBuffer midi;
    AudioBuffer<float> b(1,5003);
    b.clear(); b.setSample(0,0,.31f);
    set(p,"bypass",1); p.reset();
    p.processBlock(b,midi);
    check(b.getSample(0,p.getLatencySamples())==.31f,"Dry latency");
    set(p,"bypass",0);
    set(p,"room",0);
    AudioBuffer<float> ir(1,240);
    ir.clear(); ir.setSample(0,80,.65f); ir.setSample(0,130,.33f);
    const auto path=out.getChildFile("fixture.wav");
    writeWave(path,ir);
    check(p.loadIR(path) && !p.loadIR(out.getChildFile("Afterglow.png")),"WAV validation");
    MemoryBlock state;
    p.getStateInformation(state);
    Processor restored;
    restored.setStateInformation(state.getData(),(int)state.getSize());
    check(restored.irName()=="fixture.wav","IR recall");
    restored.prepareToPlay(rate,128);
    b.clear(); b.setSample(0,0,.5f);
    restored.processBlock(b,midi);
    check(b.getMagnitude(0,0,p.getLatencySamples()+55)<.001f && b.getMagnitude(0,p.getLatencySamples()+76,16)>.005f,"IR audio");
    // Also test first import while prepared, after the background FFT rebuild.
    for(int i=0;i<40;++i)
    {
        b.clear();
        p.processBlock(b,midi);
        Thread::sleep(3);
    }
    b.clear(); b.setSample(0,0,.5f);
    p.processBlock(b,midi);
    check(b.getMagnitude(0,0,p.getLatencySamples()+55)<.001f && b.getMagnitude(0,p.getLatencySamples()+76,16)>.005f,"Live IR");

    std::cout<<"IR, preset restore and bypass OK, latency "<<p.getLatencySamples()<<std::endl;
}
static void automation()
{
    Processor a,b;
    MidiBuffer midi;
    for(auto* p:{&a,&b}) p->prepareToPlay(rate,128);
    AudioBuffer<float> whole(2,4096),pieces(2,4096);
    float error=0;
    for (int step=0;step<8;++step)
    {
        for(auto* p:{&a,&b})
        {
            set(*p,"oversampling",step%2);
            set(*p,"crescendo",step%2?100:0);
            set(*p,"aGain",90.f-step);
            set(*p,"aChannel",step%4);
            set(*p,"aCab",step%6);
            set(*p,"route",step%3);
            set(*p,"space",step%4);
        }
        for(int i=0;i<4096;++i)
        {
            const float x=.12f*std::sin((i+step*4096)*.012f);
            for(int c=0;c<2;++c) whole.setSample(c,i,c==0 ? x : 0);
        }
        pieces.makeCopyOf(whole);
        a.processBlock(whole,midi);
        for(int pos=0;pos<4096;pos+=73)
        {
            AudioBuffer<float> chunk(pieces.getArrayOfWritePointers(),2,pos,std::min(73,4096-pos));
            b.processBlock(chunk,midi);
        }
        for(int i=0;i<4096;++i)
        {
            const auto diff=std::abs(whole.getSample(0,i)-pieces.getSample(0,i));
            check(std::isfinite(diff),"Nonfinite automation");
            error=std::max(error,diff);
        }
    }
    std::cout<<"Block partition error "<<error<<std::endl;
    check(error<.0001f,"Automation block dependence");
}


static void routing()
{
    Processor p;
    MidiBuffer midi;
    p.prepareToPlay(rate,257);
    set(p,"room",0); set(p,"roomEnd",0);
    auto signal=[&](bool play=true)
    {
        p.reset();
        AudioBuffer<float> b(2,12000);
        b.clear();
        if(play)
            for(int c=0;c<2;++c) for(int i=0;i<12000;++i)
                b.setSample(c,i,.11f*std::sin(.024f*i)+.03f*std::sin(.42f*i));
        p.processBlock(b,midi);
        return b;
    };
    auto difference=[](const auto& a,const auto& b,int ca,int cb)
    {
        float d=0;
        for(int i=0;i<a.getNumSamples();++i)
            d=std::max(d,std::abs(a.getSample(ca,i)-b.getSample(cb,i)));
        return d;
    };
    check(signal(false).getMagnitude(0,12000)==0,"Silent input");
    set(p,"route",0);
    auto single=signal();
    set(p,"route",1); set(p,"blend",0);
    check(difference(single,signal(),0,0)<1.e-6f,"Parallel A");
    set(p,"blend",100);
    auto second=signal();
    check(difference(single,second,0,0)>.01f,"Independent heads");
    set(p,"route",2); set(p,"blend",50);
    auto stereo=signal();
    check(difference(single,stereo,0,0)<1.e-5f && difference(second,stereo,0,1)<1.e-5f,"Stereo split");
    set(p,"voice",2);
    check(difference(stereo,signal(),0,0)>.005f,"Voicing");
    set(p,"crescendo",100);
    auto end=signal();
    set(p,"crescendo",0);
    for(int j=0;j<(int)std::size(glow::morphKeys);++j)
    {
        p.change(glow::morphKeys[j],p.value(glow::endBlend+j));
        auto diff=p.value(glow::morphKeys[j])-p.value(glow::endBlend+j);
        if(diff!=0) std::cout<<glow::specs[glow::morphKeys[j]].name<<" rounding "<<diff<<std::endl;
    }
    auto manual=signal();
    auto delta=std::max(difference(end,manual,0,0),difference(end,manual,1,1));
    std::cout<<"Crescendo endpoint error "<<delta<<std::endl;
    check(delta<1.e-5f,"Crescendo endpoint");
    std::cout<<"Silence, routing, voicing and crescendo OK"<<std::endl;
}

static AudioBuffer<float> phrase()
{
    AudioBuffer<float> b(2,rate*6);
    b.clear();
    Random rng(13455);
    // Open voicings and a rising tremolo line. A separate pick position,
    // tuning drift and attack time for each side simulate two takes.
    auto note=[&](int c,double t,int midi,double len,float amplitude)
    {
        int start=roundToInt(rate*(t+rng.nextDouble()*.008));
        int n=std::min(roundToInt(len*rate),b.getNumSamples()-start);
        double f=440*std::pow(2.,(midi-69+(c?.03:-.03))/12.);
        double pos=.09+.055*rng.nextDouble();
        auto* x=b.getWritePointer(c,start);
        for(int h=1;h<=55 && h*f<13000;++h)
        {
            double w=MathConstants<double>::twoPi*f*h*std::sqrt(1+h*h*.000003)/rate;
            double a=amplitude*std::sin(h*pos*3.14159)*std::sin(h*.42)/std::pow(h,1.19);
            double decay=std::exp(-(1.08+.23*h)/rate);
            double y1=0,y2=-std::sin(w),factor=2*std::cos(w);
            for(int i=0;i<n;++i)
            {
                double y=factor*y1-y2;
                y2=y1; y1=y;
                x[i]+=(float)(a*y*std::min({1.,i/100.,(n-i)/1300.}));
                a*=decay;
            }
        }
    };
    for(int c=0;c<2;++c)
    {
        int chords[][6]{{38,45,50,54,57,64},{35,42,50,54,57,62},{31,38,47,50,57,62},{33,40,47,52,57,61}};
        for(int beat=0;beat<4;++beat)
            for(int string=0;string<6;++string)
                note(c,.045+beat*1.375+string*(beat==0?.105:.013),chords[beat][string],1.42,.13f);
        for(int j=0;j<16;++j) note(c,2.81+j*.15,j<4?66:j<8?69:j<12?64:61,.165,.115f);
    }
    b.applyGain(.24f/b.getMagnitude(0,b.getNumSamples()));
    return b;
}

static void auditions(File out)
{
    Processor p;
    p.prepareToPlay(rate,257);
    MidiBuffer midi;
    auto dry=phrase();
    int n=dry.getNumSamples();
    writeWave(out.getChildFile("Synthetic DI.wav"),dry);
    AudioBuffer<float> suite(2,n*5);
    int slot=0;
    for(int j:{18,0,10,12,6})
    {
        p.applyPreset(j);
        p.reset();
        auto wet=dry;
        for(int i=0;i<n;i+=257)
        {
            if(j==6) set(p,"crescendo",std::min(100.f,i*126.f/n));
            AudioBuffer<float> block(wet.getArrayOfWritePointers(),2,i,std::min(257,n-i));
            p.processBlock(block,midi);
        }
        float rms=.5f*(wet.getRMSLevel(0,0,n)+wet.getRMSLevel(1,0,n));
        float peak=wet.getMagnitude(0,n);
        std::cout<<glow::patches[j].title<<" RMS "<<Decibels::gainToDecibels(rms)<<" peak "<<peak<<std::endl;
        check(rms>.003f && peak<1.f,"Render");
        wet.applyGain(std::min(.1f/rms,.91f/peak));
        wet.applyGainRamp(n-2000,2000,1,0);
        for(int c=0;c<2;++c) suite.copyFrom(c,slot*n,wet,c,0,n);
        ++slot;
    }
    writeWave(out.getChildFile("Afterglow.wav"),suite);
    for(int j=0;j<24;++j)
    {
        p.applyPreset(j); p.reset();
        AudioBuffer<float> b(2,12000);
        for(int c=0;c<2;++c) b.copyFrom(c,0,dry,c,rate*3,12000);
        p.processBlock(b,midi);
        check(b.getMagnitude(0,12000)>.001f,"Silent preset");
        for(int c=0;c<2;++c) for(int i=0;i<12000;++i)
            check(std::isfinite(b.getSample(c,i)),"NaN");
    }
}

int main(int argc,char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc>=3,"Expected manifest and output directory");
    auto dir=File::getCurrentWorkingDirectory();
    auto path=dir.getChildFile(argv[1]),out=dir.getChildFile(argv[2]);
    check(out.createDirectory().wasOk(),"Directory");
    if(argc==4 && String(argv[3])=="--export") exportSpec(path);
    Processor p;
    manifest(p,path);
    preview(p,out);
    response(out);
    automation();
    routing();
    auditions(out);
    std::cout<<"All checks passed"<<std::endl;
    return 0;
}
catch(const std::exception& e) {std::cerr<<e.what()<<std::endl; return 1;}
