# Places the third-party licence texts of ThirdParty, and this project's own, in the
# folder licenses of the target's data folder, so that a copied app has them. For the web,
# whose modules share little, the folders of ThirdParty to take follow the target.
function(embedded_compiler_stage_licenses target)
    set(texts "${EmbeddedCompiler_SOURCE_DIR}/ThirdParty")
    set(own "${EmbeddedCompiler_SOURCE_DIR}/LICENSE")
    embedded_compiler_get_data_dir(${target} data)
    set(staged "${data}/licenses")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-licenses.stamp")

    file(GLOB_RECURSE files CONFIGURE_DEPENDS "${texts}/*")

    # Only the sysroot has files of glibc and Linux.
    set(unused "")

    if (EMSCRIPTEN)
        file(GLOB unused RELATIVE "${texts}" "${texts}/*")
        list(REMOVE_ITEM unused README.md ${ARGN})
    else ()
        set(unused DejaVu emdawnwebgpu emscripten FreeType HarfBuzz wasi-libc)

        if (NOT LINUX)
            list(APPEND unused glibc linux)
        endif ()
    endif ()

    list(TRANSFORM unused PREPEND "${staged}/")

    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${texts}" "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf ${unused}
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${staged}/EmbeddedCompiler"
            COMMAND "${CMAKE_COMMAND}" -E copy "${own}" "${staged}/EmbeddedCompiler"
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS "${own}" ${files}
            COMMENT "Staging the licence texts"
            VERBATIM)

    add_custom_target(${target}-licenses DEPENDS "${stamp}")
    add_dependencies(${target} ${target}-licenses)
endfunction()
