// P7-UI-005: the centre display with the kick that plays (docs/contracts/P7-UI-005.md).
#include "dsp/Envelope.h"
#include "engine/BundledPresets.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/PresetCatalog.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderPool.h"
#include "engine/TempoTime.h"
#include "ui/KickDisplay.h"
#include "ui/KickSource.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace km;
using engine::ParamValues;
using engine::pid::Layer;
using engine::pid::LayerSlot;

namespace {

const engine::PresetCatalog& catalogue() {
    static const engine::PresetCatalog c(engine::bundledPresets());
    return c;
}

ParamValues played(const std::string& id) {
    const auto& preset = catalogue().find(id)->preset;
    ParamValues v;
    engine::KickEngine::playedValues(preset.macros, preset.values, v);
    return v;
}

/// A pool whose renders can be counted and held back.
struct Pool {
    std::atomic<bool> hold{false};
    std::atomic<int> begun{0};
    std::shared_ptr<engine::RenderPool> pool;

    Pool() {
        engine::RenderPool::Options options;
        options.cores = 4; // one thread
        options.render = [this](const engine::RenderJob& job, std::vector<float>& out, engine::RenderReport& report) {
            ++begun;
            while (hold) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            engine::ReferenceRenderer renderer;
            return renderer.render(job.effective, job.request, out, &report);
        };
        pool = std::make_shared<engine::RenderPool>(options);
    }
    ~Pool() { hold = false; }
};

/// What the window does at each refresh of the display, until a picture has come.
std::optional<ui::KickPicture> wait(ui::KickSource& source, int milliseconds = 10000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < end) {
        if (auto picture = source.take()) return picture;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return {};
}

/// When the envelope of a layer has ended, as the voice sets it up and runs it, in ms.
double envelopeEnd(const ParamValues& v, Layer l, double bpm) {
    const auto value = [&](LayerSlot s) { return static_cast<double>(v.get(engine::pid::layer(l, s))); };
    const dsp::EnvSegment segments[] = {{0.001 * value(LayerSlot::AmpAttack), 1.0f, 0.0f},
                                        {engine::layerHoldSeconds(v, l, bpm), 1.0f, 0.0f},
                                        {0.001 * value(LayerSlot::AmpDecay), 0.0f, v.get(engine::pid::layer(l, LayerSlot::AmpTension))}};
    dsp::Envelope envelope;
    envelope.prepare(48000.0, 64);
    envelope.setSegments(segments, 3);
    envelope.noteOn();
    float sample = 0.0f;
    int n = 0;
    for (; !envelope.finished(); ++n) envelope.process(&sample, 1);
    return n / 48.0;
}

/// The layer alone, without any effect.
std::vector<float> solo(ParamValues v, Layer l, double bpm) {
    for (const auto& spec : engine::ParamRegistry::instance().all()) // every switch off, layers and effects
        if (spec.type == engine::ParamType::Bool && spec.name.ends_with(" On")) v.set(spec.id, 0.0f);
    v.set(engine::pid::layer(l, LayerSlot::Enabled), 1.0f);
    std::vector<float> out;
    engine::ReferenceRenderer renderer;
    engine::RenderRequest request;
    request.note = 29;
    request.bpm = bpm;
    REQUIRE(renderer.render(v, request, out));
    return out;
}

/// After a layer has ended, the DC filter of the output still swings out, each sample the same part of the
/// one before. How far the sound is from that: just before `ms`, and from there on.
struct Around {
    double before = 0.0, after = 0.0;
};
Around soundAround(const std::vector<float>& x, double ms) {
    const auto at = [&](double t) { return std::min(static_cast<std::size_t>(std::max(48.0 * t, 1.0)), x.size()); };
    double up = 0.0, down = 0.0;
    for (std::size_t i = at(ms + 0.5); i < at(ms + 5.5); ++i) {
        up += static_cast<double>(x[i]) * static_cast<double>(x[i - 1]);
        down += static_cast<double>(x[i - 1]) * static_cast<double>(x[i - 1]);
    }
    const double part = down > 0.0 ? up / down : 0.0;
    const auto most = [&](double from, double to) {
        double out = 0.0;
        for (std::size_t i = at(from); i < at(to); ++i) out = std::max(out, std::abs(static_cast<double>(x[i]) - part * static_cast<double>(x[i - 1])));
        return out;
    };
    return {most(ms - 1.0, ms - 0.1), most(ms + 0.5, ms + 5.5)};
}

struct Text {
    juce::String words;
    juce::Rectangle<float> area, ink;
};

struct Shown {
    ui::Theme theme;
    ui::KickDisplay display{theme};
    std::vector<Text> texts;

