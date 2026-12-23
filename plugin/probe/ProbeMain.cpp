// km_plugin_probe (D-424): the plugin's processor, headless and without an editor, as JSON on stdout.
//   --params            parameter IDs, latency, bus layouts and 100 blocks through the real glue
//   --state-roundtrip   save, randomise, restore, and states a host should never send
// scripts/check_plugin_probe.py compares the output with the parameter schema. Exit code 1 when the
// glue itself misbehaves (a line on stderr says how), 2 for a bad command line.

#include "plugin/PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;
constexpr int kBlocks = 100;

using Values = std::vector<float>;

struct FixedTempo final : juce::AudioPlayHead {
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(150.0);
        return info;
    }
};

/// Plain values by parameter ID.
using Knobs = std::vector<std::pair<const char*, float>>;

/// total samples of one kick through a fresh processor, blocks of `block` samples, note at `noteAt`.
/// Throws when the channels differ or a sample is not finite.
Values renderKick(int total, int block, int noteAt, int velocity, bool tempo, int channel = 1, const Knobs& knobs = {}) {
    // On the heap everywhere: the processor is about 860 KB, too big for the 1 MB stack Windows gives.
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    for (const auto& [id, plain] : knobs) {
        juce::RangedAudioParameter* parameter = nullptr;
        for (auto* p : processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p); ranged != nullptr && ranged->paramID == id)
                parameter = ranged;
        if (parameter == nullptr) throw std::runtime_error(std::string("no such parameter: ") + id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(plain));
    }
    FixedTempo head;
    if (tempo) processor.setPlayHead(&head);
    processor.setRateAndBufferSizeDetails(kSampleRate, kBlock);
    processor.prepareToPlay(kSampleRate, kBlock);
    Values out;
    juce::AudioBuffer<float> buffer(2, block);
    for (int at = 0; at < total; at += block) {
        juce::MidiBuffer midi;
        if (noteAt >= at && noteAt < at + block)
            midi.addEvent(juce::MidiMessage::noteOn(channel, 29, static_cast<juce::uint8>(velocity)), noteAt - at);
        processor.processBlock(buffer, midi);
        for (int i = 0; i < block; ++i) {
            const float left = buffer.getSample(0, i);
            if (!std::isfinite(left)) throw std::runtime_error("a sample is not finite");
            if (!juce::exactlyEqual(left, buffer.getSample(1, i))) throw std::runtime_error("the channels differ");
            out.push_back(left);
        }
    }
    processor.setPlayHead(nullptr);
    return out;
}

float peak(const Values& x) {
    float p = 0.0f;
    for (const float s : x) p = std::max(p, std::abs(s));
    return p;
}

/// What only the built glue can show: notes reach the engine from every channel with their offset and
/// velocity, and so do the knobs.
void checkGlue() {
    constexpr int total = kBlock * kBlocks;
    const Values base = renderKick(total, kBlock, 0, 127, true);
    if (!(peak(base) > 0.1f && peak(base) < 1.0f)) throw std::runtime_error("the default kick is silent or over full scale");
    if (!(peak(renderKick(total, kBlock, 0, 40, true)) < 0.5f * peak(base)))
        throw std::runtime_error("velocity does not reach the engine");
    const Values late = renderKick(total, kBlock, 77, 127, true);
    if (!std::equal(late.begin() + 77, late.end(), base.begin())) throw std::runtime_error("the note offset is lost");
    if (renderKick(total, 10 * kBlock, 0, 127, true) != base)
        throw std::runtime_error("a block larger than the prepared one changes the sound");
    if (renderKick(total, kBlock, 0, 127, false) != base)
        throw std::runtime_error("the default kick depends on whether the host has a tempo");
    for (const int channel : {10, 16})
        if (renderKick(total, kBlock, 0, 127, true, channel) != base)
            throw std::runtime_error("the MIDI channel changes the sound");
    // -12 dB is a quarter of the level; half leaves room for the limiter, which may hold the default back.
    const float quiet = peak(renderKick(total, kBlock, 0, 127, true, 1, {{"master.gain", -12.0f}}));
    if (!(quiet > 0.0f && quiet < 0.5f * peak(base))) throw std::runtime_error("master.gain does not reach the engine");
    if (renderKick(total, kBlock, 0, 127, true, 1, {{"tail.level", -20.0f}}) == base)
        throw std::runtime_error("tail.level does not reach the engine");
}

