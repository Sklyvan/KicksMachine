// km_plugin_probe (D-424): the plugin's processor, headless, as JSON on stdout.
//   --params            parameter IDs, latency, bus layouts and 100 blocks through the real glue
//   --state-roundtrip   save, randomise, restore, reopen every preset in a new instance, states of older
//                       versions, states a host should never send, and each state played without an
//                       editor against the bare engine (P5-PLG-004, P5-PLG-005)
//   --presets           every bundled preset through loadPreset(), and the host tempo (P5-PRE-001)
//   --cache             stored renders in the real processor: hits, changes and shutdown (P4-CCH-003, P4-CCH-004)
//   --latency           the reported latency at every rate, before and after all that must not change it (P5-PLG-003)
//   --rt-midi           blocks full of MIDI while another thread writes parameters, states and presets
//                       (P5-PLG-009); under RealtimeSanitizer every block is checked. With --plant alloc,
//                       lock or log the host's play head breaks the rules inside processBlock(): proof
//                       that the check is on
//   --editor            the interim editor, worked through its own controls (P5-PRE-001, P5-PAR-004)
//   --controls          of --editor only the controls against the host values (P5-PAR-004 rows 12 to 16):
//                       runs in sanitizer builds, which cannot count allocations
//   --startup-states DIR  writes the states of --startup: every bundled preset, and a heavy one
//   --startup RATE restore|prepare [--plant render] FILE...  time from the constructor to the first audible
//                       block for each state, in one process: the first is a cold start (P5-PRF-001). The
//                       word says what the host does first. The plant renders the kick in that path
//   --no-editor         every state played with no message loop and no window class in the process, then on
//                       a thread of its own while the message thread is stuck (P5-PLG-006). With --plant
//                       window, message or wait the host breaks that inside processBlock(): proof of the check
//   --screenshot FILE   a PNG of the editor for people; alone or after --editor
// scripts/check_plugin_probe.py compares the output with the parameter schema and the preset files. Exit
// code 1 when the glue itself misbehaves (a line on stderr says how), 2 for a bad command line.

#include "AllocCounter.h"
#include "Sha256.h"
#include "dsp/TruePeak.h"
#include "engine/BundledPresets.h"
#include "engine/HostParams.h"
#include "engine/Json.h"
#include "engine/KickEngine.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/ParamRegistry.h"
#include "engine/PluginState.h"
#include "engine/ReferenceRenderer.h"
#include "engine/StereoSettings.h"
#include "plugin/ParameterBinding.h"
#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if JUCE_LINUX
#include <malloc.h>
#endif

#if JUCE_LINUX || JUCE_WINDOWS
namespace juce::detail {
bool dispatchNextMessageOnSystemQueue(bool returnIfNoPendingMessages); // in juce_events, in no header
}
#endif

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;
constexpr int kBlocks = 100;
constexpr const char* kMacroPreset = "zaag_01";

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

/// Whether the sound of a state has a side.
bool isWide(const juce::MemoryBlock& state) {
    km::engine::PluginState read;
    if (!km::engine::loadState({static_cast<const char*>(state.getData()), state.getSize()}, read).ok)
        throw std::runtime_error("the engine does not read a state of the headless render");
    km::engine::ParamValues effective;
    km::engine::applyMacros(read.preset.macros, read.preset.values, effective);
    return km::engine::stereoSettings(effective).width > 1.0f;
}

juce::MemoryBlock stateOf(KicksMachineProcessor& p);

/// total samples of one kick through a prepared processor, blocks of `block` samples, note at `noteAt`.
/// The left channel, and the right one behind `right`. Throws when they differ without the width on, or a sample is not finite.
Values playKick(KicksMachineProcessor& processor, int total, int block = kBlock, int noteAt = 0, int velocity = 127,
                int channel = 1, Values* right = nullptr) {
    Values out;
    bool differ = false;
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
            const float left = buffer.getSample(0, i), other = buffer.getSample(1, i);
            if (!std::isfinite(left) || !std::isfinite(other)) throw std::runtime_error("a sample is not finite");
            differ = differ || !juce::exactlyEqual(left, other);
            out.push_back(left);
            if (right != nullptr) right->push_back(other);
        }
    }
    if (differ && !isWide(stateOf(processor))) throw std::runtime_error("the channels differ");
    return out;
}

/// Both channels of playKick(): the left one, then the right one.
Values playBoth(KicksMachineProcessor& processor, int total, int block = kBlock) {
    Values right;
    Values out = playKick(processor, total, block, 0, 127, 1, &right);
    out.insert(out.end(), right.begin(), right.end());
    return out;
}