    Shown(int width, int height) {
        theme.onText = [this](const ui::DrawnText& t) {
            const auto at = display.getLocalPoint(t.owner, juce::Point<float>());
            texts.push_back({t.text, t.area + at, t.ink + at});
        };
        display.setSize(width, height);
    }
    void draw(ui::KickPicture kick) {
        display.show({std::move(kick), "F0", 155.0, {}});
        texts.clear();
        (void)display.createComponentSnapshot(display.getLocalBounds());
    }
};

} // namespace

TEST_CASE("the display asks for a kick once and gets the one that plays", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    CHECK_FALSE(source.take());
    source.want(played("raw_01"), 29, 155.0, 48000.0);
    const auto first = wait(source);
    REQUIRE(first);

    ParamValues v = played("raw_01");
    std::vector<float> kick;
    engine::ReferenceRenderer renderer;
    engine::RenderRequest request;
    request.note = 29;
    request.bpm = 155.0;
    REQUIRE(renderer.render(v, request, kick));
    CHECK(std::abs(first->lengthMs - static_cast<double>(kick.size()) / 48.0) < 1e-9);
    CHECK(*std::ranges::max_element(first->high) == *std::ranges::max_element(kick));
    CHECK(*std::ranges::min_element(first->low) == *std::ranges::min_element(kick));
    CHECK(first->high.size() == 300);

    // The same kick again and again, also with a value that no render depends on: nothing new.
    for (int i = 0; i < 100; ++i) {
        v.set(engine::pid::kMasterGain, i % 2 == 0 ? -6.0f : 0.0f);
        source.want(v, 29, 155.0, 48000.0);
        CHECK_FALSE(source.take());
    }
    CHECK_FALSE(wait(source, 200));
    CHECK(pool.begun == 1);

    source.want(v, 30, 155.0, 48000.0); // another note
    REQUIRE(wait(source));
    CHECK(pool.begun == 2);
}

TEST_CASE("while a knob turns, the newest kick wins", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    ParamValues v = played("raw_01");
    pool.hold = true;
    source.want(v, 29, 155.0, 48000.0);
    while (pool.begun == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    for (int i = 1; i <= 50; ++i) {
        v.set(engine::pid::kVoiceLengthSec, 0.5f + 0.01f * static_cast<float>(i));
        source.want(v, 29, 155.0, 48000.0);
    }
    pool.hold = false;
    // The one under way shows that something moves, then comes the last one, and none in between.
    const auto old = wait(source), last = wait(source);
    REQUIRE(old);
    REQUIRE(last);
    CHECK(std::abs(old->lengthMs - 460.0) < 0.05);
    CHECK(std::abs(last->lengthMs - 1000.0) < 0.05);
    CHECK_FALSE(wait(source, 200));
    CHECK(pool.begun == 2);
}

TEST_CASE("back at the kick that shows, nothing is drawn again", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    ParamValues v = played("raw_01");
    source.want(v, 29, 155.0, 48000.0);
    REQUIRE(wait(source));
    pool.hold = true;
    ParamValues other = v;
    other.set(engine::pid::kVoiceLengthSec, 0.9f);
    source.want(other, 29, 155.0, 48000.0);
    while (pool.begun < 2) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    source.want(v, 29, 155.0, 48000.0); // an undo while the other one is made
    pool.hold = false;
    const auto next = wait(source, 500);
    if (next) { // it may show for a moment, but the kick that is set has to be the last to come
        const auto last = wait(source);
        REQUIRE(last);
        CHECK(std::abs(last->lengthMs - 460.0) < 0.05);
    }
}

TEST_CASE("a kick that could not be made leaves no old one behind and is tried again", "[ui][p7-ui-005]") {
    std::atomic<bool> fails{false};
    std::atomic<int> begun{0};
    engine::RenderPool::Options options;
    options.cores = 4; // one thread
    options.render = [&](const engine::RenderJob&, std::vector<float>& out, engine::RenderReport&) {
        ++begun;
        if (fails) return false;
        out.assign(4800, 0.5f);
        return true;
    };
    const auto pool = std::make_shared<engine::RenderPool>(options);
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool));
    source.want(played("raw_01"), 29, 155.0, 48000.0);
    const auto first = wait(source);
    REQUIRE(first);
    CHECK(first->lengthMs > 0.0);
    fails = true;
    source.want(played("raw_01"), 30, 155.0, 48000.0);
    const auto none = wait(source);
    REQUIRE(none); // the kick of note 29 must not stay as if it were this one
    CHECK(none->lengthMs == 0.0);
    CHECK(none->high.empty());
    CHECK_FALSE(wait(source, 300)); // said once
    CHECK(begun <= 4); // not without a pause
    fails = false;
    const auto late = wait(source);
    REQUIRE(late);
    CHECK(late->note == 30);
    CHECK(late->lengthMs > 0.0);
}

