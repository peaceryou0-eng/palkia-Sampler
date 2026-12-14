#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

String pid (int pad, const char* name) { return "p" + String (pad + 1) + "_" + name; }

static float dbToGain (float db) { return db <= -59.9f ? 0.0f : Decibels::decibelsToGain (db); }

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout DrumSamplerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto freqRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    auto hzStr  = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String ((int) v) + " Hz"; };
    auto dbStr  = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    auto msStr  = [] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; };
    auto panStr = [] (float v, int)
    {
        const int p = roundToInt (v * 100.0f);
        return p == 0 ? String ("C") : (p < 0 ? "L" + String (-p) : "R" + String (p));
    };

    auto group = std::make_unique<AudioProcessorParameterGroup> ("master", "Master", "|");
    group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master Volume",
                         NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
    layout.add (std::move (group));

    for (int i = 0; i < kNumPads; ++i)
    {
        auto P = [i] (const char* n) { return ParameterID { pid (i, n), 1 }; };
        const String pre = "Pad " + String (i + 1) + " ";

        auto g = std::make_unique<AudioProcessorParameterGroup> ("pad" + String (i + 1), "Pad " + String (i + 1), "|");

        g->addChild (std::make_unique<AudioParameterInt> (P ("note"), pre + "Note", 0, 127, 36 + i,
                         AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                             { return MidiMessage::getMidiNoteName (v, true, true, 3); })));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("vol"), pre + "Volume",
                         NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 2.0f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("pan"), pre + "Pan",
                         NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (panStr)));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("pitch"), pre + "Pitch",
                         NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return (v > 0 ? "+" : "") + String ((int) v) + " st"; })));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("fine"), pre + "Fine Tune",
                         NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return (v > 0 ? "+" : "") + String ((int) v) + " ct"; })));

        NormalisableRange<float> stretchRange (0.25f, 4.0f, 0.01f);
        stretchRange.setSkewForCentre (1.0f);
        g->addChild (std::make_unique<AudioParameterFloat> (P ("stretch"), pre + "Time Stretch", stretchRange, 1.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return "x" + String (v, 2); })));

        g->addChild (std::make_unique<AudioParameterBool> (P ("keeplen"), pre + "Pitch Keeps Length", false));
        g->addChild (std::make_unique<AudioParameterBool> (P ("reverse"), pre + "Reverse", false));
        g->addChild (std::make_unique<AudioParameterBool> (P ("oneshot"), pre + "One Shot", true));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("velsens"), pre + "Velocity Sens",
                         NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return String ((int) v) + " %"; })));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("attack"), pre + "Attack",
                         NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.35f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (msStr)));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("release"), pre + "Release",
                         NormalisableRange<float> (1.0f, 3000.0f, 0.1f, 0.35f), 60.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (msStr)));

        g->addChild (std::make_unique<AudioParameterChoice> (P ("choke"), pre + "Choke Group",
                         StringArray { "Off", "1", "2", "3", "4", "5", "6", "7", "8" }, 0));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("lowfreq"), pre + "EQ Low Freq",
                         freqRange (20.0f, 600.0f, 120.0f), 100.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (hzStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("lowgain"), pre + "EQ Low Gain",
                         NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("midfreq"), pre + "EQ Mid Freq",
                         freqRange (150.0f, 10000.0f, 1000.0f), 1000.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (hzStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("midgain"), pre + "EQ Mid Gain",
                         NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));

        NormalisableRange<float> qRange (0.2f, 10.0f, 0.01f);
        qRange.setSkewForCentre (1.0f);
        g->addChild (std::make_unique<AudioParameterFloat> (P ("midq"), pre + "EQ Mid Q", qRange, 0.9f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return String (v, 2); })));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("highfreq"), pre + "EQ High Freq",
                         freqRange (1500.0f, 18000.0f, 6000.0f), 8000.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (hzStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("highgain"), pre + "EQ High Gain",
                         NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("gatethr"), pre + "Gate Threshold",
                         NormalisableRange<float> (-80.0f, 0.0f, 0.1f, 1.6f), -80.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return v <= -79.9f ? String ("Off") : String (v, 1) + " dB"; })));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("gatehold"), pre + "Gate Hold",
                         NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.4f), 10.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (msStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("gaterel"), pre + "Gate Release",
                         NormalisableRange<float> (1.0f, 1000.0f, 0.1f, 0.4f), 40.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (msStr)));

        auto pctStr = [] (float v, int) { return (v > 0 ? "+" : "") + String ((int) v) + " %"; };
        g->addChild (std::make_unique<AudioParameterFloat> (P ("tsattack"), pre + "Transient Attack",
                         NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (pctStr)));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("tssustain"), pre + "Transient Sustain",
                         NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction (pctStr)));

        g->addChild (std::make_unique<AudioParameterFloat> (P ("start"), pre + "Sample Start",
                         NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return String (v * 100.0f, 1) + " %"; })));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("end"), pre + "Sample End",
                         NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 1.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return String (v * 100.0f, 1) + " %"; })));
        g->addChild (std::make_unique<AudioParameterFloat> (P ("compthr"), pre + "Comp Threshold",
                         NormalisableRange<float> (-48.0f, 0.0f, 0.1f), 0.0f,
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                             { return v >= -0.1f ? String ("Off") : String (v, 1) + " dB"; })));

        layout.add (std::move (g));
    }

    return layout;
}