/// playBoth() from silence, again and again until the note comes from the render cache. A live kick and
/// its stored render differ by design, so only two of a kind can be compared.
Values cachedKick(KicksMachineProcessor& processor, int total, int* liveNotes = nullptr) {
    for (int i = 0; i < 2000; ++i) {
        processor.reset();
        const auto hits = processor.engine().cacheHits();
        Values kick = playBoth(processor, total);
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

/// How a host's automation reads a parameter: another type or range moves every point of it.
const char* typeOf(const juce::AudioProcessorParameter& p) {
    if (dynamic_cast<const juce::AudioParameterBool*>(&p) != nullptr) return "bool";
    if (dynamic_cast<const juce::AudioParameterChoice*>(&p) != nullptr) return "choice";
    if (dynamic_cast<const juce::AudioParameterInt*>(&p) != nullptr) return "int";
    return dynamic_cast<const juce::AudioParameterFloat*>(&p) != nullptr ? "float" : "";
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
        const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(p);
        if (ranged == nullptr) throw std::runtime_error("a host parameter without a range");
        list.add(object({{"id", ranged->paramID},
                         {"versionHint", ranged->getVersionHint()},
                         {"type", typeOf(*p)},
                         {"min", ranged->convertFrom0to1(0.0f)},
                         {"max", ranged->convertFrom0to1(1.0f)},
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

juce::MemoryBlock stateOf(KicksMachineProcessor& p) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return state;
}

void restore(KicksMachineProcessor& p, const juce::MemoryBlock& state) {
    p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
}

/// What getStateInformation() wrote before version 2 (D-461).
juce::MemoryBlock oldStateOf(const KicksMachineProcessor& p) {
    juce::XmlElement xml("KicksMachineState");
    xml.setAttribute("version", 1);
    std::size_t i = 0;
    for (const auto& h : km::engine::hostParams()) {
        const auto& parameter = p.hostParameter(i++);
        auto* entry = xml.createNewChildElement("PARAM");
        entry->setAttribute("id", juce::String(h.id));
        entry->setAttribute("value", static_cast<double>(parameter.convertFrom0to1(parameter.getValue())));
    }
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary(xml, block);
    return block;
}

/// A host may load a set while it is asked for the tempo, or hold a lock then that its loading thread waits
/// for. The block has not begun for the preset loader at that point, so the restore is taken at once; one
/// made inside the block would wait a second and be refused.
void checkRestoreFromTempo() {
    struct RestoringHead final : juce::AudioPlayHead {
        std::function<void()> ask;
        juce::Optional<PositionInfo> getPosition() const override {
            ask();
            return PositionInfo{};
        }
    } head;
    const auto sourceOwner = std::make_unique<KicksMachineProcessor>();
    if (!sourceOwner->loadPreset("raw_01")) throw std::runtime_error("raw_01 does not load");
    prepare(*sourceOwner);
    playKick(*sourceOwner, kBlock); // a state names the notes played last (D-614), and the block below plays this one
    const juce::MemoryBlock saved = stateOf(*sourceOwner);
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    prepare(processor);
    int asked = 0;
    std::chrono::steady_clock::duration took{};
    head.ask = [&] {
        if (asked++ > 0) return;
        const auto start = std::chrono::steady_clock::now();
        restore(processor, saved);
        took = std::chrono::steady_clock::now() - start;
    };
    processor.setPlayHead(&head);
    playKick(processor, kBlock);
    processor.setPlayHead(nullptr);
    if (asked == 0) throw std::runtime_error("the host was not asked for the tempo");
    if (stateOf(processor) != saved) throw std::runtime_error("a restore while the host is asked for the tempo is refused");
    if (took > std::chrono::milliseconds(750)) throw std::runtime_error("a restore while the host is asked for the tempo waits");
}

void checkReopenedSets();
void checkStateFixtures();
juce::Array<juce::var> checkHeadless();

/// The state text without what P5-PAR-006 may change between a set of the new form and one of the old: the
/// format name of its preset and the macros. Both are written over with those given.
std::string withPresetFields(const juce::MemoryBlock& state, const char* format, const km::engine::json::Value& macros) {
    km::engine::json::Value root;
    if (!km::engine::json::parse({static_cast<const char*>(state.getData()), state.getSize()}, root).ok || root.get("preset") == nullptr)
        throw std::runtime_error("the plugin's state does not parse");
    km::engine::json::Value preset = *root.get("preset");
    preset.set("format", format);
    preset.set("macros", macros);
    root.set("preset", std::move(preset));
    return km::engine::json::write(root);
}

/// A version 1 set was made when Init had no knobs (P5-PAR-006 rows 2 and 9). `processor` has just restored
/// `old`, which holds the values of `state`, a set of the new form.
void checkOldFormRestored(KicksMachineProcessor& processor, juce::Random& random, const juce::MemoryBlock& state,
                          const juce::MemoryBlock& old) {
    const auto session = processor.session();
    if (session.macroCount() != 0 || session.current().id != km::engine::kInitPresetId || session.isOwnCopy())
        throw std::runtime_error("a version 1 set does not open as Init without knobs");

    const juce::MemoryBlock next = stateOf(processor);
    km::engine::json::Value written;
    if (!km::engine::json::parse({static_cast<const char*>(state.getData()), state.getSize()}, written).ok)
        throw std::runtime_error("the plugin's state does not parse");
    const auto* preset = written.get("preset");
    if (preset == nullptr || preset->get("format") == nullptr || preset->get("macros") == nullptr ||
        preset->get("format")->asString() != km::engine::kPresetFormatAdding || preset->get("macros")->size() != 4)
        throw std::runtime_error("the set of the new form does not hold Init's four knobs");
    const std::string wanted = withPresetFields(state, km::engine::kPresetFormat, km::engine::json::Value::array());
    if (std::string(static_cast<const char*>(next.getData()), next.getSize()) != wanted)
        throw std::runtime_error("a version 1 set is saved again with more changed than the macros and the format name");
    randomise(processor, random);
    restore(processor, next);
    if (stateOf(processor) != next) throw std::runtime_error("a version 1 set saved again is not saved byte for byte");

    // The sound it had: the same values with no macro at all.
    km::engine::PluginState bare;
    if (!km::engine::loadState({static_cast<const char*>(state.getData()), state.getSize()}, bare).ok)
        throw std::runtime_error("the engine does not read the plugin's state");
    bare.preset.macros = {};
    bare.loaded.reset();
    const std::string text = km::engine::saveState(bare);
    constexpr int kHit = static_cast<int>(kSampleRate) / 2;
    const auto kickOf = [](const juce::MemoryBlock& data) {
        const auto instance = std::make_unique<KicksMachineProcessor>();
        restore(*instance, data);
        prepare(*instance); // empties the render cache: the kick is live
        return playBoth(*instance, kHit);
    };
    const Values before = kickOf(juce::MemoryBlock(text.data(), text.size()));
    if (!(peak(before) > 1e-5f)) throw std::runtime_error("the kick of a version 1 set is silent");
    if (kickOf(state) == before) throw std::runtime_error("the knobs of the new form are not heard: the comparison proves nothing");
    if (kickOf(old) != before) throw std::runtime_error("a version 1 set does not sound as it did");
}

int runStateRoundtrip() {
    checkLargestError();
    juce::Random random(20261222);
    const auto processorOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& processor = *processorOwner;
    randomise(processor, random);
    const Values saved = valuesOf(processor);
    const juce::MemoryBlock state = stateOf(processor), old = oldStateOf(processor);
    double roundTrip = 0.0;
    for (const auto* version : {&state, &old}) {
        randomise(processor, random);
        if (largestError(saved, valuesOf(processor)) < 0.5) throw std::runtime_error("randomising changed nothing");
        restore(processor, *version);
        roundTrip = std::max(roundTrip, largestError(saved, valuesOf(processor)));
        if (version == &state && stateOf(processor) != state) throw std::runtime_error("a restored state is not saved byte for byte");
    }
    checkOldFormRestored(processor, random, state, old);
    const juce::Array<juce::var> headless = checkHeadless(); // first: no editor was open in this process
    checkReopenedSets();
    checkStateFixtures();
    checkRestoreFromTempo();

    // A new instance keeps its defaults, and one with a preset and values far from them keeps those
    // (D-540). One entry per name: the checker reads one, so an input tried in several sizes reports its
    // worst.
    juce::Array<juce::var> bad;
    const auto freshOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& fresh = *freshOwner;
    const auto usedOwner = std::make_unique<KicksMachineProcessor>();
    KicksMachineProcessor& used = *usedOwner;
    if (!used.loadPreset("zaag_01")) throw std::runtime_error("the preset to keep does not load");
    randomise(used, random);
    const Values usedValues = valuesOf(used);
    const juce::MemoryBlock usedState = stateOf(used);
    auto errorFromDefault = [&](const juce::MemoryBlock& data) {
        restore(used, data);
        if (valuesOf(used) != usedValues || stateOf(used) != usedState)
            throw std::runtime_error("a bad state changes an instance in use");
        restore(fresh, data);
        return largestError(valuesOf(fresh), defaultsOf(fresh));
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
    for (const auto* whole : {&state, &old}) // JSON is whole without its last line break
        for (std::size_t cut = whole == &state ? 2 : 1; cut < whole->getSize(); cut += cut < 32 ? 1 : 211)
            worstCut = std::max(worstCut, errorFromDefault(juce::MemoryBlock(whole->getData(), whole->getSize() - cut)));
    report("truncated", state.getSize() - 2, worstCut);
    tryBad("header only", juce::MemoryBlock(old.getData(), 8));
    tryBad("random", noise(4096));
    tryBad("large", noise(10 * 1024 * 1024));
    juce::MemoryBlock headed = noise(10 * 1024 * 1024); // the right magic number and length, then noise
    headed.copyFrom(old.getData(), 0, 4);
    const juce::uint32 length = juce::ByteOrder::swapIfBigEndian(static_cast<juce::uint32>(headed.getSize() - 9));
    headed.copyFrom(&length, 4, 4);
    tryBad("large with a valid header", headed);

    // Text edits of a good state of version 1: the entry they touch falls back, the rest loads.
    auto edited = [&](const std::function<void(juce::XmlElement&)>& edit) {
        auto xml = juce::AudioProcessor::getXmlFromBinary(old.getData(), static_cast<int>(old.getSize()));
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
                                              {"headless", headless},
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
    const juce::MemoryBlock state = stateOf(*processor);
    processor->loadPreset("zaag_01");
    if (blocksInBetween) playKick(*processor, 4 * kBlock, kBlock, 4 * kBlock);
    restore(*processor, state);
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

/// Every preset, with its knobs moved, saved and opened in an instance that never had an editor: the same
/// name, macro positions, bytes and samples, and no gesture for the host to record. Also when the state
/// comes before the first prepareToPlay(), from another thread, or before a change of the sample rate.
void checkReopenedSets() {
    constexpr int kHit = static_cast<int>(kSampleRate) / 2;
    auto prepareAt = [](KicksMachineProcessor& p, double rate) {
        p.setRateAndBufferSizeDetails(rate, kBlock);
        p.prepareToPlay(rate, kBlock);
    };
    // The macro preset with one value moved: no state below is this one.
    const auto moved = std::make_unique<KicksMachineProcessor>();
    if (!moved->loadPreset(kMacroPreset)) throw std::runtime_error("the macro preset does not load");
    moved->hostParameter(static_cast<std::size_t>(idsOf(*moved).indexOf("punch.fine"))).setValueNotifyingHost(0.9f);
    const juce::MemoryBlock other = stateOf(*moved);
    prepareAt(*moved, kSampleRate);
    const Values otherHit = playBoth(*moved, kHit);
    if (peak(otherHit) <= 0.1f) throw std::runtime_error("the moved preset is silent");
    Values init;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        auto saving = std::make_unique<KicksMachineProcessor>();
        if (!saving->loadPreset(entry.id)) throw std::runtime_error("the preset to save does not load");
        const juce::StringArray ids = idsOf(*saving);
        for (int m = 1; m <= 8; ++m)
            saving->hostParameter(static_cast<std::size_t>(ids.indexOf("macro" + juce::String(m))))
                .setValueNotifyingHost(0.1f * static_cast<float>(m));
        prepareAt(*saving, 96000.0);
        const Values at96 = playBoth(*saving, kHit);
        prepareAt(*saving, kSampleRate);
        const Values hit = playBoth(*saving, kHit); // live: prepareToPlay() empties the cache
        const Values stored = cachedKick(*saving, kHit);
        if (stored == hit || hit == otherHit) throw std::runtime_error("the live and the stored kick cannot be told apart: " + entry.id);
        if (entry.id == km::engine::kInitPresetId) init = hit;
        else if (hit == init) throw std::runtime_error("a preset sounds like Init: " + entry.id);
        const Values values = valuesOf(*saving);
        const juce::MemoryBlock state = stateOf(*saving);

        const auto opened = std::make_unique<KicksMachineProcessor>();
        std::vector<GestureWatch> watches(values.size());
        const Values before = valuesOf(*opened);
        for (std::size_t i = 0; i < watches.size(); ++i) opened->hostParameter(i).addListener(&watches[i]);
        std::thread([&] { restore(*opened, state); }).join();
        for (std::size_t i = 0; i < watches.size(); ++i) {
            opened->hostParameter(i).removeListener(&watches[i]);
            if (watches[i].gestures != 0 || watches[i].inside != 0 ||
                watches[i].outside != (juce::exactlyEqual(before[i], values[i]) ? 0 : 1))
                throw std::runtime_error("a restore writes the host parameters like a user: " + entry.id);
        }
        const auto session = opened->session();
        if (session.current().id != entry.id || session.current().preset.meta.name != entry.preset.meta.name)
            throw std::runtime_error("a reopened set shows another preset than " + entry.id);
        if (valuesOf(*opened) != values || stateOf(*opened) != state)
            throw std::runtime_error("a reopened set has other values: " + entry.id);
        prepareAt(*opened, 44100.0);
        playKick(*opened, kBlock);
        prepareAt(*opened, 96000.0);
        if (playBoth(*opened, kHit) != at96) throw std::runtime_error("a reopened set sounds different at 96 kHz: " + entry.id);
        prepareAt(*opened, kSampleRate);
        if (playBoth(*opened, kHit) != hit) throw std::runtime_error("a reopened set sounds different: " + entry.id);
        restore(*opened, state); // undo in a running session
        prepareAt(*opened, kSampleRate); // the kick before is longer than kHit
        if (playBoth(*opened, kHit) != hit) throw std::runtime_error("the same state again sounds different: " + entry.id);
        if (cachedKick(*opened, kHit) != stored) throw std::runtime_error("a reopened set stores another kick: " + entry.id);
        // Another state and back, with no prepareToPlay() that would empty the cache.
        restore(*opened, other);
        opened->reset();
        const auto hits = opened->engine().cacheHits();
        if (playBoth(*opened, kHit) != otherHit || opened->engine().cacheHits() != hits)
            throw std::runtime_error("a restored state plays a stored kick of the state before: " + entry.id);
        saving.reset(); // else the pool shares its render, and none is made anew
        restore(*opened, state);
        opened->reset();
        // BRIEF 9b: a restore empties the cache (D-613). The render made anew is the one from before.
        const auto hitsBefore = opened->engine().cacheHits();
        if (playBoth(*opened, kHit) != hit || opened->engine().cacheHits() != hitsBefore)
            throw std::runtime_error("a restore keeps a stored kick: " + entry.id);
        if (cachedKick(*opened, kHit) != stored) throw std::runtime_error("a state that returns gets another stored kick: " + entry.id);
        if (opened->getActiveEditor() != nullptr) throw std::runtime_error("a restore opens the editor");
    }
}

/// The states of earlier releases (P5-PAR-005 row 4). Next to each stands <name>.expected.json.
juce::Array<juce::File> frozenStates() {
    juce::Array<juce::File> files;
    for (const auto& file : juce::File(KM_FROZEN_DIR).getChildFile("state").findChildFiles(juce::File::findFiles, false))
        if (!file.getFileName().endsWith(".expected.json")) files.add(file);
    if (files.size() < 2) throw std::runtime_error("the frozen states are missing");
    return files;
}

/// The frozen states, with the values each must give.
void checkStateFixtures() {
    for (const auto& file : frozenStates()) {
        juce::MemoryBlock state;
        km::engine::json::Value expected;
        if (!file.loadFileAsData(state) ||
            !km::engine::json::parse(file.withFileExtension(".expected.json").loadFileAsString().toStdString(), expected).ok)
            throw std::runtime_error("a state fixture cannot be read");
        const auto processor = std::make_unique<KicksMachineProcessor>();
        restore(*processor, state);
        std::size_t i = 0, compared = 0;
        for (const auto& p : km::engine::hostParams()) {
            const auto& parameter = processor->hostParameter(i++);
            const auto* want = expected.get(p.id);
            if (want == nullptr) continue;
            ++compared;
            if (std::abs(parameter.getValue() - km::engine::hostToNormalised(p, static_cast<float>(want->asNumber()))) > 1e-6f)
                throw std::runtime_error("an old state gives another value: " + p.id);
        }
        if (compared < 100) throw std::runtime_error("a state fixture expects next to nothing");
    }
}

int runPresets() {
    checkLoadGestures();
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

/// Whether every parameter list entry and macro knob shows what the preset maps. A setting mapping locks its
/// row and names its macro there; adding mappings leave the row free (P5-PAR-006 row 13).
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
            for (std::size_t t = 0; t < macros.macros[m].targetCount; ++t) {
                const km::engine::MacroTarget& target = macros.macros[m].targets[t];
                if (target.param == registry[p.index].id && target.mode == km::engine::MacroMode::Set)
                    wanted = "macro: " + juce::String(std::string(macros.macros[m].name()));
            }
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

/// The macro row of a new window that stays open while every preset is loaded (P7-UI-010): the knobs of the
/// preset, 4 to 8, named by it, and a double click goes back to the value of the preset.
void checkMacroRow() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    const Editor editor = openEditor(*processor);
    const juce::StringArray ids = idsOf(*processor);
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        if (!processor->loadPreset(entry.id)) throw std::runtime_error("a preset does not load");
        const auto fail = [&](const std::string& what) { throw std::runtime_error("the macro row of " + entry.id + ": " + what); };
        const auto& macros = entry.preset.macros;
        std::size_t shown = 0;
        for (std::size_t m = 0; m < km::engine::kMaxMacros; ++m) {
            auto& knob = control<juce::Slider>(*editor, "macroKnob" + juce::String(m + 1));
            if (knob.isVisible() != (m < macros.count)) fail("a knob without a macro shows, or one with a macro does not");
            if (!knob.isVisible()) continue;
            ++shown;
            if (knob.getTitle() != juce::String(m + 1) + " " + juce::String(std::string(macros.macros[m].name()))) fail("a wrong name");
            auto& parameter = processor->hostParameter(static_cast<std::size_t>(ids.indexOf("macro" + juce::String(m + 1))));
            const float saved = parameter.getValue();
            parameter.setValueNotifyingHost(saved > 0.5f ? 0.1f : 0.9f);
            dynamic_cast<KicksMachineEditor&>(*editor).showParameters();
            const auto middle = knob.getLocalBounds().getCentre().toFloat();
            const auto now = juce::Time::getCurrentTime();
            knob.mouseDoubleClick({juce::Desktop::getInstance().getMainMouseSource(), middle, juce::ModifierKeys::leftButtonModifier, 0.0f,
                                   0.0f, 0.0f, 0.0f, 0.0f, &knob, &knob, now, middle, now, 2, false});
            if (std::abs(parameter.getValue() - saved) > 1e-3f) fail("a double click does not lead back to the preset");
            if (knob.getTextFromValue(knob.getValue()) != juce::String(juce::roundToInt(100.0f * saved))) fail("a wrong number");
            // The same knob bound to its parameter: Ctrl for a tenth, a trackpad's small moves, a number out of range.
            constexpr int fine = juce::ModifierKeys::commandModifier;
            parameter.setValueNotifyingHost(0.4f);
            dynamic_cast<KicksMachineEditor&>(*editor).showParameters();
            const auto event = [&](juce::Point<float> at, int mods, juce::Time when) {
                return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(mods), 0.0f, 0.0f, 0.0f,
                                        0.0f, 0.0f, &knob, &knob, when, middle, now, 1, at != middle);
            };
            knob.mouseDown(event(middle, juce::ModifierKeys::leftButtonModifier | fine, now));
            knob.mouseDrag(event(middle.translated(0.0f, -100.0f), juce::ModifierKeys::leftButtonModifier | fine, now));
            knob.mouseUp(event(middle.translated(0.0f, -100.0f), juce::ModifierKeys::leftButtonModifier | fine, now));
            if (std::abs(parameter.getValue() - 0.44f) > 1.1e-3f) fail("a fine drag is not a tenth");
            for (int i = 1; i <= 100; ++i)
                knob.mouseWheelMove(event(middle, fine, now + juce::RelativeTime::milliseconds(i)), {0.0f, 0.01f, false, false, false});
            if (std::abs(parameter.getValue() - 0.455f) > 1.1e-3f) fail("small fine wheel moves are lost");
            knob.showTextBox();
            for (auto* child : knob.getChildren())
                if (auto* number = dynamic_cast<juce::Label*>(child); number != nullptr && number->getCurrentTextEditor() != nullptr) {
                    number->getCurrentTextEditor()->setText("150", false);
                    number->hideEditor(false);
                    if (!juce::exactlyEqual(parameter.getValue(), 1.0f) || number->getText() != "100") fail("150 is not shown as 100");
                }
        }
        if (shown < 4 || shown > 8) fail("not 4 to 8 knobs");
    }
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

#if JUCE_LINUX || JUCE_WINDOWS // a console program has no message loop on macOS
/// Delivers messages until `done`, for ten seconds at most; whether it is. Not runDispatchLoop(): its end
/// is final, no message is posted after it.
template <typename Done> bool pumpUntil(const Done& done) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done() && std::chrono::steady_clock::now() < end)
        if (!juce::detail::dispatchNextMessageOnSystemQueue(true)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return done();
}
#endif

/// The open editor follows a restore, from this thread and from another one, and names a preset that this
/// release has changed without selecting its successor.
void checkEditorFollowsRestore() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    if (!processor->loadPreset(kMacroPreset)) throw std::runtime_error("the macro preset does not load");
    const juce::MemoryBlock state = stateOf(*processor);
    km::engine::PluginState revised;
    if (!km::engine::loadState({static_cast<const char*>(state.getData()), state.getSize()}, revised).ok)
        throw std::runtime_error("the engine does not read the plugin's state");
    // As if this release had changed one host value of the preset.
    const auto level = km::engine::ParamRegistry::instance().indexOf("tail.level");
    revised.preset.values.setAt(*level, revised.preset.values.at(*level) - 1.5f);
    revised.loaded.reset();
    const std::string text = km::engine::saveState(revised);

    const Editor editor = openEditor(*processor);
    auto& select = control<juce::ComboBox>(*editor, "presetSelect");
    const juce::String listed = select.getText();
    // A moved knob is not a changed preset, neither now nor after reopening.
    processor->hostParameter(static_cast<std::size_t>(idsOf(*processor).indexOf("macro1"))).setValueNotifyingHost(0.12f);
    restore(*processor, stateOf(*processor));
    if (select.getText() != listed) throw std::runtime_error("a moved knob changes the name of the preset");
    processor->loadPreset(km::engine::kInitPresetId);
    restore(*processor, state);
    if (select.getText() != listed || !showsMapping(*editor, entryOf(kMacroPreset)))
        throw std::runtime_error("the editor does not follow a restore");
    restore(*processor, juce::MemoryBlock(text.data(), text.size()));
    const auto own = processor->session();
    if (select.getText() != juce::String(revised.preset.meta.name) + " (as saved)" || select.getSelectedItemIndex() != -1 ||
        !showsMapping(*editor, own.current()))
        throw std::runtime_error("the editor does not show a preset that was changed since");
    checkLabelsFit(*editor);
    for (int i = 0; i < select.getNumItems(); ++i)
        if (select.getItemText(i) == listed) select.setSelectedItemIndex(i, juce::sendNotificationSync);
    if (select.getText() != listed || !showsMapping(*editor, entryOf(kMacroPreset)))
        throw std::runtime_error("the changed preset cannot be chosen again");
#if JUCE_LINUX || JUCE_WINDOWS
    processor->loadPreset(km::engine::kInitPresetId);
    std::thread([&] { restore(*processor, state); }).join();
    if (!pumpUntil([&] { return select.getText() == listed; }) || !showsMapping(*editor, entryOf(kMacroPreset)))
        throw std::runtime_error("the editor does not follow a restore on another thread");
#endif
}

/// Whether a macro of the preset sets the parameter, and whether one adds to it.
std::pair<bool, bool> setsAndAdds(const km::engine::MacroSet& macros, const char* key) {
    const auto& registry = km::engine::ParamRegistry::instance();
    const auto id = registry[*registry.indexOf(key)].id;
    std::pair<bool, bool> kinds{false, false};
    for (std::size_t m = 0; m < macros.count; ++m)
        for (std::size_t t = 0; t < macros.macros[m].targetCount; ++t)
            if (macros.macros[m].targets[t].param == id)
                (macros.macros[m].targets[t].mode == km::engine::MacroMode::Set ? kinds.first : kinds.second) = true;
    return kinds;
}

/// The three kinds of mapped row (P5-PAR-006 row 13): only added to (Init), only set (a bundled preset), and
/// both, which no listed preset has, so a saved set gives it. A row with both is locked by the setting macro,
/// also when the adding one comes first.
void checkRowsOfEveryKind() {
    const auto require = [](bool right, const char* what) {
        if (!right) throw std::runtime_error(std::string("the rows of the mappings: ") + what);
    };
    const std::pair<bool, bool> setOnly{true, false}, addOnly{false, true}, both{true, true};
    for (const char* key : {"punch.pitchStart", "tail.level", "busClip.drive", "tail.ampHold"})
        require(setsAndAdds(entryOf(km::engine::kInitPresetId).preset.macros, key) == addOnly, "Init no longer only adds");
    require(setsAndAdds(entryOf(kMacroPreset).preset.macros, "tail.level") == setOnly, "the macro preset no longer sets");

    const auto processor = std::make_unique<KicksMachineProcessor>();
    require(processor->loadPreset(kMacroPreset), "the macro preset does not load");
    const juce::MemoryBlock state = stateOf(*processor);
    km::engine::PluginState mixed;
    require(km::engine::loadState({static_cast<const char*>(state.getData()), state.getSize()}, mixed).ok,
            "the engine does not read the plugin's state");
    // In zaag_01 the first macro sets tail.level and the second busClip.drive; nothing sets punch.level.
    const auto& registry = km::engine::ParamRegistry::instance();
    const auto add = [&](std::size_t macro, const char* key, float from, float to) {
        const km::engine::MacroTarget target{registry[*registry.indexOf(key)].id, from, to, 0.0f, km::engine::MacroMode::Add};
        require(mixed.preset.macros.macros[macro].addTarget(target), "a macro of the macro preset is full");
    };
    add(0, "busClip.drive", 6.0f, 24.0f);
    add(0, "punch.level", -6.0f, 0.0f);
    add(1, "tail.level", -3.0f, 6.0f);
    mixed.loaded.reset();
    const std::string text = km::engine::saveState(mixed);

    const Editor editor = openEditor(*processor);
    restore(*processor, juce::MemoryBlock(text.data(), text.size()));
    const auto own = processor->session();
    require(setsAndAdds(own.current().preset.macros, "busClip.drive") == both &&
                setsAndAdds(own.current().preset.macros, "tail.level") == both &&
                setsAndAdds(own.current().preset.macros, "punch.level") == addOnly,
            "the restored set has lost a kind of mapping");
    require(showsMapping(*editor, own.current()), "a row is locked or free against its mappings");
}

/// A set from before Init had knobs says so in the window, and Init can be chosen from the list there: a drop-down
/// that shows Init as selected would not tell anybody when it is chosen again.
void checkOldInitInWindow() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    const Editor editor = openEditor(*processor);
    auto& presets = control<juce::ComboBox>(*editor, "presetSelect");
    const juce::String init = presets.getText();
    restore(*processor, oldStateOf(*processor));
    if (processor->session().macroCount() != 0 || presets.getText() != init + " (as saved)")
        throw std::runtime_error("the window does not tell an old Init from the one with knobs");
    presets.setSelectedItemIndex(0, juce::sendNotificationSync);
    if (processor->session().macroCount() != 4 || presets.getText() != init)
        throw std::runtime_error("choosing Init from the list does not give the knobs");
}

// ---- The controls and the host parameters (P5-PAR-004 rows 12 to 17, D-580) ----

void require(bool right, const std::string& what) {
    if (!right) throw std::runtime_error("the controls: " + what);
}

/// What the window does as the display refreshes.
void tick(juce::AudioProcessorEditor& editor) { dynamic_cast<KicksMachineEditor&>(editor).showParameters(); }

juce::Component& rowControl(juce::Component& editor, const juce::String& id) {
    juce::Component* found = nullptr;
    visitAll(control<juce::Viewport>(editor, "paramList"), [&](juce::Component& c) {
        if (isControl(c) && c.getComponentID() == id) found = &c;
    });
    require(found != nullptr, "no row for " + id.toStdString());
    return *found;
}

/// The first parameter whose control does not show its value; empty when all do. Compared as each control
/// shows it: the legal value next to it, the item, on or off.
juce::String wrongControl(juce::Component& editor, const KicksMachineProcessor& processor) {
    const juce::StringArray ids = idsOf(processor);
    juce::String wrong;
    const auto check = [&](juce::Component& c, const juce::RangedAudioParameter& p, const juce::String& name) {
        const float value = p.getValue();
        bool right = false;
        if (const auto* slider = dynamic_cast<juce::Slider*>(&c)) {
            const auto range = p.getNormalisableRange();
            right = std::abs(slider->getValue() - static_cast<double>(range.snapToLegalValue(p.convertFrom0to1(value)))) <=
                    1e-6 * static_cast<double>(range.end - range.start);
        } else if (const auto* box = dynamic_cast<juce::ComboBox*>(&c))
            right = box->getSelectedItemIndex() == juce::roundToInt(value * static_cast<float>(box->getNumItems() - 1));
        else if (const auto* button = dynamic_cast<juce::Button*>(&c)) right = button->getToggleState() == (value >= 0.5f);
        if (!right && wrong.isEmpty()) wrong = name;
    };
    for (int i = 0; i < ids.size(); ++i) check(rowControl(editor, ids[i]), processor.hostParameter(static_cast<std::size_t>(i)), ids[i]);
    for (int m = 1; m <= 8; ++m)
        check(control<juce::Slider>(editor, "macroKnob" + juce::String(m)),
              processor.hostParameter(static_cast<std::size_t>(ids.indexOf("macro" + juce::String(m)))), "macroKnob" + juce::String(m));
    return wrong;
}

/// Follows every parameter as a host does.
struct WatchAll {
    explicit WatchAll(const KicksMachineProcessor& p) : watches(p.getParameters().size()) {
        for (std::size_t i = 0; i < idsOf(p).size(); ++i) parameters.push_back(&p.hostParameter(i));
        for (std::size_t i = 0; i < parameters.size(); ++i) parameters[i]->addListener(&watches[i]);
    }
    ~WatchAll() {
        for (std::size_t i = 0; i < parameters.size(); ++i) parameters[i]->removeListener(&watches[i]);
    }
    int gestures() const { return count(&GestureWatch::gestures); }
    int changes() const { return count(&GestureWatch::inside) + count(&GestureWatch::outside); }
    /// One gesture, closed, with every change inside it.
    bool oneGesture() const {
        return gestures() == 1 && count(&GestureWatch::outside) == 0 &&
               std::all_of(watches.begin(), watches.end(), [](const GestureWatch& w) { return w.balanced && !w.open; });
    }
    int count(int GestureWatch::*field) const {
        int sum = 0;
        for (const auto& w : watches) sum += w.*field;
        return sum;
    }
    std::vector<juce::RangedAudioParameter*> parameters;
    std::vector<GestureWatch> watches;
    JUCE_DECLARE_NON_COPYABLE(WatchAll)
};

juce::MouseEvent mouseAt(juce::Component& c, juce::Point<float> at, juce::Point<float> from, int clicks = 1,
                         int buttons = juce::ModifierKeys::leftButtonModifier) {
    const auto now = juce::Time::getCurrentTime();
    return {juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(buttons), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            &c, &c, now, from, now, clicks, at != from};
}

juce::Label& textBoxOf(juce::Slider& slider) {
    for (auto* child : slider.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child)) return *label;
    throw std::runtime_error("the controls: a slider has no text box");
}

/// Host automation, presets and restores show; showing them changes nothing.
void checkControlsFollow() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    const Editor editor = openEditor(*processor);
    require(wrongControl(*editor, *processor).isEmpty(), "a new window does not show the host values");
    juce::Random random(77);
    for (int round = 0; round < 20; ++round) {
        std::thread([&] { randomise(*processor, random); }).join(); // as a host does: any value, any thread
        const Values set = valuesOf(*processor);
        const WatchAll watch(*processor);
        for (int i = 0; i < 5; ++i) tick(*editor);
        const juce::String wrong = wrongControl(*editor, *processor);
        require(wrong.isEmpty(), "automation does not show: " + wrong.toStdString());
        require(valuesOf(*processor) == set && watch.changes() == 0 && watch.gestures() == 0, "showing a value changes one");
    }
    // Nothing to show: no work, no memory.
    double best = 1e9;
    const long before = km::test::audioThreadAllocations();
    for (int i = 0; i < 200; ++i) {
        const km::test::AudioThreadScope scope;
        const auto start = std::chrono::steady_clock::now();
        tick(*editor);
        best = std::min(best, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
    }
    require(km::test::audioThreadAllocations() == before, "a tick with nothing new allocates");
    std::cerr << "a tick of the idle window: " << best << " us\n";
    // Loads and restores show at once, without a tick.
    const juce::MemoryBlock undo = stateOf(*processor);
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        require(processor->loadPreset(entry.id), "a preset does not load");
        require(wrongControl(*editor, *processor).isEmpty(), "a loaded preset does not show");
    }
    restore(*processor, undo);
    require(wrongControl(*editor, *processor).isEmpty(), "an undone load does not show");
}

/// P5-PAR-006 row 17 (D-710): until a note is played the display shows the kick on the home note of its preset,
/// on F0 (29) without one, and on the played note after that.
void checkHomeNote() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    require(processor->loadPreset("raw_01"), "raw_01 does not load");
    prepare(*processor);
    Editor editor = openEditor(*processor);
    /// Whether the display comes to this note and is still there once nothing is on its way any more.
    const auto shows = [&](int note) {
        auto& plot = control<km::ui::KickDisplay>(*editor, "kickDisplay").plot();
        const auto look = [&] {
            tick(*editor);
            dynamic_cast<KicksMachineEditor&>(*editor).showKick();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        };
        for (int i = 0; i < 150; ++i) look();
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while ((plot.kick().lengthMs <= 0.0 || plot.kick().note != note) && std::chrono::steady_clock::now() < end) look();
        return plot.kick().lengthMs > 0.0 && plot.kick().note == note;
    };
    require(!processor->session().current().preset.meta.homeNote.has_value(), "raw_01 has a home note");
    require(shows(29), "a preset without a home note is not shown on F0");

    // States made before any note: a set of the user's own, with and without a home note.
    const auto stateWith = [&](std::optional<int> note) {
        const juce::MemoryBlock saved = stateOf(*processor);
        km::engine::PluginState state;
        require(km::engine::loadState({static_cast<const char*>(saved.getData()), saved.getSize()}, state).ok, "no state");
        state.preset.meta.name = "Mine"; // not the preset of the list: the set brings its own note
        state.preset.meta.homeNote = note;
        const std::string bytes = km::engine::saveState(state);
        return juce::MemoryBlock(bytes.data(), bytes.size());
    };
    const juce::MemoryBlock high = stateWith(40), none = stateWith(std::nullopt);

    const km::engine::PresetEntry* listed = nullptr;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries())
        if (listed == nullptr && entry.preset.meta.homeNote && *entry.preset.meta.homeNote != 29) listed = &entry;
    require(listed != nullptr, "no bundled preset has a home note other than F0");
    const int home = *listed->preset.meta.homeNote;

    require(processor->loadPreset(listed->id), "a preset does not load");
    require(shows(home), "a preset with a home note is not shown on it");
    require(processor->loadPreset("raw_01"), "raw_01 does not load");
    require(shows(29), "after a preset with a home note, one without is not shown on F0");
    restore(*processor, high);
    require(shows(40), "a restored set is not shown on its home note");
    editor.reset();
    editor = openEditor(*processor);
    require(shows(40), "a new window does not show the home note");
    restore(*processor, none);
    require(shows(29), "a restored set without a home note is not shown on F0");

    juce::AudioBuffer<float> buffer(2, kBlock);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 33, juce::uint8{127}), 0);
    processor->processBlock(buffer, midi);
    require(shows(33), "the display does not follow the first note");
    require(processor->loadPreset(listed->id), "a preset does not load");
    require(shows(33), "a home note takes the place of the played note");
    require(processor->loadPreset("raw_01"), "raw_01 does not load");
    require(shows(33), "a preset without a home note takes the place of the played note");
}

