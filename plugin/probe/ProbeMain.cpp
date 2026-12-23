// km_plugin_probe (D-424): the plugin's processor, headless, as JSON on stdout.
//   --params            parameter IDs, latency, bus layouts and 100 blocks through the real glue
//   --state-roundtrip   save, randomise, restore, and states a host should never send
//   --presets           every bundled preset through loadPreset(), and the host tempo (P5-PRE-001)
//   --cache             stored renders in the real processor: hits, changes and shutdown (P4-CCH-003, P4-CCH-004)
//   --editor            the interim editor, worked through its own controls (P5-PRE-001, P5-PAR-004)
//   --screenshot FILE   a PNG of the editor for people; alone or after --editor
// scripts/check_plugin_probe.py compares the output with the parameter schema and the preset files. Exit
// code 1 when the glue itself misbehaves (a line on stderr says how), 2 for a bad command line.

#include "AllocCounter.h"
#include "Sha256.h"
#include "dsp/TruePeak.h"
#include "engine/BundledPresets.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/ParamRegistry.h"
#include "engine/ReferenceRenderer.h"
#include "plugin/PluginProcessor.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;
constexpr int kBlocks = 100;

using Values = std::vector<float>;

struct FixedTempo final : juce::AudioPlayHead {
    explicit FixedTempo(double tempo = 150.0) : bpm(tempo) {}
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(bpm);
        return info;
    }
    double bpm;
};

/// Plain values by parameter ID.
using Knobs = std::vector<std::pair<const char*, float>>;

void prepare(KicksMachineProcessor& processor) {
    processor.setRateAndBufferSizeDetails(kSampleRate, kBlock);
    processor.prepareToPlay(kSampleRate, kBlock);
}

/// total samples of one kick through a prepared processor, blocks of `block` samples, note at `noteAt`.
/// Throws when the channels differ or a sample is not finite.
Values playKick(KicksMachineProcessor& processor, int total, int block = kBlock, int noteAt = 0, int velocity = 127,
                int channel = 1) {
    Values out;
    juce::AudioBuffer<float> buffer(2, block);
    for (int at = 0; at < total; at += block) {
        juce::MidiBuffer midi;
        if (noteAt >= at && noteAt < at + block)
            midi.addEvent(juce::MidiMessage::noteOn(channel, 29, static_cast<juce::uint8>(velocity)), noteAt - at);
        {
            const km::test::AudioThreadScope scope;
            processor.processBlock(buffer, midi);
        }
        for (int i = 0; i < block; ++i) {
            const float left = buffer.getSample(0, i);
            if (!std::isfinite(left)) throw std::runtime_error("a sample is not finite");
            if (!juce::exactlyEqual(left, buffer.getSample(1, i))) throw std::runtime_error("the channels differ");
            out.push_back(left);
        }
    }
    return out;
}

/// playKick() from silence, again and again until the note comes from the render cache. A live kick and
/// its stored render differ by design, so only two of a kind can be compared.
Values cachedKick(KicksMachineProcessor& processor, int total, int* liveNotes = nullptr) {
    for (int i = 0; i < 2000; ++i) {
        processor.reset();
        const auto hits = processor.engine().cacheHits();
        Values kick = playKick(processor, total);
        if (processor.engine().cacheHits() > hits) {
            if (liveNotes != nullptr) *liveNotes = i;
            return kick;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    throw std::runtime_error("a repeated note never comes from the render cache");
}

/// playKick() on a fresh processor.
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
    prepare(processor);
    Values out = playKick(processor, total, block, noteAt, velocity, channel);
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

/// Of normalised values; 1, the largest there is, for lists of different lengths and for a value that is
/// not finite (std::max alone would pass over a NaN).
double largestError(const Values& a, const Values& b) {
    if (a.size() != b.size()) return 1.0;
    double e = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double d = std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i]));
        if (!std::isfinite(d)) return 1.0;
        e = std::max(e, d);
    }
    return e;
}

/// The comparison every check below rests on can fail, wherever the bad value stands.
void checkLargestError() {
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const Values good{0.0f, 0.5f, 1.0f};
    for (const Values& bad : {Values{nan, 0.5f, 1.0f}, Values{0.0f, nan, 1.0f}, Values{0.0f, 0.5f, inf}, Values{0.0f, 0.5f}})
        if (!(largestError(good, bad) > 0.5) || !(largestError(bad, good) > 0.5))
            throw std::runtime_error("the probe's comparison passes over a bad value");
    if (largestError(good, good) > 0.0) throw std::runtime_error("the probe's comparison finds a difference in equal lists");
}

