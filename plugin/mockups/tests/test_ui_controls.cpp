// P7-UI-010, P7-UI-011: the knobs of the macro row under the hand (docs/contracts/P7-UI-010.md rows 3 to 8).
#include "engine/BundledPresets.h"
#include "engine/PresetCatalog.h"
#include "ui/MacroRow.h"
#include "ui/ViewState.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <optional>
#include <vector>

#if JUCE_LINUX
namespace juce::detail {
bool dispatchNextMessageOnSystemQueue(bool returnIfNoPendingMessages);
}
#endif

using namespace km;

namespace {

constexpr int kLeft = juce::ModifierKeys::leftButtonModifier;
constexpr int kRight = juce::ModifierKeys::rightButtonModifier;
constexpr int kFine = juce::ModifierKeys::commandModifier;

struct Row {
    juce::ScopedJuceInitialiser_GUI juce;
    ui::Theme theme;
    ui::MacroRow row{theme, {{"Punch", 0.4f}, {"Growl", 0.25f}, {"Drive", 0.8f}, {"Boost", 0.82f}}};
    ui::MacroKnob& knob = row.knob(0);
    int begun = 0, ended = 0;

    Row() {
        row.setBounds(0, 0, 936, 138);
        knob.onDragStart = [this] { ++begun; };
        knob.onDragEnd = [this] { ++ended; };
    }
    juce::MouseEvent at(juce::Point<float> p, juce::Point<float> from, int mods, int clicks = 1) {
        const auto now = juce::Time::getCurrentTime();
        return {juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                &knob, &knob, now, from, now, clicks, p != from};
    }
    juce::Point<float> middle() const { return knob.getLocalBounds().getCentre().toFloat(); }
    /// Up by so many pixels, in steps; returns the change of the value.
    double drag(float up, int mods) {
        const double before = knob.getValue();
        const auto from = middle();
        knob.mouseDown(at(from, from, mods));
        for (int i = 1; i <= 10; ++i) knob.mouseDrag(at(from.translated(0.0f, -up * static_cast<float>(i) / 10.0f), from, mods));
        knob.mouseUp(at(from.translated(0.0f, -up), from, mods));
        return knob.getValue() - before;
    }
    double wheel(float delta, int mods) {
        const double before = knob.getValue();
        const juce::Time now(++moment_); // the slider takes a second event of the same moment for a double
        const juce::MouseEvent later(juce::Desktop::getInstance().getMainMouseSource(), middle(), juce::ModifierKeys(mods), 0.0f, 0.0f,
                                     0.0f, 0.0f, 0.0f, &knob, &knob, now, middle(), now, 0, false);
        knob.mouseWheelMove(later, {0.0f, delta, false, false, false});
        return knob.getValue() - before;
    }
    juce::Label& number() {
        for (auto* child : knob.getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child)) return *label;
        throw std::runtime_error("no number");
    }
    void type(const juce::String& words) {
        knob.showTextBox();
        REQUIRE(number().getCurrentTextEditor() != nullptr);
        number().getCurrentTextEditor()->setText(words, false);
        number().hideEditor(false);
    }

private:
    juce::int64 moment_ = 1000;
};

} // namespace

TEST_CASE("the row shows the macros of the kick and no others", "[ui][p7-ui-010]") {
    Row r;
    const auto shown = [&] {
        juce::StringArray names;
        for (std::size_t i = 0; i < ui::MacroRow::kKnobs; ++i)
            if (r.row.knob(i).isVisible()) names.add(r.row.knob(i).getTitle());
        return names.joinIntoString("|");
    };
    CHECK(shown() == "1 Punch|2 Growl|3 Drive|4 Boost");
    r.row.setNames({"Tail", "Drive", "Bells", "Boost", "Sub", "Shine"});
    CHECK(shown() == "1 Tail|2 Drive|3 Bells|4 Boost|5 Sub|6 Shine");
    CHECK(r.row.knob(5).isEnabled());
    CHECK_FALSE(r.row.knob(6).isEnabled());
    CHECK(r.row.knob(6).getTitle() == "7 unused");
    // Evenly over the row, all of it inside.
    for (std::size_t i = 1; i < 6; ++i)
        CHECK(std::abs((r.row.knob(i).getX() - r.row.knob(i - 1).getX()) - (r.row.knob(1).getX() - r.row.knob(0).getX())) <= 1);
    CHECK(r.row.getLocalBounds().contains(r.row.knob(5).getBounds()));

    bool said = false;
    r.theme.onText = [&](const ui::DrawnText& t) { said = said || t.text.contains("no macro knobs"); };
    r.row.createComponentSnapshot(r.row.getLocalBounds());
    CHECK_FALSE(said);
    r.row.setNames({});
    CHECK(shown().isEmpty());
    r.row.createComponentSnapshot(r.row.getLocalBounds());
    CHECK(said);
}