TEST_CASE("a kick made at the second try stays, also when nobody looked meanwhile", "[ui][p7-ui-005]") {
    std::atomic<int> begun{0};
    engine::RenderPool::Options options;
    options.cores = 4; // one thread
    options.render = [&](const engine::RenderJob&, std::vector<float>& out, engine::RenderReport&) {
        out.assign(4800, 0.5f);
        return ++begun > 1;
    };
    const auto pool = std::make_shared<engine::RenderPool>(options);
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool));
    source.want(played("raw_01"), 29, 155.0, 48000.0);
    while (begun < 2) std::this_thread::sleep_for(std::chrono::milliseconds(5)); // a hidden window
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const auto kick = wait(source);
    REQUIRE(kick);
    CHECK(kick->lengthMs > 0.0);
    CHECK_FALSE(wait(source, 300));
}

TEST_CASE("the waveform has no seams at any scale", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    ui::Theme theme;
    const bool byHost = GENERATE(false, true); // the screen scales the window, or the host the editor inside its own
    for (const float scale : {1.0f, 1.25f, 1.5f, 1.75f, 2.0f})
        for (const int left : {16, 17, 18, 19, 20}) {
            INFO(scale << " at " << left << (byHost ? " by the host" : ""));
            juce::Component window, editor;
            editor.setSize(960, 240);
            window.setSize(1920, 480);
            window.addAndMakeVisible(editor);
            if (byHost) editor.setTransform(juce::AffineTransform::scale(scale));
            ui::KickDisplay display{theme};
            editor.addAndMakeVisible(display);
            display.setBounds(left, 4, 928, 230);
            ui::KickPicture kick; // as loud in every column, so every line of pixels is of one colour
            kick.lengthMs = 400.0;
            kick.high.assign(ui::kPictureColumns, 0.7f);
            kick.low.assign(ui::kPictureColumns, -0.45f);
            display.show({std::move(kick), "F0", 155.0, 300.0});
            const auto image = window.createComponentSnapshot(window.getLocalBounds(), true, byHost ? 1.0f : scale);
            const auto plot = editor.getLocalArea(&display.plot(), display.plot().plot().getSmallestIntegerContainer()).toFloat() * scale;
            const int from = juce::roundToInt(plot.getX() + 0.05f * plot.getWidth()), to = juce::roundToInt(plot.getX() + 0.7f * plot.getWidth());
            const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
            int worst = 0, tones = 0;
            for (int y = juce::roundToInt(plot.getY()); y < juce::roundToInt(plot.getBottom()); ++y) {
                const auto first = pixels.getPixelColour(from, y);
                tones += first.getBrightness() > 0.3f ? 1 : 0;
                for (int x = from; x < to; ++x) worst = std::max(worst, std::abs(pixels.getPixelColour(x, y).getGreen() - first.getGreen()));
            }
            CHECK(tones > 50); // the waveform is there
            CHECK(worst <= 2); // of 255: rounding is 1 without strips and 2 with them, a seam 36 to 44
        }
}

TEST_CASE("a host rate that the renderer refuses still shows the kick", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    int note = 29;
    for (const double rate : {22050.0, 32000.0, 0.0, 44100.0, 96000.0, 192000.0}) {
        INFO(rate);
        source.want(played("raw_01"), ++note, 155.0, rate);
        const auto kick = wait(source, 3000);
        REQUIRE(kick);
        CHECK(std::abs(kick->lengthMs - 460.0) < 0.05);
    }
}