int runStateRoundtrip() {
    checkLargestError();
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

// ---- Presets ----

const km::engine::PresetEntry& entryOf(std::string_view id) {
    const auto* entry = KicksMachineProcessor::catalogue().find(id);
    if (entry == nullptr) throw std::runtime_error("no such preset: " + std::string(id));
    return *entry;
}

/// Largest normalised distance of the host parameters from a preset's own values on their display step.
double hostError(const KicksMachineProcessor& processor, const km::engine::PresetEntry& entry) {
    Values want;
    for (const auto& p : km::engine::hostParams()) {
        const auto& spec = km::engine::ParamRegistry::instance()[p.index];
        want.push_back(km::engine::hostToNormalised(p, km::engine::quantise(spec, entry.preset.values.at(p.index))));
    }
    return largestError(valuesOf(processor), want);
}

juce::StringArray idsOf(const KicksMachineProcessor& processor) {
    juce::StringArray ids;
    for (const auto* p : processor.getParameters())
        if (const auto* withId = dynamic_cast<const juce::AudioProcessorParameterWithID*>(p)) ids.add(withId->paramID);
    return ids;
}

/// Samples until a kick has died away to nothing, at a host tempo.
int kickLength(std::string_view preset, double bpm) {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    if (!processor->loadPreset(preset)) throw std::runtime_error("the tempo preset does not load");
    FixedTempo head(bpm);
    processor->setPlayHead(&head);
    prepare(*processor);
    const Values kick = playKick(*processor, 10 * static_cast<int>(kSampleRate));
    processor->setPlayHead(nullptr);
    const auto last = std::find_if(kick.rbegin(), kick.rend(), [](float x) { return !juce::exactlyEqual(x, 0.0f); });
    if (last == kick.rend() || last == kick.rbegin()) throw std::runtime_error("the tempo kick is silent or does not end");
    return static_cast<int>(std::distance(last, kick.rend()));
}

/// A preset whose tail length counts in beats.
std::string beatPreset() {
    const auto& registry = km::engine::ParamRegistry::instance();
    const auto index = registry.indexOf("tail.lengthMode");
    if (index)
        for (const auto& entry : KicksMachineProcessor::catalogue().entries())
            if (registry[*index].choices.at(static_cast<std::size_t>(entry.preset.values.at(*index))) == "beats") return entry.id;
    throw std::runtime_error("no bundled preset has tail.lengthMode in beats");
}

/// The first kick after a preset load was undone, with or without blocks between the load and the undo.
Values kickAfterUndo(bool blocksInBetween) {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    prepare(*processor);
    processor->loadPreset("raw_01");
    playKick(*processor, kBlock, kBlock, kBlock); // no note yet
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    processor->loadPreset("zaag_01");
    if (blocksInBetween) playKick(*processor, 4 * kBlock, kBlock, 4 * kBlock);
    processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    return playKick(*processor, static_cast<int>(kSampleRate));
}

/// Follows one parameter: a host records a change only when it lies inside a gesture.
struct GestureWatch final : juce::AudioProcessorParameter::Listener {
    void parameterValueChanged(int, float) override { ++(open ? inside : outside); }
    void parameterGestureChanged(int, bool starting) override {
        balanced = balanced && open != starting;
        open = starting;
        gestures += starting ? 1 : 0;
    }
    bool open = false, balanced = true;
    int inside = 0, outside = 0, gestures = 0;
};

/// A load changes each host parameter in one gesture of its own and leaves the others alone (D-521).
void checkLoadGestures() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    const auto& parameters = processor->getParameters();
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        std::vector<GestureWatch> watches(static_cast<std::size_t>(parameters.size()));
        const Values before = valuesOf(*processor);
        for (int i = 0; i < parameters.size(); ++i) parameters[i]->addListener(&watches[static_cast<std::size_t>(i)]);
        const bool loaded = processor->loadPreset(entry.id);
        for (int i = 0; i < parameters.size(); ++i) parameters[i]->removeListener(&watches[static_cast<std::size_t>(i)]);
        const Values after = valuesOf(*processor);
        bool right = loaded;
        int changed = 0;
        for (std::size_t i = 0; i < watches.size(); ++i) {
            const auto& w = watches[i];
            const int want = juce::exactlyEqual(before[i], after[i]) ? 0 : 1;
            changed += want;
            right = right && w.balanced && !w.open && w.outside == 0 && w.inside == want && w.gestures == want;
        }
        // Init comes first and finds its own values.
        if (!right || (changed == 0) != (entry.id == km::engine::kInitPresetId))
            throw std::runtime_error("a load does not write the host parameters in gestures: " + entry.id);
    }
}

