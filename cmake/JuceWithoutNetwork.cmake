# Leaves the network code of juce_core out of the plugin (P5-PRV-001, D-522). JUCE compiles it always:
# no definition switches it off, and it stays in the binary or in its import table.
#
# The fetched sources are not touched. The build gets a copy of juce_core.cpp whose network includes are
# replaced by cmake/juce/NoNetwork.cpp. Every expected include must be there exactly once: after a JUCE
# update that moves this code, configure fails instead of shipping it again.
function(km_juce_without_network)
    get_target_property(_dir juce_core INTERFACE_JUCE_MODULE_PATH)
    if(NOT _dir)
        set(_dir "${JUCE_SOURCE_DIR}/modules")
    endif()
    set(_core "${_dir}/juce_core")
    set(_out "${CMAKE_BINARY_DIR}/juce_without_network")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_core}/juce_core.cpp")

    file(READ "${_core}/juce_core.cpp" _text)
    macro(_km_swap line replacement)
        string(REPLACE "${line}" "" _rest "${_text}")
        string(LENGTH "${_text}" _before)
        string(LENGTH "${_rest}" _after)
        string(LENGTH "${line}" _one)
        math(EXPR _count "(${_before} - ${_after}) / ${_one}")
        if(NOT _count EQUAL ${ARGV2})
            message(FATAL_ERROR "juce_core.cpp has ${_count} times '${line}', expected ${ARGV2}: "
                                "check its network code again (D-522)")
        endif()
        string(REPLACE "${line}" "${replacement}" _text "${_text}")
    endmacro()
    _km_swap("#include \"network/juce_Socket.cpp\"" "" 1)
    _km_swap("#include \"native/juce_IPAddress_posix.h\"" "" 1)
    foreach(_system IN ITEMS mac.mm windows.cpp)
        _km_swap("#include \"native/juce_Network_${_system}\"" "" 1)
    endforeach()
    _km_swap("#include \"native/juce_Network_linux.cpp\"" "" 2) # Linux and BSD
    _km_swap("#include \"network/juce_WebInputStream.cpp\""
             "#include \"${PROJECT_SOURCE_DIR}/cmake/juce/NoNetwork.cpp\"\n #include \"network/juce_WebInputStream.cpp\"" 1)

    # The copy lies elsewhere, so its own includes get their full path.
    string(REGEX REPLACE "#include \"([a-z_]+/|juce_core\\.h)" "#include \"${_core}/\\1" _text "${_text}")
    foreach(_ext IN ITEMS cpp mm)
        file(CONFIGURE OUTPUT "${_out}/juce_core.${_ext}" CONTENT "${_text}" @ONLY)
    endforeach()

    get_target_property(_sources juce_core INTERFACE_SOURCES)
    set(_swapped 0)
    set(_new "")
    foreach(_source IN LISTS _sources)
        if(_source MATCHES "/juce_core/juce_core\\.(cpp|mm)$")
            list(APPEND _new "${_out}/juce_core.${CMAKE_MATCH_1}")
            math(EXPR _swapped "${_swapped} + 1")
        else()
            list(APPEND _new "${_source}")
        endif()
    endforeach()
    if(NOT _swapped EQUAL 1)
        message(FATAL_ERROR "juce_core lists its source file ${_swapped} times, expected 1 (D-522)")
    endif()
    set_target_properties(juce_core PROPERTIES INTERFACE_SOURCES "${_new}")
endfunction()

# Takes WebKit out of what the plugin links on macOS. The header of juce_gui_extra names it, JUCE passes it
# to the linker whatever JUCE_WEB_BROWSER says, and Apple's linker keeps a framework named that way in the
# import list although nothing uses it. With JUCE_WEB_BROWSER=0 no JUCE source refers to it.
# Configure fails when the entry is not there exactly once.
function(km_juce_without_webkit)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        return()
    endif()
    get_target_property(_links juce_gui_extra INTERFACE_LINK_LIBRARIES)
    set(_webkit "${_links}")
    list(FILTER _webkit INCLUDE REGEX "WebKit")
    if(NOT _webkit STREQUAL "-framework WebKit")
        message(FATAL_ERROR "juce_gui_extra links '${_webkit}', expected '-framework WebKit' once: "
                            "check its frameworks again (D-522)")
    endif()
    list(REMOVE_ITEM _links "-framework WebKit")
    set_target_properties(juce_gui_extra PROPERTIES INTERFACE_LINK_LIBRARIES "${_links}")
endfunction()

# Fails when one of the targets, or anything they link directly or not, names a framework or library that
# scripts/check_no_network.py denies. Libraries named in a source file (#pragma comment) are not seen here.
function(km_refuse_network_links)
    set(_denied "(^|[^a-z0-9_])(lib)?(cfnetwork|network|webkit|curl|ws2_32|wsock32|mswsock|wininet|winhttp|urlmon|iphlpapi|dnsapi|netapi32|httpapi|webservices|rasapi32|wldap32)($|[^a-z0-9_])")
    set(_todo ${ARGN})
    set(_seen "")
    while(_todo)
        list(POP_FRONT _todo _target)
        list(APPEND _seen "${_target}")
        set(_links "")
        foreach(_property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
            get_target_property(_value "${_target}" ${_property})
            if(_value)
                list(APPEND _links ${_value})
            endif()
        endforeach()
        foreach(_link IN LISTS _links)
            string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" _name "${_link}")
            if(TARGET "${_name}")
                if(NOT _name IN_LIST _seen AND NOT _name IN_LIST _todo)
                    list(APPEND _todo "${_name}")
                endif()
                continue()
            endif()
            string(TOLOWER "${_name}" _lower)
            string(REGEX REPLACE "^-l" "" _lower "${_lower}")
            if(_lower MATCHES "${_denied}")
                message(FATAL_ERROR "${_target} links '${_link}', which reaches the network (D-522)")
            endif()
        endforeach()
    endwhile()
endfunction()
