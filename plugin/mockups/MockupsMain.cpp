#include "Difference.h"
#include "Mockups.h"
#include "ui/Views.h"

#include <iostream>

using namespace km;

namespace {

juce::Image draw(const ui::Theme& theme, const engine::PresetCatalog& catalogue, std::string_view preset, std::string_view name, int scale) {
    ui::MainView view(theme, ui::mockups::state(catalogue, preset, name));
    return view.createComponentSnapshot(view.getLocalBounds(), true, static_cast<float>(scale))
        .convertedToFormat(juce::Image::RGB);
}

} // namespace

int main(int argc, char** argv) {
    const juce::String mode = argc == 3 || argc == 4 ? argv[1] : "";
    if (mode != "--out" && mode != "--compare") {
        std::cerr << "usage: km_ui_mockups --out <folder> [preset] | --compare <folder> [preset]\n";
        return 2;
    }
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2]));
    const engine::PresetCatalog catalogue(engine::bundledPresets());
    const std::string_view preset = argc == 4 ? std::string_view(argv[3]) : ui::mockups::kPreset;
    if (catalogue.find(preset) == nullptr) {
        std::cerr << "no such preset\n";
        return 2;
    }
    const ui::Theme theme;
    bool ok = true;
    for (const auto name : ui::mockups::kStates)
        for (const int scale : {1, 2}) {
            const juce::String file = juce::String(name.data(), name.size()) + "_" + juce::String(100 * scale) + ".png";
            const auto image = draw(theme, catalogue, preset, name, scale);
            if (mode == "--compare") {
                const auto stored = juce::ImageFileFormat::loadFrom(folder.getChildFile(file));
                const double differs = stored.isValid() ? ui::mockups::worstTile(image, stored) : 1.0;
                std::cout << file << ": " << 100.0 * differs << " percent of the worst tile differ\n";
                ok = ok && differs <= ui::mockups::kSameTile;
                continue;
            }
            juce::MemoryOutputStream png;
            ok = juce::PNGImageFormat().writeImageToStream(image, png) && folder.createDirectory() &&
                 folder.getChildFile(file).replaceWithData(png.getData(), png.getDataSize()) && ok;
            std::cout << file << "\n";
        }
    if (!ok) std::cerr << "failed; after a wanted change, draw them again with --out docs/img/ui and look at them\n";
    return ok ? 0 : 1;
}
