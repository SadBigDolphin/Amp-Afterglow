#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace glow
{
using namespace juce;
using State = AudioProcessorValueTreeState;
enum Key
{
    input, output, bypass, voice, route, blend, mass, density, velvet, clarity, roomType, room,
    gate, cabinetMode, crescendo,
    aChannel, aGain, aBass, aMid, aTreble, aChime, aBloom, aMaster, aLevel, aCab, aMic1, aMic2,
    aEdge1, aEdge2, aDist1, aDist2, aInvert, aMix,
    bChannel, bGain, bBass, bMid, bTreble, bChime, bBloom, bMaster, bLevel, bCab, bMic1, bMic2,
    bEdge1, bEdge2, bDist1, bDist2, bInvert, bMix,
    endBlend, endMass, endDensity, endVelvet, endClarity, endRoom,
    endGainA, endMasterA, endGainB, endMasterB, oversampling, count
};
constexpr int stride = bChannel - aChannel;
constexpr int morphKeys[]{blend,mass,density,velvet,clarity,room,aGain,aMaster,bGain,bMaster};
static_assert(std::size(morphKeys)==oversampling-endBlend);
using Values = std::array<float,count>;

struct Spec
{
    String id, name, info;
    float initial, lo=0, hi=100, step=.1f;
    String unit="%";
    StringArray options;
    bool toggle=false;
};

inline const auto specs = []
{
    std::array<Spec,count> p;
    auto option = [&](int k,String id,String name,String hint,StringArray choices,int def=0)
    {
        p[k]={id,name,hint,(float)def,0,(float)(choices.size()-1),1,"",choices};
    };
    auto flag = [&](int k,String id,String name,String hint)
    {
        p[k]={id,name,hint,0,0,1,1,"",{},true};
    };
    p[input]={"input","Input","Trim before voicing and gate.",0,-24,24,.1f,"dB"};
    p[output]={"output","Output","Final wet output level.",0,-36,12,.1f,"dB"};
    flag(bypass,"bypass","Bypass","Listen to latency-aligned dry input.");
    option(voice,"voice","Voicing","JM clears low mids. JG adds body and tames attack.",{"Normal","JM","JG"},1);
    option(route,"route","Routing","Single uses A. Parallel blends A and B. Stereo sends left to A, right to B.",{"Single","Parallel","Stereo"},1);
    p[blend]={"blend","Amp Blend","Balance from A to B. In Stereo this trims the opposite side.",35};
    p[mass]={"mass","Mass","Increase depth and low-frequency weight.",52};
    p[density]={"density","Density","Push interstage saturation and compression.",45};
    p[velvet]={"velvet","Velvet","Soften bright distortion and speaker edges.",54};
    p[clarity]={"clarity","Clarity","Reduce low-end drive and blend back pick detail.",42};
    option(roomType,"space","Room Type","Select the reflection pattern and decay.",{"Studio","Bedroom","Garage","Warehouse"});
    p[room]={"room","Room","Increase the stereo room return.",22};
    p[gate]={"gate","Gate","Raise the gentle downward expansion threshold. Minimum turns it off.",-90,-90,-30,.1f,"dB"};
    option(cabinetMode,"cabMode","Cab Mode","User IR replaces both cabs when loaded. Direct skips cabs.",{"Built-in","User IR","Direct"});
    p[crescendo]={"crescendo","Crescendo","Morph between scenes I and II. Click either endpoint to edit it.",0};
    for(int offset:{0,stride})
    {
        String prefix=offset?"b":"a", label=offset?"B ":"A ";
        auto knob=[&](int key,String id,String name,float value,String hint)
        { p[key+offset]={prefix+id,label+name,hint,value}; };
        option(aChannel+offset,prefix+"Channel",label+"Channel","Select the preamp and power stage.",
               {"Glass","Bloom","Wall","Eclosion"},offset?2:1);
        knob(aGain,"Gain","Gain",offset?51:40,"Increase preamp drive.");
        knob(aBass,"Bass","Bass",50,"Increase low shelf.");
        knob(aMid,"Mid","Middle",50,"Increase midrange body.");
        knob(aTreble,"Treble","Treble",50,"Increase upper mids and treble.");
        knob(aChime,"Chime","Chime",52,"Add upper harmonics and pick sparkle.");
        knob(aBloom,"Bloom","Bloom",50,"Deepen power supply sag and slow recovery.");
        knob(aMaster,"Master","Master",54,"Drive the power stage and speaker.");
        knob(aLevel,"Level","Level",75,"Adjust rig level after saturation. Zero mutes.");
        option(aCab+offset,prefix+"Cab",label+"Cabinet","Select the speaker and enclosure.",
               {"Crystal 212","Silver 212","Blue 212","Velvet 412","Monolith 412","Glacier 412"},offset?3:2);
        for(int i:{0,1})
        {
            auto n=String(i+1);
            option(aMic1+offset+i,prefix+"Mic"+n,label+"Mic "+n,"Select microphone response.",
                   {"D57","D421","R121","C414"},i?2:0);
            knob(aEdge1+i,"Edge"+n,"Position "+n,i?58:32,"Move from centre to cone edge.");
            knob(aDist1+i,"Dist"+n,"Distance "+n,i?31:12,"Increase distance and reduce proximity bass.");
        }
        flag(aInvert+offset,prefix+"Invert",label+"Invert","Reverse the polarity of mic 2.");
        knob(aMix,"Mix","Mic Mix",45,"Crossfade from mic 1 to mic 2.");
    }
    for(int i=0;i<oversampling-endBlend;++i)
    {
        auto& s=p[endBlend+i];
        s=p[morphKeys[i]];
        s.id+="End"; s.name+=" II"; s.info="Scene II. "+s.info;
        constexpr float end[]{80,70,78,49,36,40,60,69,78,74};
        s.initial=end[i];
    }
    option(oversampling,"oversampling","Oversampling","Run both amps at host rate or 4x.",{"Off","4x"});
    return p;
}();

inline State::ParameterLayout layout()
{
    State::ParameterLayout out;
    for(auto& s:specs)
    {
        ParameterID id{s.id,1};
        if(s.toggle) out.add(std::make_unique<AudioParameterBool>(id,s.name,s.initial>0));
        else if(!s.options.isEmpty()) out.add(std::make_unique<AudioParameterChoice>(id,s.name,s.options,(int)s.initial));
        else out.add(std::make_unique<AudioParameterFloat>(id,s.name,NormalisableRange<float>{s.lo,s.hi,s.step},s.initial,
                     AudioParameterFloatAttributes().withLabel(s.unit)));
    }
    return out;
}

struct Patch
{
    const char* title;
    int a, cabA, gainA, b, cabB, gainB, balance, weight, drive, soft, detail, space, wet, routing;
};
inline constexpr Patch patches[]{
    // Head, cab, drive for each rig, then mix, soundscape, room and routing.
    {"Strawberry Haze",1,2,40, 2,3,51,35,52,45,54,42,0,22,1},
    {"Melt Away",2,3,67, 1,1,75,42,58,73,75,20,2,32,1},
    {"Pink Static",2,2,58, 2,3,65,50,48,65,46,28,1,26,2},
    {"Tokyo Rain",0,1,48, 1,2,57,45,36,31,49,63,2,41,2},
    {"Heavy Flowers",2,4,73, 3,3,46,32,73,62,68,41,1,18,1},
    {"Endless Summer",1,1,51, 2,2,34,31,43,38,37,49,0,28,1},
    {"First Light",0,0,33, 2,4,45,0,38,23,28,71,3,28,1},
    {"Distant Mountains",1,1,36, 2,4,50,22,56,40,47,54,3,48,1},
    {"The Last Train",1,2,46, 2,3,42,50,48,44,53,54,2,24,2},
    {"Everything Falls",2,4,65, 2,3,72,50,67,74,57,33,3,36,2},
    {"Cathedral of Sound",2,4,71, 1,2,67,33,78,69,53,48,3,57,1},
    {"World Without End",2,4,84, 3,5,58,38,82,80,63,36,3,42,1},
    {"Winter Burial",3,5,60, 2,4,64,32,53,65,42,56,2,22,1},
    {"Sunless",3,3,68, 2,4,53,38,63,72,70,44,3,32,1},
    {"Alpine Storm",3,5,74, 3,4,61,50,44,71,36,62,2,25,2},
    {"Eternal Snow",3,5,44, 1,2,56,36,43,46,43,61,3,42,1},
    {"Violet Ashes",3,3,51, 0,1,48,21,60,62,58,47,3,36,1},
    {"When Heaven Burns",3,5,82, 2,4,76,50,59,80,41,43,3,29,2},
    {"Sea Glass",0,0,32, 0,1,45,50,41,16,28,65,0,34,2},
    {"Pale Blue",0,1,52, 1,2,24,23,43,28,42,56,1,31,1},
    {"Moonlit Lake",0,1,39, 1,1,36,15,48,23,52,70,3,51,1},
    {"Soft Focus",1,1,26, 0,0,42,36,47,21,70,58,0,42,1},
    {"Summer Memory",0,2,56, 1,2,35,50,37,32,41,65,2,37,2},
    {"Sleepwalking",0,1,49, 1,3,49,25,56,35,65,51,3,56,1}
};
}