/// Bypass is silent and drops the kick, and the latency follows prepareToPlay, also when it fails.
void checkBypassAndLatency() {
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    processor.setRateAndBufferSizeDetails(kSampleRate, kBlock);
    processor.prepareToPlay(kSampleRate, kBlock);
    juce::AudioBuffer<float> buffer(2, kBlock);
    auto run = [&](bool bypassed, bool note) {
        juce::MidiBuffer midi;
        if (note) midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 0);
        for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill(buffer.getWritePointer(ch), 0.5f, kBlock);
        if (bypassed) processor.processBlockBypassed(buffer, midi);
        else processor.processBlock(buffer, midi);
        return buffer.getMagnitude(0, kBlock);
    };
    run(false, true);
    if (!(run(false, false) > 0.1f)) throw std::runtime_error("no kick to bypass");
    if (run(true, true) > 0.0f) throw std::runtime_error("a bypassed block is not silent");
    for (int i = 0; i < 4; ++i)
        if (run(false, false) > 0.0f) throw std::runtime_error("a kick resumes after bypass");
    run(false, true);
    if (!(run(false, false) > 0.1f)) throw std::runtime_error("no kick after bypass");

    if (processor.getLatencySamples() <= 0) throw std::runtime_error("no latency reported");
    processor.prepareToPlay(8000.0, kBlock);
    if (processor.getLatencySamples() != 0) throw std::runtime_error("a failed prepare leaves the old latency reported");
}

juce::var object(std::initializer_list<std::pair<const char*, juce::var>> fields) {
    auto* o = new juce::DynamicObject();
    for (const auto& [key, value] : fields) o->setProperty(key, value);
    return juce::var(o);
}

int runParams() {
    checkGlue();
    checkBypassAndLatency();
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    processor.setRateAndBufferSizeDetails(kSampleRate, kBlock);
    processor.prepareToPlay(kSampleRate, kBlock);
    juce::AudioBuffer<float> buffer(2, kBlock);
    int blocks = 0;
    for (; blocks < kBlocks; ++blocks) {
        juce::MidiBuffer midi;
        if (blocks == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 0);
        processor.processBlock(buffer, midi);
    }
    juce::Array<juce::var> list;
    for (const auto* p : processor.getParameters()) {
        const auto* withId = dynamic_cast<const juce::AudioProcessorParameterWithID*>(p);
        list.add(object({{"id", withId != nullptr ? withId->paramID : juce::String()},
                         {"versionHint", withId != nullptr ? withId->getVersionHint() : 0},
                         {"discrete", p->isDiscrete()},
                         {"steps", p->isDiscrete() ? p->getNumSteps() : 0}}));
    }
    auto supports = [&](const juce::AudioChannelSet& set) {
        juce::AudioProcessor::BusesLayout layout;
        layout.outputBuses.add(set);
        return processor.checkBusesLayoutSupported(layout);
    };
    std::cout << juce::JSON::toString(object({{"mode", "params"},
                                              {"parameterCount", processor.getParameters().size()},
                                              {"parameters", list},
                                              {"sampleRate", kSampleRate},
                                              {"blockSize", kBlock},
                                              {"blocksProcessed", blocks},
                                              {"latencySamples", processor.getLatencySamples()},
                                              {"busLayouts", object({{"mono", supports(juce::AudioChannelSet::mono())},
                                                                     {"stereo", supports(juce::AudioChannelSet::stereo())}})}}))
              << "\n";
    return 0;
}

Values valuesOf(const KicksMachineProcessor& p) {
    Values v;
    for (const auto* parameter : p.getParameters()) v.push_back(parameter->getValue());
    return v;
}

Values defaultsOf(const KicksMachineProcessor& p) {
    Values v;
    for (const auto* parameter : p.getParameters()) v.push_back(parameter->getDefaultValue());
    return v;
}

void randomise(KicksMachineProcessor& p, juce::Random& random) {
    for (auto* parameter : p.getParameters()) parameter->setValueNotifyingHost(random.nextFloat());
}

