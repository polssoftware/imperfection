#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace
{
using namespace juce;
constexpr int effectCount = 8;
enum Effect { age, warmth, wobble, noise, crush, damage, space, tone };
constexpr const char* names[] = { "Age", "Warmth", "Wobble", "Noise", "Crush", "Damage", "Space", "Tone" };
constexpr const char* ids[] = { "age", "warmth", "wobble", "noise", "crush", "damage", "space", "tone" };
constexpr const char* toggles[] = { "ageOn", "warmthOn", "wobbleOn", "noiseOn", "crushOn", "damageOn", "spaceOn", "toneOn" };
constexpr const char* descriptions[] = {
    "Narrow the bandwidth and wear down the recording.", "Add harmonics and soften transients.",
    "Blend slow pitch drift with faster mechanical flutter.", "Add background texture from the selected medium.",
    "Reduce bit depth and sample rate.", "Add intermittent dropouts, roughness and stereo wear.",
    "Blend a dark room, modulated reflections and tape echo.", "Darken to the left or brighten to the right."
};

struct Medium
{
    const char* name;
    float low, high, drive, asymmetry, wow, flutter, hiss, crackle, hum, bits, rate, wear, room;
};
constexpr Medium media[] = {
    {"Classic Analog", 95, 3100, 1.00f, .04f, .65f, .25f, .45f, .18f, .20f, 6, 7000, .62f, .55f},
    {"Reel-to-Reel", 55, 5200, 1.15f, .03f, .42f, .18f, .38f, .03f, .16f, 8, 10000, .35f, .65f},
    {"Cassette", 115, 2900, 1.25f, .06f, .85f, .45f, .78f, .12f, .22f, 7, 6800, .76f, .56f},
    {"Worn Cassette", 150, 2250, 1.45f, .09f, 1.10f, .75f, .90f, .27f, .23f, 6, 5100, 1.05f, .60f},
    {"VHS", 125, 2550, .82f, .09f, 1.16f, .46f, .83f, .18f, .43f, 7, 8000, .95f, .85f},
    {"Vinyl", 85, 3750, .96f, .05f, .43f, .10f, .29f, .83f, .32f, 8, 9300, .57f, .44f},
    {"Damaged Vinyl", 135, 2350, 1.22f, .10f, .62f, .25f, .41f, 1.35f, .42f, 6, 6900, 1.15f, .52f},
    {"CRT", 310, 3550, 1.33f, .12f, .30f, .62f, .48f, .37f, .78f, 6, 10000, .72f, .25f},
    {"AM Radio", 395, 1630, 1.57f, .13f, .28f, .33f, .68f, .63f, .60f, 6, 4800, .88f, .24f},
    {"FM Radio", 175, 5100, 1.52f, .06f, .16f, .27f, .50f, .20f, .37f, 8, 12800, .39f, .32f},
    {"Old Sampler", 185, 3450, 1.08f, .05f, .30f, .26f, .32f, .14f, .10f, 5, 5700, .58f, .41f},
    {"8-Bit", 235, 3000, .74f, .04f, .20f, .33f, .33f, .26f, .08f, 3, 3800, .64f, .35f},
    {"12-Bit", 130, 4100, .94f, .05f, .23f, .24f, .22f, .13f, .09f, 5, 8300, .50f, .45f},
    {"16-Bit", 85, 5700, .73f, .02f, .12f, .12f, .14f, .08f, .06f, 8, 14500, .30f, .50f},
    {"Microcassette", 435, 1950, 1.64f, .12f, .97f, .88f, .91f, .30f, .44f, 5, 4800, 1.15f, .33f},
    {"Vintage Studio", 65, 5700, 1.32f, .07f, .22f, .12f, .22f, .03f, .11f, 9, 13700, .30f, .80f},
    {"Broken Tape", 245, 1530, 1.61f, .12f, 1.23f, 1.10f, .84f, .48f, .37f, 4, 3550, 1.45f, .78f},
    {"Clean", 65, 6400, .65f, .01f, .28f, .14f, .21f, .08f, .07f, 9, 15000, .30f, .50f}
};
constexpr int mediumCount = int(std::size(media));
constexpr const char* noiseStyles[] = { "Medium", "White Noise", "Pink Noise", "Tape Hiss", "Vinyl Crackle",
                                       "Mechanical Noise", "Bird Noise", "Rain", "Electrical Hum" };
constexpr std::array<float Medium::*, 13> profileFields {
    &Medium::low, &Medium::high, &Medium::drive, &Medium::asymmetry,
    &Medium::wow, &Medium::flutter, &Medium::hiss, &Medium::crackle,
    &Medium::hum, &Medium::bits, &Medium::rate, &Medium::wear, &Medium::room
};

struct Preset
{
    const char* name;
    const char* description;
    int medium;
    std::array<float, effectCount> values;
    float mix = 100;
};
constexpr const char* groups[] = { "Essentials", "Lo-Fi & Nostalgia", "Tape & Cassette", "Vinyl",
                                  "Digital & Retro", "Hip-Hop & Underground", "Experimental" };
constexpr int groupStarts[] = {0, 8, 18, 28, 36, 45, 57, 66};
constexpr Preset presets[] = {
    {"Init", "Transparent starting point.", 0, {}},
    {"Analog Warmth", "Rounded transients and soft tape harmonics.", 0, {7,28,0,0,0,0,0,-4}},
    {"Subtle Imperfection", "A faint haze and a little playback drift.", 0, {14,15,12,5,0,4,8,-5}},
    {"Gentle Aging", "Softened top end with lightly worn edges.", 1, {24,9,7,3,0,0,0,-8}},
    {"Soft Tape", "Mild tape compression with a hint of hiss.", 1, {12,34,8,8,0,0,0,-7}},
    {"Vintage Polish", "Studio harmonics, a little air and a short room.", 15, {10,33,0,0,0,0,13,12}},
    {"Natural Texture", "Barely moving stereo texture and quiet analog dust.", 0, {15,12,16,12,0,0,10,0}},
    {"Analog Glue", "Warm, controlled saturation for a drum or mix bus.", 15, {9,52,0,0,0,0,0,-2}, 64},
    {"Childhood Memories", "Warm cassette color with deep, soft reflections.", 2, {34,29,36,15,0,12,43,-14}},
    {"Rainy Afternoon", "Dark, soft vinyl with a washed-out room.", 5, {41,16,14,19,0,5,49,-36}},
    {"Faded Photograph", "Thin faded tape and a distant reflection.", 3, {52,17,28,14,0,22,27,12}},
    {"Bedroom Memories", "Cassette drift and a small, muted room.", 2, {25,24,33,17,0,10,29,-11}},
    {"Sunday Morning", "Bright reel warmth with a gentle room bloom.", 1, {18,26,7,5,0,0,23,13}},
    {"Forgotten Summer", "Sluggish VHS movement and soft stereo echoes.", 4, {36,22,49,17,0,26,45,-19}},
    {"Warm Blanket", "Thick, dark saturation with very little movement.", 15, {30,57,4,0,0,0,16,-38}},
    {"Old Love Letter", "Worn record crackle with a gentle room tail.", 5, {40,19,17,33,0,12,35,-20}},
    {"Distant Memories", "A heavily softened recording with a wide dark tail.", 4, {55,15,25,11,0,11,68,-32}},
    {"Nostalgia", "Cassette warmth, drift and faint digital grain.", 2, {31,32,38,13,17,14,38,-13}},
    {"Fresh Cassette", "Clean cassette color with audible hiss.", 2, {17,26,15,22,0,2,0,-9}},
    {"Worn Cassette", "Flutter, high-end loss and occasional crinkles.", 3, {47,39,48,25,0,42,12,-12}},
    {"Dusty Tape", "A dark worn tape bed with pronounced hiss.", 3, {50,28,22,39,0,31,15,-18}},
    {"Cassette Mixtape", "Punchy cassette saturation and light flutter.", 2, {27,52,26,19,0,17,12,-10}},
    {"Warped Tape", "Deep, irregular pitch swings.", 3, {33,25,82,12,0,28,24,-20}},
    {"Cheap Tape Recorder", "Narrow, mid-forward recorder with crinkly peaks.", 14, {54,59,39,23,12,34,4,8}},
    {"Melting Tape", "Slow bends, faster flutter and uneven level.", 16, {57,46,87,21,0,63,31,-22}},
    {"Forgotten Mixtape", "Faded VHS with hiss and extended room reflections.", 4, {41,36,43,28,0,34,53,-25}},
    {"VHS Memories", "Soft video tape texture with stereo movement.", 4, {35,28,56,22,0,21,47,-18}},
    {"Broken Walkman", "Shaky microcassette with strong irregular dropouts.", 14, {69,51,76,36,10,72,12,-11}},
    {"Clean Vinyl", "Gentle band shaping and a little dust.", 5, {15,18,5,12,0,0,0,-3}},
    {"Dusty Record", "Persistent record dust and a lightly worn top end.", 5, {31,26,13,49,0,13,8,-15}},
    {"Record Store", "Warm vinyl, clear mids and a short room.", 5, {24,41,12,27,0,9,26,2}},
    {"Old Jazz Record", "Rounded transients and dark crackling playback.", 5, {44,35,10,36,0,11,19,-27}},
    {"Scratched Record", "Rough stylus noise and quick dropouts.", 6, {45,27,29,63,0,52,0,-15}},
    {"Attic Record", "Narrow and dusty with a roomy wash.", 6, {61,25,25,42,0,39,49,-17}},
    {"Vinyl Atmosphere", "Wide dark ambience under a dusty record.", 5, {31,22,15,45,0,10,73,-21}},
    {"Damaged Pressing", "Strong crackle and abrupt worn patches.", 6, {66,46,32,71,0,71,11,-18}},
    {"CRT Glow", "Bright TV mids, circuit hum and light aliasing.", 7, {38,27,10,27,23,8,9,19}},
    {"Old Video Game", "Chunky 8-bit quantization and sample holds.", 11, {19,16,0,0,87,0,13,4}},
    {"Vintage Sampler", "Rounded lows with a gritty sampler top.", 10, {29,25,0,7,51,0,0,-10}},
    {"Digital Dust", "Airy conversion grain over a soft noise bed.", 12, {13,10,6,15,42,2,15,16}},
    {"Early Internet", "Band-limited audio with brittle sample holds.", 10, {53,18,10,6,66,15,4,5}},
    {"Low Resolution", "Hard sample-rate reduction with softened edges.", 11, {41,29,0,0,77,0,0,-20}},
    {"Broken Television", "TV hum, unsteady level and splintered digital texture.", 7, {51,49,31,53,58,58,13,10}},
    {"Retro Computer", "Bright 12-bit aliasing and small dark echoes.", 12, {21,18,0,13,61,5,31,21}},
    {"Corrupted Audio", "Coarse bit reduction with intermittent disruption.", 11, {35,32,32,17,97,63,8,15}},
    {"Dusty Boom Bap", "Record crackle and thick, warm sample color.", 5, {33,45,11,37,15,8,0,-15}},
    {"Memphis Tape", "Narrow bass and rough, dark cassette drive.", 14, {51,62,33,23,13,25,15,-15}},
    {"Cloud Rap", "Soft VHS roll-off with a dark spacious tail.", 4, {38,25,31,12,0,16,67,-20}},
    {"Underground Mixtape", "Saturated cassette with a little digital grit.", 3, {38,55,37,19,24,32,13,-12}},
    {"Pluggnb Dreams", "Dreamy pitch drift and soft, wide ambience.", 1, {18,19,40,5,0,0,57,-8}},
    {"Dreamy Trap", "Soft room and subtle tape drift for melodies.", 2, {25,24,29,6,0,0,42,-11}},
    {"Vintage Soul Sample", "Warm record saturation with modest dust.", 5, {32,44,13,23,0,9,22,-11}},
    {"Worn Piano", "Uneven cassette transport and dark room reflections.", 3, {39,21,49,13,0,23,45,-24}},
    {"Washed Guitar", "Wide, dark reflections on gentle reel-to-reel wobble.", 1, {23,26,46,6,0,0,77,-17}},
    {"Distorted Sample", "Compressed sampler grit with a softened top end.", 10, {33,87,8,8,43,20,9,-26}, 88},
    {"Dark Ambient Sample", "Distant VHS texture with long shadowy ambience.", 4, {55,25,43,16,20,18,88,-43}},
    {"Old School Drums", "Punchy 12-bit grain with a little tape warmth.", 12, {18,47,0,0,36,0,0,-7}, 77},
    {"Beautifully Broken", "Unsteady but soft tape inside a dark room.", 16, {53,43,69,18,0,55,69,-23}},
    {"Falling Apart", "Deep transport swings and regular worn patches.", 16, {62,56,82,25,19,74,44,-17}},
    {"Lost Transmission", "Weak AM radio with hum, static and level changes.", 8, {78,47,17,52,16,58,28,8}},
    {"Dying Cassette", "Hard cassette flutter and long tape damage.", 3, {71,56,83,35,11,84,23,-32}},
    {"Unstable Reality", "Digital grain under wide, unstable cassette ambience.", 4, {45,34,95,18,56,52,74,-9}},
    {"Beyond Repair", "Extreme worn tape mixed with hard digital degradation.", 16, {84,75,93,27,65,92,25,-27}},
    {"Ghost Recording", "A faint radio signal with dark echo and diffusion.", 8, {71,26,33,36,8,28,91,-29}},
    {"Destroyed Memories", "Damaged vinyl crackle with crushed, unstable playback.", 6, {69,58,59,65,57,75,58,-18}},
    {"End of the Tape", "Deep pitch drift, heavy dropouts and a dissolving tail.", 16, {73,58,97,26,14,87,86,-33}}
};
static_assert(std::size(presets) == groupStarts[7]);

AudioProcessorValueTreeState::ParameterLayout makeParameters()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < effectCount; ++i)
    {
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{ids[i], 1}, names[i],
                   NormalisableRange<float>{i == tone ? -100.0f : 0.0f, 100.f, .1f}, 0.f,
                   AudioParameterFloatAttributes().withLabel("%")));
        layout.add(std::make_unique<AudioParameterBool>(ParameterID{toggles[i], 1}, String(names[i]) + " Enabled", true));
    }
    for (auto id : {"in", "out", "mix"})
    {
        const String key(id);
        const bool mix = key == "mix";
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 1}, key == "in" ? "In" : key == "out" ? "Out" : "Mix",
                   mix ? NormalisableRange<float>{0, 100, .1f} : NormalisableRange<float>{-24, 24, .1f},
                   mix ? 100.f : 0.f, AudioParameterFloatAttributes().withLabel(mix ? "%" : "dB")));
    }
    StringArray mediumNames;
    for (const auto& m : media)
        mediumNames.add(m.name);
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID{"medium", 1}, "Medium", mediumNames, 0));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass", false));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"mono", 1}, "Mono", false));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"gain", 1}, "Auto Gain", false));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"follow", 1}, "Noise Follows Input", true));
    for (const auto* id : {"hp", "lp"})
    {
        NormalisableRange<float> range(20.f, 20000.f, 1.f);
        range.setSkewForCentre(630.f);
        const bool highPass = StringRef(id) == StringRef("hp");
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 2}, highPass ? "High Pass" : "Low Pass",
                   range, highPass ? 20.f : 20000.f, AudioParameterFloatAttributes().withLabel("Hz")));
    }
    StringArray styles;
    for (auto* name : noiseStyles) styles.add(name);
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID{"noiseStyle", 2}, "Noise Style", styles, 0));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID{"clipAmount", 3}, "Clip",
               NormalisableRange<float>{-100.f, 100.f, .1f}, 0.f, AudioParameterFloatAttributes().withLabel("%")));
    return layout;
}

