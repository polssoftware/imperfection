#include "../Source/Plugin.cpp"
#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* detail)
{
    if (!condition) { std::cerr << detail << '\n'; std::exit(1); }
}

using Signal = std::array<std::vector<float>, 2>;
Signal stimulus(int channels, int length, int rate)
{
    juce::Random random(735);
    Signal signal;
    double phase = 0;
    for (int i = 0; i < length; ++i)
    {
        const double hz = 20 * std::pow(1000.0, double(i) / double(length - 1));
        phase += juce::MathConstants<double>::twoPi * hz / rate;
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto sample = .33f * float(std::sin(phase + .6 * ch)) + .10f * (2 * random.nextFloat() - 1);
            signal[ch].push_back(i == 0 ? .6f : sample);
        }
    }
    return signal;
}

Signal render(Processor& plugin, const Signal& input, int channels, int rate, bool bypass = false,
              std::function<void(int)> atBlock = {})
{

    plugin.prepareToPlay(rate, 511);
    juce::MidiBuffer midi;
    Signal result;
    size_t position = 0;
    for (int block = 0; position < input[0].size(); ++block)
    {
        const int length = int(std::min<size_t>(17 + (block * 113) % 495, input[0].size() - position));
        juce::AudioBuffer<float> buffer(channels, length);
        for (int ch = 0; ch < channels; ++ch)
            buffer.copyFrom(ch, 0, input[ch].data() + position, length);
        if (atBlock) atBlock(block);
        if (bypass) plugin.processBlockBypassed(buffer, midi);
        else plugin.processBlock(buffer, midi);
        for (int ch = 0; ch < channels; ++ch)
            result[ch].insert(result[ch].end(), buffer.getReadPointer(ch), buffer.getReadPointer(ch) + length);
        position += size_t(length);
    }
    plugin.releaseResources();
    return result;
}

void checkNull(const Signal& ref, const Signal& actual, int latency, int channels)
{
    for (int ch = 0; ch < channels; ++ch)
        for (size_t n = 0; n < ref[ch].size(); ++n)
            require(actual[ch][n] == (n >= size_t(latency) ? ref[ch][n - latency] : 0.f), "Null test failed");
}

