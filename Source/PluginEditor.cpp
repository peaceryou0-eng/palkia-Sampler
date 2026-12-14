#include "PluginEditor.h"

using namespace juce;

namespace Colours_
{
    const Colour bg       { 0xff16181d };
    const Colour panel    { 0xff20232a };
    const Colour panelHi  { 0xff2a2e37 };
    const Colour accent   { 0xffff8a3d };
    const Colour accent2  { 0xff3dc8ff };
    const Colour text     { 0xffe6e6e6 };
    const Colour dim      { 0xff8a8f99 };
}

//==============================================================================
DarkLookAndFeel::DarkLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, Colours_::bg);
    setColour (Slider::textBoxTextColourId, Colours_::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, Colours_::text);
    setColour (TextButton::buttonColourId, Colours_::panelHi);
    setColour (TextButton::buttonOnColourId, Colours_::accent);
    setColour (TextButton::textColourOffId, Colours_::text);
    setColour (ComboBox::backgroundColourId, Colours_::panelHi);
    setColour (ComboBox::outlineColourId, Colours::transparentBlack);
    setColour (ComboBox::textColourId, Colours_::text);
    setColour (PopupMenu::backgroundColourId, Colours_::panel);
    setColour (PopupMenu::highlightedBackgroundColourId, Colours_::accent.withAlpha (0.6f));
    setColour (ToggleButton::textColourId, Colours_::text);
}

void DarkLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = 3.5f;
    const float arcR = radius - lineW;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours_::panelHi.brighter (0.15f));
    g.strokePath (bgArc, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    // bipolar knobs (range crosses zero) draw from the centre
    const auto range = s.getRange();
    float fromAngle = startAngle;
    if (range.getStart() < 0.0 && range.getEnd() > 0.0)
        fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
    else if (range.getStart() < 1.0 && range.getEnd() > 1.0 && s.getName() == "centre1")
        fromAngle = startAngle + (float) s.valueToProportionOfLength (1.0) * (endAngle - startAngle);

    Path valArc;
    valArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (fromAngle, angle), jmax (fromAngle, angle), true);
    g.setColour (s.isEnabled() ? Colours_::accent : Colours_::dim);
    g.strokePath (valArc, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    const float knobR = arcR - 6.0f;
    g.setColour (Colours_::panelHi);
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2, knobR * 2);

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobR + 2.0f, 3.0f, knobR * 0.5f, 1.5f);
    g.setColour (Colours_::text);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre));
}

void DarkLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? Colours_::accent : (highlighted ? Colours_::panelHi.brighter (0.1f) : Colours_::panelHi));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? Colours::black : Colours_::text);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), Justification::centred, 1);
}

//==============================================================================
static bool anyAudioFile (DrumSamplerProcessor& p, const StringArray& files)
{
    for (auto& f : files)
        if (p.isAudioFile (f))
            return true;
    return false;
}

void PadButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    const bool hasSample = sampleName.isNotEmpty();
    const bool isSelected = editor.getSelectedPad() == padIndex;

    Colour base = hasSample ? Colours_::panelHi : Colours_::panel;
    base = base.interpolatedWith (Colours_::accent, flash * 0.8f);
    if (dragOver)
        base = Colours_::accent2.withAlpha (0.5f);

    g.setColour (base);
    g.fillRoundedRectangle (r, 8.0f);

    g.setColour (isSelected ? Colours_::accent : Colours_::panelHi.brighter (0.2f));
    g.drawRoundedRectangle (r, 8.0f, isSelected ? 2.5f : 1.0f);

    auto inner = r.reduced (8.0f).toNearestInt();
    g.setColour (Colours_::dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("PAD " + String (padIndex + 1), inner.removeFromTop (16), Justification::topLeft);

    g.setColour (Colours_::accent2);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText (noteName, inner.removeFromTop (16), Justification::topLeft);

    g.setColour (hasSample ? Colours_::text : Colours_::dim);
    g.setFont (FontOptions (12.0f));
    g.drawFittedText (hasSample ? sampleName : String ("Drop audio here"), inner, Justification::bottomLeft, 3);
}

void PadButton::mouseDown (const MouseEvent& e)
{
    editor.selectPad (padIndex);
    // vertical click position = velocity (top is loud)
    const float vel = jlimit (0.1f, 1.0f, 1.0f - (float) e.y / (float) jmax (1, getHeight()) * 0.9f);
    editor.proc.previewPad (padIndex, vel, true);
}