/// The kick in the middle of the window (P7-UI-005): the one that the next note plays, and no work for it
/// while nothing about it changes.
void checkKickDisplay() {
    checkHomeNote();
    const auto processor = std::make_unique<KicksMachineProcessor>();
    require(processor->loadPreset("raw_01"), "raw_01 does not load");
    prepare(*processor);
    Editor editor = openEditor(*processor);
    auto& display = control<km::ui::KickDisplay>(*editor, "kickDisplay");
    const auto& plot = display.plot();
    const auto draw = [&] { (void)editor->createComponentSnapshot(editor->getLocalBounds()); };
    const auto look = [&] {
        tick(*editor);
        dynamic_cast<KicksMachineEditor&>(*editor).showKick();
    };
    /// Refreshes until the kick on show is this one.
    const auto comes = [&](const auto& right) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < end) {
            look();
            if (right(plot.kick())) {
                draw();
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    const auto settle = [&] { // whatever is still on its way
        for (int i = 0; i < 150; ++i) {
            look();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        draw();
    };
    require(comes([](const auto& k) { return std::abs(k.lengthMs - 460.0) < 0.1; }), "a new window shows no kick");
    require(plot.kick().note == 29, "before the first note the display does not show F0");

    FixedTempo head;
    processor->setPlayHead(&head);
    juce::AudioBuffer<float> buffer(2, kBlock);
    const auto play = [&](int note) {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, note, juce::uint8{127}), 0);
        processor->processBlock(buffer, midi);
    };
    for (const int note : {33, 29}) {
        play(note);
        require(comes([note](const auto& k) { return k.note == note; }), "the display does not follow the note");
    }
    settle();

    int waves = plot.wavesDrawn();
    for (int i = 0; i < 100; ++i) {
        play(29);
        look();
        draw();
    }
    settle();
    require(plot.wavesDrawn() == waves, "a note without a new render draws the waveform again");
    const auto slotOf = [&](const char* id) { return static_cast<std::size_t>(idsOf(*processor).indexOf(id)); };
    processor->hostParameter(slotOf("master.gain")).setValueNotifyingHost(0.3f);
    settle();
    require(plot.wavesDrawn() == waves, "the master gain draws the waveform again");

    // What a note plays, macros and host values included.
    juce::Random random(505);
    for (const char* id : {"zaag_02", "raw_01"}) {
        require(processor->loadPreset(id), "a preset does not load");
        randomise(*processor, random);
        settle();
        std::vector<float> host(km::engine::hostParams().size());
        processor->readHostParameters(host.data());
        const auto session = processor->session();
        km::engine::ParamValues base = session.current().preset.values, played;
        for (std::size_t i = 0; i < host.size(); ++i)
            base.set(km::engine::ParamRegistry::instance()[km::engine::hostParams()[i].index].id, host[i]);
        km::engine::KickEngine::playedValues(session.current().preset.macros, base, played);
        const auto right = km::ui::pictureOf(played, 29, processor->hostBpm(), plot.kick().high.size());
        const auto& shown = plot.kick();
        require(std::abs(shown.lengthMs - right.lengthMs) < 1e-6 && shown.high == right.high && shown.low == right.low &&
                    std::abs(shown.punchEndMs - right.punchEndMs) < 1e-6,
                "the display shows another kick than the next note plays");
        require(plot.wavesDrawn() > waves, "a new kick is not drawn");
        waves = plot.wavesDrawn();
    }

    const long before = km::test::audioThreadAllocations();
    {
        const km::test::AudioThreadScope scope;
        for (int i = 0; i < 200; ++i) look();
    }
    require(km::test::audioThreadAllocations() == before, "looking for a new kick allocates");

#if JUCE_LINUX
    // What the open window holds, seen as what closing it gives back; the pool keeps its renderer meanwhile.
    // The engine may take 59.5 of the 64 MB (D-539), the processor 0.3: the rest is for the window, also on
    // a screen with twice the pixels.
    const auto held = [] {
        const auto info = mallinfo2();
        return static_cast<double>(info.uordblks + info.hblkhd) / 1.0e6;
    };
    for (const float scale : {1.0f, 2.0f}) {
        if (editor == nullptr) editor = openEditor(*processor);
        auto& plotNow = control<km::ui::KickDisplay>(*editor, "kickDisplay").plot();
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (plotNow.kick().lengthMs <= 0.0 && std::chrono::steady_clock::now() < end) {
            look();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        (void)editor->createComponentSnapshot(editor->getLocalBounds(), true, scale);
        const double open = held();
        editor.reset();
        const double window = open - held();
        std::cerr << "the open window holds " << window << " MB at " << scale << "\n";
        require(!km::test::allocCounterActive() || window < 4.2, "the open window holds too much memory");
    }

    // The most it holds on the way: the longest kick (9.5 s), from the arrival of its samples to its picture, in a
    // host at 192 kHz and on a screen with twice the pixels. The image that is drawn into is the screen's.
    {
        const auto big = std::make_unique<KicksMachineProcessor>();
        juce::MemoryBlock saved;
        big->getStateInformation(saved);
        km::engine::PluginState state;
        require(km::engine::loadState({static_cast<const char*>(saved.getData()), saved.getSize()}, state).ok, "no state");
        using km::engine::pid::LayerSlot;
        const auto tail = [&](LayerSlot s, float v) { state.preset.values.set(km::engine::pid::layer(km::engine::pid::Layer::Tail, s), v); };
        tail(LayerSlot::LengthMode, 1.0f);
        tail(LayerSlot::AmpHoldBeats, 4.0f); // 2 s, the tempo of a host without one is 120
        tail(LayerSlot::AmpDecay, 7500.0f);
        const std::string longest = km::engine::saveState(state);
        big->setStateInformation(longest.data(), static_cast<int>(longest.size()));
        big->setRateAndBufferSizeDetails(192000.0, kBlock);
        big->prepareToPlay(192000.0, kBlock);
        juce::Image screen(juce::Image::ARGB, 2 * 960, 2 * 620, true, juce::SoftwareImageType());
        const auto paint = [&] {
            juce::Graphics g(screen);
            g.addTransform(juce::AffineTransform::scale(2.0f));
            editor->paintEntireComponent(g, false);
        };
        const auto shown = [&]() -> const km::ui::KickPlot& { return control<km::ui::KickDisplay>(*editor, "kickDisplay").plot(); };
        const auto refresh = [&] {
            tick(*editor);
            dynamic_cast<KicksMachineEditor&>(*editor).showKick();
        };
        double peak = 0.0;
        std::size_t readings = 0;
        for (int round = 0; round < 5; ++round) {
            editor = openEditor(*big);
            paint();
            // The render is made while nobody looks; then everything until the picture is on the screen.
            refresh();
            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
            std::atomic<bool> done{false};
            std::atomic<int> started{0};
            double most = held();
            std::thread reader([&] {
                do {
                    most = std::max(most, held());
                    ++readings;
                    started = 1;
                } while (!done);
            });
            while (started == 0) std::this_thread::yield();
            for (int i = 0; i < 5; ++i) {
                refresh();
                paint();
            }
            done = true;
            reader.join();
            require(std::abs(shown().kick().lengthMs - 9502.0) < 1.0, "the longest kick is not on show");
            editor.reset();
            peak = std::max(peak, most - held());
        }
        std::cerr << "the window holds at most " << peak << " MB while the longest kick arrives (" << readings << " readings)\n";
        require(!km::test::allocCounterActive() || peak < 4.2, "the open window holds too much memory while a kick arrives");
    }
    editor = openEditor(*processor);
#endif

    // Closed while its kick is being made.
    randomise(*processor, random);
    look();
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    editor.reset();
    processor->setPlayHead(nullptr);
}

/// The window on a screen shows automation with nobody calling it, and nothing of it runs on once it is
/// closed. False when there is no screen: a Linux build machine. Windows always has one here.
bool checkWindowRefreshes() {
#if JUCE_LINUX || JUCE_WINDOWS
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
#if JUCE_WINDOWS
        throw std::runtime_error("no display to show the window on");
#endif
        return false;
    }
    const auto processor = std::make_unique<KicksMachineProcessor>();
    Editor editor = openEditor(*processor);
    editor->addToDesktop(juce::ComponentPeer::windowIsTemporary);
    editor->setVisible(true);
    juce::Random random(78);
    for (int round = 0; round < 3; ++round) {
        randomise(*processor, random);
        require(!wrongControl(*editor, *processor).isEmpty(), "nothing is left for the refresh to show");
        require(pumpUntil([&] { return wrongControl(*editor, *processor).isEmpty(); }), "the window does not refresh");
    }
    editor.reset(); // a refresh after this would reach a deleted window (ASan)
    const auto closed = std::chrono::steady_clock::now();
    pumpUntil([&] { return std::chrono::steady_clock::now() > closed + std::chrono::milliseconds(150); });
    return true;
#else
    return false;
#endif
}