/// Restoring a state keeps the loaded preset: its name, its internal parameters and its macros (D-525).
void checkRestoreKeepsPreset() {
    constexpr int kHit = static_cast<int>(kSampleRate);
    const auto processor = std::make_unique<KicksMachineProcessor>();
    prepare(*processor);
    if (!processor->loadPreset("zaag_01")) throw std::runtime_error("the preset to keep does not load");
    const Values hit = playKick(*processor, kHit);
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    if (processor->session().current().id != "zaag_01") throw std::runtime_error("a state restore changes the current preset");
    if (playKick(*processor, kHit) != hit) throw std::runtime_error("a state restore drops the loaded preset's snapshot");
    // The same state without the preset sounds different, or the line above proves nothing.
    const auto fresh = std::make_unique<KicksMachineProcessor>();
    prepare(*fresh);
    fresh->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    if (fresh->session().current().id != km::engine::kInitPresetId || playKick(*fresh, kHit) == hit)
        throw std::runtime_error("the restore check cannot tell the preset from Init");
}

int runPresets() {
    checkLoadGestures();
    checkRestoreKeepsPreset();
    juce::Random random(20261223);
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    prepare(processor);
    const juce::StringArray idsBefore = idsOf(processor);
    juce::Array<juce::var> list;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        randomise(processor, random);
        if (!processor.loadPreset(entry.id) || processor.session().current().id != entry.id)
            throw std::runtime_error("a listed preset does not load: " + entry.id);
        const double error = hostError(processor, entry);
        if (entry.id == km::engine::kInitPresetId) {
            if (!(error <= 1e-6)) throw std::runtime_error("init does not give the defaults");
            list.add(object({{"id", juce::String(entry.id)}, {"sha256", ""}}));
            continue;
        }
        const auto bundled = km::engine::bundledPresets();
        const auto bytes = std::find_if(bundled.begin(), bundled.end(), [&](const auto& b) { return b.id == entry.id; });
        list.add(object({{"id", juce::String(entry.id)},
                         {"sha256", juce::String(km::test::sha256Hex(bytes->json.data(), bytes->json.size()))},
                         {"maxHostError", error},
                         {"unverified", entry.unverified}}));
    }

    if (kickAfterUndo(false) != kickAfterUndo(true))
        throw std::runtime_error("a load undone while the host is stopped still plays in the first block (beginBlock)");

    randomise(processor, random);
    const Values before = valuesOf(processor);
    const std::string current = processor.session().current().id;
    bool ignored = true;
    for (const char* id : {"no_such_preset", "", "../zaag_01", "ZAAG_01"})
        ignored = !processor.loadPreset(id) && valuesOf(processor) == before && processor.session().current().id == current && ignored;

    const std::string tempoPreset = beatPreset();
    std::cout << juce::JSON::toString(
                     object({{"mode", "presets"},
                             {"presets", list},
                             {"rejected", static_cast<int>(KicksMachineProcessor::catalogue().rejected())},
                             {"parameterCountAfterLoads", processor.getParameters().size()},
                             {"parameterIdsUnchanged", idsOf(processor) == idsBefore},
                             {"tempo", object({{"preset", juce::String(tempoPreset)},
                                               {"samplesAt90", kickLength(tempoPreset, 90.0)},
                                               {"samplesAt150", kickLength(tempoPreset, 150.0)}})},
                             {"unknownPresetIgnored", ignored}}))
              << "\n";
    return 0;
}

// ---- Editor ----

constexpr const char* kMacroPreset = "zaag_01";

template <typename Visit> void visitAll(juce::Component& root, const Visit& visit) {
    for (auto* child : root.getChildren()) {
        visit(*child);
        visitAll(*child, visit);
    }
}