struct Delay
{
    void prepare(int size) { data.assign(size, 0.f); head = 0; }
    void push(float x)
    {
        data[head] = x;
        if (++head == int(data.size())) head = 0;
    }
    float read(float samples) const
    {
        const int whole = int(samples);
        const float t = samples - float(whole);
        int index = head - 1 - whole;
        if (index < 0) index += int(data.size());
        const int older = index == 0 ? int(data.size()) - 1 : index - 1;
        return data[index] + t * (data[older] - data[index]);
    }
    std::vector<float> data;
    int head = 0;
};

struct Channel
{
    Delay dry, tape, echo;
    float ageLow = 0, ageHigh = 0, ageSecond = 0, even = 0;
    float previous = 0, previousHalf = 0, dc = 0;
    float held = 0, holdClock = 1, crushLow = 0;
    float drop = 0, damageLow = 0, dropTarget = 0;
    int remainingDrop = 0;
    float toneLow = 0, echoLow = 0, hissLow = 0, pop = 0;
    float highPassMemory = 0, lowPassMemory = 0;
    float pinkFast = 0, pinkSlow = 0, rain = 0, grit = 0, birdPhase = 0;
    int birdRemaining = 0, birdLength = 1, birdWait = 0;
    Random random;
};

struct Processor final : AudioProcessor
{
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                                .withOutput("Output", AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "Imperfection", makeParameters())
    {
        for (int i = 0; i < effectCount; ++i)
        {
            amounts[i] = state.getRawParameterValue(ids[i]);
            enables[i] = state.getRawParameterValue(toggles[i]);
        }
        for (size_t i = 0; i < globalIds.size(); ++i)
            globals[i] = state.getRawParameterValue(globalIds[i]);
        PropertiesFile::Options options;
        options.applicationName = "Imperfection";
        options.filenameSuffix = ".settings";
        options.folderName = "polS Software/Imperfection";
        preferences.setStorageParameters(options);
    }