//==============================================================================
DrumSamplerProcessor::DrumSamplerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.registerBasicFormats();

    masterVol = apvts.getRawParameterValue ("master");

    for (int i = 0; i < kNumPads; ++i)
    {
        auto& p = pads[(size_t) i].p;
        auto get = [&] (const char* n) { return apvts.getRawParameterValue (pid (i, n)); };
        p.note = get ("note");       p.vol = get ("vol");          p.pan = get ("pan");
        p.pitch = get ("pitch");     p.fine = get ("fine");        p.stretch = get ("stretch");
        p.keepLen = get ("keeplen"); p.reverse = get ("reverse");  p.oneShot = get ("oneshot");
        p.velSens = get ("velsens"); p.attack = get ("attack");    p.release = get ("release");
        p.choke = get ("choke");
        p.lowFreq = get ("lowfreq"); p.lowGain = get ("lowgain");
        p.midFreq = get ("midfreq"); p.midGain = get ("midgain");  p.midQ = get ("midq");
        p.highFreq = get ("highfreq"); p.highGain = get ("highgain");
        p.gateThr = get ("gatethr");   p.gateHold = get ("gatehold"); p.gateRel = get ("gaterel");
        p.tsAttack = get ("tsattack"); p.tsSustain = get ("tssustain");
        p.start = get ("start");       p.end = get ("end");           p.compThr = get ("compthr");
    }

    startTimer (40);
}

DrumSamplerProcessor::~DrumSamplerProcessor()
{
    stopTimer();
    renderPool.removeAllJobs (true, 10000);
}

bool DrumSamplerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void DrumSamplerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostRate = sampleRate;
    padBus.setSize (kNumPads * 2, jmax (samplesPerBlock, 512));

    for (auto& v : voices)
    {
        v.active = false;
        v.data = nullptr;
    }

    for (auto& p : pads)
    {
        for (auto& f : p.eq) f.reset();
        for (auto& c : p.eqCache) c = -1.0f;
        p.dyn.reset();
        p.tail = 0;
    }
}