template <typename T> T& control(juce::Component& root, const juce::String& id) {
    T* found = nullptr;
    visitAll(root, [&](juce::Component& c) {
        if (auto* match = dynamic_cast<T*>(&c); match != nullptr && c.getComponentID() == id) found = match;
    });
    if (found == nullptr) throw std::runtime_error("the editor has no " + id.toStdString());
    return *found;
}

/// Closes the editor as a host does.
struct CloseEditor {
    void operator()(juce::AudioProcessorEditor* editor) const {
        editor->processor.editorBeingDeleted(editor);
        delete editor;
    }
};
using Editor = std::unique_ptr<juce::AudioProcessorEditor, CloseEditor>;

Editor openEditor(KicksMachineProcessor& processor) {
    Editor editor(processor.createEditorAndMakeActive());
    if (editor == nullptr) throw std::runtime_error("no editor");
    return editor;
}

bool isControl(const juce::Component& c) {
    return dynamic_cast<const juce::ComboBox*>(&c) != nullptr || dynamic_cast<const juce::Slider*>(&c) != nullptr ||
           dynamic_cast<const juce::Button*>(&c) != nullptr;
}

juce::String labelOf(juce::Component& editor, const juce::Component& owner) {
    juce::String label;
    visitAll(editor, [&](juce::Component& c) {
        if (auto* l = dynamic_cast<juce::Label*>(&c); l != nullptr && l->getAttachedComponent() == &owner) label = l->getText();
    });
    return label;
}

/// Presses the left button in the middle of a knob, drags it up or down and lets go.
void dragKnob(juce::Slider& knob, float distance) {
    const auto start = knob.getLocalBounds().getCentre().toFloat();
    const auto now = juce::Time::getCurrentTime();
    auto event = [&](float dy) {
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), start.translated(0.0f, dy),
                                juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &knob, &knob, now,
                                start, now, 1, !juce::exactlyEqual(dy, 0.0f));
    };
    knob.mouseDown(event(0.0f));
    knob.mouseDrag(event(0.5f * distance));
    knob.mouseDrag(event(distance));
    knob.mouseUp(event(distance));
}

struct GestureCount final : juce::AudioProcessorParameter::Listener {
    void parameterValueChanged(int, float) override {}
    void parameterGestureChanged(int, bool starting) override { ++(starting ? begun : ended); }
    int begun = 0, ended = 0;
};

/// Whether every parameter list entry and macro knob shows what the preset maps.
bool showsMapping(juce::Component& editor, const km::engine::PresetEntry& entry) {
    const auto& registry = km::engine::ParamRegistry::instance();
    const km::engine::MacroSet& macros = entry.preset.macros;
    std::map<juce::String, juce::Component*> controls;
    visitAll(control<juce::Viewport>(editor, "paramList"), [&](juce::Component& c) {
        if (isControl(c)) controls[c.getComponentID()] = &c;
    });
    bool right = true;
    for (const auto& p : km::engine::hostParams()) {
        juce::String wanted;
        for (std::size_t m = macros.count; m-- > 0;)
            for (std::size_t t = 0; t < macros.macros[m].targetCount; ++t)
                if (macros.macros[m].targets[t].param == registry[p.index].id)
                    wanted = "macro: " + juce::String(std::string(macros.macros[m].name()));
        const auto found = controls.find(p.id);
        if (found == controls.end()) throw std::runtime_error("the list lacks " + p.id);
        juce::Component& c = *found->second;
        juce::String shown;
        for (auto* sibling : c.getParentComponent()->getChildren())
            if (auto* l = dynamic_cast<juce::Label*>(sibling); l != nullptr && l->getText().startsWith("macro: ")) shown = l->getText();
        right = right && shown == wanted && c.isEnabled() == wanted.isEmpty();
    }
    for (std::size_t m = 0; m < km::engine::kMaxMacros; ++m) {
        const bool used = m < macros.count;
        auto& knob = control<juce::Slider>(editor, "macroKnob" + juce::String(m + 1));
        const juce::String name = used ? juce::String(std::string(macros.macros[m].name())) : juce::String("unused");
        right = right && knob.isEnabled() == used && labelOf(editor, knob) == juce::String(m + 1) + " " + name;
    }
    return right;
}