/// One gesture for each thing a person does, and a control in use is left alone.
void checkControlsInUse() {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    require(processor->loadPreset(kMacroPreset), "the macro preset does not load");
    Editor editor = openEditor(*processor);
    const juce::StringArray ids = idsOf(*processor);
    const auto parameter = [&](const juce::String& id) -> juce::RangedAudioParameter& {
        return processor->hostParameter(static_cast<std::size_t>(ids.indexOf(id)));
    };
    auto& knob = control<juce::Slider>(*editor, "macroKnob1");
    auto& macro = parameter("macro1");
    const auto middle = knob.getLocalBounds().getCentre().toFloat();
    // The knob and a slider of the list, dragged while the host automates the same parameter.
    juce::Slider* row = nullptr;
    for (const auto& id : ids) {
        auto& c = rowControl(*editor, id);
        if (!c.isEnabled()) continue;
        if (row == nullptr && !id.startsWith("macro")) row = dynamic_cast<juce::Slider*>(&c);
    }
    require(row != nullptr, "no slider of the list is free");
    for (juce::Slider* slider : {&knob, row}) {
        auto& p = slider == &knob ? macro : parameter(slider->getComponentID());
        const auto from = slider == &knob ? middle : juce::Point<float>(20.0f, middle.y / 4.0f);
        const auto to = slider == &knob ? from.translated(0.0f, p.getValue() > 0.5f ? 60.0f : -60.0f) : from.translated(60.0f, 0.0f);
        const WatchAll watch(*processor);
        slider->mouseDown(mouseAt(*slider, from, from));
        slider->mouseDrag(mouseAt(*slider, to, from));
        const double held = slider->getValue();
        require(watch.gestures() == 1 && watch.changes() >= 1, "a drag does not reach the host");
        const float automated = p.getValue() > 0.5f ? 0.1f : 0.9f;
        p.setValueNotifyingHost(automated);
        for (int i = 0; i < 5; ++i) tick(*editor);
        require(juce::exactlyEqual(slider->getValue(), held), "a control is moved while it is dragged");
        require(juce::exactlyEqual(p.getValue(), p.convertTo0to1(p.convertFrom0to1(automated))), "a tick takes the host's value back");
        slider->mouseUp(mouseAt(*slider, to, from));
        tick(*editor);
        require(wrongControl(*editor, *processor).isEmpty(), "a control does not follow after a drag");
        require(watch.oneGesture(), "a drag is not one gesture");
    }
    // Knob and list row are the same parameter: the other one follows.
    dragKnob(knob, macro.getValue() > 0.5f ? 40.0f : -40.0f);
    tick(*editor);
    require(wrongControl(*editor, *processor).isEmpty(), "the row of a macro does not follow its knob");
    // Double click, wheel, typing, drop-down, switch: one gesture each.
    const auto once = [&](const char* what, juce::RangedAudioParameter& p, const std::function<void()>& act) {
        const float before = p.getValue();
        const WatchAll watch(*processor);
        act();
        require(watch.oneGesture(), std::string(what) + " is not one gesture");
        require(!juce::exactlyEqual(p.getValue(), before), std::string(what) + " does not reach the host");
        tick(*editor);
        require(wrongControl(*editor, *processor).isEmpty(), std::string(what) + " leaves a wrong control");
        require(watch.changes() == 1, std::string(what) + " is more than one change");
    };
    auto& rowParameter = parameter(row->getComponentID());
    macro.setValueNotifyingHost(0.4f);
    rowParameter.setValueNotifyingHost(rowParameter.getDefaultValue() > 0.5f ? 0.2f : 0.8f);
    tick(*editor);
    once("a double click", rowParameter, [&] { row->mouseDoubleClick(mouseAt(*row, middle, middle, 2)); });
    require(std::abs(rowParameter.getValue() - rowParameter.getDefaultValue()) < 1e-6f, "a double click is not the default");
    juce::MouseWheelDetails wheel{0.0f, 0.5f, false, false, false};
    once("the wheel", macro, [&] { knob.mouseWheelMove(mouseAt(knob, middle, middle, 0, 0), wheel); });
    {
        const WatchAll watch(*processor);
        row->mouseWheelMove(mouseAt(*row, middle, middle, 0, 0), wheel);
        require(watch.changes() == 0 && watch.gestures() == 0, "the wheel moves a row of the list");
    }
    auto& typed = textBoxOf(knob);
    once("typing", macro, [&] {
        typed.showEditor();
        require(typed.getCurrentTextEditor() != nullptr, "the number cannot be typed");
        typed.getCurrentTextEditor()->setText("0.25", false);
        typed.hideEditor(false);
    });
    require(std::abs(macro.getValue() - 0.25f) < 1e-6f, "a typed number is not the value");
    // Typing goes on while the host automates; then the number counts.
    typed.showEditor();
    typed.getCurrentTextEditor()->setText("0.6", false);
    macro.setValueNotifyingHost(0.9f);
    tick(*editor);
    require(typed.isBeingEdited(), "automation closes the number that is being typed");
    typed.hideEditor(false);
    require(std::abs(macro.getValue() - 0.6f) < 1e-6f, "a number typed during automation is lost");
    tick(*editor);
    // While one of a macro's two controls is in use, the value goes away and comes back to where it was: the
    // other control went along and has to come back as well.
    auto* macroRow = dynamic_cast<juce::Slider*>(&rowControl(*editor, "macro1"));
    require(macroRow != nullptr, "the row of a macro is no slider");
    const auto bothRight = [&](const std::string& what) {
        tick(*editor);
        require(wrongControl(*editor, *processor).isEmpty(), what + " leaves a wrong control");
    };
    const auto thereAndBack = [&] {
        for (const float value : {0.8f, 0.3f}) {
            macro.setValueNotifyingHost(value);
            tick(*editor);
        }
    };
    for (juce::Slider* slider : {&knob, macroRow}) {
        const std::string name = slider == &knob ? "a macro's knob" : "a macro's row";
        const auto from = slider == &knob ? middle : juce::Point<float>(20.0f, middle.y / 4.0f);
        const auto to = from.translated(slider == &knob ? 0.0f : 40.0f, slider == &knob ? -40.0f : 0.0f);
        macro.setValueNotifyingHost(0.3f);
        bothRight("automation");
        slider->mouseDown(mouseAt(*slider, from, from));
        slider->mouseDrag(mouseAt(*slider, to, from));
        slider->mouseDrag(mouseAt(*slider, from, from));
        const float start = macro.getValue(); // where this place of the mouse is, for a row and a knob alike
        tick(*editor);
        slider->mouseDrag(mouseAt(*slider, to, from));
        tick(*editor);
        slider->mouseDrag(mouseAt(*slider, from, from));
        require(juce::exactlyEqual(macro.getValue(), start), "a drag back does not come back");
        slider->mouseUp(mouseAt(*slider, from, from));
        bothRight(name + " dragged there and back");

        macro.setValueNotifyingHost(0.3f);
        bothRight("automation");
        slider->mouseDown(mouseAt(*slider, from, from));
        slider->mouseDrag(mouseAt(*slider, to, from));
        macro.setValueNotifyingHost(0.3f);
        tick(*editor);
        thereAndBack();
        slider->mouseUp(mouseAt(*slider, to, from));
        bothRight(name + " held during automation there and back");

        auto& number = textBoxOf(*slider);
        number.showEditor();
        thereAndBack();
        number.hideEditor(true);
        bothRight(name + " typed into during automation there and back");
    }
    { // no choice and no switch is a host parameter yet; the bindings for them are there
        juce::ComboBox box;
        box.addItemList({"a", "b", "c"}, 1);
        macro.setValueNotifyingHost(0.5f);
        ParameterBinding binding(macro, box);
        require(box.getSelectedItemIndex() == 1, "a drop-down does not show its parameter");
        once("a drop-down", macro, [&] { box.setSelectedItemIndex(2, juce::sendNotificationSync); });
        require(juce::exactlyEqual(macro.getValue(), 1.0f), "a drop-down sends another item");
        macro.setValueNotifyingHost(0.1f); // no item's own value
        const float value = macro.getValue();
        const WatchAll watch(*processor);
        binding.show();
        require(box.getSelectedItemIndex() == 0, "a drop-down does not follow");
        require(watch.changes() == 0 && watch.gestures() == 0 && juce::exactlyEqual(macro.getValue(), value),
                "a drop-down that follows changes its parameter");
        tick(*editor);
    }
    {
        juce::ToggleButton button;
        ParameterBinding binding(macro, button);
        require(button.getToggleState() == (macro.getValue() >= 0.5f), "a switch does not show its parameter");
        once("a switch", macro, [&] { button.setToggleState(!button.getToggleState(), juce::sendNotificationSync); });
        macro.setValueNotifyingHost(1.0f - macro.getValue());
        const WatchAll watch(*processor);
        binding.show();
        require(button.getToggleState() == (macro.getValue() >= 0.5f) && watch.changes() == 0, "a switch does not follow");
        tick(*editor);
    }
    // The window closes in the middle of a drag: the host still gets the end of the gesture, once.
    for (const bool fromList : {false, true}) {
        auto& slider = fromList ? dynamic_cast<juce::Slider&>(rowControl(*editor, "macro1")) : control<juce::Slider>(*editor, "macroKnob1");
        const auto at = slider.getLocalBounds().getCentre().toFloat();
        const WatchAll watch(*processor);
        slider.mouseDown(mouseAt(slider, at, at));
        slider.mouseDrag(mouseAt(slider, at.translated(20.0f, 20.0f), at));
        require(watch.gestures() == 1 && !watch.oneGesture(), "no gesture is open during a drag");
        editor.reset();
        require(watch.oneGesture(), "a window that closes during a drag leaves its gesture open");
        editor = openEditor(*processor);
    }
}

