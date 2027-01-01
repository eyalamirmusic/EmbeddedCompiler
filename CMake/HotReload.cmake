# Sets output to a generator expression with each item of the list, itself one, after
# the prefix, quoted for a response file and on a line of its own.
function(embedded_compiler_get_response_lines prefix list output)
    set(escaped "$<LIST:TRANSFORM,${list},REPLACE,([\\\\\"]),\\\\\\1>")
    set(opened "$<LIST:TRANSFORM,${escaped},PREPEND,\"${prefix}>")
    set(${output} "$<JOIN:$<LIST:TRANSFORM,${opened},APPEND,\">,\n>\n" PARENT_SCOPE)
endfunction()

# Has host export all of the static libraries it links with, and plugin find their symbols
# there when it is loaded. The host's side is that of eacp's own hot reload.
function(embedded_compiler_share_host_eacp host plugin)
    eacp_set_default_visibility(${host})
    set_target_properties(${host} PROPERTIES ENABLE_EXPORTS ON)
    target_link_options(${host} PRIVATE LINKER:-export_dynamic)

    # What ReloadablePlugin asks for is hidden. Here the type information and the static
    # variables of eacp's headers have to be the host's. As these options come later,
    # they win.
    target_compile_options(${plugin} INTERFACE -fvisibility=default)

    # Apple's compiler leaves the requires clause out of the symbol of a constrained
    # function, such as those of eacp's shader values. Clang does so up to this ABI.
    if (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        target_compile_options(${plugin} INTERFACE -fclang-abi-compat=17)
    endif ()

    if (CMAKE_OSX_DEPLOYMENT_TARGET)
        target_compile_options(${plugin} INTERFACE
                "-mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif ()

    target_link_options(${plugin} INTERFACE "-Wl,-undefined,dynamic_lookup")

    # At the end of the configure, when the host's libraries are final.
    cmake_language(EVAL CODE "
        cmake_language(DEFER DIRECTORY [[${CMAKE_SOURCE_DIR}]]
                CALL eacp_link_hot_reload [[${host}]] [[${plugin}]])")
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
#   embedded_compiler_add_hot_reload(MyApp MyPlugin HOST_EACP SOURCES Views.cpp)
#   target_link_libraries(MyApp PRIVATE eacp-gpu)
#   target_link_libraries(MyPlugin INTERFACE eacp-gpu)
#
# With HOST_EACP the plugin uses the host's own eacp, so that eacp's objects, a View for
# example, can cross between them. The plugin only compiles against the libraries it
# names, and the host has to link them. Only on macOS so far. It makes every static
# library in the host's link closure export its symbols, in this whole build directory.
#
#   embedded_compiler_add_hot_reload(MyApp MyPlugin HOST_EACP)
#
# With HOST_EACP the SOURCES can be left out. The host then names them while it runs, by
# adding to the arguments and watched files of getPluginSettings(), which has none:
# EmbeddedCompiler/HotReload/SourceFolder.h does so for a folder that the user picks.
function(embedded_compiler_add_hot_reload host plugin)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "EACP;HOST_EACP" "" "SOURCES")

    if (NOT ARG_SOURCES AND NOT ARG_HOST_EACP)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} needs SOURCES, "
                "which only HOST_EACP can do without")
    endif ()

    if (ARG_HOST_EACP AND NOT APPLE)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} cannot use "
                "HOST_EACP, which is not supported on ${CMAKE_SYSTEM_NAME} yet")
    endif ()

    if (ARG_HOST_EACP AND ARG_EACP)
        message(FATAL_ERROR "embedded_compiler_add_hot_reload: ${plugin} takes either "
                "EACP or HOST_EACP")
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

    if (ARG_HOST_EACP)
        embedded_compiler_share_host_eacp(${host} ${plugin})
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
