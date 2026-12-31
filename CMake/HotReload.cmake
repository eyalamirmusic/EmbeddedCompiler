# Sets output to a generator expression with each item of the list, itself one, after
# the prefix, quoted for a response file and on a line of its own.
function(embedded_compiler_get_response_lines prefix list output)
    set(escaped "$<LIST:TRANSFORM,${list},REPLACE,([\\\\\"]),\\\\\\1>")
    set(opened "$<LIST:TRANSFORM,${escaped},PREPEND,\"${prefix}>")
    set(${output} "$<JOIN:$<LIST:TRANSFORM,${opened},APPEND,\">,\n>\n" PARENT_SCOPE)
endfunction()

# Gives the executable host a plugin that EmbeddedCompiler compiles while the host runs:
# when it starts, and again each time one of SOURCES is saved. CMake itself never
# compiles the plugin. In the host, EmbeddedCompiler/HotReload/PluginTarget.h describes
# it. Headers in SOURCES are only watched.
#
#   embedded_compiler_add_hot_reload(MyApp MyPlugin SOURCES Plugin.cpp)
#   target_include_directories(MyPlugin INTERFACE Include)
#   target_compile_definitions(MyPlugin INTERFACE NAME="value")
#   target_compile_options(MyPlugin INTERFACE -O2)
#   target_link_options(MyPlugin INTERFACE "$<TARGET_FILE:SomeStaticLibrary>")
#
# The plugin is an interface library that holds the compiler's arguments. They are
# written when CMake generates, with the link options after the sources. Libraries of
# target_link_libraries() add their interface's options to these, but not themselves.
#
#   embedded_compiler_add_hot_reload(MyApp MyPlugin EACP SOURCES Plugin.cpp)
#
# With EACP the plugin can include eacp's Core headers, and links with a copy of eacp-core
# of its own. CMake/PluginEacp.cmake defines what that is on each system.
#
# PRECOMPILE_HEADER names one C++ header to include before every source and watch.
function(embedded_compiler_add_hot_reload host plugin)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "EACP" "PRECOMPILE_HEADER" "SOURCES")

    if ("PRECOMPILE_HEADER" IN_LIST ARG_KEYWORDS_MISSING_VALUES OR
            (DEFINED ARG_PRECOMPILE_HEADER AND
                (ARG_PRECOMPILE_HEADER STREQUAL "" OR ARG_UNPARSED_ARGUMENTS)))
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} needs one "
                "header after PRECOMPILE_HEADER")
    endif ()

    if (NOT ARG_SOURCES)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} needs SOURCES")
    endif ()

    if (ARG_EACP AND NOT TARGET embedded-compiler-plugin-eacp)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} cannot use EACP, "
                "which is not supported on ${CMAKE_SYSTEM_NAME} yet")
    endif ()

    get_target_property(first ${host} EMBEDDED_COMPILER_PLUGIN)

    if (first)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${host} already has the "
                "plugin ${first}")
    endif ()

    set_target_properties(${host} PROPERTIES EMBEDDED_COMPILER_PLUGIN ${plugin})

    set(watched "")
    set(compiled "")

    foreach (source IN LISTS ARG_SOURCES)
        cmake_path(ABSOLUTE_PATH source NORMALIZE)
        list(APPEND watched "\"${source}\"")

        if (NOT source MATCHES "\\.(h|hh|hpp|hxx|inl|ipp)$")
            list(APPEND compiled "${source}")
        endif ()
    endforeach ()

    add_library(${plugin} INTERFACE)
    target_include_directories(${plugin} INTERFACE "${EmbeddedCompiler_SOURCE_DIR}/Lib")
    target_compile_options(${plugin} INTERFACE "-std=c++${CMAKE_CXX_STANDARD}")

    if (ARG_EACP)
        target_link_libraries(${plugin} INTERFACE embedded-compiler-plugin-eacp)
        add_dependencies(${host} embedded-compiler-plugin-eacp)
    endif ()

    set(property "$<TARGET_PROPERTY:${plugin},INTERFACE")

    set(compile_options "${property}_COMPILE_OPTIONS>")

    # Libraries built with Microsoft's compiler can ask for its options, such as
    # /Zc:preprocessor. EmbeddedCompiler takes clang's, and would read these as files.
    if (WIN32)
        set(compile_options "$<FILTER:${compile_options},EXCLUDE,^/>")
    endif ()

    embedded_compiler_get_response_lines("" "${compile_options}" options)
    embedded_compiler_get_response_lines(
            "-D" "${property}_COMPILE_DEFINITIONS>" definitions)
    embedded_compiler_get_response_lines(
            "-I" "$<REMOVE_DUPLICATES:${property}_INCLUDE_DIRECTORIES>>" includes)
    embedded_compiler_get_response_lines("" "${compiled}" sources)
    embedded_compiler_get_response_lines("" "${property}_LINK_OPTIONS>" links)

    set(arguments "${CMAKE_CURRENT_BINARY_DIR}/${plugin}-$<CONFIG>.rsp")

    file(GENERATE OUTPUT "${arguments}"
            CONTENT "${options}${definitions}${includes}${sources}${links}")

    if (DEFINED ARG_PRECOMPILE_HEADER)
        cmake_path(ABSOLUTE_PATH ARG_PRECOMPILE_HEADER NORMALIZE OUTPUT_VARIABLE header)
        list(APPEND watched "\"${header}\"")
        list(REMOVE_DUPLICATES watched)

        # The same flags, without the sources and link options.
        set(flags "${CMAKE_CURRENT_BINARY_DIR}/${plugin}-header-$<CONFIG>.rsp")
        file(GENERATE OUTPUT "${flags}" CONTENT "${options}${definitions}${includes}")

        target_compile_definitions(${host} PRIVATE
                EMBEDDED_COMPILER_PLUGIN_CMAKE="${CMAKE_COMMAND}"
                EMBEDDED_COMPILER_PLUGIN_SCRIPT="${CMAKE_CURRENT_FUNCTION_LIST_DIR}/PrecompileHeader.cmake"
                EMBEDDED_COMPILER_PLUGIN_HEADER="${header}"
                EMBEDDED_COMPILER_PLUGIN_FLAGS="${flags}")
    endif ()

    list(JOIN watched "," watched)

    target_compile_definitions(${host} PRIVATE
            EMBEDDED_COMPILER_PLUGIN_COMPILER="$<TARGET_FILE:EmbeddedCompiler>"
            EMBEDDED_COMPILER_PLUGIN_ARGUMENTS="${arguments}"
            "EMBEDDED_COMPILER_PLUGIN_SOURCES=${watched}")

    target_link_libraries(${host} PRIVATE embedded-compiler-hot-reload)
    add_dependencies(${host} EmbeddedCompiler)

    if (NOT WIN32)
        add_dependencies(${host} EmbeddedCompiler-runtimes)
    endif ()

    if (APPLE)
        add_dependencies(${host} EmbeddedCompiler-signature)
    endif ()
endfunction()
