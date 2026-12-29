// P7-UI-001 to 003: the window as it is drawn (docs/contracts/P7-UI-001.md rows 2, 3, 4, 6, 7).
#include "../Difference.h"
#include "../Mockups.h"
#include "RetiredPresets.h"
#include "engine/KeyTracking.h"
#include "engine/ReferenceRenderer.h"
#include "ui/Views.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace km;
using ui::Tone;

namespace {

const engine::PresetCatalog& catalogue() {
    static const engine::PresetCatalog c(test::testPresets());
    return c;
}

std::string nameOf(Tone t) { return ui::palette::kTones[static_cast<std::size_t>(t)].name; }

struct Text {
    std::string words;
    juce::Rectangle<float> area, ink; ///< in the window
    Tone tone, on;
    const juce::Component* owner;
};

/// A window, its picture and every text in it.
struct Drawn {
    ui::Theme theme;
    std::vector<Text> texts;
    std::unique_ptr<ui::MainView> view;
    juce::Image image;

    explicit Drawn(ui::ViewState state) {
        view = std::make_unique<ui::MainView>(theme, std::move(state));
        theme.onText = [this](const ui::DrawnText& t) {
            const auto at = view->getLocalPoint(t.owner, juce::Point<float>());
            texts.push_back({t.text.toStdString(), t.area + at, t.ink + at, t.tone, t.on, t.owner});
        };
        image = view->createComponentSnapshot(view->getLocalBounds()).convertedToFormat(juce::Image::RGB);
    }
};

void checkBounds(const juce::Component& parent) {
    std::vector<const juce::Component*> shown;
    for (const auto* child : parent.getChildren()) {
        if (!child->isVisible()) continue;
        INFO(parent.getName() << " > " << child->getName() << " " << child->getBounds().toString());
        CHECK_FALSE(child->getBounds().isEmpty());
        CHECK(parent.getLocalBounds().contains(child->getBounds()));
        for (const auto* other : shown) {
            INFO("over " << other->getName());
            CHECK_FALSE(child->getBounds().intersects(other->getBounds()));
        }
        shown.push_back(child);
        checkBounds(*child);
    }
}

/// The colour that fills most of the box of a text.
juce::Colour paperOf(const Drawn& d, const Text& t) {
    std::map<juce::uint32, int> colours;
    const auto box = t.ink.expanded(2.0f, 2.0f).getSmallestIntegerContainer().getIntersection(d.image.getBounds());
    for (int y = box.getY(); y < box.getBottom(); ++y)
        for (int x = box.getX(); x < box.getRight(); ++x) ++colours[d.image.getPixelAt(x, y).getARGB()];
    return juce::Colour(std::ranges::max_element(colours, {}, [](const auto& c) { return c.second; })->first);
}

bool standsOnItsPaper(const Drawn& d, const Text& t) {
    const auto most = paperOf(d, t), named = ui::Theme::colour(t.on);
    return std::max({std::abs(most.getRed() - named.getRed()), std::abs(most.getGreen() - named.getGreen()),
                     std::abs(most.getBlue() - named.getBlue())}) <= 2;
}

void checkTexts(const Drawn& d) {
    REQUIRE(d.texts.size() > 20);
    const auto pairs = ui::palette::kPairs;
    for (std::size_t i = 0; i < d.texts.size(); ++i) {
        const Text& t = d.texts[i];
        INFO("'" << t.words << "' " << nameOf(t.tone) << " on " << nameOf(t.on) << ", needs " << t.ink.toString() << " has "
                 << t.area.toString());
        CHECK(t.area.expanded(0.01f).contains(t.ink));
        CHECK(d.view->getLocalBounds().toFloat().contains(t.ink));
        const auto own = d.view->getLocalArea(t.owner, t.owner->getLocalBounds().toFloat());
        CHECK(own.expanded(0.01f).contains(t.ink)); // else its component cuts it
        CHECK(std::ranges::any_of(pairs, [&](const ui::TextPair& p) { return p.ink == t.tone && p.paper == t.on; }));
        for (std::size_t j = 0; j < i; ++j) {
            INFO("over '" << d.texts[j].words << "' " << d.texts[j].ink.toString());
            CHECK_FALSE(t.ink.intersects(d.texts[j].ink));
        }
        INFO("stands on " << paperOf(d, t).toString());
        CHECK(standsOnItsPaper(d, t));
    }
}

ui::ViewState allOfTheLongest() {
    // Every kind of block and shaper there is, spread over the five cards.
    auto view = ui::mockups::state(catalogue(), ui::mockups::kPreset, ui::mockups::kStates[0]);
    const auto& registry = engine::ParamRegistry::instance();
    std::vector<ui::BlockItem> all;
    for (const auto& spec : registry.all()) {
        if (spec.key == "shpA.type")
            for (std::size_t i = 0; i < spec.choices.size(); ++i) {
                engine::PresetEntry entry = *catalogue().find("init");
                entry.preset.macros = {};
                entry.preset.values.set(engine::pid::shaper(0, engine::pid::ShaperSlot::Enabled), 1.0f);
                entry.preset.values.set(spec.id, static_cast<float>(i));
                const auto one = ui::viewOf(entry, 29, 150.0); // a name of its own: the loop below keeps only a part of it
                for (const auto& b : one.layers[2].blocks)
                    if (b.id == "shpA") all.push_back(b);
            }
        if (spec.group.starts_with("fx.") && spec.name.ends_with(" On") && spec.key != "out.normalise" &&
            !spec.key.starts_with("widener") && !spec.key.starts_with("monoBelow") && !spec.key.starts_with("busClip"))
            all.push_back({spec.group, juce::String(spec.name).upToLastOccurrenceOf(" On", false, false), true});
    }
    all.push_back({"eq01", "EQ x16", false});
    REQUIRE(all.size() >= 11 + 11);
    REQUIRE(all.size() <= view.layers.size() * ui::kBlocksPerCard); // every one of them has to be drawn
    for (std::size_t card = 0; card < view.layers.size(); ++card) {
        const auto from = std::min(card * ui::kBlocksPerCard, all.size());
        view.layers[card].blocks.assign(all.begin() + static_cast<std::ptrdiff_t>(from),
                                        all.begin() + static_cast<std::ptrdiff_t>(std::min(from + ui::kBlocksPerCard, all.size())));
        view.layers[card].level = "-60.0 dB";
    }
    return view;
}

} // namespace