//==============================================================================
void DrumSamplerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    if (padBus.getNumSamples() < numSamples)
        padBus.setSize (kNumPads * 2, numSamples, false, false, true);

    // 1) pick up newly rendered samples (never blocks)
    for (auto& p : pads)
    {
        const SpinLock::ScopedTryLockType sl (p.lock);
        if (sl.isLocked() && p.audio != p.live)
            p.audio = p.live;

        p.activeThisBlock = false;
        p.pitchRatio = std::pow (2.0, (p.p.pitch->load() + p.p.fine->load() * 0.01) / 12.0);
    }

    for (int ch = 0; ch < padBus.getNumChannels(); ++ch)
        padBus.clear (ch, 0, numSamples);

    // 2) preview events coming from the GUI
    {
        const auto scope = previewFifo.read (previewFifo.getNumReady());
        auto handle = [this] (int start, int size)
        {
            for (int i = 0; i < size; ++i)
            {
                const auto& e = previewEvents[(size_t) (start + i)];
                if (e.on)
                    startVoice (e.pad, e.velocity, -1, true);
                else
                    for (auto& v : voices)
                        if (v.active && v.fromPreview && v.pad == e.pad && pads[(size_t) v.pad].p.oneShot->load() < 0.5f)
                            releaseVoice (v, pads[(size_t) v.pad].p.release->load());
            }
        };
        handle (scope.startIndex1, scope.blockSize1);
        handle (scope.startIndex2, scope.blockSize2);
    }

    // 3) sample-accurate MIDI + voice rendering
    int cursor = 0;
    for (const auto meta : midi)
    {
        const int pos = jlimit (0, numSamples, meta.samplePosition);
        if (pos > cursor)
        {
            renderVoices (cursor, pos - cursor);
            cursor = pos;
        }
        handleMidi (meta.getMessage());
    }
    if (cursor < numSamples)
        renderVoices (cursor, numSamples - cursor);

    // 4) per-pad EQ, volume and pan, mix to output
    const float master = dbToGain (masterVol->load());
    const bool  monoOut = buffer.getNumChannels() == 1;

    for (int i = 0; i < kNumPads; ++i)
    {
        auto& p = pads[(size_t) i];
        const auto& pp = p.p;

        const float gain  = dbToGain (pp.vol->load()) * master;
        const float angle = (pp.pan->load() + 1.0f) * MathConstants<float>::pi * 0.25f;
        const float gL = gain * std::cos (angle) * MathConstants<float>::sqrt2;
        const float gR = gain * std::sin (angle) * MathConstants<float>::sqrt2;

        if (p.tail <= 0)
        {
            // pad was idle: no gain ramp from a stale value
            p.lastGainL = gL; p.lastGainR = gR;
        }

        if (p.activeThisBlock)
            p.tail = (int) hostRate; // keep running EQ/dynamics for 1 s after the last voice
        else if (p.tail > 0)
            p.tail -= numSamples;
        else
        {
            p.lastGainL = gL; p.lastGainR = gR;
            p.dyn.reset();
            continue;
        }

        // gate -> transient shaper -> compressor (before EQ / fader)
        p.dyn.process (padBus.getWritePointer (i * 2), padBus.getWritePointer (i * 2 + 1), numSamples, hostRate,
                       pp.gateThr->load(), pp.gateHold->load(), pp.gateRel->load(),
                       pp.tsAttack->load(), pp.tsSustain->load(), pp.compThr->load());

        // EQ coefficient update only when something changed
        const float eqNow[7] = { pp.lowFreq->load(), pp.lowGain->load(), pp.midFreq->load(), pp.midGain->load(),
                                 pp.midQ->load(), pp.highFreq->load(), pp.highGain->load() };
        if (std::memcmp (eqNow, p.eqCache, sizeof (eqNow)) != 0)
        {
            std::memcpy (p.eqCache, eqNow, sizeof (eqNow));
            p.eq[0].set (Biquad::Type::lowShelf,  hostRate, eqNow[0], eqNow[1], 0.707);
            p.eq[1].set (Biquad::Type::peak,      hostRate, eqNow[2], eqNow[3], eqNow[4]);
            p.eq[2].set (Biquad::Type::highShelf, hostRate, eqNow[5], eqNow[6], 0.707);
        }

        const bool eqFlat = std::abs (eqNow[1]) < 0.01f && std::abs (eqNow[3]) < 0.01f && std::abs (eqNow[6]) < 0.01f;

        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = padBus.getWritePointer (i * 2 + ch);
            if (! eqFlat)
                for (auto& f : p.eq)
                    f.process (d, numSamples, ch);
        }

        if (monoOut)
        {
            buffer.addFromWithRamp (0, 0, padBus.getReadPointer (i * 2),     numSamples, p.lastGainL * 0.5f, gL * 0.5f);
            buffer.addFromWithRamp (0, 0, padBus.getReadPointer (i * 2 + 1), numSamples, p.lastGainR * 0.5f, gR * 0.5f);
        }
        else
        {
            buffer.addFromWithRamp (0, 0, padBus.getReadPointer (i * 2),     numSamples, p.lastGainL, gL);
            buffer.addFromWithRamp (1, 0, padBus.getReadPointer (i * 2 + 1), numSamples, p.lastGainR, gR);
        }

        p.lastGainL = gL; p.lastGainR = gR;
    }
}

void DrumSamplerProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int note = m.getNoteNumber();

        const int lp = learnPad.load();
        if (lp >= 0)
        {
            learnedNote.store (note);
            learnedPad.store (lp);
            learnPad.store (-1);
        }

        for (int i = 0; i < kNumPads; ++i)
            if ((int) pads[(size_t) i].p.note->load() == note)
                startVoice (i, m.getFloatVelocity(), note, false);
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber();
        for (auto& v : voices)
            if (v.active && ! v.fromPreview && v.note == note
                 && pads[(size_t) v.pad].p.oneShot->load() < 0.5f)
                releaseVoice (v, pads[(size_t) v.pad].p.release->load());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices)
            if (v.active)
                releaseVoice (v, 5.0f);
    }
}

void DrumSamplerProcessor::startVoice (int padIndex, float velocity, int note, bool fromPreview)
{
    auto& pad = pads[(size_t) padIndex];
    if (pad.audio == nullptr || pad.audio->buffer.getNumSamples() == 0)
        return;

    // choke group: cut other pads in the same group (e.g. closed hat cuts open hat)
    const int choke = (int) pad.p.choke->load();
    if (choke > 0)
        for (auto& v : voices)
            if (v.active && v.pad != padIndex && (int) pads[(size_t) v.pad].p.choke->load() == choke)
                releaseVoice (v, 4.0f);

    // find a free voice or steal the oldest one
    Voice* target = nullptr;
    for (auto& v : voices)
        if (! v.active) { target = &v; break; }

    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices)
            if (v.order < target->order)
                target = &v;
    }

    const float sens = pad.p.velSens->load() * 0.01f;
    const float vel  = jlimit (0.0f, 1.0f, velocity);

    auto& v = *target;
    v.active      = true;
    v.pad         = padIndex;
    v.note        = note;
    v.fromPreview = fromPreview;
    v.data        = pad.audio;
    {
        const double len   = (double) pad.audio->buffer.getNumSamples();
        const float  st    = jlimit (0.0f, 1.0f, pad.p.start->load());
        const float  en    = jlimit (0.0f, 1.0f, pad.p.end->load());
        v.pos     = st * len;
        v.endPos  = jlimit (v.pos + 16.0, len, (double) en * len);
        v.fadeIn  = st > 0.0005f;      // avoid clicks when trimmed
        v.fadeOut = en < 0.9995f;
        v.age     = 0;
    }
    v.velGain     = (1.0f - sens) + sens * vel * vel;   // velocity -> loudness
    v.order       = ++voiceCounter;
    v.stage       = 0;

    const float attackSamples = pad.p.attack->load() * 0.001f * (float) hostRate;
    if (attackSamples < 1.0f)
    {
        v.env = 1.0f;
        v.stage = 1;
    }
    else
    {
        v.env = 0.0f;
        v.attackStep = 1.0f / attackSamples;
    }

    pad.triggers.fetch_add (1);
}

void DrumSamplerProcessor::releaseVoice (Voice& v, float ms)
{
    if (! v.active)
        return;

    const float samples = jmax (1.0f, ms * 0.001f * (float) hostRate);
    v.stage = 2;
    v.releaseStep = jmax (1.0e-6f, v.env / samples);
}

static inline float hermite (const float* d, int len, int i, float t) noexcept
{
    auto at = [d, len] (int k) { return d[jlimit (0, len - 1, k)]; };
    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

void DrumSamplerProcessor::renderVoices (int start, int num)
{
    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        auto& pad = pads[(size_t) v.pad];
        const auto& buf = v.data->buffer;
        const int len = buf.getNumSamples();
        const float* L = buf.getReadPointer (0);
        const float* R = buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0);
        float* outL = padBus.getWritePointer (v.pad * 2,     start);
        float* outR = padBus.getWritePointer (v.pad * 2 + 1, start);

        const double inc = pad.pitchRatio * v.data->sampleRate / hostRate;
        pad.activeThisBlock = true;

        for (int i = 0; i < num; ++i)
        {
            if (v.pos >= v.endPos - 1.0 || v.pos >= (double) (len - 1))
            {
                v.active = false;
                break;
            }

            if (v.stage == 0)
            {
                v.env += v.attackStep;
                if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; }
            }
            else if (v.stage == 2)
            {
                v.env -= v.releaseStep;
                if (v.env <= 0.0f) { v.active = false; break; }
            }

            const int   idx = (int) v.pos;
            const float t   = (float) (v.pos - idx);
            float g = v.env * v.velGain;

            if (v.fadeIn && v.age < 64)
                g *= (float) v.age / 64.0f;
            if (v.fadeOut)
            {
                const double remaining = (v.endPos - v.pos) / inc;
                if (remaining < 96.0)
                    g *= (float) (remaining / 96.0);
            }
            ++v.age;

            outL[i] += hermite (L, len, idx, t) * g;
            outR[i] += hermite (R, len, idx, t) * g;

            v.pos += inc;
        }
        // note: v.data is kept until the slot is reused; all SampleData objects are also
        // held by the garbage list so the last reference is always released on the message thread.
    }
}

