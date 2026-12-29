# Sorts what target links with, itself and its private libraries included. Sets archives
# to the targets of the static libraries, and output to the other items as options.
function(embedded_compiler_get_static_link target output archives)
    set(pending ${target})
    set(seen "")
    set(options "")
    set(targets "")

    while (pending)
        list(POP_FRONT pending item)
        string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" item "${item}")

        # CMake's own marks of the folder that an item was linked in.
        if (item IN_LIST seen OR item MATCHES "^::@")
            continue()
        endif ()

        list(APPEND seen "${item}")

        if (NOT TARGET "${item}")
            string(REGEX REPLACE "^-framework " "-Wl,-framework," item "${item}")
            list(APPEND options "${item}")
            continue()
        endif ()

        get_target_property(type ${item} TYPE)
        get_target_property(libraries ${item} INTERFACE_LINK_LIBRARIES)

        if (type STREQUAL "STATIC_LIBRARY")
            list(APPEND targets ${item})
        endif ()

        if (libraries)
            list(APPEND pending ${libraries})
        endif ()
    endwhile ()

    set(${output} "${options}" PARENT_SCOPE)
    set(${archives} "${targets}" PARENT_SCOPE)
endfunction()

# Adds the target name, which builds eacp a second time with EmbeddedCompiler itself, for
# plugins that cannot link with the app's own libraries. It is built only when something
# depends on it. The libraries are optimised in every configuration. Sets output to the
# files that match archives, which are targets of the app's eacp.
#
# This is eacp's own CMake project without its graphics, with the sources that the app's
# build has already fetched.
#
# The app's libraries stand for eacp's sources here: when those change, both are built
# again. EmbeddedCompiler is only an ordering dependency, as it is of the runtime
# libraries. New ones of these start this build from an empty folder. To rebuild with a
# changed compiler, delete the configure stamp.
function(embedded_compiler_build_plugin_eacp name archives output)
    set(build "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    set(compilers "${build}-compilers")
    set(settings "${build}-settings.cmake")
    set(configured "${build}-configure.stamp")
    set(built "${build}.stamp")
    set(archive_folder "${build}/archives")
    set(runtimes "$<TARGET_PROPERTY:EmbeddedCompiler-runtimes,RUNTIMES_STAMP>")

    set(package_sources "")

    foreach (package IN LISTS CPM_PACKAGES)
        string(APPEND package_sources
                "set(CPM_${package}_SOURCE \"${CPM_PACKAGE_${package}_SOURCE_DIR}\" CACHE PATH \"\")\n")
    endforeach ()

    # Leaves the file alone when nothing in it changed.
    configure_file("${EmbeddedCompiler_SOURCE_DIR}/CMake/PluginEacpSettings.cmake.in"
            "${settings}" @ONLY)

    foreach (subcommand cc c++)
        embedded_compiler_write_compiler(
                EmbeddedCompiler "${compilers}" ${subcommand} "")
    endforeach ()

    set(objective_c "")

    if (APPLE)
        set(objective_c "-DCMAKE_OBJCXX_COMPILER=${compilers}/c++")
    endif ()

    add_custom_command(
            OUTPUT "${configured}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${build}"
            COMMAND "${CMAKE_COMMAND}"
                -G "${CMAKE_GENERATOR}"
                -S "${CPM_PACKAGE_eacp_SOURCE_DIR}"
                -B "${build}"
                -C "${settings}"
                "-DCMAKE_C_COMPILER=${compilers}/cc"
                "-DCMAKE_CXX_COMPILER=${compilers}/c++"
                ${objective_c}
            COMMAND "${CMAKE_COMMAND}" -E touch "${configured}"
            DEPENDS "${settings}" "${compilers}/cc" "${compilers}/c++" "${runtimes}"
            COMMENT "Configuring the plugins' copy of eacp"
            USES_TERMINAL
            VERBATIM)

    add_custom_command(
            OUTPUT "${built}"
            COMMAND "${CMAKE_COMMAND}" --build "${build}" --target ${archives}
            COMMAND "${CMAKE_COMMAND}" -E touch "${built}"
            DEPENDS "${configured}" ${archives}
            COMMENT "Building the plugins' copy of eacp with EmbeddedCompiler"
            USES_TERMINAL
            VERBATIM)

    add_custom_target(${name} DEPENDS "${built}")
    add_dependencies(${name} EmbeddedCompiler-runtimes)

    # codesign replaces the executable, which must not happen while it compiles. This too
    # is only an ordering dependency.
    if (APPLE)
        add_dependencies(${name} EmbeddedCompiler-signature)
    endif ()

    set(files "")

    foreach (archive IN LISTS archives)
        list(APPEND files "${archive_folder}/$<TARGET_FILE_NAME:${archive}>")
    endforeach ()

    set(${output} "${files}" PARENT_SCOPE)
endfunction()

# embedded-compiler-plugin-eacp is what embedded_compiler_add_hot_reload(... EACP) links
# a plugin with. Each plugin gets its own copy of eacp-core, apart from the host's.
#
# A system supports EACP when it defines this target here, with
# - eacp-core's include folders and definitions,
# - as link options, the files of static libraries that match the C++ library of what
#   EmbeddedCompiler builds, and whatever keeps their symbols out of the plugin's exports,
# - a dependency on the targets that build those files.
#
# On Linux and macOS the libraries of the app itself do not fit, so EmbeddedCompiler builds
# its own. On Linux the app's are built for GCC's C++ library. On macOS eacp's Release
# configuration fills them with the bitcode of Apple's compiler, which EmbeddedCompiler's
# linker cannot read.
#
# On Windows a plugin links with the app's own: both use Microsoft's C++ library and ABI,
# and the C runtime that CMAKE_MSVC_RUNTIME_LIBRARY names. Link-time optimisation is off
# for these libraries there, because only Microsoft's linker reads its objects.
if (APPLE OR LINUX)
    embedded_compiler_get_static_link(eacp-core options archives)
    embedded_compiler_build_plugin_eacp(
            embedded-compiler-plugin-eacp-build "${archives}" files)

    add_library(embedded-compiler-plugin-eacp INTERFACE)
    target_link_libraries(embedded-compiler-plugin-eacp INTERFACE eacp-core)
    target_link_options(embedded-compiler-plugin-eacp INTERFACE ${files})
    add_dependencies(embedded-compiler-plugin-eacp embedded-compiler-plugin-eacp-build)
endif ()

if (APPLE)
    # The items of options are frameworks. The exported name is that of
    # EMBEDDED_COMPILER_PLUGIN_TEXT.
    target_link_options(embedded-compiler-plugin-eacp INTERFACE
            ${options}
            "-Wl,-dead_strip"
            "-Wl,-exported_symbol,_embeddedCompilerText_*")

    if (CMAKE_OSX_DEPLOYMENT_TARGET)
        target_compile_options(embedded-compiler-plugin-eacp INTERFACE
                "-mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif ()
elseif (LINUX)
    # A shared library may otherwise have undefined symbols, which the app would supply or
    # fail to load.
    target_link_options(embedded-compiler-plugin-eacp INTERFACE
            -lpthread
            -ldl
            "-Wl,--gc-sections"
            "-Wl,-z,defs"
            "-Wl,--version-script=${EmbeddedCompiler_SOURCE_DIR}/CMake/PluginExports.map")
elseif (WIN32)
    embedded_compiler_get_static_link(eacp-core options archives)

    # In every configuration, so that all of them build the same way.
    foreach (archive IN LISTS archives)
        eacp_disable_link_time_optimization(${archive})
    endforeach ()

    list(TRANSFORM archives REPLACE "(.+)" "$<TARGET_FILE:\\1>" OUTPUT_VARIABLE files)

    # The items of options are names of system libraries.
    list(TRANSFORM options PREPEND "-l")

    # A DLL exports only what its code marks, so nothing has to hide the other symbols.
    add_library(embedded-compiler-plugin-eacp INTERFACE)
    target_link_libraries(embedded-compiler-plugin-eacp INTERFACE eacp-core)
    target_link_options(embedded-compiler-plugin-eacp INTERFACE ${files} ${options})
    add_dependencies(embedded-compiler-plugin-eacp ${archives})
endif ()
