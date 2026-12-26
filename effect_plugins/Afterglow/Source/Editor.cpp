#include "Processor.h"
#include "Finish.h"
#include "AfterglowArt.h"

namespace glow
{
namespace
{
constexpr int width=1160,height=776;

class Panel final : public Component, private Timer
{
    Processor& p;
    Finish finish;
    Image cover=ImageCache::getFromMemory(AfterglowArt::Afterglow_png,AfterglowArt::Afterglow_pngSize);
    Image metal{Image::RGB,width,392,true};
    std::array<Slider,count> dials;
    std::array<ComboBox,count> menus;
    std::array<std::unique_ptr<State::SliderAttachment>,count> sliderLinks;
    std::array<std::unique_ptr<State::ComboBoxAttachment>,count> menuLinks;
    ComboBox preset;
    TextButton prev,next,power,load,phase,rigs[2],pages[2],scenes[2],channels[4];
    TooltipWindow tips{this,780};
    std::unique_ptr<FileChooser> chooser;
    int rig=0,page=0,end=0;
    bool invalid=false;
    float meters[2]{};
    Values last{};
    int mapped(int key) const
    {
        if(end)
            for(int i=0;i<oversampling-endBlend;++i) if(key==morphKeys[i]) return endBlend+i;
        return key;
    }
    int offset() const { return rig*stride; }
    void refresh()
    {
        int channel=(int)p.value(aChannel+offset());
        finish.tint=lights[jlimit(0,3,channel)];
        auto set=[](TextButton& b,bool on){ b.setToggleState(on,dontSendNotification); };
        for(int i=0;i<4;++i) set(channels[i],channel==i);
        for(int i=0;i<2;++i)
        {
            set(rigs[i],rig==i); set(pages[i],page==i); set(scenes[i],end==i);
        }
        set(phase,p.value(aInvert+offset())>.5f);
        set(power,p.value(bypass)>.5f);
        preset.setSelectedId(p.patch.load()+1,dontSendNotification);
        repaint();
    }
    void arrange()
    {
        for(auto& d:dials) d.setVisible(false);
        for(auto& m:menus) m.setVisible(false);
        auto place=[](Component& c,int x,int y,int w,int h)
        { c.setBounds(x,y,w,h); c.setVisible(true); };
        auto dial=[&](int k,int x,int y,int w=99,int h=86)
        { place(dials[mapped(k)],x-w/2,y-h/2,w,h); };
        auto menu=[&](int k,int x,int y,int w=172){place(menus[k],x,y,w,33);};
        int s=offset();
        place(dials[crescendo],278,266,793,53);
        for(int i=0;i<3;++i)
            place(dials[i==0?input:i==1?gate:output],106+383*i,721,180,46);
        if(!page)
            for(int i=0;i<8;++i) dial(aGain+s+i,90+140*i,463,128,114);
        else
        {
            menu(cabinetMode,32,416,180);
            for(int i=0;i<2;++i)
            {
                int x=260+i*328;
                menu(aMic1+i+s,x,451,100);
                dial(aEdge1+i+s,x+155,462);
                dial(aDist1+i+s,x+253,462);
            }
            dial(aMix+s,958,462);
        }
        load.setVisible(page!=0); phase.setVisible(page!=0);
        menu(oversampling,809,11,69);
        menu(voice,31,584); menu(route,31,654);
        for(int i=0;i<4;++i) dial(mass+i,301+i*115,628);
        menu(aCab+s,744,584,175); menu(roomType,744,654,175);
        dial(blend,989,628); dial(room,1094,628);
        refresh();
    }
    void timerCallback() override
    {
        bool dirty=preset.getSelectedId()!=p.patch.load()+1;
        for(int i=0;i<count;++i)
            if(last[i]!=p.value(i)) { last[i]=p.value(i); dirty=true; }
        if(dirty)
        {
            int target=last[crescendo]>=99.99f?1:last[crescendo]<=.01f?0:end;
            if(end!=target) { end=target; arrange(); } else refresh();
        }
        meters[0]=std::max(meters[0]*.88f,p.inputPeak.exchange(0));
        meters[1]=std::max(meters[1]*.88f,p.outputPeak.exchange(0));
        repaint(880,0,220,56);
    }
    void loadFile()
    {
        chooser=std::make_unique<FileChooser>("Load cabinet impulse",File(),"*.wav");
        chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
            [safe=SafePointer<Panel>(this)](const FileChooser& dialog)
            {
                auto file=dialog.getResult();
                if(safe && file.existsAsFile()) { safe->invalid=!safe->p.loadIR(file); safe->repaint(); }
            });
    }
public:
    explicit Panel(Processor& proc):p(proc)
    {
        setSize(width,height);
        setLookAndFeel(&finish);
        setOpaque(true);
        Random noise(21375);
        for(int y=0;y<metal.getHeight();++y)
        {
            int base=(int)(7*std::cos(y*.012f))+noise.nextInt(3);
            for(int x=0;x<width;++x)
            {
                int v=base+noise.nextInt(6);
                metal.setPixelAt(x,y,Colour::fromRGB((uint8)(34+v),(uint8)(32+v),(uint8)(42+v)));
            }
        }
        auto button=[&](TextButton& b,String name,int x,int y,int w,int h,auto fn)
        {
            addAndMakeVisible(b); b.setButtonText(name); b.setName(name);
            b.setBounds(x,y,w,h); b.onClick=fn; b.setMouseCursor(MouseCursor::PointingHandCursor);
        };
        button(prev,"<",390,8,40,40,[this]{p.applyPreset((p.patch.load()+23)%24);refresh();});
        button(next,">",730,8,40,40,[this]{p.applyPreset((p.patch.load()+1)%24);refresh();});
        button(power,"POWER",1092,3,50,50,[this]{p.change(bypass,1-p.value(bypass));refresh();});
        power.setTooltip("Power / latency-compensated bypass");
        for(int j=0;j<24;++j)
        {
            if(j%6==0) preset.addSectionHeading(StringArray{"Shoegaze","Post-Rock","Blackgaze","Dream Pop"}[j/6]);
            preset.addItem(String(j+1).paddedLeft('0',2)+"    "+patches[j].title,j+1);
        }
        addAndMakeVisible(preset); preset.setName("Preset"); preset.setBounds(431,7,298,42);
        preset.onChange=[this]{ p.applyPreset(preset.getSelectedId()-1); refresh(); };
        for(int i=0;i<2;++i)
        {
            button(rigs[i],i?"AMP B":"AMP A",28+85*i,333,82,35,[this,i]{rig=i;arrange();});
            button(pages[i],i?"MICS":"HEAD",962+i*88,333,83,35,[this,i]{page=i;arrange();});
            button(scenes[i],i?"II":"I",i?1075:230,275,43,34,[this,i]
            {
                end=i; p.change(crescendo,100.f*i); arrange();
            });
            scenes[i].setTooltip("Jump to this scene and edit its ten morph controls.");
            rigs[i].setTooltip("Select this rig for editing. Routing controls what you hear.");
        }
        for(int j=0;j<4;++j)
        {
            button(channels[j],specs[aChannel].options[j].toUpperCase(),256+j*162,320,162,60,
                [this,j]{ p.change(aChannel+offset(),(float)j); refresh(); });
            channels[j].setComponentID("channel");
        }
        button(load,"LOAD WAV",32,458,180,31,[this]{loadFile();});
        button(phase,"INV  2",1026,447,100,32,[this]
        { int k=aInvert+offset(); p.change(k,1-p.value(k));refresh(); });
        phase.setTooltip("Invert the second microphone.");
        for(int i=0;i<count;++i)
        {
            auto& s=specs[i];
            if(s.toggle || i==aChannel || i==bChannel) continue;
            if(!s.options.isEmpty())
            {
                auto& m=menus[i];
                addChildComponent(m); m.setName(s.name); m.setTooltip(s.info);
                m.addItemList(s.options,1);
                menuLinks[i]=std::make_unique<State::ComboBoxAttachment>(p.state,s.id,m);
            }
            else
            {
                auto& d=dials[i];
                addChildComponent(d); d.setName(s.name); d.setTooltip(s.info);
                bool linear=i==input || i==output || i==gate || i==crescendo;
                d.setSliderStyle(linear?Slider::LinearHorizontal:Slider::RotaryHorizontalVerticalDrag);
                d.setTextBoxStyle(Slider::NoTextBox,false,0,0);
                d.setMouseDragSensitivity(180);
                d.setMouseCursor(linear?MouseCursor::LeftRightResizeCursor:MouseCursor::UpDownResizeCursor);
                sliderLinks[i]=std::make_unique<State::SliderAttachment>(p.state,s.id,d);
                d.setDoubleClickReturnValue(true,s.initial);
                d.onValueChange=[this]{repaint();};
            }
        }
        end=p.value(crescendo)>=99.99f;
        arrange(); startTimerHz(30);
    }
    ~Panel() override { stopTimer(); setLookAndFeel(nullptr); }

