#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;
static void check(bool valid, String message)
{
    if (!valid) throw std::runtime_error(message.toStdString());
}
int main(int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI gui;
    check(argc == 3, "Expected bundle and manifest");
    auto file = [&](int i){ return File::getCurrentWorkingDirectory().getChildFile(argv[i]); };
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile(found, file(1).getFullPathName());
    check(found.size() == 1 && !found[0]->isInstrument, "Scan failed");
    std::cout << found[0]->name << " / " << found[0]->manufacturerName << std::endl;
    check(found[0]->name == "Amp-Afterglow", "Incorrect VST3 name");
    String error;
    auto p = format.createInstanceFromDescription(*found[0],48000,257,error);
    check(p != nullptr,error);
    StringArray names;
    for (auto* q : p->getParameters()) names.add(q->getName(128));
    std::cout << names.joinIntoString(", ") << std::endl;
    auto doc = JSON::parse(file(2));
    auto* list = doc["parameters"].getArray();
    check(list && list->size() == names.size(), "Host parameter count");
    for (int i=0; i<names.size(); ++i)
    {
        check(names[i] == list->getReference(i)["name"].toString(), "Order " + names[i]);
        auto* q = p->getParameters()[i];
        check(q->isAutomatable(),names[i]);
        const float goal = q->getDefaultValue() > .5f ? 0.f : 1.f;
        q->setValueNotifyingHost(goal);
        MemoryBlock state;
        p->getStateInformation(state);
        q->setValueNotifyingHost(1-goal);
        p->setStateInformation(state.getData(), (int) state.getSize());
        check(std::abs(q->getValue() - goal) < .001f,"Recall " + names[i]);
        q->setValueNotifyingHost(q->getDefaultValue());
    }
    for (int channels : {1,2})
    for (int rate : {44100,48000,96000,192000})
    {
        p->setPlayConfigDetails(channels,channels,rate,257);
        check(p->getTotalNumInputChannels()==channels && p->getTotalNumOutputChannels()==channels,"Layout");
        p->prepareToPlay(rate,257);
        AudioBuffer<float> b(channels,257);
        MidiBuffer midi;
        float peak = 0;
        const int latency = p->getLatencySamples();
        for (int k = 0; k < 128; ++k)
        {
            b.clear();
            for (int i = 0; i < 257; ++i)
                b.setSample(0,i,.13f * std::sin(MathConstants<double>::twoPi * 73 * (k*257+i) / rate));
            p->getParameters()[names.indexOf("A Gain")]->setValueNotifyingHost(k / 127.f);
            p->getParameters()[names.indexOf("A Channel")]->setValueNotifyingHost((k/32)/3.f);
            p->getParameters()[names.indexOf("Crescendo")]->setValueNotifyingHost(k/127.f);
            p->processBlock(b,midi);
            check(p->getLatencySamples() == latency && latency > 0, "Latency changed");
            for (int c = 0; c < channels; ++c)
            for (int i = 0; i < 257; ++i)
            {
                const float v = b.getSample(c,i);
                check(std::isfinite(v) && std::abs(v) < 1, "Invalid output");
                peak = std::max(peak,std::abs(v));
            }
        }
        check(peak > .02f,"Silent output");
        std::cout << rate << " Hz, " << channels << " ch, latency " << latency << ", peak " << peak << std::endl;
        p->releaseResources();
    }
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }

