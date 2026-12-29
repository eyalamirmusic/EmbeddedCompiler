set(EMBEDDED_COMPILER_RUNTIMES_SYSROOT "" CACHE PATH
        "Sysroot whose C library headers the shipped runtime libraries are built with. Empty uses the shipped one.")

# Writes the executable <folder>/<subcommand>, which runs a subcommand of the target with
# the options before its own arguments. CMake accepts "<app>;c++" as a compiler too, but
# some projects' checks run only its first part.
function(embedded_compiler_write_compiler target folder subcommand options)
    file(GENERATE
            OUTPUT "${folder}/${subcommand}"
            CONTENT "#!/bin/sh\nexec \"$<TARGET_FILE:${target}>\" ${subcommand} ${options} \"$@\"\n"
            FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
endfunction()

# Builds libc++, libc++abi, libunwind and compiler-rt's builtins and start files
# with the target, which must be the compiler itself, and places them in its data
# folder:
#
#   include/c++/v1                          libc++ and libc++abi headers
#   include/<triple>/c++/v1                 __config_site
#   lib/<triple>                            libc++.a, libc++abi.a, libunwind.a
#   lib/clang/<major version>/lib/<triple>  compiler-rt
#
# Needs embedded_compiler_stage_sysroot() to be called for the target first.
#
# On macOS the system has all of these except some of compiler-rt's builtins, such as
# the one behind __builtin_available, so only those are built:
#
#   lib/clang/<major version>/lib/darwin/libclang_rt.osx.a
#
# This runs again when the settings file changes, which names LLVM's version and
# source folder, or when the sysroot, the commands or the compiler scripts below
# do. The target is only an ordering dependency: relinking it does not rebuild the
# libraries. To rebuild them with a changed compiler, delete the stamp.
function(embedded_compiler_stage_runtimes target)
    get_target_property(source embedded-llvm LLVM_SOURCE)
    get_target_property(version embedded-llvm LLVM_VERSION)
    get_target_property(triple embedded-llvm LLVM_TRIPLE)
    get_target_property(resources embedded-llvm CLANG_RESOURCES)

    set(template "${EmbeddedCompiler_SOURCE_DIR}/CMake/LLVMRuntimesSettings.cmake.in")
    set(settings "${CMAKE_CURRENT_BINARY_DIR}/${target}-runtimes-settings.cmake")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-runtimes.stamp")
    set(build "${CMAKE_CURRENT_BINARY_DIR}/${target}-runtimes")
    embedded_compiler_get_data_dir(${target} staged)

    if (APPLE)
        string(REGEX MATCH "^[^-]+" arch "${triple}")

        # Without a version, because compiler-rt gives the oldest macOS by itself.
        set(triple "${arch}-apple-macos")
    endif ()

    # Leaves the file alone when nothing in it changed.
    configure_file("${template}" "${settings}" @ONLY)

    # The options leave out the compiler's own defaults that are only built here.
    set(compilers "${CMAKE_CURRENT_BINARY_DIR}/${target}-runtimes-compilers")
    set(cc_options "--unwindlib=none")
    set(c++_options "--unwindlib=none -nostdlib++")

    foreach (subcommand cc c++)
        embedded_compiler_write_compiler(${target} "${compilers}" ${subcommand}
                "--start-no-unused-arguments ${${subcommand}_options} --end-no-unused-arguments")
    endforeach ()

    set(configure
            "${CMAKE_COMMAND}"
                -G "${CMAKE_GENERATOR}"
                -S "${source}/runtimes"
                -C "${settings}"
                "-DCMAKE_C_COMPILER=${compilers}/cc"
                "-DCMAKE_CXX_COMPILER=${compilers}/c++"
                "-DCMAKE_ASM_COMPILER=${compilers}/cc"
                "-DCMAKE_INSTALL_PREFIX=${staged}")

    if (APPLE)
        # Otherwise compiler-rt builds for every architecture and system that the
        # installed SDKs support.
        list(APPEND configure
                "-DDARWIN_osx_ARCHS=${arch}"
                "-DDARWIN_osx_BUILTIN_ARCHS=${arch}")

        foreach (system IOS MACCATALYST TVOS WATCHOS XROS)
            list(APPEND configure "-DCOMPILER_RT_ENABLE_${system}=OFF")
        endforeach ()

        set(sysroot "")
        set(compiler_rt_targets install-clang_rt.osx)
        set(build_libcxx "")
    else ()
        get_target_property(sysroot ${target} SYSROOT_STAMP)

        set(compiler_rt_targets install-builtins install-crt)
        set(build_libcxx
                COMMAND ${configure}
                    -B "${build}/libcxx"
                    "-DLLVM_ENABLE_RUNTIMES=libcxx\;libcxxabi\;libunwind"
                COMMAND "${CMAKE_COMMAND}" --build "${build}/libcxx" --target
                    install-cxx
                    install-cxxabi
                    install-cxxabi-headers
                    install-unwind)
    endif ()

    # compiler-rt goes first, in a build of its own whose checks link nothing,
    # because every program the compiler links needs it.
    #
    # Starts from empty folders because CMake keeps the results of its compiler
    # checks, which other settings can change.
    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf
                "${build}"
                "${staged}/include/c++"
                "${staged}/include/${triple}"
                "${staged}/lib/${triple}"
                "${staged}/${resources}/lib"
            COMMAND ${configure}
                -B "${build}/compiler-rt"
                "-DLLVM_ENABLE_RUNTIMES=compiler-rt"
                "-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY"
            COMMAND "${CMAKE_COMMAND}" --build "${build}/compiler-rt" --target
                ${compiler_rt_targets}
            ${build_libcxx}
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS "${settings}" ${sysroot} "${compilers}/cc" "${compilers}/c++"
            COMMENT "Building the runtime libraries with ${target}"
            USES_TERMINAL
            VERBATIM)

    add_custom_target(${target}-runtimes ALL DEPENDS "${stamp}")
    add_dependencies(${target}-runtimes ${target})
    set_property(TARGET ${target}-runtimes PROPERTY RUNTIMES_STAMP "${stamp}")
endfunction()
