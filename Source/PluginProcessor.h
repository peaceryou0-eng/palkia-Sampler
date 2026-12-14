#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include "SampleDSP.h"

static constexpr int kNumPads   = 16;
static constexpr int kMaxVoices = 64;

// Parameter id for a pad, e.g. pid (0, "pitch") -> "p1_pitch"
juce::String pid (int pad, const char* name);

class DrumSamplerProcessor : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    DrumSamplerProcessor();
    ~DrumSamplerProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Message-thread API used by the editor
    bool   loadSample (int pad, const juce::File& file);
    void   clearSample (int pad);
    SampleData::Ptr getPlaybackSample (int pad);   // processed (reversed/stretched) data
    juce::String getSampleName (int pad);
    juce::File   getSampleFile (int pad);
    bool   isAudioFile (const juce::String& path);

    void   previewPad (int pad, float velocity, bool noteOn);  // lock-free -> audio thread
    void   startMidiLearn (int pad)       { learnPad.store (pad); }
    void   cancelMidiLearn()              { learnPad.store (-1); }
    bool   isLearning() const             { return learnPad.load() >= 0; }
    bool   popLearnedNote (int& pad, int& note);

    juce::uint32 getTriggerCount (int pad) const { return pads[(size_t) pad].triggers.load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::AudioFormatManager formatManager;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void launchRender (int pad);

    //==========================================================================
    struct PadParams
    {
        std::atomic<float>* note {}; std::atomic<float>* vol {};   std::atomic<float>* pan {};
        std::atomic<float>* pitch {}; std::atomic<float>* fine {}; std::atomic<float>* stretch {};
        std::atomic<float>* keepLen {}; std::atomic<float>* reverse {}; std::atomic<float>* oneShot {};
        std::atomic<float>* velSens {}; std::atomic<float>* attack {}; std::atomic<float>* release {};
        std::atomic<float>* choke {};
        std::atomic<float>* lowFreq {}; std::atomic<float>* lowGain {};
        std::atomic<float>* midFreq {}; std::atomic<float>* midGain {}; std::atomic<float>* midQ {};
        std::atomic<float>* highFreq {}; std::atomic<float>* highGain {};
        std::atomic<float>* gateThr {}; std::atomic<float>* gateHold {}; std::atomic<float>* gateRel {};
        std::atomic<float>* tsAttack {}; std::atomic<float>* tsSustain {};
        std::atomic<float>* start {}; std::atomic<float>* end {}; std::atomic<float>* compThr {};
    };

    struct Pad
    {
        PadParams p;

        // message thread (guarded by padStateLock)
        SampleData::Ptr original;
        juce::File file;
        bool   reqReverse = false;
        double reqStretch = 1.0;
        double changeTime = 0.0;
        bool   launched   = true;
        bool   forceRender = false;

        // shared: published processed sample
        juce::SpinLock lock;
        SampleData::Ptr live;
        std::atomic<int> generation { 0 };

        // audio thread only
        SampleData::Ptr audio;
        Biquad eq[3];
        PadDynamics dyn;
        float  eqCache[7] { -1, -1, -1, -1, -1, -1, -1 };
        int    tail = 0;
        float  lastGainL = 0.0f, lastGainR = 0.0f;
        bool   activeThisBlock = false;
        double pitchRatio = 1.0;

        std::atomic<juce::uint32> triggers { 0 };
    };

    struct Voice
    {
        bool   active = false;
        int    pad = 0;
        int    note = -1;          // MIDI note, or -1 for preview
        bool   fromPreview = false;
        SampleData::Ptr data;
        double pos = 0.0;
        double endPos = 0.0;
        bool   fadeIn = false, fadeOut = false;
        int    age = 0;
        float  velGain = 1.0f;
        float  env = 0.0f;
        float  attackStep = 1.0f;
        float  releaseStep = 0.0f;
        int    stage = 0;          // 0 attack, 1 sustain, 2 release
        juce::uint32 order = 0;
    };

    struct PreviewEvent { int pad; float velocity; bool on; };

    void handleMidi (const juce::MidiMessage& m);
    void startVoice (int pad, float velocity, int note, bool fromPreview);
    void releaseVoice (Voice& v, float ms);
    void renderVoices (int start, int num);

    std::array<Pad, kNumPads> pads;
    std::array<Voice, kMaxVoices> voices;
    juce::uint32 voiceCounter = 0;
    juce::AudioBuffer<float> padBus;   // 2 channels per pad
    double hostRate = 44100.0;

    std::atomic<float>* masterVol = nullptr;

    juce::AbstractFifo previewFifo { 128 };
    std::array<PreviewEvent, 128> previewEvents {};
    juce::SpinLock previewWriteLock;

    std::atomic<int> learnPad { -1 }, learnedPad { -1 }, learnedNote { -1 };

    juce::CriticalSection padStateLock;
    juce::CriticalSection garbageLock;
    juce::ReferenceCountedArray<SampleData> garbage;   // ensures deletion happens on the message thread

    juce::ThreadPool renderPool { 1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumSamplerProcessor)
};