double difference(const std::vector<float>& a, const std::vector<float>& b)
{
    double error = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        require(std::isfinite(a[i]) && std::abs(a[i]) < 2.5f, "Output spike or non-finite sample");
        error += (a[i] - b[i]) * (a[i] - b[i]);
    }
    return std::sqrt(error / double(a.size()));
}
} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (const int rate : {44100, 48000, 96000, 192000})
        for (const int channels : {1, 2})
        {
            Processor p;
            AudioProcessor::BusesLayout layout;
            const auto set = channels == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo();
            layout.inputBuses.add(set);
            layout.outputBuses.add(set);
            require(p.setBusesLayout(layout), "Could not set mono/stereo bus layout");
            const auto signal = stimulus(channels, rate / 2, rate);
            for (int m = 0; m < mediumCount; ++m)
            {
                p.set("medium", float(m));
                const auto actual = render(p, signal, channels, rate);
                checkNull(signal, actual, p.getLatencySamples(), channels);
            }
            p.apply(presets[62]);
            p.set("bypass", 1);
            p.set("in", 12);
            p.set("out", -8);
            const auto actual = render(p, signal, channels, rate, true);
            checkNull(signal, actual, p.getLatencySamples(), channels);
        }

    constexpr int rate = 48000;
    Processor p;
    const auto signal = stimulus(2, rate * 4, rate);
    const auto dry = render(p, signal, 2, rate);
    for (int e = 0; e < effectCount; ++e)
    {
        p.apply(presets[0]);
        p.set(ids[e], 90);
        const auto wet = render(p, signal, 2, rate);
        const auto d = difference(wet[0], dry[0]);
        require(d > .001, names[e]);
        p.set(toggles[e], 0);
        checkNull(signal, render(p, signal, 2, rate), p.getLatencySamples(), 2);
        std::cout << names[e] << " RMS change " << d << '\n';
    }

    std::array<double, mediumCount> mediaSignatures {};
    for (int m = 0; m < mediumCount; ++m)
    {
        p.apply(presets[0]);
        p.set("medium", float(m));
        for (int e = 0; e < effectCount; ++e)
            if (e != noise && e != damage && e != wobble) p.set(ids[e], 65);
        const auto audio = render(p, signal, 2, rate);
        mediaSignatures[m] = difference(audio[0], dry[0]);
        for (int i = 0; i < m; ++i)
            require(std::abs(mediaSignatures[i] - mediaSignatures[m]) > .0000001, "Duplicate medium response");
    }
    p.apply(presets[0]);
    const auto switched = render(p, signal, 2, rate, false, [&](int block)
    {
        if (block % 9 == 0)
            p.apply(presets[(block / 9) % int(std::size(presets))]);
    });
    difference(switched[0], dry[0]);
    for (const auto& preset : presets)
    {
        p.apply(preset);
        const auto audio = render(p, stimulus(2, 12000, rate), 2, rate);
        difference(audio[0], audio[0]);
        difference(audio[1], audio[1]);
    }

    p.set("warmth", 41.5f);
    p.set("follow", 0);
    p.set("hp", 280);
    p.set("lp", 3800);
    p.set("clipAmount", -100);
    p.set("noiseStyle", 6);
    MemoryBlock data;
    p.getStateInformation(data);
    Processor second;
    second.setStateInformation(data.getData(), int(data.getSize()));
    require(std::abs(second.state.getRawParameterValue("warmth")->load() - 41.5f) < .0001f, "State value did not round trip");
    require(second.state.getRawParameterValue("follow")->load() == 0.f, "Noise follow state did not round trip");
    require(second.state.getRawParameterValue("hp")->load() == 280.f, "High pass did not round trip");
    require(second.state.getRawParameterValue("lp")->load() == 3800.f, "Low pass did not round trip");
    require(second.state.getRawParameterValue("clipAmount")->load() == -100.f, "Clip mode did not round trip");
    require(second.state.getRawParameterValue("noiseStyle")->load() == 6.f, "Noise style did not round trip");
    require(second.state.state.getProperty("presetName") == p.state.state.getProperty("presetName"), "Preset name did not round trip");
    auto legacy = p.state.copyState();
    for (auto* id : {"hp", "lp", "clipAmount", "noiseStyle"})
        legacy.removeChild(legacy.getChildWithProperty("id", id), nullptr);
    second.restore(legacy);
    require(second.state.getRawParameterValue("hp")->load() == 20.f
            && second.state.getRawParameterValue("lp")->load() == 20000.f
            && second.state.getRawParameterValue("clipAmount")->load() == 0.f
            && second.state.getRawParameterValue("noiseStyle")->load() == 0.f, "Legacy state did not get transparent defaults");

    ValueTree oldClip("PARAM");
    oldClip.setProperty("id", "clip", nullptr);
    oldClip.setProperty("value", 2, nullptr);
    legacy.removeChild(legacy.getChildWithProperty("id", "clipAmount"), nullptr);
    legacy.appendChild(oldClip, nullptr);
    second.restore(legacy);
    require(second.state.getRawParameterValue("clipAmount")->load() == 100.f, "Old Hard clip did not migrate");

    p.apply(presets[0]);
    Signal balanced = stimulus(2, rate / 4, rate);
    for (size_t n = 0; n < balanced[0].size(); ++n) balanced[1][n] = .5f * balanced[0][n];
    for (float tilt : {-100.f, 100.f})
    {
        p.set("tone", tilt);
        const auto coloured = render(p, balanced, 2, rate);
        for (size_t n = 0; n < coloured[0].size(); ++n)
            require(std::abs(coloured[1][n] - .5f * coloured[0][n]) < .000001f, "Tone changed stereo balance");
    }

    std::unique_ptr<AudioProcessorEditor> component(second.createEditor());
    for (const int width : {710, 900, 1620})
    {
        component->setSize(width, int(std::round(width * 346.0 / 900.0)));
        for (auto* child : component->getChildren())
            require(component->getLocalBounds().contains(child->getBounds()), "Control outside resizable editor");
        const auto snapshot = component->createComponentSnapshot(component->getLocalBounds());
        require(snapshot.isValid(), "Editor failed to paint");
    }
    p.apply(presets[0]);
    p.set("hp", 320);
    require(difference(render(p, signal, 2, rate)[0], dry[0]) > .03, "High pass had no effect");
    p.set("hp", 20);
    p.set("lp", 1200);
    require(difference(render(p, signal, 2, rate)[0], dry[0]) > .03, "Low pass had no effect");
    p.apply(presets[0]);
    Signal constant;
    constant[0].assign(4096, 1.25f);
    constant[1].assign(4096, .3f);
    p.set("clipAmount", -100);
    const auto soft = render(p, constant, 2, rate);
    require(soft[0].back() > .9f && soft[0].back() < 1.f, "Soft clip did not round peak");
    p.set("clipAmount", 100);
    const auto hard = render(p, constant, 2, rate);
    require(hard[0].back() == 1.f && hard[1].back() == .3f, "Hard clip ceiling or clean level incorrect");
    require(p.peak[0].load() == 1.f && p.peak[1].load() == .3f, "Output meters did not track independently");
    p.set("clipAmount", 50);
    const auto partial = render(p, constant, 2, rate);
    require(partial[0].back() == 1.125f && partial[1].back() == .3f, "Clip knob amount was not continuous");
    p.set("bypass", 1);
    checkNull(constant, render(p, constant, 2, rate), p.getLatencySamples(), 2);
    p.set("bypass", 0);
    p.apply(presets[0]);
    p.set("noise", 100);
    p.set("follow", 0);
    Signal silence;
    for (auto& channel : silence) channel.assign(rate * 3, 0.f);
    std::array<Signal, std::size(noiseStyles)> textures;
    for (size_t i = 0; i < textures.size(); ++i)
    {
        p.set("noiseStyle", float(i));
        textures[i] = render(p, silence, 2, rate);
        require(difference(textures[i][0], silence[0]) > .0005, "Noise style is silent");
        for (size_t j = 0; j < i; ++j)
            require(difference(textures[i][0], textures[j][0]) > .0005, "Noise styles are identical");
    }
    p.set("follow", 1);
    checkNull(silence, render(p, silence, 2, rate), p.getLatencySamples(), 2);
    std::cout << "Passed Init and bypass nulls, media, presets, state recall, editor sizes, filters, clip modes, meters and noise styles.\n";

    AudioFormatManager formats;
    formats.registerBasicFormats();
    Signal mixdown;
    for (int i = 1; i < argc; ++i)
    {
        std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(File::getCurrentWorkingDirectory().getChildFile(argv[i])));
        require(reader != nullptr && reader->sampleRate == rate, "Use 48 kHz files for the optional recording checks");
        const int channels = jlimit(1, 2, int(reader->numChannels));
        const int length = int(jmin<int64>(rate * 20, reader->lengthInSamples));
        require(length > rate / 8, "Recording too short");
        AudioBuffer<float> buffer(channels, length);
        require(reader->read(&buffer, 0, length, 0, true, true), "Could not read recording");
        Signal material;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* samples = buffer.getReadPointer(jmin(ch, channels - 1));
            material[ch].assign(samples, samples + length);
            mixdown[ch].resize(jmax(size_t(length), mixdown[ch].size()), 0.f);
            for (int n = 0; n < length; ++n) mixdown[ch][n] += samples[n] / float(argc - 1);
        }
        p.apply(presets[0]);
        const auto clean = render(p, material, 2, rate);
        checkNull(material, clean, p.getLatencySamples(), 2);
        p.apply(presets[47]);
        require(difference(render(p, material, 2, rate)[0], clean[0]) > .0001, "Recording was unchanged");
        std::cout << "Passed recording " << i << '\n';
    }
    if (argc > 2)
    {
        p.apply(presets[0]);
        const auto clean = render(p, mixdown, 2, rate);
        p.apply(presets[7]);
        require(difference(render(p, mixdown, 2, rate)[0], clean[0]) > .0001, "Mixed recordings were unchanged");
        std::cout << "Passed combined recording mix.\n";
    }
}


