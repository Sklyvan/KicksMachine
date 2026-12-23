# The import listing tool for the ctest no_network_binaries (P5-PRV-001, D-523): with MSVC it is
# dumpbin, which lies next to the linker, else the one on the path. When it is in neither place the
# bare name is passed on, so the checker fails with "dumpbin is missing" instead of taking an objdump
# that happens to be on the path. Other compilers: empty, the checker picks its tool.
function(km_listing_tool out)
    set(_tool "")
    if(MSVC)
        get_filename_component(_dir "${CMAKE_LINKER}" DIRECTORY)
        set(_dumpbin NOTFOUND) # an empty value would stop find_program from searching
        if(_dir)
            find_program(_dumpbin NAMES dumpbin PATHS "${_dir}" NO_DEFAULT_PATH NO_CACHE)
        endif()
        if(NOT _dumpbin)
            find_program(_dumpbin NAMES dumpbin NO_CACHE)
        endif()
        if(NOT _dumpbin)
            set(_dumpbin dumpbin)
        endif()
        set(_tool --tool "${_dumpbin}")
    endif()
    set(${out} "${_tool}" PARENT_SCOPE)
endfunction()