/// Every label has room for its text.
void checkLabelsFit(juce::Component& editor) {
    visitAll(editor, [](juce::Component& c) {
        const auto* l = dynamic_cast<juce::Label*>(&c);
        if (l == nullptr || l->getText().isEmpty()) return;
        const auto room = l->getBorderSize().subtractedFrom(l->getLocalBounds());
        const float width = juce::GlyphArrangement::getStringWidth(l->getFont(), l->getText());
        if (width > static_cast<float>(room.getWidth()) || l->getFont().getHeight() > static_cast<float>(room.getHeight()))
            throw std::runtime_error("a label is cut off: " + l->getText().toStdString());
    });
}

/// Opens and closes the editor while another thread plays.
struct Cycles {
    int done = 0;
    int allocations = 0; ///< of the playing thread, inside processBlock()
};
Cycles openAndClose(KicksMachineProcessor& processor, int cycles) {
    if (!km::test::allocCounterActive()) throw std::runtime_error("this build cannot count allocations");
    std::atomic<bool> stop{false};
    std::atomic<int> blocks{0};
    const long before = km::test::audioThreadAllocations();
    std::thread audio([&] {
        juce::AudioBuffer<float> buffer(2, kBlock);
        while (!stop) {
            juce::MidiBuffer midi;
            if (blocks % 50 == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 5);
            {
                const km::test::AudioThreadScope scope;
                processor.processBlock(buffer, midi);
            }
            ++blocks;
        }
    });
    const auto entries = KicksMachineProcessor::catalogue().entries();
    bool fine = true;
    Cycles result;
    for (int i = 0; i < cycles; ++i) {
        const Editor editor = openEditor(processor);
        const auto& entry = entries[static_cast<std::size_t>(i) % entries.size()];
        fine = processor.loadPreset(entry.id) && showsMapping(*editor, entry) && fine;
        if (i % 10 == 0) fine = editor->createComponentSnapshot(editor->getLocalBounds()).isValid() && fine;
        const int seen = blocks;
        while (blocks < seen + 2) std::this_thread::yield(); // blocks run in every cycle
        ++result.done;
    }
    stop = true;
    audio.join();
    if (!fine) throw std::runtime_error("the editor does not follow a preset loaded while audio runs");
    result.allocations = static_cast<int>(km::test::audioThreadAllocations() - before);
    return result;
}