    enum Global { input, output, mix, medium, bypass, mono, autoGain, follow, hp, lp, noiseStyle, clip, globalCount };
    static constexpr std::array<const char*, globalCount> globalIds {
        "in", "out", "mix", "medium", "bypass", "mono", "gain", "follow", "hp", "lp", "noiseStyle", "clipAmount"
    };
    AudioProcessorValueTreeState state;
    ApplicationProperties preferences;
    std::array<std::atomic<float>, 2> peak {0.f, 0.f};

    const String getName() const override { return "Imperfection"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 7.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        const auto out = layout.getMainOutputChannelSet();
        return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo()) && out == layout.getMainInputChannelSet();
    }
    void getStateInformation(MemoryBlock& data) override { copyXmlToBinary(*state.copyState().createXml(), data); }
    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName(state.state.getType()))
            restore(ValueTree::fromXml(*xml));
    }
    void restore(ValueTree tree)
    {
        // Version 1.0 states have no filter, clip, or noise-style parameters.
        for (auto* id : {"hp", "lp", "clipAmount", "noiseStyle"})
        {
            if (tree.getChildWithProperty("id", id).isValid()) continue;
            auto* param = state.getParameter(id);
            ValueTree entry("PARAM");
            entry.setProperty("id", id, nullptr);
            float value = param->convertFrom0to1(param->getDefaultValue());
            if (StringRef(id) == StringRef("clipAmount"))
            {
                const int oldMode = int(tree.getChildWithProperty("id", "clip").getProperty("value", 0));
                value = oldMode == 1 ? -100.f : oldMode == 2 ? 100.f : 0.f;
            }
            entry.setProperty("value", value, nullptr);
            tree.appendChild(entry, nullptr);
        }
        state.replaceState(tree);
    }
    void set(const char* id, float value)
    {
        if (auto* param = state.getParameter(id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1(value));
            param->endChangeGesture();
        }
    }
    void apply(const Preset& preset)
    {
        state.state.setProperty("presetName", preset.name, nullptr);
        for (int i = 0; i < effectCount; ++i)
        {
            set(ids[i], preset.values[i]);
            set(toggles[i], 1.f);
        }
        set("medium", float(preset.medium));
        set("in", 0);
        set("out", 0);
        set("mix", preset.mix);
        set("mono", 0);
        set("gain", 0);
        set("follow", 1);
        set("hp", 20);
        set("lp", 20000);
        set("noiseStyle", 0);
        set("clipAmount", 0);
    }

    void prepareToPlay(double sampleRate, int) override
    {
        rate = float(sampleRate);
        const int centre = int(std::ceil(rate * .006f));
        setLatencySamples(centre + 1);
        for (auto& c : channels)
        {
            c = Channel{};
            c.dry.prepare(centre + 4);
            c.tape.prepare(int(rate * .014f) + 8);
            c.echo.prepare(int(rate * .27f) + 8);
        }
        for (int i = 0; i < effectCount; ++i)
        {
            smoothed[i].reset(rate, i == crush ? .07 : .035);
            smoothed[i].setCurrentAndTargetValue(effectTarget(i));
        }
        for (int i = 0; i < globalCount; ++i)
        {
            globalSmooth[i].reset(rate, .035);
            globalSmooth[i].setCurrentAndTargetValue(globals[i]->load());
        }
        reverb.setSampleRate(sampleRate);
        reverb.reset();
        Reverb::Parameters p;
        p.roomSize = .68f;
        p.damping = .78f;
        p.width = .9f;
        p.wetLevel = .28f;
        p.dryLevel = 0;
        reverb.setParameters(p);
        profile = media[jlimit(0, mediumCount - 1, int(globals[medium]->load()))];
        mediumSpeed = coefficient(6.f);
        closeEnvelope = coefficient(3.5f);
        openEnvelope = coefficient(55.f);
        eventSmooth = coefficient(38.f);
        lowDC = coefficient(10.f);
        low350 = coefficient(350.f);
        low1300 = coefficient(1300.f);
        toneSpeed = coefficient(1050.f);
        low3800 = coefficient(3800.f);
        low5300 = coefficient(5300.f);
        low7200 = coefficient(7200.f);
        powerSpeed = coefficient(2.5f);
        gainSpeed = coefficient(1.1f);
        pinkFastSpeed = coefficient(280.f);
        pinkSlowSpeed = coefficient(40.f);
        for (size_t i = 0; i < noiseBlend.size(); ++i)
            noiseBlend[i] = int(i) == int(globals[noiseStyle]->load()) ? 1.f : 0.f;
        phase = 0;
        envelope = dryPower = wetPower = 0;
        gainCorrection = 1;
        drift = driftTarget = 0;
        clock = driftClock = remainingSpace = 0;
        for (auto& meter : peak) meter.store(0, std::memory_order_relaxed);
    }
    void releaseResources() override {}

    void processBlock(AudioBuffer<float>& buffer, MidiBuffer&) override { process(buffer, false); }
    void processBlockBypassed(AudioBuffer<float>& buffer, MidiBuffer&) override { process(buffer, true); }