/// F1, D2 and C2 a quarter of a second apart, once each, so that every one is live. After the first, none may
/// lie in the octave 24 to 35: the pool renders that ahead of time, and a note in it is a hit when the machine
/// is slow (D-613).
constexpr int kHeadlessNotes[][2] = {{29, 127}, {38, 64}, {36, 1}};

template <typename Block> Values playNotes(double rate, const Block& block) {
    const int gap = static_cast<int>(rate) / 4;
    Values out;
    for (int at = 0; at < 4 * gap; at += kBlock) {
        int offset = -1, note = 0, velocity = 0;
        for (int i = 0; i < 3; ++i)
            if (i * gap >= at && i * gap < at + kBlock) {
                offset = i * gap - at;
                note = kHeadlessNotes[i][0];
                velocity = kHeadlessNotes[i][1];
            }
        block(out, offset, note, velocity);
    }
    return out;
}

/// The state in a plugin that never had an editor: setStateInformation(), prepareToPlay(), notes. With
/// `editorFirst` a window opens and closes before that. Left, then right, block by block; they differ only with the width on.
Values throughPlugin(const juce::MemoryBlock& state, double rate, bool editorFirst, juce::AudioPlayHead* head = nullptr) {
    const auto processor = std::make_unique<KicksMachineProcessor>();
    processor->setPlayHead(head);
    if (editorFirst) openEditor(*processor).reset();
    restore(*processor, state);
    processor->setRateAndBufferSizeDetails(rate, kBlock);
    processor->prepareToPlay(rate, kBlock);
    juce::AudioBuffer<float> buffer(2, kBlock);
    bool differ = false;
    Values out = playNotes(rate, [&](Values& x, int offset, int note, int velocity) {
        juce::MidiBuffer midi;
        if (offset >= 0) midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(velocity)), offset);
        processor->processBlock(buffer, midi);
        for (int channel = 0; channel < 2; ++channel) {
            const float* y = buffer.getReadPointer(channel);
            if (!std::all_of(y, y + kBlock, [](float s) { return std::isfinite(s); }))
                throw std::runtime_error("a sample of a headless render is not finite");
            x.insert(x.end(), y, y + kBlock);
        }
        const float* left = buffer.getReadPointer(0);
        differ = differ || !std::equal(left, left + kBlock, buffer.getReadPointer(1));
    });
    if (processor->getActiveEditor() != nullptr) throw std::runtime_error("a headless render has an editor");
    if (differ != isWide(state)) throw std::runtime_error("the channels of a headless render differ without width, or do not with it");
    if (processor->engine().cacheHits() != 0) throw std::runtime_error("a note of the headless render is not live");
    return out;
}

