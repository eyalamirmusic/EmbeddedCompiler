# Run by embedded_compiler_stage_sysroot(). Unpacks the two Debian packages in
# UNPACKED, copies what compiling and linking need to STAGED, and removes UNPACKED.
# Nothing from the packages is run.
cmake_minimum_required(VERSION 3.31)

# A .deb is an archive that holds the package's files in another archive.
function(unpack package folder)
    file(MAKE_DIRECTORY "${folder}/package" "${folder}/files")
    file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${folder}/package")

    file(GLOB data "${folder}/package/data.tar*")

    if (NOT data)
        message(FATAL_ERROR "${package} is not a Debian package.")
    endif ()

    file(ARCHIVE_EXTRACT INPUT "${data}" DESTINATION "${folder}/files")
endfunction()

function(stage folder)
    foreach (path IN LISTS ARGN)
        if (NOT EXISTS "${folder}/files/${path}")
            message(FATAL_ERROR "The package in ${folder} has no ${path}.")
        endif ()

        cmake_path(GET path PARENT_PATH parent)
        file(COPY "${folder}/files/${path}" DESTINATION "${STAGED}/${parent}")
    endforeach ()
endfunction()

file(REMOVE_RECURSE "${UNPACKED}" "${STAGED}")

unpack("${GLIBC}" "${UNPACKED}/glibc")
unpack("${LINUX_HEADERS}" "${UNPACKED}/linux")

set(libraries "usr/lib/${MULTIARCH}")

stage("${UNPACKED}/glibc"
        usr/include
        "${libraries}/crt1.o"
        "${libraries}/Scrt1.o"
        "${libraries}/crti.o"
        "${libraries}/crtn.o"
        "${libraries}/libc_nonshared.a"
        usr/share/doc/libc6-dev/copyright)

stage("${UNPACKED}/linux"
        usr/include
        usr/share/doc/linux-libc-dev/copyright)

file(REMOVE_RECURSE "${UNPACKED}")

# A link could lead out of the folder, which has to work wherever it is copied.
file(GLOB_RECURSE staged LIST_DIRECTORIES true "${STAGED}/*")

foreach (path IN LISTS staged)
    if (IS_SYMLINK "${path}")
        message(FATAL_ERROR "The packages have an unexpected symbolic link: ${path}")
    endif ()
endforeach ()
