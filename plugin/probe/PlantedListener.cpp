// The plugin with one of JUCE's parameter attachments on every parameter, as the window had them before
// D-580: the negative test of km_automation_host (D-581). Never shipped. The plugin's own factory function
// gets another name here.
#define createPluginFilter createRealPluginFilter
#include "plugin/PluginProcessor.cpp"
#undef createPluginFilter

#include <memory>
#include <vector>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    auto* processor = new KicksMachineProcessor();
    // Never deleted: the host ends without unloading the plugin.
    auto* planted = new std::vector<std::unique_ptr<juce::ParameterAttachment>>();
    for (std::size_t i = 0; i < km::engine::hostParams().size(); ++i)
        planted->push_back(std::make_unique<juce::ParameterAttachment>(processor->hostParameter(i), [](float) {}));
    return processor;
}
