# Google Benchmark suite (wall time) and a fixed workload for Cachegrind instruction counts.
add_executable(km_bench bench_dsp.cpp bench_dynamics_bus.cpp)
target_link_libraries(km_bench PRIVATE km::engine km::dsp km::options benchmark::benchmark benchmark::benchmark_main)

add_executable(km_instr instr_workload.cpp)
target_link_libraries(km_instr PRIVATE km::engine km::dsp km::options)