void PadButton::mouseUp (const MouseEvent&)
{
    editor.proc.previewPad (padIndex, 0.0f, false);
}

bool PadButton::isInterestedInFileDrag (const StringArray& files) { return anyAudioFile (editor.proc, files); }

void PadButton::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    editor.loadFiles (padIndex, files);
    repaint();
}

//==============================================================================
void WaveformView::setSample (SampleData::Ptr s)
{
    if (s.get() == sample.get())
        return;
    sample = s;
    rebuild();
}

void WaveformView::rebuild()
{
    peaks.clear();
    const int w = getWidth();
    if (sample == nullptr || w <= 0)
    {
        repaint();
        return;
    }

    const auto& b = sample->buffer;
    const int n = b.getNumSamples();
    peaks.resize ((size_t) w, { 0.0f, 0.0f });

    for (int x = 0; x < w; ++x)
    {
        const int s0 = (int) ((int64) n * x / w);
        const int s1 = jmax (s0 + 1, (int) ((int64) n * (x + 1) / w));
        float lo = 0.0f, hi = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const auto range = FloatVectorOperations::findMinAndMax (b.getReadPointer (ch, s0), jmin (s1, n) - s0);
            lo = jmin (lo, range.getStart());
            hi = jmax (hi, range.getEnd());
        }
        peaks[(size_t) x] = { lo, hi };
    }
    repaint();
}

float WaveformView::yForDb (float db, bool lower) const
{
    const float mid  = (float) getHeight() * 0.5f;
    const float half = (float) getHeight() * 0.45f;
    const float lin  = Decibels::decibelsToGain (db);
    return lower ? mid + lin * half : mid - lin * half;
}

void WaveformView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (dragOver ? Colours_::accent2.withAlpha (0.3f) : Colours_::panel);
    g.fillRoundedRectangle (r, 6.0f);

    if (peaks.empty())
    {
        g.setColour (Colours_::dim);
        g.setFont (FontOptions (14.0f));
        g.drawText ("Drag & drop an audio file (WAV / AIFF / FLAC / OGG / MP3)", getLocalBounds(), Justification::centred);
        return;
    }

    const float w = r.getWidth();
    const float mid = r.getCentreY();
    const float half = r.getHeight() * 0.45f;
    const float thrLin = Decibels::decibelsToGain (compDb);
    const bool  compOn = compDb < -0.1f;
    const int   xs = roundToInt (startN * w), xe = roundToInt (endN * w);

    for (size_t xi = 0; xi < peaks.size(); ++xi)
    {
        const int x = (int) xi;
        const bool inside = x >= xs && x <= xe;
        const float hi = peaks[xi].second, lo = peaks[xi].first;

        g.setColour (Colours_::accent2.withAlpha (inside ? 0.85f : 0.2f));
        g.drawVerticalLine (x, mid - hi * half, mid - lo * half + 1.0f);

        // the part above the compressor line is drawn orange
        if (compOn && inside)
        {
            g.setColour (Colours_::accent.withAlpha (0.9f));
            if (hi > thrLin)  g.drawVerticalLine (x, mid - hi * half, mid - thrLin * half);
            if (-lo > thrLin) g.drawVerticalLine (x, mid + thrLin * half, mid - lo * half + 1.0f);
        }
    }

    // compressor threshold lines (mirrored)
    const float yTop = yForDb (compDb, false), yBot = yForDb (compDb, true);
    g.setColour (compOn ? Colours_::accent : Colours_::dim.withAlpha (0.6f));
    const float dash[] = { 6.0f, 4.0f };
    g.drawDashedLine ({ 0.0f, yTop, w, yTop }, dash, 2, compOn ? 1.6f : 1.0f);
    g.drawDashedLine ({ 0.0f, yBot, w, yBot }, dash, 2, compOn ? 1.6f : 1.0f);

    // start / end markers
    g.setColour (Colours_::text);
    for (int x : { xs, xe })
    {
        g.drawVerticalLine (jlimit (0, (int) w - 1, x), 0.0f, r.getHeight());
        g.fillRect ((float) jlimit (0, (int) w - 8, x - 4), 0.0f, 8.0f, 8.0f);
    }

    g.setFont (FontOptions (12.0f, Font::bold));
    g.setColour (compOn ? Colours_::accent : Colours_::dim);
    g.drawText (compOn ? "COMP " + String (compDb, 1) + " dB" : String ("COMP Off - drag the dashed line down"),
                getLocalBounds().reduced (8, 4), Justification::bottomLeft);

    g.setColour (Colours_::dim);
    g.setFont (FontOptions (12.0f));
    const double secs = sample->buffer.getNumSamples() / sample->sampleRate * (endN - startN);
    g.drawText (String (secs, 3) + " s", getLocalBounds().reduced (8, 4), Justification::topRight);
}

RangedAudioParameter* WaveformView::param (Target t) const
{
    const int pad = editor.getSelectedPad();
    switch (t)
    {
        case Target::start: return editor.proc.apvts.getParameter (pid (pad, "start"));
        case Target::end:   return editor.proc.apvts.getParameter (pid (pad, "end"));
        case Target::comp:  return editor.proc.apvts.getParameter (pid (pad, "compthr"));
        case Target::none:
        default:            return nullptr;
    }
}

void WaveformView::updateFromParams()
{
    const int pad = editor.getSelectedPad();
    auto& s = editor.proc.apvts;
    const float st = s.getRawParameterValue (pid (pad, "start"))->load();
    const float en = s.getRawParameterValue (pid (pad, "end"))->load();
    const float cd = s.getRawParameterValue (pid (pad, "compthr"))->load();

    if (! approximatelyEqual (st, startN) || ! approximatelyEqual (en, endN) || ! approximatelyEqual (cd, compDb))
    {
        startN = st; endN = en; compDb = cd;
        repaint();
    }
}

WaveformView::Target WaveformView::findTarget (Point<float> p) const
{
    if (peaks.empty())
        return Target::none;

    const float w = (float) getWidth();
    if (std::abs (p.x - startN * w) < 7.0f) return Target::start;
    if (std::abs (p.x - endN * w) < 7.0f)   return Target::end;
    if (std::abs (p.y - yForDb (compDb, false)) < 7.0f || std::abs (p.y - yForDb (compDb, true)) < 7.0f)
        return Target::comp;
    return Target::none;
}

void WaveformView::mouseMove (const MouseEvent& e)
{
    const auto t = findTarget (e.position);
    setMouseCursor (t == Target::comp ? MouseCursor::UpDownResizeCursor
                  : t == Target::none ? MouseCursor::NormalCursor
                                      : MouseCursor::LeftRightResizeCursor);
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    dragging = findTarget (e.position);
    if (auto* p = param (dragging))
        p->beginChangeGesture();
    mouseDrag (e);
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    auto* p = param (dragging);
    if (p == nullptr)
        return;

    float value = 0.0f;
    const float w = (float) jmax (1, getWidth());

    if (dragging == Target::start)
        value = jlimit (0.0f, endN - 0.01f, e.position.x / w);
    else if (dragging == Target::end)
        value = jlimit (startN + 0.01f, 1.0f, e.position.x / w);
    else
    {
        // distance from the centre line -> amplitude -> dB
        const float half = (float) getHeight() * 0.45f;
        const float lin = std::abs (e.position.y - (float) getHeight() * 0.5f) / half;
        value = jlimit (-48.0f, 0.0f, Decibels::gainToDecibels (lin, -100.0f));
    }

    p->setValueNotifyingHost (p->convertTo0to1 (value));
    updateFromParams();
}

void WaveformView::mouseUp (const MouseEvent&)
{
    if (auto* p = param (dragging))
        p->endChangeGesture();
    dragging = Target::none;
}

void WaveformView::mouseDoubleClick (const MouseEvent& e)
{
    // double-click a marker / line to reset it
    if (auto* p = param (findTarget (e.position)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
        updateFromParams();
    }
}

bool WaveformView::isInterestedInFileDrag (const StringArray& files) { return anyAudioFile (editor.proc, files); }

void WaveformView::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    editor.loadFiles (editor.getSelectedPad(), files);
    repaint();
}

//==============================================================================
Knob::Knob (const String& labelText)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 18);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    addAndMakeVisible (slider);

    label.setText (labelText, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setFont (FontOptions (12.0f, Font::bold));
    label.setColour (Label::textColourId, Colours_::dim);
    addAndMakeVisible (label);
}

