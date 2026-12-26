# Lets the plugin read the host's automation points (P5-PAR-002, D-650). JUCE's VST3 wrapper hands over only
# the last value of each parameter in a block and drops the sample it belongs to.
#
# The fetched sources are not touched, as in JuceWithoutNetwork.cmake (D-522). The build gets a copy of the
# wrapper with one include and one object more: cmake/juce/HostPointScope.h, alive during process(), in front
# of the place where JUCE reads the points. That place must be there exactly once: after a JUCE update that
# moves it, configure fails instead of going back to values per block.
function(km_juce_with_host_points)
    get_target_property(_dir juce_audio_plugin_client INTERFACE_JUCE_MODULE_PATH)
    if(NOT _dir)
        set(_dir "${JUCE_SOURCE_DIR}/modules")
    endif()
    set(_client "${_dir}/juce_audio_plugin_client")
    set(_name juce_audio_plugin_client_VST3)
    set(_out "${CMAKE_BINARY_DIR}/juce_with_host_points")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_client}/${_name}.cpp" "${_client}/${_name}.mm")

    file(READ "${_client}/${_name}.cpp" _text)
    macro(_km_add_before line addition)
        string(REPLACE "${line}" "" _rest "${_text}")
        string(LENGTH "${_text}" _before)
        string(LENGTH "${_rest}" _after)
        string(LENGTH "${line}" _one)
        math(EXPR _count "(${_before} - ${_after}) / ${_one}")
        if(NOT _count EQUAL 1)
            message(FATAL_ERROR "${_name}.cpp has ${_count} times '${line}', expected 1: "
                                "check how it reads the host's automation again (D-650)")
        endif()
        string(REPLACE "${line}" "${addition}${line}" _text "${_text}")
    endmacro()
    # Written only when it changed, and as it is: file(CONFIGURE) would replace every @name@ in it.
    macro(_km_write path)
        file(WRITE "${path}.new" "${_text}")
        configure_file("${path}.new" "${path}" COPYONLY)
    endmacro()
    _km_add_before("#include <juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h>"
                   "#include \"${PROJECT_SOURCE_DIR}/cmake/juce/HostPointScope.h\"\n")
    _km_add_before("if (data.inputParameterChanges != nullptr)"
                   "const km::plugin::HostPointScope kmHostPoints (*pluginInstance, data.inputParameterChanges, comPluginInstance.get(),
            [] (void* wrapper, Vst::ParamID id) { return static_cast<JuceAudioProcessor*> (wrapper)->getParamForVSTParamID (id); });
        ")
    _km_write("${_out}/${_name}.cpp")
    # The file for macOS includes the one beside it.
    file(READ "${_client}/${_name}.mm" _text)
    if(NOT _text MATCHES "#include \"${_name}\\.cpp\"")
        message(FATAL_ERROR "${_name}.mm does not include ${_name}.cpp any more (D-650)")
    endif()
    _km_write("${_out}/${_name}.mm")

    get_target_property(_sources ${_name} INTERFACE_SOURCES)
    set(_swapped 0)
    set(_new "")
    foreach(_source IN LISTS _sources)
        if(_source MATCHES "/juce_audio_plugin_client/${_name}\\.(cpp|mm)$")
            list(APPEND _new "${_out}/${_name}.${CMAKE_MATCH_1}")
            math(EXPR _swapped "${_swapped} + 1")
        else()
            list(APPEND _new "${_source}")
        endif()
    endforeach()
    if(NOT _swapped EQUAL 1)
        message(FATAL_ERROR "${_name} lists its source file ${_swapped} times, expected 1 (D-650)")
    endif()
    set_target_properties(${_name} PROPERTIES INTERFACE_SOURCES "${_new}")
endfunction()