TEST_CASE("nothing is clipped, overlaps or stands on a colour it does not name", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    for (const auto& entry : catalogue().entries())
        for (const auto state : ui::mockups::kStates) {
            INFO(entry.id << ", " << state);
            const Drawn d(ui::mockups::state(catalogue(), entry.id, state, entry.id == "init" ? "tail" : "shpA"));
            CHECK(d.image.getBounds() == juce::Rectangle<int>(960, 620));
            checkBounds(*d.view);
            checkTexts(d);
        }
}

TEST_CASE("every block, every panel and a second state of the header fit", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    auto view = allOfTheLongest();
    view.header.showsB = view.header.canRedo = true;
    view.header.status = ui::RenderStatus::Rendering;
    view.header.cpuPercent = 100.0f;
    view.header.quality = "Offline";
    const Drawn d(std::move(view));
    checkBounds(*d.view);
    checkTexts(d);

    std::set<std::string> groups;
    for (const auto& spec : engine::ParamRegistry::instance().all())
        if (spec.group != "global" && !spec.group.starts_with("macro") && !spec.group.starts_with("lane")) groups.insert(spec.group);
    REQUIRE(groups.size() > 30);
    for (const auto& group : groups) {
        INFO(group);
        const Drawn p(ui::mockups::state(catalogue(), "raw_01", ui::mockups::kStates[1], group));
        checkBounds(*p.view);
        checkTexts(p);
    }
}

