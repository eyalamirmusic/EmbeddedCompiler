include(CPM)

# Named LLVMProject rather than LLVM so that find_package(LLVM) keeps its usual
# meaning, also inside LLVM's own tree. To build an unpacked llvm-project instead
# of downloading one, configure with -DCPM_LLVMProject_SOURCE=<path>.
#
# The settings live in a function so that none of them reach the rest of the
# project, and find_package(LLVMProject) must run before eacp_default_setup() so
# that eacp's directory-wide flags do not reach LLVM.
function(embedded_compiler_add_llvm)
    unset(CMAKE_CXX_STANDARD)

    # ccache cannot cache GCC compilations that use a precompiled header.
    set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)

    # Silences a warning from LLVM's FindOCaml about being called from here.
    set(FPHSA_NAME_MISMATCHED ON)

    # LLVM_ENABLE_ASSERTIONS and LLVM_ABI_BREAKING_CHECKS are pinned as well:
    # their defaults follow the build type.
    set(CMAKE_BUILD_TYPE Release)
    set(LLVM_ENABLE_ASSERTIONS OFF)
    set(LLVM_ABI_BREAKING_CHECKS FORCE_OFF)

    set(LLVM_ENABLE_PROJECTS clang lld)
    set(LLVM_TARGETS_TO_BUILD Native)

    foreach (feature BINDINGS CURL DIA_SDK FFI HTTPLIB ICONV ICU LIBEDIT LIBPFM
            LIBXML2 OCAMLDOC PLUGINS WARNINGS Z3_SOLVER ZLIB ZSTD)
        set(LLVM_ENABLE_${feature} OFF)
    endforeach ()

    foreach (part BENCHMARKS DOCS EXAMPLES RUNTIMES TESTS UTILS)
        set(LLVM_INCLUDE_${part} OFF)
    endforeach ()

    set(LLVM_APPEND_VC_REV OFF)
    set(LLVM_BUILD_TOOLS OFF)
    set(LLVM_BUILD_UTILS OFF)

    set(CLANG_BUILD_TOOLS OFF)
    set(CLANG_ENABLE_LIBXML2 OFF)
    set(CLANG_ENABLE_STATIC_ANALYZER OFF)
    set(CLANG_INCLUDE_DOCS OFF)
    set(CLANG_INCLUDE_EXAMPLES OFF)
    set(CLANG_INCLUDE_TESTS OFF)
    set(CLANG_PLUGIN_SUPPORT OFF)
    set(LLD_BUILD_TOOLS OFF)

    # Compiling LLVM to WebAssembly. LLVM_NATIVE_ARCH follows the host triple, which LLVM
    # would otherwise guess from the machine that builds. LLVM builds its TableGen tools
    # for that machine by itself.
    if (EMSCRIPTEN)
        set(LLVM_HOST_TRIPLE wasm32-unknown-emscripten)
        set(LLVM_DEFAULT_TARGET_TRIPLE wasm32-unknown-emscripten)
        set(LLVM_TARGETS_TO_BUILD WebAssembly)
        set(LLVM_ENABLE_THREADS OFF)

        # Such code is only for modules that load others, and is larger.
        set(LLVM_ENABLE_PIC OFF)

        # The module has to be downloaded.
        set(CMAKE_BUILD_TYPE MinSizeRel)
    endif ()

    # The hash is the digest GitHub publishes for the release asset.
    CPMAddPackage(
            NAME LLVMProject
            VERSION 23.1.8
            URL https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.8/llvm-project-23.1.8.src.tar.xz
            URL_HASH SHA256=3c29e3e3f31b01df916fabbbf3590bb1901e6e88f96daa1891f9722a33916433
            SOURCE_SUBDIR llvm
            EXCLUDE_FROM_ALL YES)

    if (NOT LLVMProject_ADDED)
        return()
    endif ()

    set(source "${LLVMProject_SOURCE_DIR}")
    set(binary "${LLVMProject_BINARY_DIR}")

    get_directory_property(arch
            DIRECTORY "${source}/llvm"
            DEFINITION LLVM_NATIVE_ARCH)

    # LLVM's targets carry no include directories of their own.
    add_library(embedded-llvm INTERFACE)

    target_include_directories(embedded-llvm SYSTEM INTERFACE
            "${source}/llvm/include"
            "${binary}/include"
            "${source}/clang/include"
            "${binary}/tools/clang/include"
            "${source}/lld/include"
            "${binary}/tools/lld/include")

    # Some LLVM headers change with NDEBUG, so users must match LLVM's own build.
    target_compile_definitions(embedded-llvm INTERFACE NDEBUG)

    # LLVM's option tables need MSVC's standard preprocessor.
    target_compile_options(embedded-llvm INTERFACE
            $<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor>)

    target_link_libraries(embedded-llvm INTERFACE
            clangFrontendTool
            clangCodeGen
            clangDriver
            clangFrontend
            clangSerialization
            clangOptions
            clangBasic
            $<$<PLATFORM_ID:Linux>:lldELF>
            $<$<PLATFORM_ID:Darwin>:lldMachO>
            $<$<PLATFORM_ID:Windows>:lldCOFF>
            $<$<PLATFORM_ID:Emscripten>:lldWasm>
            lldCommon
            LLVM${arch}CodeGen
            LLVM${arch}AsmParser
            LLVM${arch}Desc
            LLVM${arch}Info)

    add_dependencies(embedded-llvm clang-tablegen-targets intrinsics_gen)

    # The clang command's compiler and assembler entry points, which LLVM puts in
    # no library.
    add_library(embedded-clang-tools STATIC
            "${source}/clang/tools/driver/cc1_main.cpp"
            "${source}/clang/tools/driver/cc1as_main.cpp")

    target_link_libraries(embedded-clang-tools PRIVATE embedded-llvm)
    target_compile_features(embedded-clang-tools PRIVATE cxx_std_17)
    target_compile_options(embedded-clang-tools PRIVATE
            $<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/GR-,-fno-rtti>)

    # LLVM puts dsymutil in no library either. It collects the debug information that
    # a linked Mach-O file only refers to.
    if (APPLE)
        set(dsymutil "${source}/llvm/tools/dsymutil")

        add_library(embedded-dsymutil STATIC
                "${dsymutil}/BinaryHolder.cpp"
                "${dsymutil}/CFBundle.cpp"
                "${dsymutil}/DebugMap.cpp"
                "${dsymutil}/DwarfLinkerForBinary.cpp"
                "${dsymutil}/MachODebugMapParser.cpp"
                "${dsymutil}/MachOUtils.cpp"
                "${dsymutil}/RelocationMap.cpp"
                "${dsymutil}/Reproducer.cpp"
                "${dsymutil}/SwiftModule.cpp"
                "${dsymutil}/dsymutil.cpp")

        target_include_directories(embedded-dsymutil PRIVATE
                "${binary}/tools/dsymutil")
        target_link_libraries(embedded-dsymutil PRIVATE
                embedded-llvm
                LLVMAsmPrinter
                LLVMBitstreamReader
                LLVMCodeGen
                LLVMCodeGenTypes
                LLVMDWARFLinker
                LLVMDWARFLinkerClassic
                LLVMDWARFLinkerParallel
                LLVMDebugInfoDWARF
                LLVMDebugInfoDWARFLowLevel
                LLVMMC
                LLVMObject
                LLVMOption
                LLVMRemarks
                LLVMSupport
                LLVMTarget
                LLVMTargetParser
                "-framework CoreFoundation")
        target_compile_features(embedded-dsymutil PRIVATE cxx_std_17)
        target_compile_options(embedded-dsymutil PRIVATE -fno-rtti)
        add_dependencies(embedded-dsymutil DsymutilTableGen)
    endif ()

    get_target_property(headers clang-resource-headers SOURCES)

    foreach (part MAJOR MINOR PATCH)
        get_directory_property(${part}
                DIRECTORY "${source}/llvm"
                DEFINITION LLVM_VERSION_${part})
    endforeach ()

    get_directory_property(triple
            DIRECTORY "${source}/llvm"
            DEFINITION LLVM_DEFAULT_TARGET_TRIPLE)

    # CLANG_RESOURCES is where clang looks for its own files, relative to the app's
    # data folder.
    set_target_properties(embedded-llvm PROPERTIES
            LLVM_SOURCE "${source}"
            LLVM_VERSION "${MAJOR}.${MINOR}.${PATCH}"
            LLVM_TRIPLE "${triple}"
            CLANG_RESOURCES "lib/clang/${MAJOR}"
            CLANG_HEADERS "${binary}/lib/clang/${MAJOR}/include"
            CLANG_HEADER_FILES "${headers}")
endfunction()

# Places clang's built-in headers in lib/clang/<major version>/include of the target's
# data folder. The runtime libraries are staged in the folder next to it, so nothing
# outside include may be touched here.
function(embedded_compiler_stage_clang_headers target)
    get_target_property(resources embedded-llvm CLANG_RESOURCES)
    get_target_property(headers embedded-llvm CLANG_HEADERS)
    get_target_property(files embedded-llvm CLANG_HEADER_FILES)

    embedded_compiler_get_data_dir(${target} data)
    set(staged "${data}/${resources}/include")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-clang-headers.stamp")

    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${headers}" "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS clang-resource-headers ${files}
            COMMENT "Staging clang's built-in headers"
            VERBATIM)

    add_custom_target(${target}-clang-headers DEPENDS "${stamp}")
    add_dependencies(${target} ${target}-clang-headers)
endfunction()

embedded_compiler_add_llvm()