TEST_CASE("a kick that is dear to make leaves the pool to others", "[ui][p7-ui-005]") {
    using Clock = std::chrono::steady_clock;
    std::mutex mutex;
    std::vector<std::pair<Clock::time_point, Clock::time_point>> renders;
    engine::RenderPool::Options options;
    options.cores = 4; // one thread
    options.render = [&](const engine::RenderJob&, std::vector<float>& out, engine::RenderReport&) {
        const auto begin = Clock::now();
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        out.assign(4800, 0.5f);
        const std::lock_guard lock(mutex);
        renders.emplace_back(begin, Clock::now());
        return true;
    };
    const auto pool = std::make_shared<engine::RenderPool>(options);
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool));
    ParamValues v = played("raw_01");
    const auto end = Clock::now() + std::chrono::milliseconds(1500);
    for (int i = 0; Clock::now() < end; ++i) { // a value that never rests
        v.set(engine::pid::kVoiceLengthSec, 0.5f + 0.001f * static_cast<float>(i % 400));
        source.want(v, 29, 155.0, 48000.0);
        (void)source.take();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const std::lock_guard lock(mutex);
    REQUIRE(renders.size() >= 2);
    for (std::size_t i = 1; i < renders.size(); ++i) // a quarter of one thread at most
        CHECK(renders[i].first - renders[i - 1].second >= 3 * std::chrono::milliseconds(80));
}