TEST_CASE("Design A as chosen: no mascot in the header, no word on verification in a list", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto holds = [](const auto& self, const juce::Component& c, const juce::String& name) -> bool {
        return c.getName() == name || std::ranges::any_of(c.getChildren(), [&](const auto* child) { return self(self, *child, name); });
    };
    for (const auto& entry : catalogue().entries())
        for (const auto state : ui::mockups::kStates) {
            INFO(entry.id << ", " << state);
            const Drawn d(ui::mockups::state(catalogue(), entry.id, state));
            const auto* header = d.view->getChildComponent(0);
            REQUIRE(header->getName() == "Header");
            CHECK_FALSE(holds(holds, *header, "Mascot"));
            int words = 0;
            for (const Text& t : d.texts) words += juce::String(t.words).containsIgnoreCase("verified") ? 1 : 0;
            // Once in the details of the chosen kick, and nowhere else.
            CHECK(words == (state == ui::mockups::kStates[2] && entry.id != "init" ? 1 : 0));
            // A card of a bundled kick hides nothing.
            for (const auto& layer : ui::mockups::state(catalogue(), entry.id, state).layers)
                if (layer.blocks.size() > ui::kBlocksPerCard) UNSCOPED_INFO(layer.name << " " << layer.blocks.size());
            CHECK(std::ranges::none_of(d.texts, [](const Text& t) { return std::isdigit(static_cast<unsigned char>(t.words.front())) != 0 && t.words.ends_with(" more"); }));
        }
}

TEST_CASE("the descriptions are for musicians", "[ui][p7-ui-003]") {
    for (const auto& entry : catalogue().entries()) {
        INFO(entry.id);
        const juce::String text(entry.preset.meta.description);
        CHECK(text.length() <= 170);
        for (const char* word : {"Hz", "shaper", "bell", "shelf", "tanh", "low-pass", "saturator", "clip last", "tempo-relative"})
            CHECK_FALSE(text.containsIgnoreCase(word));
    }
}

TEST_CASE("the checks see a text that is cut and one on another colour", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    auto view = ui::mockups::state(catalogue(), "raw_01", ui::mockups::kStates[0]);
    view.layers[0].blocks[0].name = "A name much too long for a chip";
    const Drawn d(std::move(view));
    const auto it = std::ranges::find_if(d.texts, [](const Text& t) { return t.words.starts_with("A name much"); });
    REQUIRE(it != d.texts.end());
    CHECK_FALSE(it->area.contains(it->ink));

    const auto ready = std::ranges::find_if(d.texts, [](const Text& t) { return t.words == "Ready"; });
    REQUIRE(ready != d.texts.end());
    CHECK(standsOnItsPaper(d, *ready));
    for (const Tone other : {Tone::Panel, Tone::Raised, Tone::Accent}) {
        Text wrong = *ready;
        wrong.on = other;
        CHECK_FALSE(standsOnItsPaper(d, wrong));
    }
}

TEST_CASE("green is for a state only, and a state shows without colour", "[ui][p7-ui-001]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto grey = [](const juce::Image& image, juce::Rectangle<int> r) {
        std::vector<int> out;
        for (int y = r.getY(); y < r.getBottom(); ++y)
            for (int x = r.getX(); x < r.getRight(); ++x) out.push_back(image.getPixelAt(x, y).getPerceivedBrightness() > 0.3f ? 1 : 0);
        return out;
    };
    for (const auto state : ui::mockups::kStates)
        for (const auto& t : Drawn(ui::mockups::state(catalogue(), "raw_01", state)).texts)
            if (t.tone == Tone::State) CHECK((t.words == "Ready" || t.words == "Verified"));

    auto on = ui::mockups::state(catalogue(), "raw_01", ui::mockups::kStates[0]);
    auto off = on;
    REQUIRE(on.layers[2].blocks.at(1).on);
    off.layers[2].blocks[1].on = false;
    const Drawn a(std::move(on)), b(std::move(off));
    // The dot of that chip: full or a ring, as shapes in black and white.
    const auto chip = std::ranges::find_if(a.texts, [](const Text& t) { return t.words == "EQ" && t.area.getX() > 380.0f; });
    REQUIRE(chip != a.texts.end());
    const auto dot = juce::Rectangle<float>(chip->area.getX() - 12.0f, chip->area.getCentreY() - 4.0f, 8.0f, 8.0f).toNearestInt();
    const auto full = grey(a.image, dot), ring = grey(b.image, dot);
    int differ = 0;
    for (std::size_t i = 0; i < full.size(); ++i) differ += full[i] != ring[i] ? 1 : 0;
    CHECK(differ >= 8);
}

