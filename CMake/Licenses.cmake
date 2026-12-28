# Places the third-party licence texts of ThirdParty, and this project's own, in the
# folder licenses beside the target's executable, so that a copied app folder has
# them.
function(embedded_compiler_stage_licenses target)
    set(texts "${EmbeddedCompiler_SOURCE_DIR}/ThirdParty")
    set(own "${EmbeddedCompiler_SOURCE_DIR}/LICENSE")
    set(staged "$<TARGET_FILE_DIR:${target}>/licenses")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-licenses.stamp")

    file(GLOB_RECURSE files CONFIGURE_DEPENDS "${texts}/*")

    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${texts}" "${staged}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${staged}/EmbeddedCompiler"
            COMMAND "${CMAKE_COMMAND}" -E copy "${own}" "${staged}/EmbeddedCompiler"
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS "${own}" ${files}
            COMMENT "Staging the licence texts"
            VERBATIM)

    add_custom_target(${target}-licenses DEPENDS "${stamp}")
    add_dependencies(${target} ${target}-licenses)
endfunction()
