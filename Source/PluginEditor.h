#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class DrumSamplerEditor;

//==============================================================================
class DarkLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DarkLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

//==============================================================================
class PadButton : public juce::Component,
                  public juce::FileDragAndDropTarget
{
public:
    PadButton (DrumSamplerEditor& e, int index) : editor (e), padIndex (index) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true;  repaint(); }
    void fileDragExit (const juce::StringArray&) override               { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    float flash = 0.0f;
    juce::String sampleName, noteName;

private:
    DrumSamplerEditor& editor;
    int padIndex;
    bool dragOver = false;
};

//==============================================================================
class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    explicit WaveformView (DrumSamplerEditor& e) : editor (e) {}

    void setSample (SampleData::Ptr s);
    void paint (juce::Graphics&) override;
    void resized() override { rebuild(); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true;  repaint(); }
    void fileDragExit (const juce::StringArray&) override               { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    // start / end markers and compressor threshold line
    void updateFromParams();
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class Target { none, start, end, comp };
    Target findTarget (juce::Point<float> p) const;
    float  yForDb (float db, bool lower) const;
    juce::RangedAudioParameter* param (Target t) const;

    void rebuild();
    DrumSamplerEditor& editor;
    SampleData::Ptr sample;
    std::vector<std::pair<float, float>> peaks;
    bool dragOver = false;

    float startN = 0.0f, endN = 1.0f, compDb = 0.0f;
    Target dragging = Target::none;
};

//==============================================================================
struct Knob : public juce::Component
{
    Knob (const juce::String& labelText);
    void attach (juce::AudioProcessorValueTreeState& s, const juce::String& id);
    void resized() override;

    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class DrumSamplerEditor : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit DrumSamplerEditor (DrumSamplerProcessor&);
    ~DrumSamplerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void selectPad (int index);
    void loadFiles (int firstPad, const juce::StringArray& files);
    int  getSelectedPad() const { return selected; }

    DrumSamplerProcessor& proc;

private:
    void timerCallback() override;
    void bindSelectedPad();
    void openFileChooser();

    DarkLookAndFeel lnf;

    std::vector<std::unique_ptr<PadButton>> padButtons;
    std::array<juce::uint32, kNumPads> lastTriggers {};
    int selected = 0;

    juce::Label titleLabel, padTitle, hintLabel;
    juce::TextButton loadButton { "Load..." }, clearButton { "Clear" }, learnButton { "MIDI Learn" };
    juce::ComboBox noteBox, chokeBox;
    juce::Label noteLabel { {}, "Note" }, chokeLabel { {}, "Choke" };
    juce::ToggleButton reverseButton { "Reverse" }, keepLenButton { "Pitch keeps length" }, oneShotButton { "One shot" };

    WaveformView waveform { *this };

    Knob master { "Master" };
    Knob volume { "Volume" }, pan { "Pan" }, pitch { "Pitch" }, fine { "Fine" }, stretch { "Stretch" };
    Knob velSens { "Vel Sens" }, attack { "Attack" }, release { "Release" };
    Knob lowFreq { "Low Freq" }, lowGain { "Low Gain" }, midFreq { "Mid Freq" }, midGain { "Mid Gain" },
         midQ { "Mid Q" }, highFreq { "High Freq" }, highGain { "High Gain" };
    Knob gateThr { "Threshold" }, gateHold { "Hold" }, gateRel { "Release" },
         tsAttack { "Attack" }, tsSustain { "Sustain" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> noteAttachment, chokeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment, keepLenAttachment, oneShotAttachment;

    juce::Rectangle<int> sampleArea, envArea, eqArea, gateArea, tsArea;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumSamplerEditor)
};