double largestError(const Values& a, const Values& b) {
    double e = a.size() == b.size() ? 0.0 : 1.0;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
        e = std::max(e, std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
    return e;
}

int runStateRoundtrip() {
    juce::Random random(20261222);
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    randomise(processor, random);
    const Values saved = valuesOf(processor);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    randomise(processor, random);
    if (largestError(saved, valuesOf(processor)) < 0.5) throw std::runtime_error("randomising changed nothing");
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    const double roundTrip = largestError(saved, valuesOf(processor));

    // Every bad input meets a processor whose values are far from the defaults. One entry per name: the
    // checker reads one, so an input tried in several sizes reports its worst.
    juce::Array<juce::var> bad;
    auto errorFromDefault = [&](const juce::MemoryBlock& data) {
        const auto victimOwner = std::make_unique<KicksMachineProcessor>();
        KicksMachineProcessor& victim = *victimOwner;
        randomise(victim, random);
        victim.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
        return largestError(valuesOf(victim), defaultsOf(victim));
    };
    auto report = [&](const char* name, std::size_t bytes, double error) {
        bad.add(object({{"name", name}, {"bytes", static_cast<int>(bytes)}, {"maxNormalisedErrorFromDefault", error}}));
        if (!(error <= 1e-6)) throw std::runtime_error(std::string("bad state input did not give the defaults: ") + name);
    };
    auto tryBad = [&](const char* name, const juce::MemoryBlock& data) { report(name, data.getSize(), errorFromDefault(data)); };
    auto noise = [&](std::size_t size) {
        juce::MemoryBlock block(size);
        random.fillBitsRandomly(block.getData(), size);
        return block;
    };
    tryBad("empty", {});
    double worstCut = 0.0;
    for (std::size_t cut = 1; cut < state.getSize(); cut += cut < 32 ? 1 : 211)
        worstCut = std::max(worstCut, errorFromDefault(juce::MemoryBlock(state.getData(), state.getSize() - cut)));
    report("truncated", state.getSize() - 1, worstCut);
    tryBad("header only", juce::MemoryBlock(state.getData(), 8));
    tryBad("random", noise(4096));
    tryBad("large", noise(10 * 1024 * 1024));
    juce::MemoryBlock headed = noise(10 * 1024 * 1024); // the right magic number and length, then noise
    headed.copyFrom(state.getData(), 0, 4);
    const juce::uint32 length = juce::ByteOrder::swapIfBigEndian(static_cast<juce::uint32>(headed.getSize() - 9));
    headed.copyFrom(&length, 4, 4);
    tryBad("large with a valid header", headed);

    // Text edits of a good state: the entry they touch falls back, the rest loads.
    auto edited = [&](const std::function<void(juce::XmlElement&)>& edit) {
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        edit(*xml);
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(*xml, block);
        const auto targetOwner = std::make_unique<KicksMachineProcessor>();
        KicksMachineProcessor& target = *targetOwner;
        randomise(target, random);
        target.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        return valuesOf(target);
    };
    const Values unknown = edited([](juce::XmlElement& xml) {
        auto* extra = new juce::XmlElement("PARAM");
        extra->setAttribute("id", "no.such.parameter");
        extra->setAttribute("value", 1.0);
        xml.prependChildElement(extra);
        xml.createNewChildElement("SOMETHING_NEWER");
        xml.setAttribute("version", 99);
    });
    const Values defaults = defaultsOf(processor);
    auto firstFallsBack = [&](const Values& got) {
        Values want = saved;
        want[0] = defaults[0];
        return largestError(got, want) <= 1e-6;
    };
    for (const char* text : {"nan", "inf", "abc", ""})
        if (!firstFallsBack(edited([text](juce::XmlElement& xml) { xml.getFirstChildElement()->setAttribute("value", text); })))
            throw std::runtime_error("an unusable value did not fall back to the default");
    if (!firstFallsBack(edited([](juce::XmlElement& xml) { xml.removeChildElement(xml.getFirstChildElement(), true); })))
        throw std::runtime_error("a missing parameter did not get its default");

    std::cout << juce::JSON::toString(object({{"mode", "state-roundtrip"},
                                              {"parameterCount", processor.getParameters().size()},
                                              {"parametersSet", static_cast<int>(saved.size())},
                                              {"stateBytes", static_cast<int>(state.getSize())},
                                              {"maxNormalisedError", roundTrip},
                                              {"badInputs", bad},
                                              {"unknownKey", object({{"maxNormalisedError", largestError(saved, unknown)}})}}))
              << "\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    const juce::String mode = argc == 2 ? argv[1] : "";
    try {
        if (mode == "--params") return runParams();
        if (mode == "--state-roundtrip") return runStateRoundtrip();
    } catch (const std::exception& e) {
        std::cerr << "km_plugin_probe: " << e.what() << "\n";
        return 1;
    }
    std::cerr << "usage: km_plugin_probe --params | --state-roundtrip\n";
    return 2;
}
