add_executable(render_cli main.cpp)
target_link_libraries(render_cli PRIVATE km::engine km::options)