private:
    std::array<std::atomic<float>*, effectCount> amounts {}, enables {};
    std::array<std::atomic<float>*, globalCount> globals {};
    std::array<SmoothedValue<float>, effectCount> smoothed;
    std::array<SmoothedValue<float>, globalCount> globalSmooth;
    std::array<Channel, 2> channels;
    Medium profile = media[0];
    Reverb reverb;
    float rate = 48000, drift = 0, driftTarget = 0;
    double phase = 0;
    float envelope = 0, dryPower = 0, wetPower = 0, gainCorrection = 1;
    float mediumSpeed = 0, openEnvelope = 0, closeEnvelope = 0, eventSmooth = 0;
    float toneSpeed = 0, lowDC = 0, low350 = 0, low1300 = 0, low3800 = 0, low5300 = 0, low7200 = 0;
    float powerSpeed = 0, gainSpeed = 0;
    float pinkFastSpeed = 0, pinkSlowSpeed = 0;
    std::array<float, std::size(noiseStyles)> noiseBlend {};
    int clock = 0, driftClock = 0, remainingSpace = 0;

    float effectTarget(int i) const { return amounts[i]->load() * .01f * enables[i]->load(); }
    float coefficient(float hz) const { return 1.f - std::exp(-MathConstants<float>::twoPi * hz / rate); }
    static float filter(float inputSample, float& z, float a) { return z += a * (inputSample - z); }
    static float blend(float a, float b, float x) { return x == 1.f ? b : a + x * (b - a); }

    float aged(Channel& c, float x, float amount, float low, float high)
    {
        if (amount == 0) return x;
        const float band = filter(x - filter(x, c.ageLow, low), c.ageHigh, high);
        const float worn = filter(band, c.ageSecond, high);
        return blend(x, band * (1.f - .21f * amount) + worn * (.14f * amount), amount);
    }

    float saturated(Channel& c, float x, float amount)
    {
        const float half = (x + c.previous) * .5f;
        const float previous = c.previous;
        const float previousHalf = c.previousHalf;
        c.previous = x;
        c.previousHalf = half;
        if (amount == 0) { c.even = previous; c.dc = 0; return previous; }

        const float drive = 1 + profile.drive * amount * amount * 5.f;
        const float bias = profile.asymmetry * amount;
        const float memory = filter(previous, c.even, low350) * amount * .09f;
        const auto shape = [drive, bias, memory](float v)
        {
            // Smooth transfer curve evaluated at twice the host rate.
            const float u = (v + bias + memory) * drive;
            return u / std::sqrt(1.f + u * u);
        };
        // Centre the low-pass decimator on the previous full-rate sample.
        const float wet = (.25f * shape(previousHalf) + .5f * shape(previous) + .25f * shape(half))
                        * (.92f / std::sqrt(drive));
        return blend(previous, wet - filter(wet, c.dc, lowDC), std::sqrt(amount));
    }

    float crushed(Channel& c, float x, float amount, float holdStep, float levels)
    {
        if (amount == 0) { c.holdClock = 1; c.crushLow = x; return x; }
        const float softened = filter(x, c.crushLow, low7200);
        if (c.holdClock >= 1.f)
        {
            c.holdClock -= 1.f;
            c.held = std::round(blend(x, softened, amount * .32f) * levels) / levels;
        }
        c.holdClock += holdStep;
        return blend(x, c.held, std::sqrt(amount));
    }

    float damaged(Channel& c, float x, float amount)
    {
        if (amount == 0) { c.remainingDrop = 0; c.drop = 0; c.damageLow = x; return x; }
        if (c.remainingDrop > 0)
            --c.remainingDrop;
        else
        {
            c.dropTarget = 0;
            if (c.random.nextFloat() < (1.1f + 12.f * amount) * amount * profile.wear / rate)
            {
                c.dropTarget = .25f + .65f * c.random.nextFloat();
                c.remainingDrop = int(rate * (.008f + (.03f + .14f * amount) * c.random.nextFloat()));
            }
        }
        const float drop = filter(c.dropTarget, c.drop, eventSmooth) * amount;
        const float band = filter(x, c.damageLow, low1300);
        const float strained = blend(x, band, drop * .82f) * (1.f - .92f * drop);
        const float rough = strained / std::sqrt(1.f + 5.f * strained * strained);
        return blend(strained, rough, drop * .7f);
    }

    float toned(Channel& c, float x, float amount)
    {
        // Apply the same linear, complementary tilt to each channel.
        const float low = filter(x, c.toneLow, toneSpeed);
        return x + .45f * amount * (x - 2.f * low);
    }

    float noiseSample(Channel& c, float amount, float tracked, float humWave)
    {
        if (amount == 0) { c.pop = 0; c.hissLow = 0; return 0; }
        const float white = 2.f * c.random.nextFloat() - 1.f;
        const float smooth = filter(white, c.hissLow, low5300);
        const float hiss = (.7f * smooth + .25f * (white - smooth)) * .041f * profile.hiss;
        const float decay = 1.f - 1450.f / rate;
        if (c.random.nextFloat() < (3.f + 110.f * amount) * profile.crackle / rate)
            c.pop += white * profile.crackle * (.013f + .053f * c.random.nextFloat());
        c.pop *= decay;
        float texture = noiseBlend[0] * (hiss + c.pop + humWave * profile.hum * .014f);
        texture += noiseBlend[1] * white * .035f;
        if (noiseBlend[2] > .00001f)
        {
            const float fast = filter(white, c.pinkFast, pinkFastSpeed);
            const float slow = filter(white, c.pinkSlow, pinkSlowSpeed);
            texture += noiseBlend[2] * (.011f * white + .055f * smooth + .11f * fast + .17f * slow);
        }
        texture += noiseBlend[3] * (.043f * (white - smooth) + .022f * smooth);
        texture += noiseBlend[4] * (c.pop * (1.f / jmax(.12f, profile.crackle)) + .011f * smooth);
        if (noiseBlend[5] > .00001f)
        {
            if (c.random.nextFloat() < 19.f / rate) c.grit += .052f * white;
            c.grit *= 1.f - 620.f / rate;
            texture += noiseBlend[5] * (.010f * humWave + c.grit + .024f * smooth);
        }
        if (noiseBlend[6] > .00001f)
        {
            if (--c.birdWait <= 0 && c.birdRemaining <= 0)
            {
                c.birdLength = int(rate * (.10f + .10f * c.random.nextFloat()));
                c.birdRemaining = c.birdLength;
                c.birdWait = c.birdLength + int(rate * (.12f + .46f * c.random.nextFloat()));
            }
            if (c.birdRemaining > 0)
            {
                const float progress = 1.f - float(c.birdRemaining--) / float(c.birdLength);
                const float span = std::sin(MathConstants<float>::pi * progress);
                c.birdPhase += (1900.f + 1200.f * span + 420.f * progress) / rate;
                if (c.birdPhase >= 1.f) c.birdPhase -= 1.f;
                const float angle = MathConstants<float>::twoPi * c.birdPhase;
                texture += noiseBlend[6] * .034f * span * span * (std::sin(angle) + .18f * std::sin(2.f * angle));
            }
        }
        if (noiseBlend[7] > .00001f)
        {
            if (c.random.nextFloat() < 145.f / rate) c.rain += .026f * white;
            c.rain *= 1.f - 970.f / rate;
            texture += noiseBlend[7] * (.032f * smooth + c.rain);
        }
        texture += noiseBlend[8] * (.026f * humWave + .004f * smooth);
        return texture * amount * (.45f + .55f * amount) * tracked;
    }

    void process(AudioBuffer<float>& buffer, bool hostBypass)
    {
        const ScopedNoDenormals noDenormals;
        const int count = getTotalNumInputChannels();
        if (count < 1 || buffer.getNumSamples() == 0) return;
        const int latency = getLatencySamples();
        const int targetMedium = jlimit(0, mediumCount - 1, int(globals[medium]->load()));
        const auto& target = media[targetMedium];
        const int selectedNoise = int(globals[noiseStyle]->load());
        for (int e = 0; e < effectCount; ++e)
            smoothed[e].setTargetValue(effectTarget(e));
        for (int k = 0; k < globalCount; ++k)
            if (k != medium && k != noiseStyle)
                globalSmooth[k].setTargetValue(k == bypass && hostBypass ? 1.f : globals[k]->load());

        float inGain = 1, outGain = 1, ageLo = 0, ageHi = 0;
        float slow = 0, flutter = 0, humWave = 0, holdStep = 1, levels = 32768;
        std::array<float, 2> blockPeak {};
        float hpCoeff = 0, lpCoeff = 0;
        const auto data = buffer.getArrayOfWritePointers();
        int n = 0;
        while (n < buffer.getNumSamples())
        {
            std::array<float, effectCount> values;
            for (int e = 0; e < effectCount; ++e)
                values[e] = smoothed[e].getNextValue();

            for (auto field : profileFields)
                profile.*field = blend(profile.*field, target.*field, mediumSpeed);
            if (driftClock-- <= 0)
            {
                driftClock = int(rate * .17f);
                driftTarget = channels[0].random.nextFloat() * 2.f - 1.f;
            }
            drift = blend(drift, driftTarget, mediumSpeed * .06f);

            const float inDb = globalSmooth[input].getNextValue();
            const float outDb = globalSmooth[output].getNextValue();
            const float wetMix = globalSmooth[mix].getNextValue() * .01f;
            const float bypassMix = globalSmooth[bypass].getNextValue();
            const float monoMix = globalSmooth[mono].getNextValue();
            const float autoMix = globalSmooth[autoGain].getNextValue();
            const float followMix = globalSmooth[follow].getNextValue();
            const float hpHz = globalSmooth[hp].getNextValue();
            const float lpHz = globalSmooth[lp].getNextValue();
            const float hpAmount = jlimit(0.f, 1.f, (hpHz - 20.f) / 30.f);
            const float lpAmount = jlimit(0.f, 1.f, (20000.f - lpHz) / 500.f);
            const float clipValue = globalSmooth[clip].getNextValue() * .01f;
            if (n == 0 || clock == 0)
            {
                inGain = Decibels::decibelsToGain(inDb);
                outGain = Decibels::decibelsToGain(outDb);
                ageLo = coefficient(blend(14.f, profile.low, values[age]));
                ageHi = coefficient(blend(17500.f, profile.high, values[age]));
                const float reduction = values[crush] * values[crush];
                const float targetRate = rate * std::pow(profile.rate / rate, reduction);
                holdStep = jlimit(.01f, 1.f, targetRate / rate);
                levels = std::exp2(blend(16.f, profile.bits, reduction) - 1.f);
                hpCoeff = coefficient(jmin(hpHz, rate * .45f));
                lpCoeff = coefficient(jmin(lpHz, rate * .45f));
            }
            for (size_t i = 0; i < noiseBlend.size(); ++i)
                noiseBlend[i] = blend(noiseBlend[i], int(i) == selectedNoise ? 1.f : 0.f, mediumSpeed);

            // The phases use whole numbers of cycles over a ten-second wrap.
            const float angle = float(MathConstants<double>::twoPi * phase);
            slow = values[wobble] > 0 ? std::sin(7.f * angle) : 0.f;
            flutter = values[wobble] > 0 ? std::sin(79.f * angle + .3f * slow) : 0.f;
            humWave = values[noise] > 0 ? std::sin(600.f * angle) + .28f * std::sin(1200.f * angle) : 0.f;
            phase += .1 / rate;
            if (phase >= 1.f) phase -= 1.f;

            std::array<float, 2> dry {}, wet {}, room {};
            float inputPeak = 0, prePower = 0, postPower = 0;
            for (int ch = 0; ch < count; ++ch)
            {
                auto& c = channels[ch];
                const float raw = data[ch][n];
                c.dry.push(raw);
                dry[ch] = c.dry.read(float(latency));
                inputPeak = jmax(inputPeak, std::abs(raw));
                float x = aged(c, raw * inGain, values[age], ageLo, ageHi);
                c.tape.push(x);
                const float detune = values[wobble] > 0
                    ? (ch == 0 ? 1.f : -1.f) * .13f * std::sin(29.f * angle) : 0.f;
                const float offset = rate * values[wobble] * (.00235f * profile.wow * (.75f * slow + .25f * drift)
                                   + .00029f * profile.flutter * flutter + .00047f * detune);
                x = c.tape.read(float(latency - 1) + offset);
                x = saturated(c, x, values[warmth]);
                x = crushed(c, x, values[crush], holdStep, levels);
                x = damaged(c, x, values[damage]);
                wet[ch] = toned(c, x, values[tone]);
                room[ch] = wet[ch] * values[space];
                prePower += square(dry[ch] * inGain);
                postPower += square(wet[ch]);
            }

            if (values[space] > 0) remainingSpace = int(rate * 7.f);
            const bool spaceActive = remainingSpace > 0;
            if (spaceActive)
            {
                --remainingSpace;
                if (count == 2) reverb.processStereo(&room[0], &room[1], 1);
                else reverb.processMono(&room[0], 1);
            }
            envelope = blend(envelope, inputPeak, inputPeak > envelope ? openEnvelope : closeEnvelope);
            const float noiseGate = blend(1.f, jlimit(0.f, 1.f, envelope * 29.f), followMix);
            dryPower = blend(dryPower, prePower, powerSpeed);
            wetPower = blend(wetPower, postPower, powerSpeed);
            const float desiredGain = autoMix > 0 && dryPower > .00002f && wetPower > .00002f
                ? jlimit(.67f, 1.55f, std::sqrt(dryPower / wetPower)) : 1.f;
            gainCorrection = blend(gainCorrection, desiredGain, gainSpeed);

            for (int ch = 0; ch < count; ++ch)
            {
                auto& c = channels[ch];
                if (spaceActive)
                {
                    const float reflect = c.echo.read(rate * (.012f + .0013f * std::sin(4.f * angle + float(ch))));
                    const float echo = c.echo.read(rate * (.078f + .117f * profile.room + .016f * float(ch)));
                    const float softEcho = filter(echo, c.echoLow, low3800);
                    c.echo.push(wet[ch] * values[space] + softEcho * .25f * values[space]);
                    wet[ch] += (room[ch] * (.50f + profile.room * .48f)
                           + .11f * reflect + .25f * softEcho) * values[space];
                }
                wet[ch] += noiseSample(c, values[noise], noiseGate, humWave);
                wet[ch] -= hpAmount * filter(wet[ch], c.highPassMemory, hpCoeff);
                wet[ch] = blend(wet[ch], filter(wet[ch], c.lowPassMemory, lpCoeff), lpAmount);
                wet[ch] *= blend(1.f, gainCorrection, autoMix);
            }
            if (count == 2 && monoMix > 0)
            {
                const float centre = .5f * (wet[0] + wet[1]);
                for (auto& y : wet) y = blend(y, centre, monoMix);
            }
            for (int ch = 0; ch < count; ++ch)
            {
                const float dryWet = blend(dry[ch] * inGain, wet[ch], wetMix) * outGain;
                const float amplitude = std::abs(dryWet);
                const float excess = jmax(0.f, amplitude - .72f);
                const float softened = std::copysign(jmin(amplitude, .72f) + .28f * excess / (.28f + excess), dryWet);
                const float clipped = clipValue < 0.f ? blend(dryWet, softened, -clipValue)
                                    : blend(dryWet, jlimit(-1.f, 1.f, dryWet), clipValue);
                const float result = blend(clipped, dry[ch], bypassMix);
                data[ch][n] = result;
                blockPeak[ch] = jmax(blockPeak[ch], std::abs(result));
            }
            clock = (clock + 1) % 32;
            ++n;
        }
        if (count == 1) blockPeak[1] = blockPeak[0];
        const float decay = std::exp(-6.f * float(buffer.getNumSamples()) / rate);
        for (int ch = 0; ch < 2; ++ch)
            peak[ch].store(jmax(blockPeak[ch], peak[ch].load(std::memory_order_relaxed) * decay), std::memory_order_relaxed);
    }
};