TEST_CASE("a fine drag goes a tenth of the way", "[ui][p7-ui-011]") {
    Row r;
    const double plain = r.drag(100.0f, kLeft);
    CHECK(plain > 0.2);
    CHECK(r.begun == 1);
    CHECK(r.ended == 1);
    r.knob.setValue(0.4, juce::dontSendNotification);
    const double fine = r.drag(100.0f, kLeft | kFine);
    CHECK(std::abs(fine - 0.1 * plain) <= 0.0011);
    CHECK(r.drag(-100.0f, kLeft | kFine) < 0.0);

    // Ctrl goes down in the middle of a drag: on from there, no jump.
    r.knob.setValue(0.4, juce::dontSendNotification);
    const auto from = r.middle();
    r.knob.mouseDown(r.at(from, from, kLeft));
    r.knob.mouseDrag(r.at(from.translated(0.0f, -50.0f), from, kLeft));
    const double before = r.knob.getValue();
    r.knob.mouseDrag(r.at(from.translated(0.0f, -50.0f), from, kLeft | kFine));
    CHECK(r.knob.getValue() == before);
    r.knob.mouseDrag(r.at(from.translated(0.0f, -60.0f), from, kLeft | kFine));
    CHECK(std::abs(r.knob.getValue() - before - 0.01 * plain) <= 0.0011);
    r.knob.mouseUp(r.at(from.translated(0.0f, -60.0f), from, kLeft | kFine));
}

TEST_CASE("the wheel turns a knob, finely with Ctrl", "[ui][p7-ui-011]") {
    Row r;
    const double up = r.wheel(0.5f, 0);
    CHECK(up > 0.01);
    r.knob.setValue(0.4, juce::dontSendNotification);
    CHECK(std::abs(r.wheel(0.5f, kFine) - 0.1 * up) <= 0.0011);
    CHECK(r.wheel(-0.5f, 0) < 0.0);

    // A trackpad sends many small moves: together they go a tenth of the way as well.
    for (const float small : {0.05f, 0.01f, 0.002f}) {
        INFO(small);
        r.knob.setValue(0.4, juce::dontSendNotification);
        double moved = 0.0;
        for (int i = 0; i < juce::roundToInt(2.0f / small); ++i) moved += r.wheel(small, kFine);
        CHECK(std::abs(moved - 0.4 * up) <= 0.0015);
    }
}

TEST_CASE("a fine drag leaves the end at once", "[ui][p7-ui-011]") {
    Row r;
    r.knob.setValue(0.63, juce::dontSendNotification);
    const auto from = r.middle();
    r.knob.mouseDown(r.at(from, from, kLeft));
    r.knob.mouseDrag(r.at(from.translated(0.0f, -260.0f), from, kLeft)); // far over the end
    REQUIRE(r.knob.getValue() == 1.0);
    r.knob.mouseDrag(r.at(from.translated(0.0f, -260.0f), from, kLeft | kFine));
    r.knob.mouseDrag(r.at(from.translated(0.0f, -160.0f), from, kLeft | kFine));
    CHECK(std::abs(r.knob.getValue() - 0.96) <= 0.0011);
    r.knob.mouseUp(r.at(from.translated(0.0f, -160.0f), from, kLeft | kFine));
}

TEST_CASE("another preset ends what a hand was doing", "[ui][p7-ui-011]") {
    Row r;
    r.knob.showTextBox();
    r.number().getCurrentTextEditor()->setText("77", false);
    r.row.setNames({});
    CHECK_FALSE(r.number().isBeingEdited());
    CHECK(std::abs(r.knob.getValue() - 0.4) < 1e-6);

    // The menu was open while it came.
    r.row.setNames({"Punch"});
    std::optional<juce::PopupMenu> menu;
    r.knob.showMenu = [&](juce::PopupMenu& m) { menu = m; };
    r.drag(80.0f, kRight);
    REQUIRE(menu);
    r.row.setNames({});
    r.knob.setValue(0.9, juce::dontSendNotification);
    for (juce::PopupMenu::MenuItemIterator it(*menu); it.next();) it.getItem().action();
    CHECK(std::abs(r.knob.getValue() - 0.9) < 1e-6);
    CHECK_FALSE(r.number().isBeingEdited());
}

