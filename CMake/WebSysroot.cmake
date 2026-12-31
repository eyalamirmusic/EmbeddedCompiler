include(CPM)

# What programs built in the browser are compiled against and linked with: wasi-libc,
# libc++, libc++abi, libunwind and compiler-rt's builtins, as wasi-sdk builds them with
# LLVM 23.1.0. The hashes are the digests GitHub publishes for the release assets.
#
# wasi-sdk 35 does not fit: its libunwind has a patch for exceptions that clang 23.1.8
# lacks, so programs that catch any do not link (_Unwind_CallPersonality is undefined).
set(wasi_sdk "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-34")

CPMAddPackage(
        NAME WasiSysroot
        VERSION 34.0
        URL "${wasi_sdk}/wasi-sysroot-34.0.tar.gz"
        URL_HASH SHA256=9d813544eeebe38b7b8f2244ed591de46b6db812c6dd1a257ff9f0d2a905a2be
        DOWNLOAD_ONLY YES)
CPMAddPackage(
        NAME WasiBuiltins
        VERSION 34.0
        URL "${wasi_sdk}/libclang_rt-34.0.tar.gz"
        URL_HASH SHA256=eee3e634dcf71aa22b1333391623cf5c9965a637dc428a27b1a858c026c587f1
        DOWNLOAD_ONLY YES)

# Appends a line for each file below the folder source, except those that match a
# regular expression after EXCLUDE: its path in the package, a tab, and the file.
function(embedded_compiler_list_packed_files output destination source)
    cmake_parse_arguments(PARSE_ARGV 3 arg "" "" EXCLUDE)
    file(GLOB_RECURSE files RELATIVE "${source}" "${source}/*")

    foreach (pattern IN LISTS arg_EXCLUDE)
        list(FILTER files EXCLUDE REGEX "${pattern}")
    endforeach ()

    foreach (file IN LISTS files)
        list(APPEND ${output} "${destination}/${file}\t${source}/${file}")
    endforeach ()

    return(PROPAGATE ${output})
endfunction()

# Makes <target>.sysroot beside the target: one file with all headers and libraries that
# compiling for single-threaded WASI needs, which UnpackSysroot.js unpacks.
function(embedded_compiler_package_web_sysroot target)
    set(wasi wasm32-wasip1)
    set(lines "")

    # There is a set of libc++ with exceptions in eh and one without in noeh.
    # Platform-Web.cpp always chooses the first. Its headers go where clang looks for a
    # single set, and without which it does not look for others. libc++ uses its headers
    # for C++03 only when a macro asks for them.
    embedded_compiler_list_packed_files(lines sysroot/include/${wasi}
            "${WasiSysroot_SOURCE_DIR}/include/${wasi}"
            EXCLUDE "^eh/" "^noeh/")
    embedded_compiler_list_packed_files(lines sysroot/include/c++
            "${WasiSysroot_SOURCE_DIR}/include/${wasi}/eh/c++"
            EXCLUDE "/__cxx03/")
    embedded_compiler_list_packed_files(lines sysroot/lib/${wasi}
            "${WasiSysroot_SOURCE_DIR}/lib/${wasi}"
            EXCLUDE "^noeh/" "llvm-lto/" "\\.so$" "\\.json$")

    get_target_property(resources embedded-llvm CLANG_RESOURCES)
    embedded_compiler_list_packed_files(lines ${resources}/lib/wasm32-unknown-wasip1
            "${WasiBuiltins_SOURCE_DIR}/wasm32-unknown-wasip1")

    # clang's own headers, without those for other processors.
    get_target_property(llvm embedded-llvm LLVM_SOURCE)
    set(headers "${llvm}/clang/lib/Headers")

    foreach (group core webassembly utility)
        get_directory_property(files DIRECTORY "${headers}" DEFINITION ${group}_files)

        foreach (file IN LISTS files)
            list(APPEND lines "${resources}/include/${file}\t${headers}/${file}")
        endforeach ()
    endforeach ()

    set(list "${CMAKE_CURRENT_BINARY_DIR}/${target}-sysroot.txt")
    set(package "${CMAKE_CURRENT_BINARY_DIR}/${target}.sysroot")
    set(script "${CMAKE_CURRENT_SOURCE_DIR}/PackSysroot.cjs")

    list(JOIN lines "\n" lines)
    file(CONFIGURE OUTPUT "${list}" CONTENT "${lines}\n" @ONLY)

    add_custom_command(
            OUTPUT "${package}"
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${script}" "${list}" "${package}"
            DEPENDS "${script}" "${list}"
            COMMENT "Packing the C and C++ libraries"
            VERBATIM)

    add_custom_target(${target}-sysroot DEPENDS "${package}")
    add_dependencies(${target} ${target}-sysroot)
    set_property(TARGET ${target} PROPERTY SYSROOT_PACKAGE "${package}")
endfunction()