struct Palette
{
    Colour background, panel, text, knob, accent, active, border;
};

Palette palette(bool dark)
{
    const auto c = [](uint32 rgb) { return Colour(0xff000000u | rgb); };
    if (dark)
        return {c(0x292720), c(0x343129), c(0xe8e0d2), c(0x534b3e), c(0xa6af91), c(0xd6a66c), c(0x665e4f)};
    return {c(0xe8e0d2), c(0xd6ccbc), c(0x403b35), c(0xb5a797), c(0x87947d), c(0xc99b61), c(0xa99b8a)};
}

struct Skin final : LookAndFeel_V4
{
    Palette colours = palette(false);

    void apply(bool dark)
    {
        colours = palette(dark);
        const auto& p = colours;
        setColour(TextButton::buttonColourId, p.panel);
        setColour(TextButton::buttonOnColourId, p.accent);
        setColour(TextButton::textColourOffId, p.text);
        setColour(TextButton::textColourOnId, dark ? p.background : p.text);
        setColour(ComboBox::backgroundColourId, p.panel);
        setColour(ComboBox::outlineColourId, p.border);
        setColour(ComboBox::textColourId, p.text);
        setColour(ComboBox::arrowColourId, p.text);
        setColour(PopupMenu::backgroundColourId, p.background);
        setColour(PopupMenu::textColourId, p.text);
        setColour(PopupMenu::highlightedBackgroundColourId, p.accent.withMultipliedAlpha(.3f));
        setColour(PopupMenu::highlightedTextColourId, p.text);
        setColour(AlertWindow::backgroundColourId, p.background);
        setColour(AlertWindow::textColourId, p.text);
        setColour(TooltipWindow::backgroundColourId, p.panel);
        setColour(TooltipWindow::outlineColourId, p.border);
        setColour(TooltipWindow::textColourId, p.text);
    }
    void drawButtonBackground(Graphics& g, Button& b, const Colour& colour, bool hot, bool down) override
    {
        const auto bounds = b.getLocalBounds().toFloat().reduced(.55f);
        g.setColour(down ? colour.contrasting(.14f) : hot ? colour.contrasting(.065f) : colour);
        g.fillRoundedRectangle(bounds, 5.f);
        g.setColour(colours.border.withAlpha(.82f));
        g.drawRoundedRectangle(bounds, 5.f, 1.f);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int width, int height, float pos, float start, float end, Slider& s) override
    {
        const auto p = colours;
        const float alpha = s.isEnabled() ? 1.f : .42f;
        const auto center = Point<float>(float(x) + float(width) * .5f, float(y) + float(height) * .5f);
        const float radius = jmin(width, height) * .40f;
        const float theta = start + (end - start) * pos;
        const float neutral = s.getMinimum() < 0 ? .5f * (start + end) : start;
        Path track, value;
        track.addCentredArc(center.x, center.y, radius + 2.f, radius + 2.f, 0, start, end, true);
        g.setColour(p.border.withAlpha(alpha * .7f));
        g.strokePath(track, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded));
        if (std::abs(theta - neutral) > .002f)
        {
            value.addCentredArc(center.x, center.y, radius + 2.f, radius + 2.f, 0,
                               jmin(theta, neutral), jmax(theta, neutral), true);
            g.setColour(p.accent.withAlpha(alpha));
            g.strokePath(value, PathStrokeType(2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        const auto disc = Rectangle<float>(radius * 1.58f, radius * 1.58f).withCentre(center);
        g.setColour(p.text.withAlpha(.14f * alpha));
        g.fillEllipse(disc.translated(0, 2));
        g.setColour(p.knob.withAlpha(alpha));
        g.fillEllipse(disc);
        g.setColour(p.text.withAlpha(.30f * alpha));
        g.drawEllipse(disc, 1.f);
        g.setColour(p.text.withAlpha(.94f * alpha));
        const Point<float> direction(std::sin(theta), -std::cos(theta));
        g.drawLine({center + direction * (radius * .41f), center + direction * (radius * .67f)}, 2.3f);
    }
};

struct Symbol final : TextButton
{
    enum Shape { previous, next, dice, sun, power, lamp };
    explicit Symbol(Shape icon = lamp) : shape(icon) {}
    Shape shape;
    const Palette* colours = nullptr;
    void paintButton(Graphics& g, bool hot, bool down) override
    {
        const auto p = *colours;
        const auto centre = getLocalBounds().toFloat().getCentre();
        const float x = centre.x, y = centre.y;
        const auto ink = p.text.withAlpha(getToggleState() && shape != lamp && shape != power ? .96f : .85f);
        if (shape == lamp)
        {
            g.setColour(p.border);
            g.fillEllipse(x - 5, y - 5, 10, 10);
            g.setColour(getToggleState() ? p.active : p.panel);
            g.fillEllipse(x - 3.6f, y - 3.6f, 7.2f, 7.2f);
            if (hot) { g.setColour(p.text.withAlpha(.35f)); g.drawEllipse(x - 6, y - 6, 12, 12, 1); }
            return;
        }
        getLookAndFeel().drawButtonBackground(g, *this, findColour(buttonColourId), hot, down);
        g.setColour(shape == power && getToggleState() ? p.active : ink);
        if (shape == previous || shape == next)
        {
            const float d = shape == next ? 1.f : -1.f;
            Path arrow;
            arrow.startNewSubPath(x - d * 2.5f, y - 4);
            arrow.lineTo(x + d * 2.f, y);
            arrow.lineTo(x - d * 2.5f, y + 4);
            g.strokePath(arrow, PathStrokeType(1.5f));
        }
        if (shape == dice)
        {
            g.drawRoundedRectangle(x - 6, y - 6, 12, 12, 2, 1.2f);
            for (float k : {-3.f, 0.f, 3.f}) g.fillEllipse(x + k - .9f, y + k - .9f, 1.8f, 1.8f);
        }
        if (shape == sun)
        {
            g.drawEllipse(x - 3, y - 3, 6, 6, 1.3f);
            for (int k = 0; k < 8; ++k)
            {
                const float a = MathConstants<float>::twoPi * float(k) / 8.f;
                const Point<float> v(std::cos(a), std::sin(a));
                g.drawLine({centre + v * 5, centre + v * 7}, 1.15f);
            }
        }
        if (shape == power)
        {
            Path ring;
            ring.addCentredArc(x, y, 5.3f, 5.3f, 0, .65f, MathConstants<float>::twoPi - .65f, true);
            g.strokePath(ring, PathStrokeType(1.45f, PathStrokeType::curved, PathStrokeType::rounded));
            g.drawLine(x, y - 7, x, y - 1, 1.45f);
        }
    }
};

struct Knob final : Slider
{
    std::function<void()> contextMenu;
    void mouseDown(const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (contextMenu) contextMenu(); return; }
        Slider::mouseDown(e);
    }
    void mouseDrag(const MouseEvent& e) override { if (!e.mods.isPopupMenu()) Slider::mouseDrag(e); }
    void mouseUp(const MouseEvent& e) override { if (!e.mods.isPopupMenu()) Slider::mouseUp(e); }
    void mouseDoubleClick(const MouseEvent& e) override { if (!e.mods.isPopupMenu()) Slider::mouseDoubleClick(e); }
};

struct PresetRow final : PopupMenu::CustomComponent
{
    PresetRow(const Preset& entry, Palette colours, bool selected)
        : PopupMenu::CustomComponent(true), preset(entry), p(colours), checked(selected) {}

