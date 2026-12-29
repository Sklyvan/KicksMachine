#pragma once
// The window, on its way to the design of P7: centre display (P7-UI-005) and macro row (P7-UI-010) are the designed ones; preset
// drop-down and the list of every host parameter are the interim ones (P5-PRE-001, P5-PAR-004).
// Host values are read as the display refreshes, never listened to: a listener runs on the audio thread
// when the host automates (D-580). No timer of its own; a window that is not shown reads nothing. The processor's onPresetChanged brings a new preset at once.

#include "engine/ParamRegistry.h"
#include "engine/Session.h"
#include "plugin/ParameterBinding.h"
#include "ui/KickDisplay.h"
#include "ui/KickSource.h"
#include "ui/MacroRow.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>
#include <optional>
#include <vector>

class KicksMachineProcessor;

class KicksMachineEditor final : public juce::AudioProcessorEditor {
public:
    explicit KicksMachineEditor(KicksMachineProcessor&);
    ~KicksMachineEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    /// Every control as its host parameter is now, but for one in use. The display's refresh calls it.
    void showParameters();
    /// Asks for the kick that the next note plays, and shows the one that has come. After showParameters().
    void showKick();

private:
    struct MacroBinding {
        std::size_t slot = 0; ///< in hostParams() order
        std::optional<ParameterBinding> binding;
    };
    class ParameterRow;

    void refresh(double seconds);
    void fillPresetList();
    void choosePreset();
    /// Drop-down, knob names and mapped parameters of the current preset.
    void showPreset();

    KicksMachineProcessor& processor_;
    km::ui::Theme theme_;
    juce::LookAndFeel_V4 look_;
    juce::Label title_, presetLabel_, listLabel_;
    juce::ComboBox presets_;
    km::engine::Session session_; ///< of the preset that shows
    km::ui::KickDisplay kick_{theme_};
    km::ui::KickSource kicks_;
    struct Wanted {
        int note = -1;
        double bpm = 0.0, sampleRate = 0.0;
        bool operator==(const Wanted&) const = default;
    } wanted_;             ///< asked for last, with the values in shown_
    bool newValues_ = true; ///< since then
    km::ui::MacroRow macroRow_{theme_, {}};
    std::array<MacroBinding, km::ui::MacroRow::kKnobs> knobs_; ///< go before the row
    juce::Component rowHolder_; ///< outlives the viewport that shows it
    std::vector<std::unique_ptr<ParameterRow>> rows_; ///< in hostParams() order
    std::array<float, km::engine::kMaxAutomatable> shown_{}; ///< the host values that every control shows
    juce::Viewport list_;
    double refreshed_ = 0.0; ///< when showParameters() ran last, in the display's seconds
    juce::VBlankAttachment display_{this, [this](double seconds) { refresh(seconds); }}; ///< last, so first to go

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineEditor)
};