TEST_CASE("a double click goes back to the value of the kick", "[ui][p7-ui-011]") {
    Row r;
    r.knob.setResetValue(0.4);
    r.knob.setValue(0.9, juce::dontSendNotification);
    r.knob.mouseDoubleClick(r.at(r.middle(), r.middle(), kLeft, 2));
    CHECK(std::abs(r.knob.getValue() - 0.4) < 1e-6);
    CHECK(r.begun == 1);
    CHECK(r.ended == 1);
}

TEST_CASE("numbers can be typed", "[ui][p7-ui-011]") {
    Row r;
    CHECK(r.number().getText() == "40");
    const auto typed = [&](const char* words) {
        r.knob.setValue(0.4, juce::dontSendNotification);
        r.type(words);
        return r.knob.getValue();
    };
    CHECK(std::abs(typed("25") - 0.25) < 1e-6);
    CHECK(std::abs(typed("25 %") - 0.25) < 1e-6);
    CHECK(std::abs(typed("33.5") - 0.335) < 1e-6);
    CHECK(std::abs(typed("33,5") - 0.335) < 1e-6);
    CHECK(std::abs(typed("0.25") - 0.25) < 1e-6); // as the host writes it
    CHECK(std::abs(typed("1") - 0.01) < 1e-6);
    CHECK(typed("150") == 1.0);
    CHECK(r.number().getText() == "100");
    CHECK(typed("-5") == 0.0);
    CHECK(r.number().getText() == "0");
    for (const char* nonsense : {"", "loud", "-", "%", "1/2", "3x4", "1e1", "5-10", "1.2.3", "20 30"}) {
        INFO(nonsense);
        CHECK(std::abs(typed(nonsense) - 0.4) < 1e-6);
        CHECK(r.number().getText() == "40");
    }
}

TEST_CASE("a right click opens the menu and moves nothing", "[ui][p7-ui-011]") {
    Row r;
    std::optional<juce::PopupMenu> menu;
    r.knob.showMenu = [&](juce::PopupMenu& m) { menu = m; };
    CHECK(r.drag(80.0f, kRight) == 0.0);
    CHECK(r.begun == 0);
    REQUIRE(menu);
    juce::StringArray names;
    const auto choose = [&](const juce::String& name) {
        for (juce::PopupMenu::MenuItemIterator it(*menu); it.next();)
            if (it.getItem().text == name) it.getItem().action();
    };
    for (juce::PopupMenu::MenuItemIterator it(*menu); it.next();) names.add(it.getItem().text);
    CHECK(names.joinIntoString("|") == "Reset to 40|Type a value");

    r.knob.setValue(0.9, juce::dontSendNotification);
    choose("Reset to 40");
    CHECK(std::abs(r.knob.getValue() - 0.4) < 1e-6);
    CHECK(r.begun == 1);
    CHECK(r.ended == 1);
    choose("Type a value");
    CHECK(r.number().isBeingEdited());

    // A knob that is off has no menu.
    menu.reset();
    r.knob.setEnabled(false);
    r.drag(80.0f, kRight);
    CHECK_FALSE(menu);
}

TEST_CASE("a knob works from the keyboard, and a click leaves the keyboard to the host", "[ui][p7-ui-011]") {
    Row r;
    CHECK(r.knob.getWantsKeyboardFocus());
    // One stop for Tab at each knob: the number is none, also after the knob was off.
    CHECK_FALSE(r.number().getWantsKeyboardFocus());
    r.knob.setEnabled(false);
    r.knob.setEnabled(true);
    CHECK_FALSE(r.number().getWantsKeyboardFocus());
    CHECK_FALSE(r.knob.getMouseClickGrabsKeyboardFocus());
    CHECK(r.knob.keyPressed(juce::KeyPress(juce::KeyPress::upKey)));
    CHECK(r.knob.getValue() > 0.4);
    CHECK(r.begun == 1);
    CHECK(r.ended == 1);
    CHECK(r.knob.keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
    CHECK(std::abs(r.knob.getValue() - 0.4) < 1e-6);
    CHECK(r.knob.keyPressed(juce::KeyPress('7', {}, '7')));
    REQUIRE(r.number().isBeingEdited());
    CHECK(r.number().getCurrentTextEditor()->getText() == "7");
    r.number().hideEditor(true);
    CHECK(r.knob.keyPressed(juce::KeyPress('1', juce::ModifierKeys::shiftModifier, '1'))); // a French keyboard
    CHECK(r.number().isBeingEdited());
    r.number().hideEditor(true);
    CHECK_FALSE(r.knob.keyPressed(juce::KeyPress('1', juce::ModifierKeys::commandModifier, '1')));
    CHECK(r.knob.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)));
    CHECK(r.number().isBeingEdited());
    r.number().hideEditor(true);
    CHECK_FALSE(r.knob.keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)));
}