    void getIdealSize(int& width, int& height) override { width = 375; height = 36; }
    void paint(Graphics& g) override
    {
        const bool hovered = isItemHighlighted();
        if (hovered)
        {
            g.setColour(p.accent.withAlpha(.28f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1), 4);
        }
        g.setColour(p.text);
        g.setFont(14.f);
        g.drawFittedText(preset.name, 23, hovered ? 0 : 6, getWidth() - 31, 23, Justification::centredLeft, 1);
        if (checked)
        {
            g.setColour(p.active);
            g.fillEllipse(8.f, 15.f, 6.f, 6.f);
        }
        if (hovered)
        {
            g.setColour(p.text.withAlpha(.84f));
            g.setFont(11.f);
            g.drawFittedText(preset.description, 23, 19, getWidth() - 30, 15, Justification::centredLeft, 1);
        }
    }
    const Preset& preset;
    Palette p;
    bool checked;
};

struct NoiseLabel final : TextButton
{
    void paintButton(Graphics& g, bool hovered, bool pressed) override
    {
        const auto bounds = getLocalBounds();
        const auto ink = findColour(textColourOffId);
        g.setColour(ink.withAlpha(pressed ? .67f : 1.f));
        g.setFont(Font(FontOptions(jlimit(11.f, 21.f, bounds.getHeight() * .65f), Font::bold)));
        g.drawText("Noise", bounds, Justification::centred);
        const float x = bounds.getCentreX() + bounds.getWidth() * .33f;
        const float y = float(bounds.getCentreY());
        Path arrow;
        arrow.startNewSubPath(x - 2.f, y - 1.f);
        arrow.lineTo(x, y + 1.5f);
        arrow.lineTo(x + 2.f, y - 1.f);
        g.strokePath(arrow, PathStrokeType(1.f));
        if (hovered) g.drawLine(x - 6.f, y + 5.f, x + 6.f, y + 5.f, .6f);
    }
};

struct Editor final : AudioProcessorEditor, private Timer
{
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), plugin(owner), tooltips(this, 475)
    {
        if (auto* prefs = plugin.preferences.getUserSettings()) dark = prefs->getBoolValue("midnight");
        setLookAndFeel(&skin);
        const auto setupSymbol = [this](Symbol& b, const char* name)
        {
            b.colours = &skin.colours;
            b.setTitle(name);
            b.setTooltip(name);
            addAndMakeVisible(b);
        };
        setupSymbol(back, "Previous preset");
        setupSymbol(forward, "Next preset");
        setupSymbol(diceButton, "Randomize effect amounts");
        setupSymbol(theme, "Switch between Ivory and Midnight");
        setupSymbol(power, "Bypass all processing");
        addAndMakeVisible(presetButton);
        addAndMakeVisible(mediumBox);
        mediumBox.setTooltip("Medium changes the character of the effects without moving the knobs.");
        StringArray choices;
        for (const auto& m : media) choices.add(m.name);
        mediumBox.addItemList(choices, 1);
        mediumAttachment = std::make_unique<ComboAttachment>(plugin.state, "medium", mediumBox);

        presetButton.onClick = [this] { showPresets(); };
        back.onClick = [this] { cycle(-1); };
        forward.onClick = [this] { cycle(1); };
        diceButton.onClick = [this] { randomize(); };
        theme.onClick = [this]
        {
            dark = !dark;
            if (auto* prefs = plugin.preferences.getUserSettings())
            {
                prefs->setValue("midnight", dark);
                plugin.preferences.saveIfNeeded();
            }
            applyTheme();
        };
        power.setClickingTogglesState(true);
        powerAttachment = std::make_unique<ButtonAttachment>(plugin.state, "bypass", power);
        for (int i = 0; i < effectCount; ++i)
        {
            setupKnob(i, ids[i], descriptions[i], "%");
            setupSymbol(lamps[i], (String("Enable ") + names[i]).toRawUTF8());
            lamps[i].setClickingTogglesState(true);
            lamps[i].onStateChange = [this, i] { knobs[i].setAlpha(lamps[i].getToggleState() ? 1.f : .5f); };
            lampAttachments[i] = std::make_unique<ButtonAttachment>(plugin.state, toggles[i], lamps[i]);
        }
        setupKnob(8, "in", "Adjust the input level.", " dB");
        setupKnob(9, "out", "Adjust the output level.", " dB");
        setupKnob(10, "mix", "Blend processed and dry audio.", "%");
        setupKnob(11, "hp", "Cut low frequencies on the wet signal. Fully left is off.", " Hz");
        setupKnob(12, "lp", "Cut high frequencies on the wet signal. Fully right is off.", " Hz");
        setupKnob(13, "clipAmount", "Turn left for soft clipping or right for hard clipping. 0% is off.", "%");
        const auto setupButton = [this](TextButton& b, const char* title, const char* tip)
        {
            b.setButtonText(title);
            b.setTooltip(tip);
            b.setClickingTogglesState(true);
            addAndMakeVisible(b);
        };
        setupButton(monoButton, "Mono", "Collapse the processed stereo signal to mono.");
        setupButton(gainButton, "Auto Gain", "Match the processed signal to the input level.");
        monoAttachment = std::make_unique<ButtonAttachment>(plugin.state, "mono", monoButton);
        gainAttachment = std::make_unique<ButtonAttachment>(plugin.state, "gain", gainButton);
        noiseLabel.setTitle("Noise Style");
        noiseLabel.setTooltip("Click to choose the noise style. Use the knob to set the level.");
        noiseLabel.onClick = [this] { showNoiseStyles(); };
        addAndMakeVisible(noiseLabel);
        Random grainRandom(524);
        for (auto& point : grain) point = {grainRandom.nextFloat(), grainRandom.nextFloat()};
        applyTheme();
        refreshPreset();
        setResizable(true, true);
        setResizeLimits(710, 275, 1620, 630);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio(900.0 / 346.0);
        setSize(900, 346);
        startTimerHz(30);
    }

