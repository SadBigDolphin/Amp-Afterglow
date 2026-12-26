#pragma once
#include "Parameters.h"
#include <juce_dsp/juce_dsp.h>

namespace glow
{
using Block = dsp::AudioBlock<float>;
inline float lerpf(float x,float y,float t) { return x+t*(y-x); }
inline float pole(float hz,float sr) { return 1-std::exp(-MathConstants<float>::twoPi*hz/sr); }
inline float sat(float x) { return x/std::sqrt(1+x*x); }
inline float shape(float n,float a,float b,float c,float d)
{
    return n<1 ? lerpf(a,b,n) : n<2 ? lerpf(b,c,n-1) : lerpf(c,d,n-2);
}

struct Pole
{
    float z=0;
    float low(float x,float k) { return z+=k*(x-z); }
    float high(float x,float k) { return x-low(x,k); }
};

struct Front
{
    Pole rumble, body, mid, pick, detector, gain{1};
    float cut, bass, centre, treble, attack, release, open, close;
    void prepare(float sr)
    {
        cut=pole(36,sr); bass=pole(200,sr); centre=pole(580,sr); treble=pole(2950,sr);
        attack=pole(200,sr); release=pole(2,sr); open=pole(110,sr); close=pole(1,sr);
    }
    float run(float x,const Values& v)
    {
        x=rumble.high(x,cut);
        float env=detector.low(std::abs(x),std::abs(x)>detector.z?attack:release);
        float factor=v[gate]<=.000032f?1.f:std::min(1.f,env/v[gate]);
        float low=body.low(x,bass), box=mid.low(x,centre)-low, top=pick.high(x,treble);
        float jm=1-std::abs(v[voice]-1),jg=std::max(0.f,v[voice]-1);
        x+=jm*(.115f*top-.38f*box)+jg*(.33f*low+.16f*box-.44f*top);
        return x*gain.low(.035f+.965f*factor*factor,factor>gain.z?open:close);
    }
};

struct Head
{
    struct Coeff
    {
        float tight, block, fizz, bass, treble, air, load, recover, cone;
        void prepare(float sr)
        {
            tight=pole(280,sr); block=pole(21,sr); fizz=pole(5600,sr);
            bass=pole(195,sr); treble=pole(1480,sr); air=pole(3300,sr);
            load=pole(26,sr); recover=pole(3,sr); cone=pole(3950,sr);
        }
    };
    Pole pre, dc, hf, low, upper, high, sag, breakup, dcOut;
    float run(float x,const Values& v,int s,const Coeff& k)
    {
        const float n=v[s+aChannel],gain=v[s+aGain],master=v[s+aMaster],bloom=v[s+aBloom];
        const float grit=v[density], detail=v[clarity];
        // Frequency-selective drive before the grid, then a biased first
        // stage and AC coupling. Interstage shelving keeps tremolo lines clear.
        const float bottom=pre.low(x,k.tight);
        float y=x-bottom*(shape(n,.04f,.23f,.31f,.69f)+detail*.21f);
        const float drive=shape(n,.66f,1.4f,2.7f,4.6f)*(1+gain*(1.2f+gain*5));
        const float bias=shape(n,.015f,.21f,.12f,.075f);
        float first=dc.high(sat(y*drive+bias)-sat(bias),k.block);
        first-=hf.high(first,k.fizz)*(.17f+.53f*v[velvet]);
        const float push=shape(n,.55f,1.55f,2.55f,4.25f)*(.74f+grit*.87f);
        y=sat(first*push);
        // The last cold clipping stage is most prominent on Eclosion.
        float hard=sat(y*(1+gain*grit*4.2f)-.16f)+sat(.16f);
        y=lerpf(y,hard,shape(n,0,.05f,.32f,.91f));
        y=lerpf(y,sat(x*2.2f),detail*detail*.43f);
        const float lo=low.low(y,k.bass), hi=upper.high(y,k.treble);
        const float mid=y-lo-hi;
        y=lo*(.33f+v[s+aBass]*1.12f+v[mass]*.53f)
         +mid*(shape(n,.14f,.32f,.38f,.31f)+v[s+aMid]*1.35f)
         +hi*(.32f+1.38f*v[s+aTreble]);
        y+=high.high(y,k.air)*(v[s+aChime]*1.46f-.54f);
        float energy=std::abs(y)*master;
        float supply=sag.low(energy,energy>sag.z?k.load:k.recover/(.5f+2.6f*bloom));
        float power=(.44f+master*master*2.5f)/(1+1.85f*supply*bloom);
        y=sat(y*power);
        // Cone compression depends on both programme level and master.
        float edge=breakup.high(y,k.cone);
        y-=edge*(.07f+v[velvet]*.66f+supply*.13f);
        y=lerpf(y,sat(y*1.55f),master*master*.58f);
        return dcOut.high(y,k.block)*shape(n,2.23f,.65f,.35f,.275f)*v[s+aLevel];
    }
};

// Baffle and cone resonances are represented by fixed biquad cascades.
// A mode change fades independent filter states, never interpolating poles.
struct Cabinets
{
    using Biquad=dsp::IIR::Filter<float>;
    struct Stack
    {
        std::array<Biquad,12> filters;
        void prepare(double sr,int id)
        {
            using C=dsp::IIR::Coefficients<float>;
            struct Box { float cutoff,res,db,scoop,bite,pres,roll,scale; };
            constexpr Box data[]{
                {81,127,2.1f, -2,2,3,6150,1.08f}, {69,112,3.6f,-4,1,4,5360,1},
                {76,121,3, -1,4,5,5020,.91f}, {69,105,4.3f,-2,3,2,4100,.98f},
                {58,91,5.8f,-1,2,3,4570,1.04f}, {75,117,4.1f,-3,4,5.6f,4910,.94f}
            };
            auto b=data[id]; int j=0;
            auto add=[&](C::Ptr c){auto& f=filters[j++]; f.coefficients=c; f.reset();};
            auto safe=[&](float hz){return std::min(hz,(float)sr*.46f);};
            auto peak=[&](float fc,float q,float db)
            { add(C::makePeakFilter(sr,safe(fc*b.scale),q,Decibels::decibelsToGain(db))); };
            add(C::makeHighPass(sr,b.cutoff,.78f));
            peak(b.res,1.6f,b.db); peak(375,1.85f,b.scoop);
            peak(636,2.6f,2); peak(842,3,-3.6f); peak(1370,2.1f,b.bite);
            peak(1930,4.1f,-4.7f); peak(2670,2.9f,b.pres); peak(3480,5,-5.2f);
            peak(4010,3.8f,id==3?-1.f:2.2f);
            add(C::makeLowPass(sr,safe(b.roll),.83f));
            add(C::makeLowPass(sr,safe(b.roll*1.12f),.61f));
        }
        float run(float x) { for(auto& f:filters) x=f.processSample(x); return x; }
        void reset() { for(auto& f:filters) f.reset(); }
    };
    struct Mic
    {
        Pole proximity, bite, top;
        float run(float x,float model,float edge,float dist,float k0,float k1,float k2)
        {
            auto lo=proximity.low(x,k0), hi=bite.high(x,k1), air=top.high(x,k2);
            return x+lo*(shape(model,-.13f,.21f,.18f,.02f)+.19f-.43f*dist)
                    +hi*(shape(model,.52f,.08f,-.35f,.17f)-.66f*edge)
                    +air*(shape(model,-.06f,-.13f,-.24f,.22f)-.31f*dist);
        }
    };
    Stack stacks[6];
    SmoothedValue<float> weights[6];
    Mic mic[2];
    float k0,k1,k2,samplesPerMs;
    std::array<float,1024> delay{};
    int cursor=0;
    void prepare(double sr)
    {
        for(int j=0;j<6;++j) { stacks[j].prepare(sr,j); weights[j].reset(sr,.026); }
        samplesPerMs=(float)sr*.001f;
        k0=pole(250,(float)sr); k1=pole(1520,(float)sr); k2=pole(3540,(float)sr);
    }
    void reset(int id)
    {
        cursor=0; delay.fill(0); mic[0]={}; mic[1]={};
        for(int i=0;i<6;++i) { stacks[i].reset(); weights[i].setCurrentAndTargetValue(i==id?1.f:0.f); }
    }
    void select(int id)
    {
        for(int i=0;i<6;++i)
        {
            if(i==id && weights[i].getCurrentValue()==0) stacks[i].reset();
            weights[i].setTargetValue(i==id?1.f:0.f);
        }
    }
    float run(float x,const Values& v,int s)
    {
        float y=0;
        for(int j=0;j<6;++j)
            if(float w=weights[j].getNextValue();w>0) y+=w*stacks[j].run(x);
        auto tap=[&](float t)
        {
            int n=(int)t;
            return lerpf(delay[(cursor-n)&1023],delay[(cursor-n-1)&1023],t-n);
        };
        delay[cursor]=y;
        auto capture=[&](int m)
        {
            float d=v[s+aDist1+m];
            float t=d*d*.57f*samplesPerMs;
            float sig=tap(t)-.094f*tap(t+.32f*samplesPerMs)+.067f*tap(t+1.13f*samplesPerMs);
            return mic[m].run(sig,v[s+aMic1+m],v[s+aEdge1+m],d,k0,k1,k2);
        };
        float one=capture(0),two=capture(1);
        cursor=(cursor+1)&1023;
        return lerpf(one,two*(1-2*v[s+aInvert]),v[s+aMix]);
    }
};

struct Rig
{
    dsp::Oversampling<float> os{2,2,dsp::Oversampling<float>::filterHalfBandFIREquiripple,true,true};
    AudioBuffer<float> head,cab;
    Head amps[2], native[2];
    Head::Coeff k, host;
    AudioBuffer<float> pad;
    int pos=0;
    bool wasOn=false, wasOff=false;
    Cabinets speakers[2];
    void prepare(float sr,int size)
    {
        os.initProcessing(size); k.prepare(sr*4); host.prepare(sr);
        pad.setSize(2,roundToInt(os.getLatencyInSamples()));
        head.setSize(2,size); cab.setSize(2,size);
        for(auto& c:speakers) c.prepare(sr);
    }
    void reset(int box)
    {
        wasOn=wasOff=false;
        for(auto& c:speakers) c.reset(box);
    }
    void render(Block in,const Values* curves,int s,int box)
    {
        const int n=(int)in.getNumSamples();
        const bool on=curves[0][oversampling]>0 || curves[n-1][oversampling]>0;
        const bool off=curves[0][oversampling]<1 || curves[n-1][oversampling]<1;
        if(on)
        {
            if(!wasOn)
            {
                os.reset();
                for(auto& a:amps) a={};
            }
            auto up=os.processSamplesUp(in);
            for(size_t c=0;c<in.getNumChannels();++c)
            {
                float* p=up.getChannelPointer(c);
                for(size_t i=0;i<up.getNumSamples();++i) p[i]=amps[c].run(p[i],curves[i/4],s,k);
            }
            auto down=Block(head).getSubsetChannelBlock(0,in.getNumChannels()).getSubBlock(0,in.getNumSamples());
            os.processSamplesDown(down);
        }
        if(off)
        {
            if(!wasOff)
            {
                pad.clear(); pos=0;
                for(auto& a:native) a={};
            }
            for(int i=0;i<n;++i)
            {
                for(int c=0;c<(int)in.getNumChannels();++c)
                {
                    float x=native[c].run(in.getChannelPointer(c)[i],curves[i],s,host);
                    std::swap(x,pad.getWritePointer(c)[pos]);
                    auto& y=head.getWritePointer(c)[i];
                    y=on ? lerpf(x,y,curves[i][oversampling]) : x;
                }
                if(++pos==pad.getNumSamples()) pos=0;
            }
        }
        wasOn=on; wasOff=off;
        for(int c=0;c<(int)in.getNumChannels();++c)
        {
            speakers[c].select(box);
            auto* p=cab.getWritePointer(c);
            for(int i=0;i<(int)in.getNumSamples();++i)
                p[i]=speakers[c].run(head.getSample(c,i),curves[i],s);
        }
    }
};

// Four damped delay lines with an orthogonal feedback matrix. Room switches
// crossfade taps rather than moving the read head through a pitch sweep.
struct Space
{
    std::array<std::vector<float>,4> lines;
    Pole damp[4],hp[2];
    int taps[4][4]{}, pos=0, length=0;
    float dark,cut;
    void prepare(float sr)
    {
        constexpr float ms[4][4]{{11,17,23,29},{7,13,16,21},{17,21,31,37},{33,43,53,67}};
        length=(int)(sr*.08f)+1;
        for(auto& line:lines) line.resize(length);
        for(int i=0;i<4;++i) for(int j=0;j<4;++j) taps[i][j]=roundToInt(sr*ms[i][j]*.001f);
        dark=pole(3800,sr); cut=pole(155,sr);
    }
    void reset()
    {
        pos=0;
        for(auto& l:lines) std::fill(l.begin(),l.end(),0.f);
        for(auto& d:damp) d={};
        for(auto& h:hp) h={};
    }
    void run(float& l,float& r,const Values& v)
    {
        float mode=v[roomType], f=shape(mode,.43f,.34f,.59f,.69f);
        float d[4], sum=0;
        for(int i=0;i<4;++i)
        {
            auto tap=[&](int k){ int ix=pos-taps[k][i]; return lines[i][ix<0?ix+length:ix]; };
            int a=std::min(2,(int)mode);
            d[i]=damp[i].low(lerpf(tap(a),tap(a+1),mode-a),dark);
            sum+=d[i];
        }
        float left=hp[0].high(l,cut),right=hp[1].high(r,cut);
        const float drives[]{left,right,.74f*left,-.74f*right};
        for(int i=0;i<4;++i) lines[i][pos]=drives[i]+f*(d[i]-.5f*sum);
        if(++pos==length) pos=0;
        l+=v[room]*(.48f*d[0]+.35f*d[2]-.31f*d[3]);
        r+=v[room]*(.48f*d[1]-.35f*d[3]+.31f*d[2]);
    }
};
}
