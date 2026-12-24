# Google Benchmark suite (wall time) and a fixed workload for Cachegrind instruction counts.
add_executable(km_bench bench_dsp.cpp bench_host_sim.cpp)
target_link_libraries(km_bench PRIVATE km::engine km::dsp km::presets km::options benchmark::benchmark)
target_compile_definitions(km_bench PRIVATE KM_PRESET_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures/presets")

add_executable(km_instr instr_workload.cpp)
target_link_libraries(km_instr PRIVATE km::engine km::dsp km::options)