int runEditor() {
    constexpr int kHit = 3 * static_cast<int>(kSampleRate);
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    prepare(processor);
    Editor editor = openEditor(processor);

    // The drop-down: what it lists, then every item chosen through it.
    auto& select = control<juce::ComboBox>(*editor, "presetSelect");
    juce::Array<juce::var> items;
    juce::StringArray chosen;
    double worstError = 0.0;
    bool selects = true;
    select.setSelectedItemIndex(select.getNumItems() - 1, juce::sendNotificationSync); // so "Init" is a change too
    juce::String heading;
    for (juce::PopupMenu::MenuItemIterator it(*select.getRootMenu()); it.next();) {
        const auto& item = it.getItem();
        if (item.isSectionHeader) heading = item.text;
        if (item.isSectionHeader || item.isSeparator) continue;
        select.setSelectedId(item.itemID, juce::sendNotificationSync);
        const auto& current = processor.session().current();
        const double error = hostError(processor, current);
        worstError = std::max(worstError, error);
        selects = selects && error <= 1e-6 && item.text.startsWith(juce::String(current.preset.meta.name)) &&
                  select.getText() == item.text && chosen.addIfNotAlreadyThere(juce::String(current.id));
        checkLabelsFit(*editor);
        items.add(object({{"id", juce::String(current.id)}, {"text", item.text}, {"heading", heading}}));
    }

    bool topMost = true;
    const int selectBottom = editor->getLocalArea(&select, select.getLocalBounds()).getBottom();
    visitAll(*editor, [&](juce::Component& c) {
        if (&c != &select && isControl(c) && c.findParentComponentOfClass<juce::Viewport>() == nullptr)
            topMost = topMost && editor->getLocalArea(&c, c.getLocalBounds()).getY() >= selectBottom;
    });
    auto& list = control<juce::Viewport>(*editor, "paramList");
    topMost = topMost && editor->getLocalArea(&list, list.getLocalBounds()).getY() >= selectBottom;

    int paramControls = 0;
    const juce::StringArray ids = idsOf(processor);
    visitAll(list, [&](juce::Component& c) { paramControls += isControl(c) && ids.contains(c.getComponentID()) ? 1 : 0; });

    // The macro knobs. A load that does not come from the drop-down has to show as well.
    if (!processor.loadPreset(km::engine::kInitPresetId) || !showsMapping(*editor, entryOf(km::engine::kInitPresetId)) ||
        select.getText() != "Init")
        throw std::runtime_error("the editor does not follow a preset loaded elsewhere");
    if (!processor.loadPreset(kMacroPreset)) throw std::runtime_error("the macro preset does not load");
    const bool mapped = showsMapping(*editor, entryOf(kMacroPreset));
    juce::Array<juce::var> knobs;
    juce::StringArray groups;
    int enabledKnobs = 0;
    for (int m = 1; m <= 8; ++m) {
        const juce::String component = "macroKnob" + juce::String(m);
        auto& knob = control<juce::Slider>(*editor, component);
        const auto* group = knob.findParentComponentOfClass<juce::GroupComponent>();
        groups.addIfNotAlreadyThere(group != nullptr ? group->getText() : juce::String());
        const Values before = valuesOf(processor);
        const double value = knob.getValue();
        juce::StringArray moved; // the parameters this knob moves
        {
            const juce::Slider::ScopedDragNotification drag(knob);
            knob.setValue(value > 0.5 ? 0.25 : 0.75, juce::sendNotificationSync);
            const Values after = valuesOf(processor);
            for (std::size_t i = 0; i < after.size(); ++i)
                if (!juce::exactlyEqual(after[i], before[i])) moved.add(ids[static_cast<int>(i)]);
            knob.setValue(value, juce::sendNotificationSync);
        }
        enabledKnobs += knob.isEnabled() ? 1 : 0;
        knobs.add(object({{"component", component},
                          {"parameter", moved.joinIntoString(" ")},
                          {"label", labelOf(*editor, knob)},
                          {"enabled", knob.isEnabled()}}));
    }

    // One knob moved with the mouse, heard on the next hit.
    const Values firstHit = cachedKick(processor, kHit);
    if (playKick(processor, kHit) != firstHit) throw std::runtime_error("two equal hits differ");
    auto& knob = control<juce::Slider>(*editor, "macroKnob1");
    auto& parameter = processor.hostParameter(static_cast<std::size_t>(ids.indexOf("macro1")));
    const float valueBefore = parameter.getValue();
    GestureCount gestures;
    parameter.addListener(&gestures);
    dragKnob(knob, valueBefore > 0.5f ? 80.0f : -80.0f);
    parameter.removeListener(&gestures);
    const bool changesHost = std::abs(parameter.getValue() - valueBefore) > 0.05f &&
                             std::abs(knob.getValue() - static_cast<double>(parameter.getValue())) < 1e-6;
    const bool changesSound = cachedKick(processor, kHit) != firstHit;
    editor.reset();
    if (processor.onPresetChanged) throw std::runtime_error("a closed editor is still called at a preset change");

    const Cycles cycles = openAndClose(processor, 50);
    std::cout << juce::JSON::toString(object({{"mode", "editor"},
                                              {"presetItems", items},
                                              {"selectSetsPreset", selects},
                                              {"maxHostError", worstError},
                                              {"presetSelectIsTopMost", topMost},
                                              {"paramControls", paramControls},
                                              {"macroPreset", kMacroPreset},
                                              {"macroKnobs", knobs},
                                              {"macroCount", enabledKnobs},
                                              {"macroGroup", groups.joinIntoString(" | ")},
                                              {"gestureBegin", gestures.begun},
                                              {"gestureEnd", gestures.ended},
                                              {"moveChangesHost", changesHost},
                                              {"moveChangesSound", changesSound},
                                              {"mappedDisabled", mapped},
                                              {"openCloseCycles", cycles.done},
                                              {"audioAllocations", cycles.allocations}}))
              << "\n";
    return 0;
}

// ---- Render cache ----

/// What the plugin is set to: a preset, and its first macro moved or not (below 0).
struct Sound {
    std::string preset;
    float macro = -1.0f;
    bool operator==(const Sound&) const = default;
};

void setSound(KicksMachineProcessor& processor, const Sound& sound) {
    if (!processor.loadPreset(sound.preset)) throw std::runtime_error("a preset does not load: " + sound.preset);
    if (sound.macro < 0.0f) return;
    processor.hostParameter(static_cast<std::size_t>(idsOf(processor).indexOf("macro1"))).setValueNotifyingHost(sound.macro);
}

