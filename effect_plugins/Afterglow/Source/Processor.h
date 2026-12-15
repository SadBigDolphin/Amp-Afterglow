#pragma once
#include "Engine.h"

namespace glow
{
struct Impulse
{
    juce::AudioBuffer<float> samples;
    double rate = 0;
};

// Latest-value triple buffer. Producer owns writeSlot and reclaims old
// buffers there. The audio thread only moves buffers into JUCE's loader.
class ImpulseMailbox
{
    Impulse slots[3];
    static constexpr int ready = 4;
    std::atomic<int> middle{1};
    int writeSlot = 0, readSlot = 2;
public:
    void publish(Impulse&& ir)
    {
        slots[writeSlot] = std::move(ir);
        writeSlot = middle.exchange(writeSlot | ready) & ~ready;
    }
    Impulse* consume()
    {
        if (!(middle.load() & ready)) return nullptr;
        readSlot = middle.exchange(readSlot) & ~ready;
        return &slots[readSlot];
    }
};


class Processor final : public AudioProcessor
{
public:
    Processor();
    State state;
    std::atomic<float> inputPeak{0},outputPeak{0};
    std::atomic<int> patch{0};
    float value(int k) const { return raw[k]->load(); }
    void change(int,float);
    void applyPreset(int);
    bool loadIR(const File&);
    String irName() const;
    void prepareToPlay(double,int) override;
    void reset() override;
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>&,MidiBuffer&) override;
    void processBlockBypassed(AudioBuffer<float>&,MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    const String getName() const override { return JucePlugin_Name; }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int,const String&) override {}
    void getStateInformation(MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
private:
    std::array<std::atomic<float>*,count> raw{};
    std::array<SmoothedValue<float>,count> ramps;
    std::vector<Values> curves;
    AudioBuffer<float> signal,direct,dry;
    Front front[2];
    Rig rigs[2];
    Space space;
    using Conv=dsp::Convolution;
    Conv external{Conv::NonUniform{256}};
    CriticalSection irLock;
    ImpulseMailbox mailbox;
    SmoothedValue<float> irFade;
    bool supplied=false;
    int settle=0,capacity=0,cursor=0;
    float rate=48000;
    Values targets() const;
    void render(AudioBuffer<float>&,bool);
    void processChunk(Block);
    void acceptIR();
};
}
