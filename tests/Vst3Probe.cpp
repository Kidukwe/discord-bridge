// SPDX-License-Identifier: GPL-3.0-only
// Loads the Windows VST3 binary through its exported factory, independent of JUCE's processor test.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstmessage.h>
#include <pluginterfaces/vst/vstspeaker.h>
#include <pluginterfaces/gui/iplugview.h>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
using namespace Steinberg;
using namespace Steinberg::Vst;
static void check(bool ok, const char* what) { if (!ok) { std::cerr << "FAIL: " << what << '\n'; std::exit(1); } }
int main(int argc, char** argv) {
    check(argc == 2, "pass the path to the inner VST3 Windows module");
    auto dll = LoadLibraryA(argv[1]); check(dll != nullptr, "LoadLibrary (DLL and dependencies)");
    auto init = reinterpret_cast<bool(*)()>(GetProcAddress(dll, "InitDll"));
    auto exit = reinterpret_cast<bool(*)()>(GetProcAddress(dll, "ExitDll"));
    auto factoryFn = reinterpret_cast<IPluginFactory*(PLUGIN_API*)()>(GetProcAddress(dll, "GetPluginFactory"));
    check(init && exit && factoryFn && init(), "VST3 entry points and InitDll");
    auto* factory = factoryFn(); check(factory != nullptr && factory->countClasses() >= 2, "factory/class enumeration");
    IComponent* component = nullptr;
    IEditController* controller = nullptr;
    for (int32 i = 0; i < factory->countClasses(); ++i) {
        PClassInfo info{}; check(factory->getClassInfo(i, &info) == kResultOk, "getClassInfo");
        std::cout << info.category << ": " << info.name << '\n';
        if (std::strcmp(info.category, kVstAudioEffectClass) == 0)
            check(factory->createInstance(info.cid, IComponent::iid, reinterpret_cast<void**>(&component)) == kResultOk, "create effect");
        if (std::strcmp(info.category, kVstComponentControllerClass) == 0)
            check(factory->createInstance(info.cid, IEditController::iid, reinterpret_cast<void**>(&controller)) == kResultOk, "create controller");
    }
    check(component && controller, "processor and controller instantiated");
    check(component->initialize(nullptr) == kResultOk && controller->initialize(nullptr) == kResultOk, "initialize components");
    IConnectionPoint *componentConnection = nullptr, *controllerConnection = nullptr;
    check(component->queryInterface(IConnectionPoint::iid, reinterpret_cast<void**>(&componentConnection)) == kResultOk &&
          controller->queryInterface(IConnectionPoint::iid, reinterpret_cast<void**>(&controllerConnection)) == kResultOk,
          "component/controller connection points");
    check(componentConnection->connect(controllerConnection) == kResultOk &&
          controllerConnection->connect(componentConnection) == kResultOk, "connect processor and controller");
    IAudioProcessor* processor = nullptr;
    check(component->queryInterface(IAudioProcessor::iid, reinterpret_cast<void**>(&processor)) == kResultOk, "IAudioProcessor");
    check(component->getBusCount(kAudio,kInput) == 2 && component->getBusCount(kAudio,kOutput) == 1, "two input buses and one output");
    BusInfo mic{}; check(component->getBusInfo(kAudio,kInput,1,mic) == kResultOk && mic.busType == kAux, "auxiliary microphone bus");
    SpeakerArrangement inputs[] = {SpeakerArr::kStereo, SpeakerArr::kStereo}, outputs[] = {SpeakerArr::kStereo};
    check(processor->setBusArrangements(inputs,2,outputs,1) == kResultTrue, "stereo bus arrangements");
    check(component->activateBus(kAudio,kInput,0,true) == kResultOk && component->activateBus(kAudio,kInput,1,true) == kResultOk && component->activateBus(kAudio,kOutput,0,true) == kResultOk, "activate buses");
    ProcessSetup setup{}; setup.processMode=kRealtime; setup.symbolicSampleSize=kSample32; setup.maxSamplesPerBlock=256; setup.sampleRate=48000;
    check(processor->setupProcessing(setup) == kResultOk && component->setActive(true) == kResultOk && processor->setProcessing(true) == kResultOk, "activate processing");
    check(processor->getLatencySamples() == 0, "zero reported latency");
    std::array<float, 256> l{},r{},ml{},mr{},ol{},orr{};
    for (std::size_t i=0;i<l.size();++i) { l[i]=float(i)*.002f; r[i]=-float(i)*.001f; ml[i]=.8f; mr[i]=.8f; }
    float* mainIn[]={l.data(),r.data()}; float* micIn[]={ml.data(),mr.data()}; float* mainOut[]={ol.data(),orr.data()};
    AudioBusBuffers in[2]{}, out[1]{};
    in[0].numChannels=2; in[0].channelBuffers32=mainIn; in[1].numChannels=2; in[1].channelBuffers32=micIn;
    out[0].numChannels=2; out[0].channelBuffers32=mainOut;
    ProcessData data{}; data.processMode=kRealtime; data.symbolicSampleSize=kSample32; data.numSamples=256;
    data.numInputs=2; data.numOutputs=1; data.inputs=in; data.outputs=out;
    check(processor->process(data) == kResultOk, "VST3 process call");
    check(std::memcmp(l.data(),ol.data(),sizeof(l)) == 0 && std::memcmp(r.data(),orr.data(),sizeof(r)) == 0, "bit-identical stereo main output, mic isolated");
    auto* view = controller->createView(ViewType::kEditor); check(view != nullptr, "VST3 editor created");
    check(view->isPlatformTypeSupported(kPlatformTypeHWND) == kResultTrue, "HWND editor supported");
    ViewRect rect{}; check(view->getSize(&rect) == kResultOk && rect.getWidth()>0 && rect.getHeight()>0, "editor size");
    std::cout << "Editor: " << rect.getWidth() << " x " << rect.getHeight() << '\n';
    view->release(); processor->setProcessing(false); component->setActive(false);
    controllerConnection->disconnect(componentConnection); componentConnection->disconnect(controllerConnection);
    componentConnection->release(); controllerConnection->release();
    processor->release(); component->terminate(); controller->terminate(); component->release(); controller->release(); factory->release();
    exit(); FreeLibrary(dll);
    std::cout << "PASS: exported factory, VST3 buses, activation, bit-identical stereo pass-through, editor\n";
}