//==============================================================================
bool DrumSamplerProcessor::isAudioFile (const String& path)
{
    return formatManager.findFormatForFileExtension (File (path).getFileExtension()) != nullptr;
}

bool DrumSamplerProcessor::loadSample (int padIndex, const File& file)
{
    if (! isPositiveAndBelow (padIndex, kNumPads))
        return false;

    std::unique_ptr<AudioFormatReader> reader (formatManager.createReaderFor (file));
    auto& pad = pads[(size_t) padIndex];

    if (reader == nullptr)
    {
        const ScopedLock sl (padStateLock);
        pad.file = file;          // remember the path so it is saved with the project
        pad.original = nullptr;
        ++pad.generation;
        const SpinLock::ScopedLockType l (pad.lock);
        pad.live = nullptr;
        return false;
    }

    const auto maxLen = (int64) (reader->sampleRate * 60.0);   // max 60 s per pad
    const int len = (int) jmin (reader->lengthInSamples, maxLen);
    const int nch = (int) jlimit (1u, 2u, reader->numChannels);

    SampleData::Ptr data = new SampleData();
    data->buffer.setSize (nch, len);
    reader->read (&data->buffer, 0, len, 0, true, nch > 1);
    data->sampleRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
    data->name = file.getFileName();

    {
        const ScopedLock g (garbageLock);
        garbage.add (data);
    }

    const ScopedLock sl (padStateLock);
    pad.original    = data;
    pad.file        = file;
    pad.forceRender = true;
    pad.launched    = false;
    pad.changeTime  = 0.0;

    // publish an unprocessed version immediately so the pad is playable at once
    // when no processing is required; otherwise the render thread replaces it shortly.
    {
        const bool needsRender = pad.p.reverse->load() > 0.5f
                              || std::abs (pad.p.stretch->load() - 1.0f) > 1.0e-3f
                              || (pad.p.keepLen->load() > 0.5f && (std::abs (pad.p.pitch->load()) > 0.001f || std::abs (pad.p.fine->load()) > 0.001f));
        if (! needsRender)
        {
            ++pad.generation;
            const SpinLock::ScopedLockType l (pad.lock);
            pad.live = data;
        }
    }

    timerCallback();
    return true;
}

void DrumSamplerProcessor::clearSample (int padIndex)
{
    auto& pad = pads[(size_t) padIndex];
    const ScopedLock sl (padStateLock);
    pad.original = nullptr;
    pad.file = File();
    ++pad.generation;
    const SpinLock::ScopedLockType l (pad.lock);
    pad.live = nullptr;
}

SampleData::Ptr DrumSamplerProcessor::getPlaybackSample (int padIndex)
{
    auto& pad = pads[(size_t) padIndex];
    const SpinLock::ScopedLockType l (pad.lock);
    return pad.live;
}

String DrumSamplerProcessor::getSampleName (int padIndex)
{
    const ScopedLock sl (padStateLock);
    auto& pad = pads[(size_t) padIndex];
    if (pad.file == File())
        return {};
    return pad.original != nullptr ? pad.file.getFileName() : "(missing) " + pad.file.getFileName();
}

File DrumSamplerProcessor::getSampleFile (int padIndex)
{
    const ScopedLock sl (padStateLock);
    return pads[(size_t) padIndex].file;
}

void DrumSamplerProcessor::previewPad (int padIndex, float velocity, bool on)
{
    const SpinLock::ScopedLockType l (previewWriteLock);
    const auto scope = previewFifo.write (1);
    if (scope.blockSize1 > 0)
        previewEvents[(size_t) scope.startIndex1] = { padIndex, velocity, on };
    else if (scope.blockSize2 > 0)
        previewEvents[(size_t) scope.startIndex2] = { padIndex, velocity, on };
}