    ~Editor() override
    {
        stopTimer();
        PopupMenu::dismissAllActiveMenus();
        setLookAndFeel(nullptr);
    }

    void resized() override
    {
        back.setBounds(box(250, 26, 30, 31));
        presetButton.setBounds(box(285, 26, 196, 31));
        forward.setBounds(box(486, 26, 30, 31));
        mediumBox.setBounds(box(545, 26, 169, 31));
        diceButton.setBounds(box(727, 26, 34, 31));
        theme.setBounds(box(775, 26, 34, 31));
        power.setBounds(box(823, 26, 48, 31));
        for (int i = 0; i < effectCount; ++i)
        {
            const int x = 23 + i * 107;
            lamps[i].setBounds(box(x + 39, 94, 24, 21));
            knobs[i].setBounds(box(x + 13, 114, 76, 80));
        }
        noiseLabel.setBounds(box(23 + noise * 107 + 12, 191, 78, 23));
        monoButton.setBounds(box(23, 265, 79, 28));
        gainButton.setBounds(box(23, 301, 79, 28));
        knobs[13].setBounds(box(127, 264, 51, 47));
        knobs[11].setBounds(box(381, 264, 51, 47));
        knobs[12].setBounds(box(468, 264, 51, 47));
        knobs[8].setBounds(box(586, 264, 51, 47));
        knobs[9].setBounds(box(673, 264, 51, 47));
        knobs[10].setBounds(box(814, 264, 51, 47));
    }

    void paint(Graphics& g) override
    {
        g.addTransform(AffineTransform::scale(float(getWidth()) / 900.f, float(getHeight()) / 346.f));
        const auto p = skin.colours;
        g.fillAll(p.background);
        g.setColour(p.text.withAlpha(.075f));
        for (auto dot : grain) g.fillRect(dot.x * 900.f, dot.y * 346.f, 1.1f, 1.1f);
        g.setColour(p.border);
        g.drawRoundedRectangle(7, 7, 886, 332, 10, 1);
        drawTitle(g);
        g.setColour(p.text.withAlpha(.76f));
        g.setFont(11.f);
        g.drawText("Medium", 545, 9, 169, 16, Justification::centredLeft);
        g.setColour(p.border);
        g.drawHorizontalLine(80, 20, 880);
        g.drawHorizontalLine(251, 20, 880);
        for (int i = 0; i < effectCount; ++i)
        {
            const int x = 23 + i * 107;
            if (i > 0)
            {
                g.setColour(p.border.withAlpha(.44f));
                g.drawVerticalLine(x - 4, 103, 230);
            }
            drawValue(g, i, i == noise ? "" : names[i], x, 195, 102);
        }
        drawValue(g, 8, "In", 575, 307, 73);
        drawValue(g, 9, "Out", 663, 307, 72);
        drawValue(g, 10, "Mix", 804, 307, 71);
        drawValue(g, 11, "HP", 372, 307, 69);
        drawValue(g, 12, "LP", 459, 307, 69);
        drawValue(g, 13, "Clip", 118, 307, 69);
        drawMeter(g);
    }

private:
    using KnobAttachment = AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = AudioProcessorValueTreeState::ComboBoxAttachment;
    Processor& plugin;
    Skin skin;
    TooltipWindow tooltips;
    Symbol back {Symbol::previous}, forward {Symbol::next}, diceButton {Symbol::dice};
    Symbol theme {Symbol::sun}, power {Symbol::power};
    std::array<Symbol, effectCount> lamps;
    std::array<Knob, 14> knobs;
    TextButton presetButton, monoButton, gainButton;
    ComboBox mediumBox;
    NoiseLabel noiseLabel;
    std::array<std::unique_ptr<KnobAttachment>, 14> knobAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, effectCount> lampAttachments;
    std::unique_ptr<ButtonAttachment> powerAttachment, monoAttachment, gainAttachment;
    std::unique_ptr<ComboAttachment> mediumAttachment;
    std::array<Point<float>, 1600> grain;
    Array<File> custom;
    bool dark = false;
    std::array<float, 2> meterDb {-72.f, -72.f};

    Rectangle<int> box(int x, int y, int w, int h) const
    {
        return Rectangle<float>(float(x), float(y), float(w), float(h))
            .transformedBy(AffineTransform::scale(float(getWidth()) / 900.f, float(getHeight()) / 346.f)).toNearestInt();
    }
    void applyTheme() { skin.apply(dark); sendLookAndFeelChange(); repaint(); }
    void setupKnob(int i, const char* id, const char* tip, const char* unit)
    {
        auto& knob = knobs[i];
        auto* param = plugin.state.getParameter(id);
        knob.setTitle(param->getName(64));
        knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        knob.setTooltip(tip);
        knob.setTextValueSuffix(unit);
        knob.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
        knob.setVelocityModeParameters(1.0, 1, 0.0, true, ModifierKeys::shiftModifier);
        knob.setRotaryParameters(MathConstants<float>::pi * 1.24f, MathConstants<float>::pi * 2.76f, true);
        knob.contextMenu = [this, i, id] { showKnobOptions(i, id); };
        knob.onValueChange = [this] { repaint(); };
        addAndMakeVisible(knob);
        knobAttachments[i] = std::make_unique<KnobAttachment>(plugin.state, id, knob);
    }

    void drawValue(Graphics& g, int i, const char* name, int x, int y, int w)
    {
        const auto p = skin.colours;
        const float alpha = i >= effectCount || lamps[i].getToggleState() ? 1.f : .48f;
        g.setColour(p.text.withAlpha(alpha));
        g.setFont(Font(FontOptions(i < effectCount ? 15.f : 12.f, Font::bold)));
        g.drawText(name, x, y, w, 15, Justification::centred);
        g.setColour(p.text.withAlpha(alpha * .80f));
        g.setFont(i < effectCount ? 12.f : 10.f);
        const bool db = i == 8 || i == 9;
        const double value = knobs[i].getValue();
        const String number = (value > 0 && (db || i == tone || i == 13) ? "+" : "") + String(value, db ? 1 : 0);
        const bool cutoff = i == 11 || i == 12;
        const bool off = (i == 11 && value <= 20) || (i == 12 && value >= 20000);
        const String display = off ? "Off" : cutoff ? (value >= 1000 ? String(value / 1000, 2) + " kHz" : number + " Hz")
                               : number + (db ? " dB" : "%");
        g.drawText(display, x, y + 16, w, 14, Justification::centred);
    }