TEST_CASE("yellow lines stand on black", "[ui][p7-ui-001]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    for (const auto& entry : catalogue().entries()) {
        INFO(entry.id);
        const Drawn d(ui::mockups::state(catalogue(), entry.id, ui::mockups::kStates[0]));
        const auto yellow = ui::Theme::colour(Tone::Highlight);
        // The playhead: the longest upright run of yellow away from the frame.
        int column = 0, top = 0, longest = 0;
        for (int x = 60; x < 880; ++x)
            for (int y = 90, run = 0; y < 330; ++y) {
                run = d.image.getPixelAt(x, y) == yellow ? run + 1 : 0;
                if (run > longest) longest = run, column = x, top = y - run + 1;
            }
        REQUIRE(longest > 60);
        for (const int side : {-1, 1}) {
            int x = column;
            while (d.image.getPixelAt(x, top + longest / 2) == yellow) x += side;
            x += side; // past a column that yellow and its ground share
            int light = 0;
            for (int y = top; y < top + longest; ++y) light += d.image.getPixelAt(x, y).getPerceivedBrightness() > 0.3f ? 1 : 0;
            CHECK(light == 0);
        }
    }
}

TEST_CASE("the panel shows whether its block is on", "[ui][p7-ui-001]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    int on = 0, off = 0;
    for (const char* preset : {"raw_01", "init"})
        for (const char* block : {"shpA", "tail", "noise", "rumble", "fx.widener"}) {
            INFO(preset << ", " << block);
            auto view = ui::mockups::state(catalogue(), preset, ui::mockups::kStates[1], block);
            REQUIRE(view.panel);
            REQUIRE_FALSE(view.panel->rows.empty());
            const auto& entry = *catalogue().find(preset);
            bool enabled = false;
            for (const auto& spec : engine::ParamRegistry::instance().all())
                if (spec.group == block && spec.name.ends_with(" On")) enabled = entry.preset.values.getBool(spec.id);
            CHECK(view.panel->on == enabled);
            const juce::String title = view.panel->title;
            const Drawn d(std::move(view));
            const auto it = std::ranges::find_if(d.texts, [&](const Text& t) { return t.words == title.toStdString() && t.area.getX() > 630.0f; });
            REQUIRE(it != d.texts.end());
            // The middle of the dot: filled with green, or the card behind a ring.
            const auto middle = d.image.getPixelAt(juce::roundToInt(it->area.getX() - 13.0f), juce::roundToInt(it->area.getCentreY()));
            CHECK((middle == ui::Theme::colour(Tone::State)) == enabled);
            ++(enabled ? on : off);
        }
    CHECK(on >= 2);
    CHECK(off >= 2);
}