bool DrumSamplerProcessor::popLearnedNote (int& pad, int& note)
{
    const int n = learnedNote.exchange (-1);
    if (n < 0)
        return false;
    note = n;
    pad = learnedPad.load();
    return true;
}

//==============================================================================
void DrumSamplerProcessor::launchRender (int padIndex)
{
    auto& pad = pads[(size_t) padIndex];
    const int gen = ++pad.generation;
    SampleData::Ptr orig = pad.original;
    const bool rev = pad.reqReverse;
    const double st = pad.reqStretch;

    renderPool.addJob ([this, padIndex, gen, orig, rev, st]
    {
        SampleData::Ptr result = SampleDSP::render (*orig, rev, st);

        {
            const ScopedLock g (garbageLock);
            garbage.add (result);
        }

        auto& p = pads[(size_t) padIndex];
        const SpinLock::ScopedLockType l (p.lock);
        if (p.generation.load() == gen)
            p.live = result;
    });
}

void DrumSamplerProcessor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();

    {
        const ScopedLock sl (padStateLock);

        for (int i = 0; i < kNumPads; ++i)
        {
            auto& pad = pads[(size_t) i];
            if (pad.original == nullptr)
                continue;

            const bool rev = pad.p.reverse->load() > 0.5f;
            double st = pad.p.stretch->load();
            if (pad.p.keepLen->load() > 0.5f)   // pitch shift without length change
                st *= std::pow (2.0, (pad.p.pitch->load() + pad.p.fine->load() * 0.01) / 12.0);

            if (rev != pad.reqReverse || std::abs (st - pad.reqStretch) > 1.0e-4)
            {
                pad.reqReverse = rev;
                pad.reqStretch = st;
                pad.changeTime = now;
                pad.launched   = false;
            }

            // small debounce while a knob is being turned
            if (! pad.launched && (pad.forceRender || now - pad.changeTime > 120.0))
            {
                const bool trivial = ! pad.reqReverse && std::abs (pad.reqStretch - 1.0) <= 1.0e-3;
                if (trivial)
                {
                    const int gen = ++pad.generation;
                    const SpinLock::ScopedLockType l (pad.lock);
                    if (pad.generation.load() == gen)
                        pad.live = pad.original;
                }
                else
                {
                    launchRender (i);
                }

                pad.launched = true;
                pad.forceRender = false;
            }
        }
    }

    // free sample data nobody uses any more (on the message thread)
    const ScopedLock g (garbageLock);
    for (int i = garbage.size(); --i >= 0;)
        if (garbage.getObjectPointerUnchecked (i)->getReferenceCount() == 1)
            garbage.remove (i);
}

//==============================================================================
void DrumSamplerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();

    ValueTree samples ("Samples");
    for (int i = 0; i < kNumPads; ++i)
    {
        const auto f = getSampleFile (i);
        if (f != File())
        {
            ValueTree s ("Pad");
            s.setProperty ("index", i, nullptr);
            s.setProperty ("path", f.getFullPathName(), nullptr);
            samples.appendChild (s, nullptr);
        }
    }

    auto old = state.getChildWithName ("Samples");
    if (old.isValid())
        state.removeChild (old, nullptr);
    state.appendChild (samples, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DrumSamplerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    auto tree = ValueTree::fromXml (*xml);
    if (! tree.hasType (apvts.state.getType()))
        return;

    auto samples = tree.getChildWithName ("Samples").createCopy();
    auto old = tree.getChildWithName ("Samples");
    if (old.isValid())
        tree.removeChild (old, nullptr);

    apvts.replaceState (tree);

    std::array<String, kNumPads> paths;
    for (auto s : samples)
    {
        const int idx = s.getProperty ("index", -1);
        if (isPositiveAndBelow (idx, kNumPads))
            paths[(size_t) idx] = s.getProperty ("path").toString();
    }

    for (int i = 0; i < kNumPads; ++i)
    {
        if (paths[(size_t) i].isNotEmpty())
            loadSample (i, File (paths[(size_t) i]));
        else
            clearSample (i);
    }
}

//==============================================================================
AudioProcessorEditor* DrumSamplerProcessor::createEditor()
{
    return new DrumSamplerEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumSamplerProcessor();
}
