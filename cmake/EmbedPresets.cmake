# Embeds plugin/presets/*.json and the roll tables plugin/rolls/*.json as bytes: library km_presets,
# engine/BundledPresets.h and engine/Roll.h (P5-PRE-001, D-480, P5-PRE-002).
# The build runs this same file as a script:
#   cmake -DOUT=<file.cpp> -DPRESET_DIR=<dir> [-DFUNCTION=bundledRollTables -DHEADER=engine/Roll.h] -P cmake/EmbedPresets.cmake
if(CMAKE_SCRIPT_MODE_FILE)
    if(NOT OUT OR NOT PRESET_DIR)
        message(FATAL_ERROR "usage: cmake -DOUT=<file.cpp> -DPRESET_DIR=<dir> -P EmbedPresets.cmake")
    endif()
    if(NOT FUNCTION)
        set(FUNCTION bundledPresets)
        set(HEADER engine/BundledPresets.h)
    endif()
    get_filename_component(PRESET_DIR "${PRESET_DIR}" ABSOLUTE)
    file(GLOB _files RELATIVE "${PRESET_DIR}" "${PRESET_DIR}/*.json")
    set(_ids "")
    foreach(_file IN LISTS _files)
        string(REGEX REPLACE "\\.json$" "" _id "${_file}")
        string(LENGTH "${_id}" _length)
        if(NOT _file MATCHES "^[a-z0-9_]+\\.json$" OR _length GREATER 64)
            message(FATAL_ERROR "preset file name '${_file}': the stem must match [a-z0-9_]{1,64}")
        endif()
        list(APPEND _ids "${_id}")
    endforeach()
    if(NOT _ids)
        message(FATAL_ERROR "no preset (*.json) in ${PRESET_DIR}")
    endif()
    list(SORT _ids COMPARE STRING)

    # Byte arrays: MSVC limits the length of a string literal.
    set(_arrays "")
    set(_entries "")
    foreach(_id IN LISTS _ids)
        file(READ "${PRESET_DIR}/${_id}.json" _hex HEX)
        if(_hex STREQUAL "")
            message(FATAL_ERROR "preset file '${_id}.json' is empty")
        endif()
        string(REGEX REPLACE "(................................................)" "\\1\n" _hex "${_hex}")
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
        string(APPEND _arrays "constexpr unsigned char k_${_id}[] = {\n${_bytes}\n};\n")
        string(APPEND _entries "        {\"${_id}\", text(k_${_id})},\n")
    endforeach()
    file(WRITE "${OUT}" "// Written by cmake/EmbedPresets.cmake.
#include \"${HEADER}\"

#include <cstddef>

namespace km::engine {
namespace {
${_arrays}
template <std::size_t N> std::string_view text(const unsigned char (&bytes)[N]) noexcept {
    return {reinterpret_cast<const char*>(bytes), N};
}
} // namespace

std::span<const BundledPreset> ${FUNCTION}() noexcept {
    static const BundledPreset presets[] = {
${_entries}    };
    return presets;
}

} // namespace km::engine
")
    return()
endif()

set(_km_presets_dir "${PROJECT_SOURCE_DIR}/plugin/presets")
set(_km_presets_out "${PROJECT_BINARY_DIR}/presets")
file(GLOB _km_presets CONFIGURE_DEPENDS "${_km_presets_dir}/*.json")
# A removed file changes no time stamp the build looks at; this list does.
list(JOIN _km_presets "\n" _km_presets_list)
file(CONFIGURE OUTPUT "${_km_presets_out}/files.txt" CONTENT "${_km_presets_list}\n" @ONLY)
add_custom_command(
    OUTPUT "${_km_presets_out}/BundledPresets.cpp"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${_km_presets_out}/BundledPresets.cpp" "-DPRESET_DIR=${_km_presets_dir}"
            -P "${CMAKE_CURRENT_LIST_FILE}"
    DEPENDS ${_km_presets} "${_km_presets_out}/files.txt" "${CMAKE_CURRENT_LIST_FILE}"
    COMMENT "Embedding the style presets"
    VERBATIM)
set(_km_rolls_dir "${PROJECT_SOURCE_DIR}/plugin/rolls")
file(GLOB _km_rolls CONFIGURE_DEPENDS "${_km_rolls_dir}/*.json")
list(JOIN _km_rolls "\n" _km_rolls_list)
file(CONFIGURE OUTPUT "${_km_presets_out}/rolls.txt" CONTENT "${_km_rolls_list}\n" @ONLY)
add_custom_command(
    OUTPUT "${_km_presets_out}/BundledRollTables.cpp"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${_km_presets_out}/BundledRollTables.cpp" "-DPRESET_DIR=${_km_rolls_dir}"
            -DFUNCTION=bundledRollTables -DHEADER=engine/Roll.h -P "${CMAKE_CURRENT_LIST_FILE}"
    DEPENDS ${_km_rolls} "${_km_presets_out}/rolls.txt" "${CMAKE_CURRENT_LIST_FILE}"
    COMMENT "Embedding the roll tables"
    VERBATIM)
add_library(km_presets STATIC "${_km_presets_out}/BundledPresets.cpp" "${_km_presets_out}/BundledRollTables.cpp")
add_library(km::presets ALIAS km_presets)
target_include_directories(km_presets PUBLIC "${PROJECT_SOURCE_DIR}/plugin/Source")
target_link_libraries(km_presets PRIVATE km::options)
