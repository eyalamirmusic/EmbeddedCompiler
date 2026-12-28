# Sets output to the folder for the files that ship with the target: Resources in a
# macOS bundle, whose signature allows only code beside the executable, and the
# executable's own folder elsewhere. Platform::getDataDirectory() is its counterpart in
# the app.
function(embedded_compiler_get_data_dir target output)
    if (APPLE)
        set(${output} "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources" PARENT_SCOPE)
    else ()
        set(${output} "$<TARGET_FILE_DIR:${target}>" PARENT_SCOPE)
    endif ()
endfunction()

# Seals the target's macOS bundle with an ad-hoc signature. Needs the other
# embedded_compiler_stage_ functions to be called for the target first.
#
# This cannot be a step of the target itself, which is linked before the runtime
# libraries are built with it. The target only orders that build, so changing the
# executable here does not repeat it. The stamp has to be written after codesign,
# which makes the executable newer than it was when this began.
function(embedded_compiler_sign_bundle target)
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-signature.stamp")
    set(staged "")

    add_custom_target(${target}-signature ALL DEPENDS "${stamp}")

    foreach (part clang-headers licenses runtimes)
        list(APPEND staged "${CMAKE_CURRENT_BINARY_DIR}/${target}-${part}.stamp")
        add_dependencies(${target}-signature ${target}-${part})
    endforeach ()

    add_custom_command(
            OUTPUT "${stamp}"
            COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:${target}>"
            COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
            DEPENDS
                ${target}
                "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Info.plist"
                ${staged}
            COMMENT "Signing ${target}'s bundle"
            VERBATIM)
endfunction()