    void drawTitle(Graphics& g)
    {
        const Rectangle<int> textBounds(22, 23, 220, 38);
        g.setFont(Font(FontOptions("Arial", 26.f, Font::bold)));
        g.setColour(skin.colours.accent.withAlpha(.65f));
        g.drawFittedText("Imperfection", textBounds.translated(1, 1), Justification::centredLeft, 1);
        g.setColour(skin.colours.text);
        g.drawFittedText("Imperfection", textBounds, Justification::centredLeft, 1);
        for (const auto strip : {Rectangle<int>(24, 38, 78, 1), Rectangle<int>(112, 47, 72, 1)})
        {
            Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(strip);
            g.fillAll(skin.colours.background);
            g.setColour(skin.colours.text.withAlpha(.68f));
            g.drawFittedText("Imperfection", textBounds.translated(2, 0), Justification::centredLeft, 1);
        }
    }
    void drawMeter(Graphics& g)
    {
        const auto p = skin.colours;
        g.setFont(9.f);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = 736.f + 13.f * float(ch);
            const float db = meterDb[ch];
            const float h = 39.f * jlimit(0.f, 1.f, (db + 54.f) / 54.f);
            g.setColour(p.panel);
            g.fillRoundedRectangle(x, 277, 8, 39, 2);
            g.setColour(db > -.5f ? p.active : p.accent);
            g.fillRoundedRectangle(x, 316.f - h, 8, h, 2);
            g.setColour(p.text.withAlpha(.85f));
            g.drawText(ch == 0 ? "L" : "R", int(x) - 2, 263, 12, 14, Justification::centred);
            g.drawText(db <= -69 ? "-inf" : String(db, 1), 763, 276 + 17 * ch, 43, 15, Justification::centredLeft);
        }
    }
    void timerCallback() override
    {
        refreshPreset();
        for (int ch = 0; ch < 2; ++ch)
            meterDb[ch] = Decibels::gainToDecibels(plugin.peak[ch].load(std::memory_order_relaxed), -72.f);
        repaint(box(732, 262, 73, 56));
    }

    void showNoiseStyles()
    {
        PopupMenu menu;
        menu.setLookAndFeel(&skin);
        const int selected = int(plugin.state.getRawParameterValue("noiseStyle")->load());
        for (int i = 0; i < int(std::size(noiseStyles)); ++i)
            menu.addItem(i + 1, noiseStyles[i], true, i == selected);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(noiseLabel), [self = SafePointer<Editor>(this)](int result)
        {
            if (self && result > 0) self->plugin.set("noiseStyle", float(result - 1));
        });
    }

    void showKnobOptions(int index, const char* id)
    {
        auto* param = plugin.state.getParameter(id);
        PopupMenu menu;
        menu.setLookAndFeel(&skin);
        SafePointer<Editor> self(this);
        menu.addItem("Reset parameter", [self, param, id]
        {
            if (self) self->plugin.set(id, param->convertFrom0to1(param->getDefaultValue()));
        });
        menu.addItem("Enter exact value...", [self, index, id] { if (self) self->enterValue(index, id); });
        if (index == noise)
            menu.addItem("Noise follows input", true, plugin.state.getRawParameterValue("follow")->load() > .5f,
                         [self] { if (self) self->plugin.set("follow", 1.f - self->plugin.state.getRawParameterValue("follow")->load()); });
        if (auto* host = getHostContext())
            if (auto context = host->getContextMenuForParameter(param))
                menu.addSubMenu("Host automation", context->getEquivalentPopupMenu());
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(knobs[index]));
    }

    void enterValue(int index, const char* id)
    {
        auto* dialog = new AlertWindow(knobs[index].getTitle(), "Enter a value within the knob's range.", MessageBoxIconType::NoIcon, this);
        dialog->setLookAndFeel(&skin);
        dialog->addTextEditor("value", String(knobs[index].getValue(), 1));
        dialog->addButton("Apply", 1, KeyPress(KeyPress::returnKey));
        dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        SafePointer<Editor> self(this);
        dialog->enterModalState(true, ModalCallbackFunction::create([self, dialog, index, id](int result)
        {
            if (!self || result != 1) return;
            const auto value = dialog->getTextEditorContents("value").trim();
            auto& knob = self->knobs[index];
            if (value.containsOnly("+-0123456789.") && value.containsAnyOf("0123456789"))
                self->plugin.set(id, float(jlimit(knob.getMinimum(), knob.getMaximum(), value.getDoubleValue())));
        }), true);
    }

    String currentPreset() const { return plugin.state.state.getProperty("presetName", "Init").toString(); }
    void refreshPreset()
    {
        const auto name = currentPreset();
        if (presetButton.getButtonText() == name) return;
        presetButton.setButtonText(name);
        presetButton.setTooltip("Browse presets");
        for (const auto& p : presets)
            if (name == p.name) { presetButton.setTooltip(p.description); break; }
    }
    File presetDirectory()
    {
        return File::getSpecialLocation(File::userApplicationDataDirectory)
            .getChildFile("polS Software").getChildFile("Imperfection").getChildFile("Presets");
    }
    void scanPresets()
    {
        custom = presetDirectory().findChildFiles(File::findFiles, false, "*.imperfectionpreset");
        auto comparator = [] (const File& a, const File& b) { return a.getFileName().compareNatural(b.getFileName()); };
        struct Sorter
        {
            decltype(comparator)& compare;
            int compareElements(const File& a, const File& b) const { return compare(a, b); }
        } sorter {comparator};
        custom.sort(sorter);
    }
    void loadCustom(const File& file)
    {
        if (auto xml = parseXML(file); xml && xml->hasTagName(plugin.state.state.getType()))
        {
            auto tree = ValueTree::fromXml(*xml);
            tree.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
            plugin.restore(tree);
            refreshPreset();
        }
    }
    void saveCustom()
    {
        auto* dialog = new AlertWindow("Save preset", "Choose a name for your preset.", MessageBoxIconType::NoIcon, this);
        dialog->setLookAndFeel(&skin);
        dialog->addTextEditor("name", currentPreset() == "Init" ? "" : currentPreset());
        dialog->addButton("Save", 1, KeyPress(KeyPress::returnKey));
        dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        SafePointer<Editor> self(this);
        dialog->enterModalState(true, ModalCallbackFunction::create([self, dialog](int result)
        {
            if (!self || result != 1) return;
            const auto name = File::createLegalFileName(dialog->getTextEditorContents("name").trim())
                              .trimCharactersAtEnd(". ").substring(0, 65);
            if (name.isEmpty()) return;
            const auto directory = self->presetDirectory();
            auto file = directory.getChildFile(name + ".imperfectionpreset");
            const auto isFactory = [](const String& s)
            {
                for (const auto& p : presets)
                    if (s.equalsIgnoreCase(p.name)) return true;
                return s.equalsIgnoreCase("Randomized");
            };
            int suffix = 2;
            while (file.exists() || isFactory(file.getFileNameWithoutExtension()))
                file = directory.getChildFile(name + " " + String(suffix++) + ".imperfectionpreset");
            auto tree = self->plugin.state.copyState();
            tree.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
            if (directory.createDirectory().wasOk() && tree.createXml()->writeTo(file))
            {
                self->plugin.state.state.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
                self->refreshPreset();
            }
            else
                AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Preset could not be saved",
                                                "Check that the preset folder is writable.");
        }), true);
    }
    void showPresets()
    {
        scanPresets();
        PopupMenu menu;
        menu.setLookAndFeel(&skin);
        SafePointer<Editor> self(this);
        const auto name = currentPreset();
        for (int group = 0; group < int(std::size(groups)); ++group)
        {
            PopupMenu items;
            for (int i = groupStarts[group]; i < groupStarts[group + 1]; ++i)
                items.addCustomItem(i + 1, std::make_unique<PresetRow>(presets[i], skin.colours, name == presets[i].name),
                                    nullptr, presets[i].name);
            menu.addSubMenu(groups[group], items);
        }
        PopupMenu user;
        user.addItem("Save current preset...", [self] { if (self) self->saveCustom(); });
        if (!custom.isEmpty()) user.addSeparator();
        for (const auto& file : custom)
            user.addItem(file.getFileNameWithoutExtension(), true, name == file.getFileNameWithoutExtension(),
                         [self, file] { if (self) self->loadCustom(file); });
        menu.addSubMenu("User", user);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(presetButton), [self](int result)
        {
            if (self && result >= 1 && result <= int(std::size(presets)))
            {
                self->plugin.apply(presets[result - 1]);
                self->refreshPreset();
            }
        });
    }

    void cycle(int delta)
    {
        scanPresets();
        const int factoryCount = int(std::size(presets));
        const int total = factoryCount + custom.size();
        const auto name = currentPreset();
        int index = delta < 0 ? 0 : -1;
        for (int i = 0; i < factoryCount; ++i)
            if (name == presets[i].name) index = i;
        for (int i = 0; i < custom.size(); ++i)
            if (name == custom[i].getFileNameWithoutExtension()) index = factoryCount + i;
        index = (index + delta + total) % total;
        if (index < factoryCount) plugin.apply(presets[index]);
        else loadCustom(custom[index - factoryCount]);
        refreshPreset();
    }

    void randomize()
    {
        Random random;
        constexpr std::array<float, effectCount> maxima {52, 56, 55, 28, 37, 37, 63, 29};
        for (int i = 0; i < effectCount; ++i)
        {
            const float r = random.nextFloat();
            plugin.set(ids[i], i == tone ? (r * 2.f - 1.f) * maxima[i] : r * r * maxima[i]);
            plugin.set(toggles[i], 1.f);
        }
        plugin.state.state.setProperty("presetName", "Randomized", nullptr);
        refreshPreset();
    }
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }



