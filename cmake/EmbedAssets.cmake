# Embeds the fonts and the mascot of the window as bytes: ui/Assets.h (P7-UI-002).
#   cmake -DOUT=<file.cpp> -DASSET_DIR=<plugin/Resources> -P cmake/EmbedAssets.cmake
if(NOT OUT OR NOT ASSET_DIR)
    message(FATAL_ERROR "usage: cmake -DOUT=<file.cpp> -DASSET_DIR=<dir> -P EmbedAssets.cmake")
endif()
set(_arrays "")
set(_functions "")
foreach(_asset
        "archivoBlackRegular=fonts/ArchivoBlack-Regular.ttf"
        "interRegular=fonts/Inter-Regular.ttf"
        "interSemiBold=fonts/Inter-SemiBold.ttf"
        "mascot=mascot.svg")
    string(REPLACE "=" ";" _parts "${_asset}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _file)
    file(READ "${ASSET_DIR}/${_file}" _hex HEX)
    if(_hex STREQUAL "")
        message(FATAL_ERROR "'${_file}' is empty")
    endif()
    string(REGEX REPLACE "(................................................)" "\\1\n" _hex "${_hex}")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    string(APPEND _arrays "constexpr unsigned char k_${_name}[] = {\n${_bytes}\n};\n")
    string(APPEND _functions "std::span<const unsigned char> ${_name}() noexcept { return k_${_name}; }\n")
endforeach()
file(WRITE "${OUT}" "// Written by cmake/EmbedAssets.cmake.
#include \"ui/Assets.h\"

namespace km::ui::assets {
namespace {
${_arrays}} // namespace

${_functions}
} // namespace km::ui::assets
")