TEST_CASE("every pitch line is drawn all the way, where the axes say", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    int seconds = 0;
    for (const auto& entry : catalogue().entries()) {
        INFO(entry.id);
        auto view = ui::mockups::state(catalogue(), entry.id, ui::mockups::kStates[0]);
        view.display.playheadMs.reset();
        const auto kick = view.display.kick;
        const Drawn d(std::move(view));
        // Both axes, read from two labels each.
        std::map<double, float> times, pitches;
        std::vector<juce::Rectangle<float>> covered; // by the tags at the nodes
        for (const Text& t : d.texts) {
            const juce::String w(t.words);
            if (t.area.getY() < 60.0f || t.area.getBottom() > 345.0f) continue;
            if (t.tone == Tone::Accent && t.on == Tone::Window) covered.push_back(t.area.expanded(7.0f, 3.0f));
            if (t.tone == Tone::TextDim && w.containsOnly("0123456789")) times[w.getDoubleValue()] = t.area.getCentreX();
            if (t.tone == Tone::Accent && t.on == Tone::Panel && w.containsOnly("0123456789k"))
                pitches[w.getDoubleValue() * (w.endsWith("k") ? 1000.0 : 1.0)] = t.area.getCentreY();
        }
        REQUIRE(times.size() >= 2);
        REQUIRE(pitches.size() >= 2);
        const auto on = [](const std::map<double, float>& axis, double value, const auto& scale) {
            const auto [a, x] = *axis.begin();
            const auto [b, y] = *axis.rbegin();
            return x + (y - x) * static_cast<float>((scale(value) - scale(a)) / (scale(b) - scale(a)));
        };
        for (std::size_t n = 0; n < kick.pitch.size(); ++n) {
            INFO("line " << n);
            const auto& line = kick.pitch[n];
            seconds += n > 0 ? 1 : 0;
            int looked = 0, missing = 0;
            for (const auto& p : line.points) {
                const juce::Point<float> at(on(times, p.ms, [](double v) { return v; }), on(pitches, p.hz, [](double v) { return std::log(v); }));
                // The nodes and their tags stand on the lines; the thick line may cover the thin one.
                if (std::ranges::any_of(covered, [&](const auto& r) { return r.contains(at); })) continue;
                ++looked;
                bool orange = false;
                for (int dy = -3; dy <= 3; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const auto c = d.image.getPixelAt(static_cast<int>(at.x) + dx, static_cast<int>(at.y) + dy);
                        orange = orange || (c.getRed() > c.getBlue() + 60 && c.getRed() > c.getGreen() + 30);
                    }
                missing += orange ? 0 : 1;
            }
            CHECK(looked > 60);
            CHECK(missing == 0);
        }
    }
    CHECK(seconds >= 3); // kicks whose punch has a line of its own
}

TEST_CASE("one changed value is seen when the pictures are compared", "[ui][p7-ui-003]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto shot = [](std::string_view name, const auto& change) {
        auto view = ui::mockups::state(catalogue(), "raw_01", name);
        change(view);
        return Drawn(std::move(view)).image;
    };
    const auto none = [](ui::ViewState&) {};
    for (const auto name : ui::mockups::kStates) {
        INFO(name);
        const auto before = shot(name, none);
        CHECK(ui::mockups::worstTile(before, shot(name, none)) == 0.0);
        CHECK(ui::mockups::worstTile(before, shot(name, [](ui::ViewState& v) { v.header.cpuPercent = 0.3f; })) > ui::mockups::kSameTile);
        CHECK(ui::mockups::worstTile(before, shot(name, [](ui::ViewState& v) { v.macros[1].value = 0.26f; })) > ui::mockups::kSameTile);
    }
    const auto browser = ui::mockups::kStates[2];
    CHECK(ui::mockups::worstTile(shot(browser, none), shot(browser, [](ui::ViewState& v) { v.browser->approval = {}; })) > ui::mockups::kSameTile);
}

