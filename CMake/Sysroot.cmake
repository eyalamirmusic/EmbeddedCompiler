set(EMBEDDED_COMPILER_GLIBC_PACKAGE "" CACHE FILEPATH
        "A libc6-dev .deb to ship instead of downloading the pinned one.")
set(EMBEDDED_COMPILER_LINUX_HEADERS_PACKAGE "" CACHE FILEPATH
        "A linux-libc-dev .deb to ship instead of downloading the pinned one.")

# The Debian packages the shipped sysroot is made of, and the name of their
# architecture's folders. This is all that differs between architectures.
#
# glibc's version is the oldest one that compiled code can be expected to run on.
function(embedded_compiler_get_sysroot_packages)
    get_target_property(triple embedded-llvm LLVM_TRIPLE)

    if (triple MATCHES "^aarch64-.*linux-gnu$")
        set(MULTIARCH aarch64-linux-gnu)
        set(GLIBC_URL "https://snapshot.debian.org/archive/debian-security/20240630T100320Z/pool/updates/main/g/glibc/libc6-dev_2.28-10+deb10u4_arm64.deb")
        set(GLIBC_SHA256 353477d4bf9f766826231b30fde1a5941f177a4c5f27a60def988aaaca3c8437)
        set(LINUX_HEADERS_URL "https://snapshot.debian.org/archive/debian/20260704T211317Z/pool/main/l/linux/linux-libc-dev_6.1.176-1_arm64.deb")
        set(LINUX_HEADERS_SHA256 eeca5ec13bed7206f8171fab9a48e84119dcc20cc79557f104628447a524ad10)
    else ()
        message(FATAL_ERROR
                "EmbeddedCompiler has no pinned glibc and Linux header packages for '${triple}'. "
                "Only aarch64 Linux with glibc is supported; add others in ${CMAKE_CURRENT_FUNCTION_LIST_FILE}.")
    endif ()

    return(PROPAGATE
            MULTIARCH
            GLIBC_URL GLIBC_SHA256
            LINUX_HEADERS_URL LINUX_HEADERS_SHA256)
endfunction()

# Sets the variable to the path of a package: the override, or a checked download
# that later configures reuse.
function(embedded_compiler_fetch_package variable override url sha256)
    if (override)
        if (NOT EXISTS "${override}")
            message(FATAL_ERROR "The package '${override}' does not exist.")
        endif ()

        set(${variable} "${override}" PARENT_SCOPE)
        return()
    endif ()

    cmake_path(GET url FILENAME name)
    set(package "${CMAKE_BINARY_DIR}/_deps/sysroot-packages/${name}")
    set(${variable} "${package}" PARENT_SCOPE)

    if (EXISTS "${package}")
        file(SHA256 "${package}" existing)

        if (existing STREQUAL sha256)
            return()
        endif ()
    endif ()

    message(STATUS "Downloading ${name}")
    file(DOWNLOAD "${url}" "${package}" TLS_VERIFY ON STATUS status)
    list(POP_FRONT status code)

    if (code EQUAL 0)
        file(SHA256 "${package}" downloaded)

        if (downloaded STREQUAL sha256)
            return()
        endif ()

        set(status "its SHA256 is ${downloaded}, not ${sha256}")
    endif ()

    file(REMOVE "${package}")
    message(FATAL_ERROR "Could not download ${url}: ${status}")
endfunction()

# Places the C library's and the Linux kernel's headers, and the C library's
# link-time files, in the folder sysroot beside the target's executable. It has no
# C library: programs are linked with the machine's own.
function(embedded_compiler_stage_sysroot target)
    embedded_compiler_get_sysroot_packages()

    embedded_compiler_fetch_package(glibc
            "${EMBEDDED_COMPILER_GLIBC_PACKAGE}"
            "${GLIBC_URL}"
            "${GLIBC_SHA256}")
    embedded_compiler_fetch_package(linux_headers
            "${EMBEDDED_COMPILER_LINUX_HEADERS_PACKAGE}"
            "${LINUX_HEADERS_URL}"
            "${LINUX_HEADERS_SHA256}")

    set(script "${EmbeddedCompiler_SOURCE_DIR}/CMake/StageSysroot.cmake")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-sysroot.stamp")

    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND "${CMAKE_COMMAND}"
                "-DGLIBC=${glibc}"
                "-DLINUX_HEADERS=${linux_headers}"
                "-DMULTIARCH=${MULTIARCH}"
                "-DUNPACKED=${CMAKE_CURRENT_BINARY_DIR}/${target}-sysroot-packages"
                "-DSTAGED=$<TARGET_FILE_DIR:${target}>/sysroot"
                -P "${script}"
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS "${script}" "${glibc}" "${linux_headers}"
            COMMENT "Staging the C library's headers and link-time files"
            VERBATIM)

    add_custom_target(${target}-sysroot DEPENDS "${stamp}")
    add_dependencies(${target} ${target}-sysroot)

    set_property(TARGET ${target} PROPERTY SYSROOT_STAMP "${stamp}")
endfunction()