/// What one lone note 29 at full velocity must sound like, live and stored. Made without the processor
/// under test: the stored one by the reference renderer from the preset's own values, the live one by a
/// processor that has never played anything else.
struct Expected {
    Sound sound;
    Values live, stored;
};

Expected expect(const Sound& sound) {
    namespace pid = km::engine::pid;
    const auto& preset = entryOf(sound.preset).preset;
    km::engine::ParamValues base = preset.values, effective;
    if (sound.macro >= 0.0f) base.setAt(km::engine::ParamRegistry::instance().indexOf("macro1").value(), sound.macro);
    km::engine::applyMacros(preset.macros, base, effective);
    effective.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f); // D-537

    static const auto renderer = std::make_unique<km::engine::ReferenceRenderer>();
    Values render;
    km::engine::RenderReport report;
    if (!renderer->render(effective, {29, 127, 150.0, kSampleRate}, render, &report))
        throw std::runtime_error("the reference renderer refuses " + sound.preset);
    km::dsp::TruePeakLimiter limiter;
    limiter.setCeilingDb(km::engine::KickEngine::kCeilingDb);
    limiter.prepare(kSampleRate, kBlock);
    const auto delay = static_cast<std::size_t>(limiter.smoothingLatencySamples());
    const std::size_t total = (render.size() / kBlock + 2) * kBlock;
    Expected e{sound, {}, Values(total, 0.0f)};
    const auto gain = static_cast<float>(report.playbackGain);
    for (std::size_t i = 0; i < render.size(); ++i) e.stored[i + (gain > 1.0f ? 0 : delay)] = render[i] * gain;
    if (gain > 1.0f) limiter.processSmoothingOnly(e.stored.data(), total);
    limiter.processVerificationOnly(e.stored.data(), total);

    const auto fresh = std::make_unique<KicksMachineProcessor>();
    FixedTempo head;
    fresh->setPlayHead(&head);
    prepare(*fresh);
    setSound(*fresh, sound);
    e.live = playKick(*fresh, static_cast<int>(total));
    fresh->setPlayHead(nullptr);
    if (!(peak(e.live) > 0.1f && peak(e.stored) > 0.1f) || e.live == e.stored)
        throw std::runtime_error("the live and the stored kick of " + sound.preset + " cannot be told apart");
    return e;
}

/// Plays one note from silence, which must be exactly the live or the stored kick of `e`, as the engine
/// says. Returns whether it was the stored one.
bool checkNote(KicksMachineProcessor& processor, const Expected& e) {
    processor.reset();
    const auto& engine = processor.engine();
    const auto hits = engine.cacheHits(), misses = engine.cacheMisses();
    const Values kick = playKick(processor, static_cast<int>(e.live.size()));
    const bool hit = engine.cacheHits() == hits + 1;
    if (!hit && engine.cacheMisses() != misses + 1) throw std::runtime_error("a note is neither a hit nor a miss");
    if (kick != (hit ? e.stored : e.live))
        throw std::runtime_error(std::string("a ") + (hit ? "stored" : "live") + " kick is not the one of the current state: " +
                                 e.sound.preset);
    return hit;
}

/// Starts a note and leaves right after its render was asked for.
void askForRender(KicksMachineProcessor& processor, int note) {
    const auto posted = processor.engine().jobsPosted();
    juce::AudioBuffer<float> buffer(2, kBlock);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, note, juce::uint8{127}), 0);
    processor.processBlock(buffer, midi);
    if (processor.engine().jobsPosted() != posted + 1) throw std::runtime_error("a new note asks for no render");
}