TEST_CASE("the picture is the kick", "[ui][p7-ui-003]") {
    for (const auto& entry : catalogue().entries()) {
        INFO(entry.id);
        constexpr int kNote = 29;
        constexpr double kBpm = 155.0;
        const auto picture = ui::pictureOf(entry.preset, kNote, kBpm, 500);

        engine::ParamValues v;
        engine::applyMacros(entry.preset.macros, entry.preset.values, v);
        engine::ReferenceRenderer renderer;
        std::vector<float> kick;
        engine::RenderRequest request;
        request.note = kNote;
        request.bpm = kBpm;
        REQUIRE(renderer.render(v, request, kick));
        CHECK(std::abs(picture.lengthMs - static_cast<double>(kick.size()) / 48.0) < 1e-9);
        REQUIRE(picture.low.size() == 500);
        REQUIRE(picture.high.size() == 500);
        CHECK(*std::ranges::max_element(picture.high) == *std::ranges::max_element(kick));
        CHECK(*std::ranges::min_element(picture.low) == *std::ranges::min_element(kick));
        for (std::size_t i = 0; i < kick.size(); ++i) { // every sample is inside its column or the one beside it
            const std::size_t c = i * 500 / kick.size();
            const std::size_t d = c + 1 < 500 ? c + 1 : c, b = c > 0 ? c - 1 : c;
            if (kick[i] > std::max({picture.high[b], picture.high[c], picture.high[d]}) ||
                kick[i] < std::min({picture.low[b], picture.low[c], picture.low[d]}))
                FAIL("sample " << i);
        }

        CHECK(picture.tokEndMs >= 0.0);
        CHECK(picture.tokEndMs <= picture.punchEndMs);
        CHECK(picture.punchEndMs <= picture.lengthMs);
        REQUIRE_FALSE(picture.pitch.empty());
        for (const auto& line : picture.pitch) {
            // Starts at the top of its own sweep, falls without a jump and lands on its own note.
            CHECK(line.points.front().ms == 0.0);
            CHECK(std::abs(line.points.front().hz / (line.noteHz * std::exp2(line.sweepSemitones / 12.0)) - 1.0) < 0.005);
            const double biggest = std::max(1.0, 0.1 * std::abs(line.sweepSemitones));
            for (std::size_t i = 1; i < line.points.size(); ++i) {
                CHECK(line.points[i].ms > line.points[i - 1].ms);
                CHECK(std::abs(12.0 * std::log2(line.points[i].hz / line.points[i - 1].hz)) < biggest);
            }
            for (const auto& p : line.points)
                if (p.ms >= line.sweepMs) CHECK(std::abs(p.hz / line.noteHz - 1.0) < 1e-6);
        }
    }
}

TEST_CASE("sections and pitch of a known preset", "[ui][p7-ui-003]") {
    // raw_01: tick 3 ms; punch 0.3 + 40 + 130 ms; both sweep 66 semitones in 380 ms; key tracking 1.
    const auto p = ui::pictureOf(catalogue().find("raw_01")->preset, 29, 155.0, 100);
    CHECK(std::abs(p.tokEndMs - 3.0) < 1e-3);
    CHECK(std::abs(p.punchEndMs - 170.3) < 1e-3);
    CHECK(std::abs(p.lengthMs - 460.0) < 0.05);
    REQUIRE(p.pitch.size() == 1); // punch and tail fall alike
    CHECK(std::abs(p.pitch[0].noteHz - 43.6535) < 1e-3);
    CHECK(std::abs(p.pitch[0].points.back().hz - 43.6535) < 1e-3);
    CHECK(std::abs(p.pitch[0].points.front().hz - 43.6535 * std::exp2(5.5)) < 0.01);

    // zaag_02: the punch falls in 354 ms, the tail in 234: a line and its nodes for each.
    const auto z = ui::pictureOf(catalogue().find("zaag_02")->preset, 29, 155.0, 100);
    REQUIRE(z.pitch.size() == 2);
    CHECK(std::abs(z.pitch[0].sweepMs - 234.0) < 1.0);
    CHECK(std::abs(z.pitch[0].points.back().ms - z.lengthMs) < 1e-9);
    CHECK(std::abs(z.pitch[1].sweepMs - 354.0) < 1.0);
    CHECK(std::abs(z.pitch[1].points.back().ms - z.punchEndMs) < 1e-9);
    // As in Ableton Live (D-685), one octave below render_cli.
    CHECK(ui::noteName(29) == "F0");
    CHECK(ui::noteName(60) == "C3");
    CHECK(ui::noteName(0) == "C-2");
    CHECK(ui::noteName(127) == "G8");
}
