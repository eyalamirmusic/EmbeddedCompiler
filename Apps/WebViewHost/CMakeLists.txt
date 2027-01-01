# A page that shows a View which was compiled after the page: WebViewHost.html, for a frame,
# loads the View as a side module. The project's README.md describes the files.
#
# The page's module and everything that is compiled for it need other options than the
# compiler and the window, so Module is a CMake project of its own, built here with the same
# Emscripten and the sources that this build has already fetched. It also makes the
# headers and arguments for compiling a View, so that they fit the page.
#
# The window's eacp libraries stand for eacp's sources: when those change, the page is built
# again. Other settings or another Emscripten start from an empty folder.
set(build "${CMAKE_CURRENT_BINARY_DIR}/Module")
set(settings "${build}-settings.cmake")
set(configured "${build}-configure.stamp")

set(package_sources "")

foreach (package IN LISTS CPM_PACKAGES)
    string(APPEND package_sources
            "set(CPM_${package}_SOURCE \"${CPM_PACKAGE_${package}_SOURCE_DIR}\" CACHE PATH \"\")\n")
endforeach ()

# Leaves the file alone when nothing in it changed.
configure_file(Settings.cmake.in "${settings}" @ONLY)

add_custom_command(
        OUTPUT "${configured}"
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${build}"
        COMMAND "${CMAKE_COMMAND}"
            -G "${CMAKE_GENERATOR}"
            -S "${CMAKE_CURRENT_SOURCE_DIR}/Module"
            -B "${build}"
            -C "${settings}"
            "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
        COMMAND "${CMAKE_COMMAND}" -E touch "${configured}"
        DEPENDS "${settings}"
        COMMENT "Configuring the page for views"
        USES_TERMINAL
        VERBATIM)

# The page goes where WebWindow's is, so that it has the same origin and is published too.
get_target_property(site WebCompiler BINARY_DIR)
set(built_files WebViewHost.js WebViewHost.wasm WebView.sysroot WebViewArguments.json)
set(page_files WebViewHost.html HostPage.js SaveShortcut.js LiveView.js Includes.js)
list(TRANSFORM built_files PREPEND "${build}/" OUTPUT_VARIABLE built_paths)
list(TRANSFORM page_files PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/Page/" OUTPUT_VARIABLE page_paths)
list(TRANSFORM built_files PREPEND "${site}/" OUTPUT_VARIABLE staged_built)
list(TRANSFORM page_files PREPEND "${site}/" OUTPUT_VARIABLE staged_page)
set(manifest "${site}/WebView.json")

add_custom_command(
        OUTPUT ${staged_built} "${manifest}"
        COMMAND "${CMAKE_COMMAND}" --build "${build}" --target WebViewFiles
        COMMAND "${CMAKE_COMMAND}" -E copy ${built_paths} "${site}"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/WebCompiler/WriteManifest.cjs"
            "${manifest}" ${staged_built}
        DEPENDS "${configured}" eacp-core eacp-graphics eacp-gpu
            "${EmbeddedCompiler_SOURCE_DIR}/CMake/Findeacp.cmake"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/WebCompiler/PackSysroot.cjs"
            "${EmbeddedCompiler_SOURCE_DIR}/Apps/WebCompiler/WriteManifest.cjs"
            Module/CMakeLists.txt
            Module/LoadView.js
            Module/Main.cpp
            Module/UnwindShim.cpp
            Module/WriteViewFiles.cjs
        COMMENT "Building the page for views"
        USES_TERMINAL
        VERBATIM)

add_custom_command(
        OUTPUT ${staged_page}
        COMMAND "${CMAKE_COMMAND}" -E copy ${page_paths} "${site}"
        DEPENDS ${page_paths}
        VERBATIM)

set(files ${staged_page} ${staged_built} "${manifest}")
add_custom_target(WebViewHost ALL DEPENDS ${files})
set_target_properties(WebViewHost PROPERTIES SITE_FILES "${files}")
