# Saved plugin states

Bytes the plugin wrote in an earlier release, and next to each the values it must give (`<name>.expected.json`,
parameter key to plain value). `test_plugin_state.cpp` and `km_plugin_probe` read every file here. Never change
or remove one: sets that people saved hold this format. A new state version adds a file.

- `state_v1_minimal.bin`: `getStateInformation` of the build at 5d39e17 (version 1, D-461) after its 208 host
  parameters were set to `juce::Random(20261223)` draws. The preset is not in it.
