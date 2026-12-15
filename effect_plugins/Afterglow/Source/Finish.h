#pragma once
#include "Parameters.h"

namespace glow
{
const Colour paper{0xfffbede2}, ash{0xffb9afba}, rose{0xffffbbaf}, ink{0xff15141b}, hair{0xff49414e};
const Colour lights[]{Colour(0xffa3def7),rose,Colour(0xffffa16e),Colour(0xffc1bbff)};
inline Font type(float height,float tracking=0,bool italic=false)
{
    return Font(FontOptions(italic?"Georgia":"Segoe UI",height,italic?Font::italic:Font::plain)).withExtraKerningFactor(tracking);
}
inline void print(Graphics& g,String text,int x,int y,int width,int height,float size,Colour c=paper,
                  float spacing=.08f,int align=Justification::centred,bool italic=false)
{
    g.setColour(c); g.setFont(type(size,spacing,italic));
    g.drawText(text,x,y,width,height,align,true);
}
inline void haze(Graphics& g,Point<float> pt,float r,Colour c)
{
    g.setGradientFill(ColourGradient(c,pt.x,pt.y,c.withAlpha(0.f),pt.x+r,pt.y,true));
    g.fillEllipse(pt.x-r,pt.y-r,r*2,r*2);
}
inline void star(Graphics& g,float x,float y,float radius,Colour c)
{
    Path p;
    p.addStar({x,y},4,radius*.28f,radius);
    g.setColour(c); g.fillPath(p);
}

struct Finish final : LookAndFeel_V4
{
    Colour tint=rose;
    Finish()
    {
        setColour(ComboBox::textColourId,paper);
        setColour(PopupMenu::backgroundColourId,ink);
        setColour(PopupMenu::textColourId,paper);
        setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff553f50));
        setColour(PopupMenu::highlightedTextColourId,Colours::white);
        setColour(TooltipWindow::backgroundColourId,ink);
        setColour(TooltipWindow::textColourId,paper);
        setColour(TooltipWindow::outlineColourId,hair);
    }
    void drawButtonBackground(Graphics&,Button&,const Colour&,bool,bool) override {}
    void drawButtonText(Graphics& g,TextButton& b,bool over,bool) override
    {
        int w=b.getWidth(),h=b.getHeight();
        auto text=b.getButtonText();
        auto bounds=b.getLocalBounds().toFloat().reduced(.5f);
        bool active=b.getToggleState();
        Colour light=over?Colours::white:active?tint:ash;
        if(text=="POWER")
        {
            auto p=bounds.getCentre();
            light=active?ash:over?paper:tint;
            if(!active) haze(g,p,23,tint.withAlpha(.21f));
            Path path; path.addCentredArc(p.x,p.y,10,10,0,.59f,5.69f,true);
            path.startNewSubPath(p.x,p.y-13); path.lineTo(p.x,p.y);
            g.setColour(light); g.strokePath(path,PathStrokeType(2));
            return;
        }
        if(text=="<" || text==">")
        {
            float x=w*.5f,y=h*.5f,d=text=="<"?3.f:-3.f;
            Path p; p.startNewSubPath(x+d,y-6); p.lineTo(x-d,y); p.lineTo(x+d,y+6);
            g.setColour(light); g.strokePath(p,PathStrokeType(1.5f)); return;
        }
        if(b.getComponentID()=="channel")
        {
            if(active)
            {
                g.setGradientFill(ColourGradient(tint.withAlpha(0.f),0,0,tint.withAlpha(.13f),0,(float)h,false));
                g.fillAll(); g.setColour(tint); g.fillRect(0,h-2,w,2);
            }
            float x=w*.5f-10.f-3.9f*text.length(), y=h*.5f;
            haze(g,{x,y},14,light.withAlpha(active?.5f:0.f));
            g.setColour(active?tint:Colour(0xff59515f)); g.fillEllipse(x-3,y-3,6,6);
            print(g,text,10,0,w-4,h,16,light,.13f);
            return;
        }
        if(active || over || text=="LOAD WAV")
        {
            g.setColour(light.withAlpha(.105f)); g.fillRoundedRectangle(bounds,4);
            g.setColour(light.withAlpha(.45f)); g.drawRoundedRectangle(bounds,4,1);
        }
        print(g,text,0,0,w,h,14,light,.09f);
    }
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox& b) override
    {
        auto r=b.getLocalBounds().toFloat().reduced(.5f);
        bool preset=b.getName()=="Preset";
        if(!preset)
        {
            g.setColour(ink.withAlpha(.85f)); g.fillRoundedRectangle(r,4);
            g.setColour(b.isMouseOver(true)?tint:hair); g.drawRoundedRectangle(r,4,1);
        }
        float x=w-18.f,y=h*.5f;
        Path p; p.startNewSubPath(x-4,y-2); p.lineTo(x,y+2); p.lineTo(x+4,y-2);
        g.setColour(tint); g.strokePath(p,PathStrokeType(1.4f));
    }
    void positionComboBoxText(ComboBox& b,Label& label) override
    {
        bool preset=b.getName()=="Preset";
        label.setBounds(10,0,b.getWidth()-36,b.getHeight());
        label.setFont(type(preset?18.f:16.f,.035f));
        label.setJustificationType(preset?Justification::centred:Justification::centredLeft);
    }
    void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider::SliderStyle,Slider& s) override
    {
        bool main=s.getName()=="Crescendo";
        float cy=y+h*.5f;
        g.setColour(paper.withAlpha(main?.48f:.28f)); g.drawLine((float)x,cy,(float)(x+w),cy,1);
        g.setColour(tint); g.drawLine((float)x,cy,pos,cy,2);
        if(main)
        {
            for(int i=0;i<=32;++i)
            {
                float px=x+w*i/32.f,len=(i%8==0)?5.f:2.f;
                g.setColour(paper.withAlpha(.46f)); g.drawLine(px,cy-len,px,cy+len);
            }
            haze(g,{pos,cy},21,tint.withAlpha(.65f));
            star(g,pos,cy,11,paper);
        }
        else
        {
            g.setColour(s.isMouseOverOrDragging()?paper:tint);
            g.fillRoundedRectangle(pos-2.5f,cy-7,5,14,1);
        }
    }
    void drawRotarySlider(Graphics& g,int,int,int,int,float fraction,float,float,Slider& s) override
    {
        const bool large=s.getWidth()>=110;
        const float cx=s.getWidth()*.5f,cy=s.getHeight()*.5f;
        const float radius=large?38.f:27.f;
        const float angle=4.92f*(fraction-.5f);
        auto pt=[&](float theta,float r){return Point<float>{cx+std::sin(theta)*r,cy-std::cos(theta)*r};};
        auto ring=[&](float r){return Rectangle<float>(cx-r,cy-r,r*2,r*2);};
        auto disk=[&](float r,Colour a,Colour b)
        {
            g.setGradientFill(ColourGradient(a,cx-r*.3f,cy-r,b,cx+r*.3f,cy+r,false));
            g.fillEllipse(ring(r));
        };
        bool over=s.isMouseOverOrDragging();
        for(int i=0;i<=30;++i)
        {
            float theta=4.92f*(i/30.f-.5f);
            g.setColour(theta<=angle?tint:ash.withAlpha(.52f));
            g.drawLine({pt(theta,radius+6),pt(theta,radius+(i%5?8.f:12.f))},i%5?1.f:1.7f);
        }
        for(int i=0;i<7;++i)
        {
            g.setColour(Colours::black.withAlpha(.12f)); g.fillEllipse(ring(radius+i*.7f).translated(0,4));
        }
        disk(radius+2,Colour(0xff08080c),Colour(0xff56505a));
        disk(radius,Colour(0xff6d6670),Colour(0xff0a0a11));
        for(int i=0;i<90;++i)
        {
            float theta=i*MathConstants<float>::twoPi/90;
            g.setColour(Colours::black.withAlpha(.62f));
            g.drawLine({pt(theta,radius-6),pt(theta,radius)},1.25f);
        }
        float face=radius-5;
        disk(face+1,Colour(0xfffff5e5),Colour(0xff57515c));
        ColourGradient grad(large?Colour(0xffe2d9d1):Colour(0xff5d5867),cx-face,cy-face,
                            large?Colour(0xff94848b):Colour(0xff292633),cx+face,cy+face,false);
        grad.addColour(.24,large?Colour(0xffb1a6a8):Colour(0xff34303d));
        grad.addColour(.52,large?Colour(0xfff9efdf):Colour(0xff55505c));
        grad.addColour(.74,large?Colour(0xffd9c9bb):Colour(0xff3a3542));
        g.setGradientFill(grad); g.fillEllipse(ring(face));
        for(float i=2;i<face;i+=1.1f)
        {
            g.setColour(ink.withAlpha(.12f)); g.drawEllipse(ring(i),.4f);
        }
        g.setColour(large?ink:tint); g.drawLine({pt(angle,face*.35f),pt(angle,face-1)},3.f);
        auto tip=pt(angle,radius+3);
        haze(g,tip,over?16.f:10.f,tint.withAlpha(over?.84f:.57f));
        g.setColour(paper); g.fillEllipse(tip.x-2,tip.y-2,4,4);
    }
};
}