TEST_CASE("a kick that another instance holds needs no render", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource one(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    ui::KickSource two(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    pool.hold = true; // both ask while it is made
    one.want(played("raw_01"), 29, 155.0, 48000.0);
    two.want(played("raw_01"), 29, 155.0, 48000.0);
    while (pool.begun == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    pool.hold = false;
    const auto a = wait(one), b = wait(two);
    REQUIRE(a);
    REQUIRE(b);
    CHECK(a->high == b->high);
    CHECK(a->low == b->low);
    CHECK(pool.begun == 1);
}

TEST_CASE("marks of values between two steps are those of the render", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    ParamValues v = played("raw_01");
    v.set(engine::pid::layer(Layer::Punch, LayerSlot::LengthMode), 1.0f);
    v.set(engine::pid::layer(Layer::Punch, LayerSlot::AmpHoldBeats), 0.0504f); // the engine plays 0.05
    source.want(v, 29, 20.0, 48000.0);
    const auto kick = wait(source);
    REQUIRE(kick);
    CHECK(std::abs(kick->punchEndMs - envelopeEnd(v.quantised(), Layer::Punch, 20.0)) < 0.1);
}

TEST_CASE("the line shows the tempo the kick is made for", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    Shown shown(936, 230);
    shown.draw(ui::pictureOf(played("raw_01"), 29, 155.0, 300));
    for (const auto& [host, words] : {std::pair{0.0, "20 BPM"}, {-3.0, "20 BPM"}, {1.0e6, "999 BPM"},
                                      {std::numeric_limits<double>::infinity(), " BPM"}, {174.6, "175 BPM"}}) {
        INFO(host);
        shown.display.showTempo(host);
        CHECK(shown.display.line().contains(words));
        const int bpm = shown.display.line().fromFirstOccurrenceOf("   ", false, false).getIntValue();
        CHECK(bpm >= 20);
        CHECK(bpm <= 999);
    }
}

TEST_CASE("a window can close while its kick is made", "[ui][p7-ui-005]") {
    Pool pool;
    pool.hold = true;
    {
        ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
        source.want(played("raw_01"), 29, 155.0, 48000.0);
        while (pool.begun == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } // must not wait for the render
    pool.hold = false;
    ui::KickSource again(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    again.want(played("zaag_02"), 29, 155.0, 96000.0); // shown at a rate that costs little
    REQUIRE(wait(again));
}

TEST_CASE("a kick over the limit is not made, and the display says so", "[ui][p7-ui-005]") {
    Pool pool;
    ui::KickSource source(300, std::make_unique<engine::PooledExecutor>(pool.pool));
    ParamValues v = played("raw_01");
    v.set(engine::pid::layer(Layer::Tail, LayerSlot::LengthMode), 1.0f);
    v.set(engine::pid::layer(Layer::Tail, LayerSlot::AmpHoldBeats), 4.0f);
    source.want(v, 29, 20.0, 48000.0); // four beats at 20 BPM are 12 seconds
    const auto picture = wait(source);
    REQUIRE(picture);
    CHECK(picture->high.empty());
    CHECK(picture->lengthMs > 9500.0);
    CHECK(pool.begun == 0);

    const juce::ScopedJuceInitialiser_GUI juce;
    Shown shown(936, 230);
    shown.draw(*picture);
    CHECK(std::ranges::any_of(shown.texts, [](const Text& t) { return t.words == "This kick is too long to draw."; }));
}

TEST_CASE("the marks stand where the layers of the engine end", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    Shown shown(936, 230);
    std::mt19937 random(5);
    const auto between = [&](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random); };
    int toks = 0, punches = 0, hitsLater = 0, listened = 0, heard = 0;
    for (const auto& entry : catalogue().entries())
        for (int round = 0; round < 3; ++round) {
            INFO(entry.id << " round " << round);
            ParamValues v = played(entry.id);
            const double bpm = round == 0 ? 155.0 : static_cast<double>(between(120.0f, 220.0f));
            if (round > 0) { // the punch as somebody may set it
                v.set(engine::pid::layer(Layer::Punch, LayerSlot::Enabled), 1.0f);
                v.set(engine::pid::layer(Layer::Punch, LayerSlot::AmpAttack), between(0.0f, 5.0f));
                v.set(engine::pid::layer(Layer::Punch, LayerSlot::AmpDecay), between(20.0f, 150.0f));
            }
            if (round == 2) {
                v.set(engine::pid::retrig(engine::pid::RetrigSlot::Enabled), 1.0f);
                v.set(engine::pid::retrig(engine::pid::RetrigSlot::Count), 2.0f);
                v.set(engine::pid::retrig(engine::pid::RetrigSlot::OffsetBeats), 0.25f);
            }
            const auto kick = ui::pictureOf(v, 29, bpm, 1000);
            REQUIRE(kick.lengthMs > 0.0);
            shown.draw(kick);
            const auto on = [&](Layer l) { return v.getBool(engine::pid::layer(l, LayerSlot::Enabled)); };
            for (const auto& mark : shown.display.plot().marks()) {
                INFO(mark.name << " at " << mark.ms);
                // Where it is drawn, read back from its place in the window.
                const auto plot = shown.display.plot().plot();
                const double drawn = static_cast<double>((mark.x - plot.getX()) / plot.getWidth()) * kick.lengthMs;
                double end = 0.0;
                Layer last = Layer::Punch;
                if (mark.name == "TOK") {
                    ++toks;
                    for (const Layer l : {Layer::Tok, Layer::Tick, Layer::Noise})
                        if (on(l))
                            if (const double e = envelopeEnd(v, l, bpm); e <= 30.1 && e > end) end = e, last = l;
                } else {
                    ++punches;
                    end = envelopeEnd(v, Layer::Punch, bpm);
                }
                if (round == 0 && end + 6.0 < kick.lengthMs) { // and heard
                    const auto [before, after] = soundAround(solo(v, last, bpm), drawn);
                    INFO("before " << before << ", after " << after);
                    CHECK(after < 1.0e-4);
                    heard += before > 5.0 * after ? 1 : 0;
                    ++listened;
                }
                if (last == Layer::Punch && v.getBool(engine::pid::retrig(engine::pid::RetrigSlot::Enabled))) {
                    ++hitsLater;
                    end += v.getInt(engine::pid::retrig(engine::pid::RetrigSlot::Count)) *
                           static_cast<double>(v.get(engine::pid::retrig(engine::pid::RetrigSlot::OffsetBeats))) * 60000.0 / bpm;
                }
                CHECK(std::abs(drawn - std::min(end, kick.lengthMs)) <= 1.0);
            }
        }
    CHECK(toks > 10);
    CHECK(punches > 30);
    CHECK(hitsLater > 10);
    INFO(heard << " of " << listened);
    CHECK(heard >= 10); // some layers are too quiet at their end to hear when it is
}

TEST_CASE("no label of the display meets another at any setting", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    for (const auto [width, height] : {std::pair{936, 230}, {608, 290}, {936, 290}}) {
        Shown shown(width, height);
        for (const double length : {250.0, 460.0, 2000.0, 8000.0})
            for (const double tok : {0.0, 0.5, 30.0})
                for (const double punchPart : {0.0, 0.01, 0.2, 0.9, 0.97, 1.0})
                    for (const double sweep : {0.0, 1.0, 4.0, 12.0, 96.0})
                        for (const double sweepMs : {1.0, 30.0, 0.5 * length, 0.9 * length, 0.999 * length, 2000.0})
                            for (const double noteHz : {8.2, 43.65, 12543.0}) {
                                ui::KickPicture k;
                                k.lengthMs = length;
                                k.low.assign(200, -0.5f);
                                k.high.assign(200, 0.5f);
                                k.tokEndMs = tok;
                                k.punchEndMs = std::max(tok, punchPart * length);
                                const auto line = [&](double semitones, double ms) {
                                    ui::PitchLine l;
                                    l.sweepSemitones = semitones;
                                    l.sweepMs = ms;
                                    l.noteHz = noteHz;
                                    for (int i = 0; i <= 20; ++i) {
                                        const double at = length * i / 20.0;
                                        l.points.push_back({at, noteHz * std::exp2(semitones * std::max(0.0, 1.0 - at / ms) / 12.0)});
                                    }
                                    return l;
                                };
                                k.pitch.push_back(line(sweep, sweepMs));
                                if (sweepMs < 100.0) k.pitch.push_back(line(96.0, 200.0)); // a wide axis over a flat line
                                shown.draw(std::move(k));
                                const auto room = shown.display.getLocalBounds().toFloat();
                                for (std::size_t i = 0; i < shown.texts.size(); ++i) {
                                    const auto& a = shown.texts[i];
                                    if (!room.contains(a.ink) || !a.area.expanded(0.01f).contains(a.ink))
                                        FAIL(a.words << " is cut: " << width << " " << length << " " << tok << " " << punchPart << " " << sweep << " " << sweepMs << " " << noteHz);
                                    for (std::size_t j = 0; j < i; ++j)
                                        if (a.ink.intersects(shown.texts[j].ink))
                                            FAIL(a.words << " over " << shown.texts[j].words << ": " << width << " " << length << " " << tok << " " << punchPart
                                                         << " " << sweep << " " << sweepMs << " " << noteHz);
                                }
                            }
    }
    SUCCEED();
}

TEST_CASE("a pitch that hardly falls has no label that says +0", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    Shown shown(936, 230);
    for (const auto [semitones, label] : {std::pair{0.0, false}, {0.3, false}, {0.6, true}, {12.0, true}}) {
        INFO(semitones);
        ParamValues v = played("raw_01");
        v.set(engine::pid::layer(Layer::Tail, LayerSlot::PitchStart), static_cast<float>(semitones));
        shown.draw(ui::pictureOf(v, 29, 155.0, 500));
        int labels = 0, zero = 0;
        for (const auto& t : shown.texts) labels += t.words.endsWith(" st") ? 1 : 0, zero += t.words == "+0 st" ? 1 : 0;
        CHECK(zero == 0);
        CHECK(labels == (label ? 1 : 0));
    }
}

TEST_CASE("the waveform is drawn when a kick is shown and at no other time", "[ui][p7-ui-005]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    struct Window final : juce::Component { // what is around the display draws itself again and again
        void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); }
    } window;
    Shown shown(936, 230);
    window.setSize(960, 620);
    window.addAndMakeVisible(shown.display);
    const auto look = [&] { (void)window.createComponentSnapshot(window.getLocalBounds()); };
    shown.display.show({ui::pictureOf(played("raw_01"), 29, 155.0, 500), "F0", 155.0, {}});
    look();
    const int before = shown.display.plot().wavesDrawn();
    CHECK(before >= 1);
    for (int i = 0; i < 100; ++i) look();
    CHECK(shown.display.plot().wavesDrawn() == before);
    shown.display.show({ui::pictureOf(played("zaag_02"), 29, 155.0, 500), "F0", 155.0, {}});
    look();
    CHECK(shown.display.plot().wavesDrawn() == before + 1);
    // Another tempo with the same kick: the line changes, the waveform stays.
    CHECK(shown.display.line().contains("155 BPM"));
    shown.display.showTempo(200.0);
    look();
    CHECK(shown.display.line().contains("200 BPM"));
    CHECK(shown.display.plot().wavesDrawn() == before + 1);
    window.removeAllChildren();
}