void Knob::attach (AudioProcessorValueTreeState& s, const String& id)
{
    attachment.reset();
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);

    if (auto* p = s.getParameter (id))
    {
        // double-click resets to default
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setName (id.endsWith ("stretch") ? "centre1" : "");
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (r.getHeight() < 60)   // compact horizontal layout (header)
    {
        label.setBounds (r.removeFromLeft (52));
        slider.setTextBoxStyle (Slider::TextBoxRight, false, 64, 18);
        slider.setBounds (r);
        return;
    }
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

//==============================================================================
DrumSamplerEditor::DrumSamplerEditor (DrumSamplerProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    titleLabel.setText ("DRUM SAMPLER", dontSendNotification);
    titleLabel.setFont (FontOptions (20.0f, Font::bold));
    titleLabel.setColour (Label::textColourId, Colours_::accent);
    addAndMakeVisible (titleLabel);

    hintLabel.setText ("Drop files on pads. Click a pad to audition. Waveform: drag white markers to trim, drag the dashed line to compress.",
                       dontSendNotification);
    hintLabel.setFont (FontOptions (12.0f));
    hintLabel.setColour (Label::textColourId, Colours_::dim);
    addAndMakeVisible (hintLabel);

    for (int i = 0; i < kNumPads; ++i)
    {
        padButtons.push_back (std::make_unique<PadButton> (*this, i));
        addAndMakeVisible (*padButtons.back());
    }

    padTitle.setFont (FontOptions (16.0f, Font::bold));
    addAndMakeVisible (padTitle);

    addAndMakeVisible (loadButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (learnButton);
    loadButton.onClick  = [this] { openFileChooser(); };
    clearButton.onClick = [this] { proc.clearSample (selected); };
    learnButton.setClickingTogglesState (true);
    learnButton.onClick = [this]
    {
        if (learnButton.getToggleState()) proc.startMidiLearn (selected);
        else                              proc.cancelMidiLearn();
    };

    for (int n = 0; n < 128; ++n)
        noteBox.addItem (MidiMessage::getMidiNoteName (n, true, true, 3) + "  (" + String (n) + ")", n + 1);
    chokeBox.addItemList ({ "Off", "1", "2", "3", "4", "5", "6", "7", "8" }, 1);

    for (auto* c : std::initializer_list<Component*> { &noteBox, &chokeBox, &noteLabel, &chokeLabel,
                                                       &reverseButton, &keepLenButton, &oneShotButton, &waveform })
        addAndMakeVisible (c);

    noteLabel.setColour (Label::textColourId, Colours_::dim);
    chokeLabel.setColour (Label::textColourId, Colours_::dim);

    for (auto* k : { &master, &volume, &pan, &pitch, &fine, &stretch, &velSens, &attack, &release,
                     &lowFreq, &lowGain, &midFreq, &midGain, &midQ, &highFreq, &highGain,
                     &gateThr, &gateHold, &gateRel, &tsAttack, &tsSustain })
        addAndMakeVisible (k);

    master.attach (proc.apvts, "master");

    bindSelectedPad();
    setSize (1140, 790);
    startTimerHz (30);
}

DrumSamplerEditor::~DrumSamplerEditor()
{
    proc.cancelMidiLearn();
    setLookAndFeel (nullptr);
}

void DrumSamplerEditor::selectPad (int index)
{
    if (index == selected)
        return;

    selected = index;
    if (learnButton.getToggleState())
        proc.startMidiLearn (selected);

    bindSelectedPad();
    for (auto& b : padButtons)
        b->repaint();
}

void DrumSamplerEditor::bindSelectedPad()
{
    auto& s = proc.apvts;
    const int i = selected;

    // destroy old attachments before creating new ones
    noteAttachment.reset(); chokeAttachment.reset();
    reverseAttachment.reset(); keepLenAttachment.reset(); oneShotAttachment.reset();

    noteAttachment    = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, pid (i, "note"), noteBox);
    chokeAttachment   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, pid (i, "choke"), chokeBox);
    reverseAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, pid (i, "reverse"), reverseButton);
    keepLenAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, pid (i, "keeplen"), keepLenButton);
    oneShotAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, pid (i, "oneshot"), oneShotButton);

    volume.attach   (s, pid (i, "vol"));
    pan.attach      (s, pid (i, "pan"));
    pitch.attach    (s, pid (i, "pitch"));
    fine.attach     (s, pid (i, "fine"));
    stretch.attach  (s, pid (i, "stretch"));
    velSens.attach  (s, pid (i, "velsens"));
    attack.attach   (s, pid (i, "attack"));
    release.attach  (s, pid (i, "release"));
    lowFreq.attach  (s, pid (i, "lowfreq"));
    lowGain.attach  (s, pid (i, "lowgain"));
    midFreq.attach  (s, pid (i, "midfreq"));
    midGain.attach  (s, pid (i, "midgain"));
    midQ.attach     (s, pid (i, "midq"));
    highFreq.attach (s, pid (i, "highfreq"));
    highGain.attach (s, pid (i, "highgain"));
    gateThr.attach  (s, pid (i, "gatethr"));
    gateHold.attach (s, pid (i, "gatehold"));
    gateRel.attach  (s, pid (i, "gaterel"));
    tsAttack.attach (s, pid (i, "tsattack"));
    tsSustain.attach (s, pid (i, "tssustain"));

    timerCallback();
}

