// P7-UI-001 to 003: the window as it is drawn (docs/contracts/P7-UI-001.md rows 2, 3, 4, 6, 7).
#include "../Mockups.h"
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
    static const engine::PresetCatalog c(engine::bundledPresets());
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
        // The colour that fills most of the box is the background the text named.
        std::map<juce::uint32, int> colours;
        const auto box = t.ink.expanded(2.0f, 2.0f).getSmallestIntegerContainer().getIntersection(d.image.getBounds());
        for (int y = box.getY(); y < box.getBottom(); ++y)
            for (int x = box.getX(); x < box.getRight(); ++x) ++colours[d.image.getPixelAt(x, y).getARGB()];
        const juce::Colour most(std::ranges::max_element(colours, {}, [](const auto& c) { return c.second; })->first);
        const juce::Colour named = ui::Theme::colour(t.on);
        INFO("stands on " << most.toString());
        CHECK(std::max({std::abs(most.getRed() - named.getRed()), std::abs(most.getGreen() - named.getGreen()),
                        std::abs(most.getBlue() - named.getBlue())}) <= 2);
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
        CHECK(picture.pitch.front().begins);
        const double top = picture.noteHz * std::exp2(picture.sweepSemitones / 12.0);
        CHECK(std::abs(picture.pitch.front().hz / top - 1.0) < 0.005);
        for (std::size_t i = 1; i < picture.pitch.size(); ++i) CHECK(picture.pitch[i].ms >= picture.pitch[i - 1].ms);
    }
}

TEST_CASE("sections and pitch of a known preset", "[ui][p7-ui-003]") {
    // raw_01: tick 3 ms; punch 0.3 + 40 + 130 ms; both sweep 66 semitones in 380 ms; key tracking 1.
    const auto p = ui::pictureOf(catalogue().find("raw_01")->preset, 29, 155.0, 100);
    CHECK(std::abs(p.tokEndMs - 3.0) < 1e-3);
    CHECK(std::abs(p.punchEndMs - 170.3) < 1e-3);
    CHECK(std::abs(p.lengthMs - 460.0) < 0.05);
    CHECK(std::abs(p.noteHz - 43.6535) < 1e-3);
    CHECK(std::abs(p.pitch.back().hz - 43.6535) < 1e-3);
    CHECK(std::abs(p.pitch.front().hz - 43.6535 * std::exp2(5.5)) < 0.01);
    // As in Ableton Live (D-685), one octave below render_cli.
    CHECK(ui::noteName(29) == "F0");
    CHECK(ui::noteName(60) == "C3");
    CHECK(ui::noteName(0) == "C-2");
    CHECK(ui::noteName(127) == "G8");
}