/// The same state in an engine with nothing of the plugin around it.
Values throughEngine(const juce::MemoryBlock& state, double rate) {
    km::engine::PluginState read;
    if (!km::engine::loadState({static_cast<const char*>(state.getData()), state.getSize()}, read).ok)
        throw std::runtime_error("the engine does not read a state of the headless render");
    const auto engine = std::make_unique<km::engine::KickEngine>();
    engine->publish({read.preset.values, read.preset.macros, read.preset.curves});
    if (!engine->prepare(rate, kBlock)) throw std::runtime_error("the bare engine does not start");
    Values host;
    for (const auto& p : km::engine::hostParams()) host.push_back(read.preset.values.at(p.index));
    return playNotes(rate, [&](Values& x, int offset, int note, int velocity) {
        const km::engine::MidiEvent event{offset, 0x90, static_cast<std::uint8_t>(note), static_cast<std::uint8_t>(velocity)};
        x.resize(x.size() + 2 * static_cast<std::size_t>(kBlock));
        float* left = x.data() + x.size() - 2 * kBlock;
        engine->processBlock(km::engine::AudioOut(left, left + kBlock), static_cast<std::size_t>(kBlock), host.data(),
                             std::numeric_limits<double>::quiet_NaN(), &event, offset >= 0 ? 1u : 0u);
    });
}

struct HeadlessSet {
    std::string id;
    juce::MemoryBlock state;
    std::string hash[2]; ///< one per rate, of checkHeadless()
};

/// Every preset with its knobs moved, and the frozen states.
std::vector<HeadlessSet> headlessSets() {
    std::vector<HeadlessSet> sets;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        const auto saving = std::make_unique<KicksMachineProcessor>();
        if (!saving->loadPreset(entry.id)) throw std::runtime_error("the preset to save does not load");
        const juce::StringArray ids = idsOf(*saving);
        for (int m = 1; m <= 8; ++m)
            saving->hostParameter(static_cast<std::size_t>(ids.indexOf("macro" + juce::String(m))))
                .setValueNotifyingHost(0.1f * static_cast<float>(m));
        sets.push_back({entry.id, stateOf(*saving), {}});
    }
    for (const auto& file : frozenStates()) {
        juce::MemoryBlock state;
        if (!file.loadFileAsData(state)) throw std::runtime_error("a state fixture cannot be read");
        sets.push_back({file.getFileNameWithoutExtension().toStdString(), state, {}});
    }
    return sets;
}

/// P5-PLG-004 row 9: every preset with its knobs moved, and the frozen states, at two rates. The plugin
/// without an editor, the bare engine and a plugin whose editor was open before give the same samples.
juce::Array<juce::var> checkHeadless() {
    std::vector<HeadlessSet> sets = headlessSets();
    constexpr double rates[] = {44100.0, 96000.0};
    auto hashOf = [](const Values& x) { return km::test::sha256Hex(x.data(), x.size() * sizeof(float)); };
    for (auto& set : sets)
        for (int r = 0; r < 2; ++r) {
            const Values kicks = throughPlugin(set.state, rates[r], false);
            // The old state has random values, among them a master gain of -46 dB.
            if (!(peak(kicks) > 1e-5f)) throw std::runtime_error("a headless render is silent: " + set.id);
            set.hash[r] = hashOf(kicks);
        }
    juce::Array<juce::var> list;
    for (const auto& set : sets)
        for (int r = 0; r < 2; ++r)
            list.add(object({{"id", juce::String(set.id)},
                             {"sampleRate", rates[r]},
                             {"plugin", juce::String(set.hash[r])},
                             {"engine", juce::String(hashOf(throughEngine(set.state, rates[r])))},
                             {"afterEditor", juce::String(hashOf(throughPlugin(set.state, rates[r], true)))}}));
    return list;
}

/// Whether the refresh could be tried.
bool checkControls() {
    checkMacroRow();
    checkControlsFollow();
    checkControlsInUse();
    checkKickDisplay();
    return checkWindowRefreshes();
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
        const auto session = processor.session();
        const auto& current = session.current();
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
    if (playBoth(processor, kHit) != firstHit) throw std::runtime_error("two equal hits differ");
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
    checkEditorFollowsRestore();
    checkRowsOfEveryKind();
    checkOldInitInWindow();
    const bool refreshes = checkControls();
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
                                              {"windowRefreshes", refreshes}, // false: no display to try it on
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
    Values live, stored; ///< the left channel, then the right one
    juce::MemoryBlock state; ///< as a host saves it
    [[nodiscard]] int samples() const { return static_cast<int>(stored.size() / 2); }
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
    Expected e{sound, {}, Values(total, 0.0f), {}};
    const auto gain = static_cast<float>(report.playbackGain);
    for (std::size_t i = 0; i < render.size(); ++i) e.stored[i + (gain > 1.0f ? 0 : delay)] = render[i] * gain;
    if (gain > 1.0f) limiter.processSmoothingOnly(e.stored.data(), total);
    limiter.processVerificationOnly(e.stored.data(), total);
    Values right = e.stored;
    if (km::engine::stereoSettings(effective).width > 1.0f) {
        const auto both = km::engine::widened(e.stored, effective, kSampleRate, limiter.verificationLatencySamples(),
                                              static_cast<float>(std::pow(10.0, km::engine::KickEngine::kCeilingDb / 20.0)));
        for (std::size_t i = 0; i < total; ++i) {
            e.stored[i] = both[2 * i];
            right[i] = both[2 * i + 1];
        }
    }
    e.stored.insert(e.stored.end(), right.begin(), right.end());

    const auto fresh = std::make_unique<KicksMachineProcessor>();
    FixedTempo head;
    fresh->setPlayHead(&head);
    prepare(*fresh);
    setSound(*fresh, sound);
    e.state = stateOf(*fresh);
    e.live = playBoth(*fresh, static_cast<int>(total));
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
    const Values kick = playBoth(processor, e.samples());
    const bool hit = engine.cacheHits() == hits + 1;
    if (!hit && engine.cacheMisses() != misses + 1) throw std::runtime_error("a note is neither a hit nor a miss");
    if (kick != (hit ? e.stored : e.live))
        throw std::runtime_error(std::string("a ") + (hit ? "stored" : "live") + " kick is not the one of the current state: " +
                                 e.sound.preset);
    return hit;
}