    void paint(Graphics& g) override
    {
        auto tint=finish.tint;
        g.fillAll(ink);
        print(g,"OS",778,10,30,35,14,ash);
        // Engraved flower mark.
        g.setColour(tint);
        for(int i=0;i<8;++i)
        {
            Path petal; petal.addEllipse(43.f,9.f,8.f,19.f);
            g.strokePath(petal,PathStrokeType(.92f),AffineTransform::rotation(i*.785398f,47,28));
        }
        star(g,47,28,6,paper);
        print(g,"MELANCHOLY DOLPHIN",82,0,267,55,15,paper,.17f,Justification::centredLeft);
        for(int i=0;i<2;++i)
        {
            print(g,i?"OUT":"IN",880,10+18*i,43,18,12,ash);
            float level=(Decibels::gainToDecibels(meters[i],-55.f)+55.f)/55.f;
            for(int j=0;j<28;++j)
            {
                g.setColour(j<level*28?(j>24?Colour(0xffff8170):tint):hair);
                g.fillRect(933+j*5,16+i*18,3,7);
            }
        }
        drawArt(g,tint);
        g.drawImageAt(metal,0,380);
        g.setColour(ink); g.fillRect(0,712,width,64);
        g.setColour(hair);
        for(int y:{320,380,546,712}) g.drawHorizontalLine(y,0,(float)width);
        for(int x:{228,712,943}) g.drawVerticalLine(x,568,691);
        for(int x:{389,772}) g.drawVerticalLine(x,731,756);
        int s=offset();
        auto label=[&](int k,String text,int x,int y)
        {
            auto key=mapped(k);
            print(g,text,x-55,y,110,20,14.5f,paper,.115f);
            auto& d=dials[key];
            print(g,String(d.getValue(),1),x-48,y+121,96,20,14.5f,d.isMouseOverOrDragging()?paper:tint,.05f);
        };
        if(!page)
        {
            const char* titles[]{"GAIN","BASS","MIDDLE","TREBLE","CHIME","BLOOM","MASTER","LEVEL"};
            for(int i=0;i<8;++i) label(aGain+s+i,titles[i],90+i*140,394);
        }
        else
        {
            print(g,"CAB SOURCE",31,390,182,23,14,ash);
            auto file=p.irName();
            print(g,invalid?"Invalid WAV":file.isEmpty()?"No IR loaded":file,23,495,202,26,14,invalid?rose:ash,.01f);
            for(int i=0;i<2;++i)
            {
                int x=260+i*328;
                print(g,i?"MIC 2":"MIC 1",x,394,100,20,14,ash);
                label(aEdge1+s+i,"EDGE",x+155,394); label(aDist1+s+i,"DIST",x+253,394);
            }
            label(aMix+s,"MIC MIX",958,394);
            if(p.value(cabinetMode)>0)
                print(g,p.value(cabinetMode)==2?"CAB OFF":file.isEmpty()?"BUILT-IN":"IR ACTIVE",1021,494,110,22,12,tint);
        }
        auto caption=[&](String name,int x,int y){ print(g,name,x,y,192,20,13,ash,.14f,Justification::centredLeft); };
        caption("VOICING",32,560); caption("ROUTING",32,630);
        caption(rig?"CABINET  B":"CABINET  A",745,560); caption("ROOM TYPE",745,630);
        auto small=[&](int key,String text,int x)
        {
            print(g,text,x-55,564,110,20,14,paper,.08f);
            print(g,String(dials[mapped(key)].getValue(),1),x-44,672,88,20,14,tint);
        };
        small(mass,"MASS",301); small(density,"DENSITY",416);
        small(velvet,"VELVET",531); small(clarity,"CLARITY",646);
        small(blend,"A / B",989); small(room,"ROOM",1094);
        for(int i=0;i<3;++i)
        {
            int x=383*i;
            auto level=dials[i==0?input:i==1?gate:output].getValue();
            print(g,i==0?"INPUT":i==1?"GATE":"OUTPUT",x+21,722,86,44,14,paper,.11f);
            print(g,i==1 && level<=-89.99?"OFF":String(level,1)+" dB",x+290,722,86,44,14,ash,.03f);
        }
    }
    void drawArt(Graphics& g,Colour tint)
    {
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(0,56,width,264);
        g.drawImage(cover,Rectangle<float>(0,45,width,332),RectanglePlacement::stretchToFit);
        int ch=jlimit(0,3,(int)p.value(aChannel+offset()));
        float morph=p.value(crescendo)*.01f;
        Colour sky[]{Colour(0xff356095),Colour(0xff9e4464),Colour(0xffca5324),Colour(0xff19145e)};
        g.setColour(sky[ch].withAlpha((ch==1?.04f:ch==3?.36f:.18f)+morph*.1f)); g.fillAll();
        g.setGradientFill(ColourGradient(ink.withAlpha(.01f),0,186,ink.withAlpha(.93f),0,320,false));
        g.fillRect(0,186,width,134);
        haze(g,{427,169},213,ink.withAlpha(.43f));
        haze(g,{723,191},125,tint.withAlpha(.08f+.37f*morph));
        print(g,"Afterglow",207,111,436,111,102,ink.withAlpha(.4f),-.055f,Justification::centred,true);
        print(g,"Afterglow",206,109,436,111,102,paper,-.055f,Justification::centred,true);
        print(g,"STEREO AMPLIFIER",218,215,412,28,14,paper,.32f);
        star(g,424,98,9,paper); star(g,399,98,3,paper); star(g,449,98,3,paper);
        print(g,"CRESCENDO",24,269,134,47,15,paper,.16f);
        print(g,String(roundToInt(p.value(crescendo)))+"%",161,269,60,47,15,tint);
    }
};

class Editor final : public AudioProcessorEditor
{
    Panel panel;
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),panel(p)
    {
        addAndMakeVisible(panel);
        setResizable(true,true);
        getConstrainer()->setFixedAspectRatio((double)width/height);
        setResizeLimits(812,543,1740,1164);
        setSize(width,height);
    }
    void resized() override
    {
        panel.setTransform(AffineTransform::scale((float)getWidth()/width,(float)getHeight()/height));
    }
};
}
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