int runCache() {
    juce::Random random(20261224);
    const long allocationsBefore = km::test::audioThreadAllocations();
    std::vector<Expected> expected;
    juce::Array<juce::var> list;
    FixedTempo head;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        expected.push_back(expect({entry.id}));
        if (entry.preset.macros.count > 0) expected.push_back(expect({entry.id, 0.25f}));
    }

    // A repeated note is live first and then the reference render, sample for sample.
    for (const Expected& e : expected) {
        if (e.sound.macro >= 0.0f) continue;
        const auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        prepare(*processor);
        setSound(*processor, e.sound);
        const bool liveFirst = !checkNote(*processor, e);
        int liveNotes = 0;
        const bool same = cachedKick(*processor, static_cast<int>(e.stored.size()), &liveNotes) == e.stored;
        list.add(object({{"id", juce::String(e.sound.preset)}, {"liveFirst", liveFirst}, {"hitIsReference", same && checkNote(*processor, e)}}));
        processor->setPlayHead(nullptr);
    }

    // The state changes while the render of the state before it is on its way. Every note, stored or live,
    // is the kick of the state it was played in; the late renders are found when their state comes back.
    int changes = 0, changedHits = 0, changedMisses = 0;
    {
        const auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        prepare(*processor);
        const Expected* current = nullptr;
        for (; changes < 80; ++changes) {
            const Expected* next = current;
            while (next == current) next = &expected[static_cast<std::size_t>(random.nextInt(static_cast<int>(expected.size())))];
            current = next;
            setSound(*processor, current->sound);
            ++(checkNote(*processor, *current) ? changedHits : changedMisses);
            askForRender(*processor, 40 + changes); // a job of this state is pending when the next one is set
            std::this_thread::sleep_for(std::chrono::milliseconds(random.nextInt(30)));
        }
        for (const Expected& e : expected) {
            setSound(*processor, e.sound);
            if (cachedKick(*processor, static_cast<int>(e.stored.size())) != e.stored)
                throw std::runtime_error("a stored kick is not the one of its state: " + e.sound.preset);
        }
        processor->setPlayHead(nullptr);
    }

    // Everything a host does to an instance, with a render under way; the pause moves it through the render.
    int rounds = 0;
    for (; rounds < 40; ++rounds) {
        const Expected& e = expected[static_cast<std::size_t>(rounds) % expected.size()];
        auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        prepare(*processor);
        setSound(*processor, e.sound);
        cachedKick(*processor, kBlock);
        askForRender(*processor, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(3 * (rounds / 4)));
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 0);
        bool stored = false; // whether the next note must be a hit
        switch (rounds % 4) {
        case 0: openEditor(*processor).reset(); stored = true; break;
        case 1: prepare(*processor); break;
        case 2:
            processor->releaseResources();
            processor->processBlock(buffer, midi);
            if (buffer.getMagnitude(0, kBlock) > 0.0f) throw std::runtime_error("a released plugin is not silent");
            prepare(*processor);
            break;
        default:
            processor->processBlockBypassed(buffer, midi);
            processor.reset(); // destroyed with the render under way
            continue;
        }
        if (checkNote(*processor, e) != stored) throw std::runtime_error("prepare or release keeps a stored kick, or an editor loses it");
        if (cachedKick(*processor, static_cast<int>(e.stored.size())) != e.stored)
            throw std::runtime_error("no right stored kick after prepare, release or an editor");
        processor->setPlayHead(nullptr);
    }

    std::cout << juce::JSON::toString(object(
                     {{"mode", "cache"},
                      {"presets", list},
                      {"changesDuringRender", changes},
                      {"hitsAfterChange", changedHits},
                      {"missesAfterChange", changedMisses},
                      {"lifecycleRounds", rounds},
                      {"audioAllocations", static_cast<int>(km::test::audioThreadAllocations() - allocationsBefore)}}))
              << "\n";
    return 0;
}

int saveScreenshot(const juce::String& path) {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    if (!processor->loadPreset(kMacroPreset)) throw std::runtime_error("the macro preset does not load");
    const Editor editor = openEditor(*processor);
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(path);
    file.deleteFile();
    juce::FileOutputStream out(file);
    if (!out.openedOk() ||
        !juce::PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), out))
        throw std::runtime_error("the screenshot cannot be written");
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    const juce::StringArray args(argv + 1, argc - 1);
    try {
        if (args == juce::StringArray{"--params"}) return runParams();
        if (args == juce::StringArray{"--state-roundtrip"}) return runStateRoundtrip();
        if (args == juce::StringArray{"--presets"}) return runPresets();
        if (args == juce::StringArray{"--cache"}) return runCache();
        if (args == juce::StringArray{"--editor"}) return runEditor();
        if (args.size() == 2 && args[0] == "--screenshot") return saveScreenshot(args[1]);
        if (args.size() == 3 && args[0] == "--editor" && args[1] == "--screenshot") {
            runEditor();
            return saveScreenshot(args[2]);
        }
    } catch (const std::exception& e) {
        std::cerr << "km_plugin_probe: " << e.what() << "\n";
        return 1;
    }
    std::cerr << "usage: km_plugin_probe --params | --state-roundtrip | --presets | --cache | [--editor] [--screenshot FILE.png]\n";
    return 2;
}