/// After a restore the first note is a stored one, although this note was never played with that state: the
/// pre-warm made it (P4-CCH-010). e.state remembers no note, so 29 is one of the octave that is always made.
/// Every try has an instance of its own and waits longer, because a miss would ask for the render itself.
bool firstNoteIsStored(const Expected& e, juce::AudioPlayHead& head) {
    for (int wait = 500; wait <= 16000; wait *= 2) {
        const auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        prepare(*processor);
        restore(*processor, e.state);
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait);
        juce::AudioBuffer<float> buffer(2, kBlock);
        while (std::chrono::steady_clock::now() < until) {
            juce::MidiBuffer none;
            processor->processBlock(buffer, none);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        if (processor->engine().jobsPosted() != 0) throw std::runtime_error("a render is asked for without a note");
        const bool hit = checkNote(*processor, e);
        processor->setPlayHead(nullptr);
        if (hit) return true;
    }
    return false;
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
        const bool same = cachedKick(*processor, e.samples(), &liveNotes) == e.stored;
        list.add(object({{"id", juce::String(e.sound.preset)}, {"liveFirst", liveFirst}, {"hitIsReference", same && checkNote(*processor, e)},
                         {"prewarmedHit", firstNoteIsStored(e, head)}}));
        processor->setPlayHead(nullptr);
    }

    // The state changes while the render of the state before it is on its way. Every note, stored or live,
    // is the kick of the state it was played in; the late renders are found when their state comes back.
    int changes = 0, changedHits = 0, changedMisses = 0;
    {
        const auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        prepare(*processor);
        const Expected *current = nullptr, *before = nullptr;
        for (; changes < 80; ++changes) {
            // Every third change goes back to the sound before the last one, whose render was on its way when it was left. A free
            // choice comes back that soon only by chance, and with a longer list of presets not once in 80 changes.
            const Expected* next = changes % 3 == 2 ? before : current;
            while (next == current) next = &expected[static_cast<std::size_t>(random.nextInt(static_cast<int>(expected.size())))];
            before = current;
            current = next;
            if (random.nextBool()) setSound(*processor, current->sound);
            else restore(*processor, current->state);
            ++(checkNote(*processor, *current) ? changedHits : changedMisses);
            askForRender(*processor, 40 + changes); // a job of this state is pending when the next one is set
            // Before a way back the render of the sound left behind gets time to end.
            std::this_thread::sleep_for(std::chrono::milliseconds(random.nextInt(30) + (changes % 3 == 1 ? 150 : 0)));
        }
        for (const Expected& e : expected) {
            setSound(*processor, e.sound);
            if (cachedKick(*processor, e.samples()) != e.stored)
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
        if (cachedKick(*processor, e.samples()) != e.stored)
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

// ---- Offline rendering ----

/// The processor as a host that renders to a file drives it (P4-CCH-009 rows 12 and 13). Judges itself.
int runOffline() {
    juce::Array<juce::var> list;
    FixedTempo head;
    const auto fresh = [&](const Sound& sound, bool offline) {
        auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setPlayHead(&head);
        processor->setNonRealtime(offline);
        prepare(*processor);
        setSound(*processor, sound);
        return processor;
    };
    const auto same = [](const Values& a, const Values& b) {
        const std::size_t n = std::min(a.size(), b.size());
        return n > 0 && std::equal(a.begin(), a.begin() + static_cast<std::ptrdiff_t>(n), b.begin());
    };
    // A block size that does not divide the length plays a little more than the expected samples.
    const auto playsStored = [&](const Values& left, const Values& right, const Expected& e) {
        const auto half = e.stored.begin() + e.samples();
        return same(left, Values(e.stored.begin(), half)) && same(right, Values(half, e.stored.end()));
    };
    const auto require = [](bool right, const std::string& what) {
        if (!right) throw std::runtime_error("offline: " + what);
    };
    std::vector<Expected> expected;
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) expected.push_back(expect({entry.id}));
    for (const Expected& e : expected) {
        const std::string& id = e.sound.preset;
        const int total = e.samples();
        for (const int block : {kBlock, 37, 8192}) {
            const auto processor = fresh(e.sound, true);
            Values right;
            const int latency = processor->getLatencySamples();
            require(playsStored(playKick(*processor, total, block, 0, 127, 1, &right), right, e), "the first note is not the reference render: " + id);
            require(processor->getLatencySamples() == latency && latency == fresh(e.sound, false)->getLatencySamples(),
                    "another latency than in real time: " + id);
        }
        // A host that says nothing gets the live kick, as without this feature, and asks for the render.
        const auto live = fresh(e.sound, false);
        require(playBoth(*live, total) == e.live, "with the flag false the first note is not the live kick: " + id);
        require(live->engine().jobsPosted() == 1, "with the flag false no render is asked for: " + id);

        // Claimed on a live thread: the right kick, and the block takes as long as the render.
        const auto claimed = fresh(e.sound, true);
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 0);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        claimed->processBlock(buffer, midi);
        const double ms = juce::Time::getMillisecondCounterHiRes() - start;
        for (int i = 0; i < kBlock; ++i)
            require(juce::exactlyEqual(buffer.getSample(0, i), e.stored[static_cast<std::size_t>(i)]) &&
                        juce::exactlyEqual(buffer.getSample(1, i), e.stored[static_cast<std::size_t>(total + i)]),
                    "a wrong first block: " + id);
        list.add(object({{"id", juce::String(id)}, {"firstBlockMs", ms}}));
        for (const auto* p : {live.get(), claimed.get()}) const_cast<KicksMachineProcessor*>(p)->setPlayHead(nullptr);
    }

    // One instance through changes of preset, state, macro, flag and prepareToPlay(). Every note is the
    // stored kick of its own state, also the first one.
    juce::Random random(20261225);
    const auto processor = fresh(expected.front().sound, true);
    int changes = 0;
    for (; changes < 60; ++changes) {
        const Expected& e = expected[static_cast<std::size_t>(random.nextInt(static_cast<int>(expected.size())))];
        if (random.nextBool()) setSound(*processor, e.sound);
        else restore(*processor, e.state);
        if (changes % 7 == 3) prepare(*processor);
        if (changes % 9 == 5) processor->reset();
        processor->setNonRealtime(true);
        const int total = e.samples();
        processor->reset();
        // The first blocks offline, the rest in real time: the kick goes on.
        const int turn = random.nextBool() ? kBlock * (1 + random.nextInt(20)) : total;
        Values right;
        Values kick = playKick(*processor, turn, kBlock, 0, 127, 1, &right);
        if (turn < total) {
            processor->setNonRealtime(false);
            const Values rest = playKick(*processor, total - turn, kBlock, -1, 127, 1, &right);
            kick.insert(kick.end(), rest.begin(), rest.end());
        }
        require(playsStored(kick, right, e), "after a change a note is not the reference render of its state: " + e.sound.preset);
    }
    require(processor->engine().cacheMisses() == 0 && processor->engine().jobsPosted() == 0, "a note went to the queue");
    processor->setPlayHead(nullptr);
    std::cout << juce::JSON::toString(object({{"mode", "offline"}, {"presets", list}, {"changes", changes}})) << "\n";
    return 0;
}

int runLatency() {
    juce::Array<juce::var> rates;
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        km::dsp::TruePeakLimiter limiter; // the engine has nothing else that delays (D-488)
        limiter.prepare(rate, kBlock);
        const auto processor = std::make_unique<KicksMachineProcessor>();
        processor->setRateAndBufferSizeDetails(rate, kBlock);
        processor->prepareToPlay(rate, kBlock);
        juce::Array<juce::var> reported{processor->getLatencySamples()};
        juce::AudioBuffer<float> buffer(2, kBlock);
        for (int b = 0; b < kBlocks; ++b) {
            juce::MidiBuffer midi;
            if (b % 20 == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), b);
            processor->processBlock(buffer, midi);
        }
        reported.add(processor->getLatencySamples());
        const juce::MemoryBlock state = stateOf(*processor);
        for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
            if (!processor->loadPreset(entry.id)) throw std::runtime_error("a bundled preset does not load");
            reported.add(processor->getLatencySamples());
        }
        restore(*processor, state);
        reported.add(processor->getLatencySamples());
        openEditor(*processor).reset();
        reported.add(processor->getLatencySamples());
        rates.add(object({{"sampleRate", rate}, {"limiter", limiter.latencySamples()}, {"reported", reported}}));
    }
    std::cout << juce::JSON::toString(object({{"mode", "latency"}, {"rates", rates}})) << "\n";
    return 0;
}

/// A host's play head. Asked inside processBlock(), it can break the rules there.
struct PlantingHead final : juce::AudioPlayHead {
    explicit PlantingHead(const juce::String& what) : plant(what) {}
    juce::Optional<PositionInfo> getPosition() const override {
        if (plant == "alloc") {
            kept.reset(new int(1));
            block.malloc(16); // JUCE's own way, past operator new
            ++calls;
        }
        if (plant == "lock") const std::lock_guard lock(mutex);
        if (plant == "log") std::fputs("planted\n", stderr);
        PositionInfo info;
        info.setBpm(bpm.load());
        return info;
    }
    juce::String plant;
    std::atomic<double> bpm{150.0};
    mutable std::unique_ptr<int> kept;
    mutable juce::HeapBlock<char> block;
    mutable int calls = 0;
    mutable std::mutex mutex;
};

int runRtMidi(const juce::String& plant) {
    constexpr int blocksPerSize = 4000;
    const long allocationsBefore = km::test::audioThreadAllocations(), freesBefore = km::test::audioThreadDeallocations();
    juce::Array<juce::var> list;
    int planted = 0;
    for (const int size : {64, 128}) {
        const auto processor = std::make_unique<KicksMachineProcessor>();
        PlantingHead head(plant);
        processor->setPlayHead(&head);
        processor->setRateAndBufferSizeDetails(kSampleRate, size);
        processor->prepareToPlay(kSampleRate, size);
        std::vector<char> sysex(1024, 0x11);
        const juce::MemoryBlock state = stateOf(*processor);

        std::atomic<bool> done{false};
        float peak = 0.0f;
        bool finite = true;
        std::thread audio([&] {
            juce::Random random(size);
            juce::AudioBuffer<float> whole(2, 2 * size);
            for (int b = 0; b < blocksPerSize; ++b) {
                const int n = b % 101 == 0 ? 0 : b % 97 == 0 ? 2 * size : size;
                juce::MidiBuffer midi;
                const auto noteAt = [&](int offset) {
                    midi.addEvent(juce::MidiMessage::noteOn(1 + random.nextInt(16), 24 + random.nextInt(30),
                                                            static_cast<juce::uint8>(1 + random.nextInt(127))), offset);
                };
                const int last = std::max(0, n - 1);
                if (b % 16 == 0) noteAt(0);
                if (b % 16 == 3) noteAt(std::min(1, last));
                if (b % 16 == 6) noteAt(last);
                if (b % 64 == 9) { noteAt(0); noteAt(last); }
                midi.addEvent(juce::MidiMessage::noteOff(1, 29), last);
                midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, b % 128), 0);
                midi.addEvent(juce::MidiMessage::pitchWheel(1, b % 16384), last / 2);
                if (b % 10 == 0) midi.addEvent(juce::MidiMessage::createSysExMessage(sysex.data(), static_cast<int>(sysex.size())), 0);
                head.bpm = 60.0 + b % 200;
                // Offline blocks may allocate (P4-CCH-009). They come in between, and only the others are counted.
                const bool offline = b % 200 >= 192;
                processor->setNonRealtime(offline);
                juce::AudioBuffer<float> block(whole.getArrayOfWritePointers(), 2, n);
                {
                    const bool bypassed = b % 500 == 499;
                    if (offline && !bypassed) {
                        const auto counted = head.calls;
                        processor->processBlock(block, midi);
                        head.calls = counted; // what is planted here is not in the scope below
                    }
                    const km::test::AudioThreadScope scope;
                    if (bypassed) processor->processBlockBypassed(block, midi);
                    else if (!offline) processor->processBlock(block, midi);
                    if (b % 700 == 699) processor->reset();
                }
                const float magnitude = n > 0 ? block.getMagnitude(0, n) : 0.0f;
                finite = finite && std::isfinite(magnitude);
                peak = std::max(peak, magnitude);
                if (b % 8 == 0) std::this_thread::sleep_for(std::chrono::microseconds(500)); // the others get a turn
            }
            done = true;
        });
        const auto entries = KicksMachineProcessor::catalogue().entries();
        juce::Random random(size + 1);
        int changes = 0;
        for (; !done; ++changes) {
            if (changes % 40 == 13) restore(*processor, state);
            else if (changes % 40 == 27) processor->loadPreset(entries[static_cast<std::size_t>(random.nextInt(static_cast<int>(entries.size())))].id);
            else processor->hostParameter(static_cast<std::size_t>(random.nextInt(static_cast<int>(idsOf(*processor).size())))).setValueNotifyingHost(random.nextFloat());
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        audio.join();
        processor->setPlayHead(nullptr);
        planted += head.calls;
        if (!finite || !(peak > 0.1f)) throw std::runtime_error("no kick, or a sample that is not finite");
        if (changes < 80) throw std::runtime_error("the host hardly changed anything meanwhile");
        list.add(object({{"blockSize", size}, {"blocks", blocksPerSize}, {"hostChanges", changes}}));
    }
    const auto allocations = static_cast<int>(km::test::audioThreadAllocations() - allocationsBefore);
    const auto frees = static_cast<int>(km::test::audioThreadDeallocations() - freesBefore);
    if (plant.isEmpty() && (allocations != 0 || frees != 0)) throw std::runtime_error("the audio thread allocates or frees");
