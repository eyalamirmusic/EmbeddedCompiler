# Not part of the default build or of ctest: it needs podman and a download.
add_custom_target(ContainerCheck
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/run.sh"
            "$<TARGET_FILE_DIR:EmbeddedCompiler>"
        USES_TERMINAL
        VERBATIM)

add_dependencies(ContainerCheck EmbeddedCompiler EmbeddedCompiler-runtimes)