TEST_CASE("a screen reader hears percent and moves in percent", "[ui][p7-ui-011]") {
    Row r;
    const auto handler = r.knob.createAccessibilityHandler();
    REQUIRE(handler != nullptr);
    auto* value = handler->getValueInterface();
    REQUIRE(value != nullptr);
    CHECK(value->getCurrentValueAsString() == "40%");
    CHECK(std::abs(value->getRange().getInterval() - 0.01) < 1e-9);
    value->setValue(0.5);
    CHECK(std::abs(r.knob.getValue() - 0.5) < 1e-6);
    CHECK(r.begun == 1);
    CHECK(r.ended == 1);
    r.knob.setEnabled(false); // a reader may still hold it
    value->setValue(0.7);
    CHECK(std::abs(r.knob.getValue() - 0.5) < 1e-6);
    r.knob.setEnabled(true);
    CHECK(r.row.getDescription().isEmpty());
    r.row.setNames({});
    CHECK(r.row.getDescription() == "This preset has no macro knobs.");
}

#if JUCE_LINUX // the focus of a real window; a build machine without a screen has none
TEST_CASE("typing gives the keyboard back", "[ui][p7-ui-011]") {
    Row r;
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) SKIP("no screen");
    r.row.addToDesktop(0);
    r.row.setVisible(true);
    r.row.toFront(true);
    const auto pump = [&](const auto& done) {
        for (int i = 0; i < 300 && !done(); ++i)
            if (!juce::detail::dispatchNextMessageOnSystemQueue(true)) juce::Thread::sleep(5);
        return done();
    };
    if (!pump([&] { return r.row.getPeer()->isFocused(); })) SKIP("the window gets no focus");
    const auto focused = [] { return juce::Component::getCurrentlyFocusedComponent(); };

    // From the menu: the keyboard was the host's and is again.
    r.knob.giveAwayKeyboardFocus();
    std::optional<juce::PopupMenu> menu;
    r.knob.showMenu = [&](juce::PopupMenu& m) { menu = m; };
    r.drag(80.0f, kRight);
    for (juce::PopupMenu::MenuItemIterator it(*menu); it.next();)
        if (it.getItem().text == "Type a value") it.getItem().action();
    REQUIRE(r.number().isBeingEdited());
    CHECK(focused() == r.number().getCurrentTextEditor());
    r.number().hideEditor(false);
    CHECK_FALSE(r.knob.hasKeyboardFocus(true));

    // Another knob takes the keyboard while the number is open: the first one can have it again later.
    for (juce::PopupMenu::MenuItemIterator it(*menu); it.next();)
        if (it.getItem().text == "Type a value") it.getItem().action();
    r.row.knob(1).grabKeyboardFocus();
    CHECK(pump([&] { return !r.number().isBeingEdited(); }));
    r.knob.grabKeyboardFocus();
    CHECK(focused() == &r.knob);

    // From the keyboard: back to the knob, which shows it.
    r.knob.grabKeyboardFocus();
    REQUIRE(focused() == &r.knob);
    CHECK(r.knob.keyPressed(juce::KeyPress('7', {}, '7')));
    r.number().hideEditor(false);
    CHECK(focused() == &r.knob);
    r.knob.moveKeyboardFocusToSibling(true);
    CHECK(focused() == &r.row.knob(1));
}
#endif

// P5-PAR-006 row 10, P7-UI-010 acceptance: "Knob count between 4 and 8 for every preset", Init included.
TEST_CASE("every preset of the list shows 4 to 8 macro knobs", "[ui][p7-ui-010][p5-par-006]") {
    const engine::PresetCatalog catalogue(engine::bundledPresets());
    REQUIRE(catalogue.rejected() == 0u);
    REQUIRE(catalogue.entries().size() > 1u);
    REQUIRE(catalogue.entries().front().id == engine::kInitPresetId);
    Row r;
    for (const engine::PresetEntry& entry : catalogue.entries()) {
        INFO(entry.id);
        const ui::ViewState view = ui::viewOf(entry, 29, 150.0);
        juce::StringArray names;
        for (const auto& macro : view.macros) names.add(macro.name);
        r.row.setNames(names);
        std::size_t shown = 0;
        for (std::size_t i = 0; i < ui::MacroRow::kKnobs; ++i) shown += r.row.knob(i).isVisible() ? 1u : 0u;
        CHECK(shown >= 4u);
        CHECK(shown <= 8u);
        CHECK(shown == view.macros.size());
    }
}