void DrumSamplerEditor::loadFiles (int firstPad, const StringArray& files)
{
    int pad = firstPad;
    for (auto& f : files)
    {
        if (pad >= kNumPads)
            break;
        if (! proc.isAudioFile (f))
            continue;
        proc.loadSample (pad++, File (f));
    }
    selectPad (firstPad);
    timerCallback();
}

void DrumSamplerEditor::openFileChooser()
{
    chooser = std::make_unique<FileChooser> ("Load sample for pad " + String (selected + 1),
                                             proc.getSampleFile (selected),
                                             proc.formatManager.getWildcardForAllFormats());
    const int target = selected;
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::canSelectMultipleItems,
                          [this, target] (const FileChooser& fc)
                          {
                              StringArray paths;
                              for (auto& r : fc.getResults())
                                  paths.add (r.getFullPathName());
                              if (! paths.isEmpty())
                                  loadFiles (target, paths);
                          });
}

void DrumSamplerEditor::timerCallback()
{
    for (int i = 0; i < kNumPads; ++i)
    {
        auto& b = *padButtons[(size_t) i];
        bool changed = false;

        const auto t = proc.getTriggerCount (i);
        if (t != lastTriggers[(size_t) i]) { lastTriggers[(size_t) i] = t; b.flash = 1.0f; changed = true; }
        else if (b.flash > 0.0f)           { b.flash = jmax (0.0f, b.flash - 0.12f); changed = true; }

        const auto name = proc.getSampleName (i);
        const int note = (int) proc.apvts.getRawParameterValue (pid (i, "note"))->load();
        const auto noteName = MidiMessage::getMidiNoteName (note, true, true, 3);
        if (name != b.sampleName || noteName != b.noteName)
        {
            b.sampleName = name;
            b.noteName = noteName;
            changed = true;
        }

        if (changed)
            b.repaint();
    }

    const auto name = proc.getSampleName (selected);
    padTitle.setText ("PAD " + String (selected + 1) + (name.isNotEmpty() ? "  -  " + name : String ("  -  (empty)")),
                      dontSendNotification);

    waveform.setSample (proc.getPlaybackSample (selected));
    waveform.updateFromParams();

    int learnedPad = -1, learnedNote = -1;
    if (proc.popLearnedNote (learnedPad, learnedNote))
    {
        if (auto* param = proc.apvts.getParameter (pid (learnedPad, "note")))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) learnedNote));
            param->endChangeGesture();
        }
        learnButton.setToggleState (false, dontSendNotification);
    }
    else if (learnButton.getToggleState() && ! proc.isLearning())
    {
        learnButton.setToggleState (false, dontSendNotification);
    }

    // "pitch keeps length" only matters when pitch is not zero; stretch is always active
    const bool keepLen = keepLenButton.getToggleState();
    pitch.slider.setColour (Slider::textBoxTextColourId, keepLen ? Colours_::accent2 : Colours_::text);
}

//==============================================================================
void DrumSamplerEditor::paint (Graphics& g)
{
    g.fillAll (Colours_::bg);

    g.setColour (Colours_::panel);
    g.fillRect (0, 0, getWidth(), 48);

    auto section = [&g] (Rectangle<int> r, const String& title)
    {
        g.setColour (Colours_::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (Colours_::dim);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, r.reduced (10, 4).removeFromTop (16), Justification::topLeft);
    };

    section (sampleArea, "SAMPLE  -  pitch / time stretch / reverse");
    section (envArea,    "VELOCITY / ENVELOPE");
    section (eqArea,     "EQ  (3 band)");
    section (gateArea,   "GATE");
    section (tsArea,     "TRANSIENT SHAPER");
}