#if defined(__GLIBC__)
    constexpr int seenPerCall = 2;
#else
    constexpr int seenPerCall = 1; // operator new only
#endif
    if (plant == "alloc" && km::test::allocCounterActive() && (planted == 0 || allocations != planted * seenPerCall))
        throw std::runtime_error("the counter does not see the planted allocations");
    std::cout << juce::JSON::toString(object({{"mode", "rt-midi"}, {"runs", list}, {"audioAllocations", allocations}, {"audioFrees", frees}}))
              << "\n";
    return 0;
}

/// The states runStartup() reads, from another process, so that nothing is warm there.
int writeStartupStates(const juce::String& path) {
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(path);
    if (!folder.createDirectory()) throw std::runtime_error("the folder for the states cannot be made");
    const auto write = [&](const juce::String& name, KicksMachineProcessor& from) {
        // A state remembers its last notes: none in Init, several in the heavy one. The last is the note
        // runStartup() plays, so the state is the same after it.
        if (name.toStdString() != km::engine::kInitPresetId) {
            from.setRateAndBufferSizeDetails(kSampleRate, kBlock);
            from.prepareToPlay(kSampleRate, kBlock);
            juce::AudioBuffer<float> buffer(2, kBlock);
            for (const int number : name == "heavy" ? std::vector<int>{40, 24, 33, 29} : std::vector<int>{29}) {
                juce::MidiBuffer note;
                note.addEvent(juce::MidiMessage::noteOn(1, number, juce::uint8{127}), 0);
                from.processBlock(buffer, note);
            }
        }
        const auto state = stateOf(from);
        if (!folder.getChildFile(name + ".state").replaceWithData(state.getData(), state.getSize()))
            throw std::runtime_error("a state cannot be written");
    };
    for (const auto& entry : KicksMachineProcessor::catalogue().entries()) {
        const auto processor = std::make_unique<KicksMachineProcessor>();
        if (!processor->loadPreset(entry.id)) throw std::runtime_error("a bundled preset does not load");
        write(juce::String(entry.id), *processor);
    }
    // Everything a host value can switch on is on, and no value is the preset's.
    const auto processor = std::make_unique<KicksMachineProcessor>();
    if (!processor->loadPreset("zaag_02")) throw std::runtime_error("the heavy preset does not load");
    juce::Random random(200);
    randomise(*processor, random);
    const auto ids = idsOf(*processor);
    for (std::size_t i = 0; i < static_cast<std::size_t>(ids.size()); ++i)
        if (auto& p = processor->hostParameter(i); dynamic_cast<juce::AudioParameterBool*>(&p) != nullptr) p.setValueNotifyingHost(1.0f);
    // The random volume is about -47 dB, whatever the seed. At 0 dB the state is as heavy, and can be heard.
    auto& volume = processor->hostParameter(static_cast<std::size_t>(ids.indexOf("master.gain")));
    volume.setValueNotifyingHost(volume.convertTo0to1(0.0f));
    const auto listener = std::make_unique<KicksMachineProcessor>();
    prepare(*listener);
    restore(*listener, stateOf(*processor));
    if (const float loudest = peak(playKick(*listener, static_cast<int>(kSampleRate))); !(loudest > 0.1f))
        throw std::runtime_error("the heavy state cannot be heard in its first second: " + std::to_string(loudest));
    write("heavy", *processor);
    return 0;
}

/// What a host does when it opens a set, timed. `renderInPath` makes the block wait for the stored render.
int runStartup(double rate, bool restoreFirst, bool renderInPath, const juce::StringArray& files) {
    using Clock = std::chrono::steady_clock;
    juce::Array<juce::var> list;
    for (const auto& name : files) {
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(name);
        juce::MemoryBlock state;
        if (!file.loadFileAsData(state)) throw std::runtime_error("a state file cannot be read");
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer note, none;
        note.addEvent(juce::MidiMessage::noteOn(1, 29, juce::uint8{127}), 0);
        const auto ms = [](Clock::time_point from, Clock::time_point to) {
            return std::chrono::duration<double, std::milli>(to - from).count();
        };

        const auto start = Clock::now();
        const auto processor = std::make_unique<KicksMachineProcessor>();
        const auto made = Clock::now();
        const auto prepareNow = [&] {
            processor->setNonRealtime(renderInPath);
            processor->setRateAndBufferSizeDetails(rate, kBlock);
            processor->prepareToPlay(rate, kBlock);
        };
        if (restoreFirst) restore(*processor, state);
        else prepareNow();
        const auto half = Clock::now();
        if (restoreFirst) prepareNow();
        else restore(*processor, state);
        const auto ready = Clock::now();
        int blocks = 0;
        float peak = 0.0f;
        for (; blocks < 1000 && !(peak > 0.0f); ++blocks) {
            processor->processBlock(buffer, blocks == 0 ? note : none);
            peak = buffer.getMagnitude(0, kBlock);
        }
        const auto heard = Clock::now();
        if (!(peak > 0.0f) || !std::isfinite(peak)) throw std::runtime_error("the first note is not heard");
        if (file.getFileNameWithoutExtension().toStdString() != km::engine::kInitPresetId && stateOf(*processor) != state)
            throw std::runtime_error("the state was not restored");
        // The stored render comes from the background: some later note is a hit.
        for (int i = 0; processor->engine().cacheHits() == 0; ++i) {
            if (i == 4000) throw std::runtime_error("no stored render comes from the background");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            processor->reset();
            processor->processBlock(buffer, note);
        }
        const auto untouched = std::make_unique<KicksMachineProcessor>(); // no note yet, so also for Init
        restore(*untouched, state);
        if (stateOf(*untouched) != state) throw std::runtime_error("the state was not restored");
        const double first = ms(made, half), second = ms(half, ready);
        list.add(object({{"state", file.getFileNameWithoutExtension()},
                         {"cold", list.isEmpty()},
                         {"constructMs", ms(start, made)},
                         {"restoreMs", restoreFirst ? first : second},
                         {"prepareMs", restoreFirst ? second : first},
                         {"playMs", ms(ready, heard)},
                         {"totalMs", ms(start, heard)},
                         {"storedMs", ms(heard, Clock::now())},
                         {"blocks", blocks}}));
    }
    std::cout << juce::JSON::toString(object({{"mode", "startup"},
                                              {"sampleRate", rate},
                                              {"first", restoreFirst ? "restore" : "prepare"},
                                              {"runs", list}}))
              << "\n";
    return 0;
}

/// A host's play head that does, inside processBlock(), what an instance without an editor must not do.
struct UiPlantingHead final : juce::AudioPlayHead {
    explicit UiPlantingHead(const juce::String& what) : plant(what) {}
    juce::Optional<PositionInfo> getPosition() const override {
        if (plant == "window") const juce::Label label;
        if (plant == "message") juce::MessageManager::getInstance();
        if (plant == "wait") const juce::MessageManagerLock lock;
        return {};
    }
    juce::String plant;
};

/// P5-PLG-006. No JUCE runtime may exist when this starts: main() calls it before it makes one.
int runNoEditor(const juce::String& plant) {
    constexpr double rate = 48000.0;
    UiPlantingHead head(plant);
    const auto noWindow = [] {
        // Fonts, colours, screens and every stock widget go through it.
        if (juce::Desktop::getInstanceWithoutCreating() != nullptr)
            throw std::runtime_error("an instance without an editor makes window resources");
    };
    const auto play = [&](const std::vector<HeadlessSet>& sets, juce::AudioPlayHead* with) {
        for (const auto& set : sets) {
            const Values kicks = throughPlugin(set.state, rate, false, with);
            if (!(peak(kicks) > 1e-5f)) throw std::runtime_error("silent without an editor: " + set.id);
            if (kicks != throughEngine(set.state, rate)) throw std::runtime_error("not the engine's sound without an editor: " + set.id);
            noWindow();
        }
    };
    const auto noMessages = [] {
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr)
            throw std::runtime_error("an instance without an editor starts the message thread");
    };
    noMessages();
    noWindow();
    const auto sets = headlessSets();
    const bool waits = plant == "wait"; // only where a message thread is
    play(sets, plant.isEmpty() || waits ? nullptr : &head);
    noMessages();

    // A message thread that exists and never answers: whoever waits for it hangs.
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    std::string wrong;
    std::promise<void> finished;
    std::thread other([&] {
        try {
            play(sets, waits ? &head : nullptr);
        } catch (const std::exception& e) {
            wrong = e.what();
        }
        finished.set_value();
    });
    if (finished.get_future().wait_for(std::chrono::seconds(waits ? 5 : 120)) != std::future_status::ready) {
        std::cerr << "km_plugin_probe: an instance without an editor waits for the message thread" << std::endl;
        std::_Exit(1); // the thread cannot be joined
    }
    other.join();
    if (!wrong.empty()) throw std::runtime_error("with a stuck message thread: " + wrong);
    std::cout << juce::JSON::toString(object({{"mode", "no-editor"}, {"states", static_cast<int>(sets.size())}})) << "\n";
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
    const juce::StringArray args(argv + 1, argc - 1);
    try { // the one mode that must not find a JUCE runtime
        if (args == juce::StringArray{"--no-editor"}) return runNoEditor({});
        if (args.size() == 3 && args[0] == "--no-editor" && args[1] == "--plant" &&
            juce::StringArray{"window", "message", "wait"}.contains(args[2]))
            return runNoEditor(args[2]);
    } catch (const std::exception& e) {
        std::cerr << "km_plugin_probe: " << e.what() << "\n";
        return 1;
    }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    try {
        if (args == juce::StringArray{"--params"}) return runParams();
        if (args == juce::StringArray{"--state-roundtrip"}) return runStateRoundtrip();
        if (args == juce::StringArray{"--presets"}) return runPresets();
        if (args == juce::StringArray{"--cache"}) return runCache();
        if (args == juce::StringArray{"--latency"}) return runLatency();
        if (args == juce::StringArray{"--offline"}) return runOffline();
        if (args == juce::StringArray{"--rt-midi"}) return runRtMidi({});
        if (args.size() == 3 && args[0] == "--rt-midi" && args[1] == "--plant" &&
            juce::StringArray{"alloc", "lock", "log"}.contains(args[2]))
            return runRtMidi(args[2]);
        if (args == juce::StringArray{"--editor"}) return runEditor();
        if (args == juce::StringArray{"--controls"}) {
            std::cout << "controls right, " << (checkControls() ? "window refreshes" : "no display") << "\n";
            return 0;
        }
        if (args.size() == 2 && args[0] == "--startup-states") return writeStartupStates(args[1]);
        if (args.size() >= 4 && args[0] == "--startup" && args[1].getDoubleValue() > 0.0 &&
            (args[2] == "restore" || args[2] == "prepare")) {
            const bool planted = args[3] == "--plant" && args[4] == "render";
            auto files = args;
            files.removeRange(0, planted ? 5 : 3);
            if (!files.isEmpty()) return runStartup(args[1].getDoubleValue(), args[2] == "restore", planted, files);
        }
        if (args.size() == 2 && args[0] == "--screenshot") return saveScreenshot(args[1]);
        if (args.size() == 3 && args[0] == "--editor" && args[1] == "--screenshot") {
            runEditor();
            return saveScreenshot(args[2]);
        }
    } catch (const std::exception& e) {
        std::cerr << "km_plugin_probe: " << e.what() << "\n";
        return 1;
    }
    std::cerr << "usage: km_plugin_probe --params | --state-roundtrip | --presets | --cache | --latency | --rt-midi [--plant alloc|lock|log] | --controls | --startup-states DIR | --startup RATE restore|prepare [--plant render] FILE... | --no-editor [--plant window|message|wait] | [--editor] [--screenshot FILE.png]\n";
    return 2;
}