void DrumSamplerEditor::resized()
{
    auto r = getLocalBounds();

    // header
    auto header = r.removeFromTop (48).reduced (14, 6);
    titleLabel.setBounds (header.removeFromLeft (190));
    master.setBounds (header.removeFromRight (180));
    hintLabel.setBounds (header);

    r.reduce (12, 10);

    // pad grid (MPC style: pad 1 bottom-left)
    auto grid = r.removeFromLeft (440);
    const int cellW = grid.getWidth() / 4;
    const int cellH = grid.getHeight() / 4;
    for (int i = 0; i < kNumPads; ++i)
    {
        const int col = i % 4;
        const int row = 3 - i / 4;
        padButtons[(size_t) i]->setBounds (grid.getX() + col * cellW, grid.getY() + row * cellH, cellW, cellH);
    }

    r.removeFromLeft (14);

    // selected pad header
    auto top = r.removeFromTop (30);
    clearButton.setBounds (top.removeFromRight (70));
    top.removeFromRight (6);
    loadButton.setBounds (top.removeFromRight (80));
    padTitle.setBounds (top);

    r.removeFromTop (6);
    auto row2 = r.removeFromTop (28);
    noteLabel.setBounds (row2.removeFromLeft (40));
    noteBox.setBounds (row2.removeFromLeft (130));
    row2.removeFromLeft (6);
    learnButton.setBounds (row2.removeFromLeft (100));
    row2.removeFromLeft (20);
    chokeLabel.setBounds (row2.removeFromLeft (50));
    chokeBox.setBounds (row2.removeFromLeft (70));

    r.removeFromTop (8);
    waveform.setBounds (r.removeFromTop (110));
    r.removeFromTop (10);

    const int knobW = 88, knobH = 92;

    // sample section
    sampleArea = r.removeFromTop (knobH + 26 + 34);
    {
        auto a = sampleArea.reduced (8, 0);
        a.removeFromTop (22);
        auto knobs = a.removeFromTop (knobH);
        for (auto* k : { &volume, &pan, &pitch, &fine, &stretch })
            k->setBounds (knobs.removeFromLeft (knobW));
        auto toggles = a.removeFromTop (30).reduced (0, 2);
        reverseButton.setBounds (toggles.removeFromLeft (110));
        toggles.removeFromLeft (8);
        keepLenButton.setBounds (toggles.removeFromLeft (170));
        toggles.removeFromLeft (8);
        oneShotButton.setBounds (toggles.removeFromLeft (110));
    }

    r.removeFromTop (8);
    {
        auto dynRow = r.removeFromTop (knobH + 26);
        gateArea = dynRow.removeFromLeft (knobW * 3 + 16);
        dynRow.removeFromLeft (8);
        tsArea = dynRow.removeFromLeft (knobW * 2 + 16);

        auto a = gateArea.reduced (8, 0);
        a.removeFromTop (22);
        auto row = a.removeFromTop (knobH);
        for (auto* k : { &gateThr, &gateHold, &gateRel })
            k->setBounds (row.removeFromLeft (knobW));

        auto b = tsArea.reduced (8, 0);
        b.removeFromTop (22);
        auto row2t = b.removeFromTop (knobH);
        for (auto* k : { &tsAttack, &tsSustain })
            k->setBounds (row2t.removeFromLeft (knobW));
    }

    r.removeFromTop (8);
    auto bottom = r;
    envArea = bottom.removeFromLeft (knobW * 3 + 16);
    bottom.removeFromLeft (8);
    eqArea = bottom;

    {
        auto a = envArea.reduced (8, 0);
        a.removeFromTop (22);
        auto row = a.removeFromTop (knobH);
        for (auto* k : { &velSens, &attack, &release })
            k->setBounds (row.removeFromLeft (knobW));
    }
    {
        auto a = eqArea.reduced (8, 0);
        a.removeFromTop (22);
        const int w = a.getWidth() / 4;
        auto row1 = a.removeFromTop (knobH);
        for (auto* k : { &lowFreq, &midFreq, &midQ, &highFreq })
            k->setBounds (row1.removeFromLeft (w));
        auto row2b = a.removeFromTop (knobH);
        for (auto* k : { &lowGain, &midGain })
            k->setBounds (row2b.removeFromLeft (w));
        row2b.removeFromLeft (w);
        highGain.setBounds (row2b.removeFromLeft (w));
    }
}
