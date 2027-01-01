# clang and lld as one WebAssembly module, with the JavaScript that loads it.
add_executable(WebCompiler Main.cpp)

target_link_libraries(WebCompiler PRIVATE
        embedded-compiler-command-line
        embedded-compiler-toolchain)

# - An instance runs one job, through callMain() and with its files in FS, and is then
#   thrown away. EXIT_RUNTIME flushes its output.
# - clang starts to look for more stack once 8 MB are used, and there is no thread that
#   could give it any.
target_link_options(WebCompiler PRIVATE
        -Oz
        -sMODULARIZE
        -sEXPORT_NAME=createWebCompiler
        -sENVIRONMENT=web,worker,node
        -sINVOKE_RUN=0
        -sEXIT_RUNTIME=1
        -sEXPORTED_RUNTIME_METHODS=FS,callMain
        -sSTACK_SIZE=16MB
        -sINITIAL_MEMORY=64MB
        -sALLOW_MEMORY_GROWTH
        -sMAXIMUM_MEMORY=4GB
        "SHELL:--pre-js \"${CMAKE_CURRENT_SOURCE_DIR}/UnpackSysroot.js\"")

set_property(TARGET WebCompiler APPEND PROPERTY
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/UnpackSysroot.js")

embedded_compiler_package_web_sysroot(WebCompiler)

# Also those of Apps/WebWindow and Apps/WebViewHost, which are built into the same folder.
embedded_compiler_stage_licenses(WebCompiler
        DejaVu
        eacp
        ea_data_structures
        ECode
        emdawnwebgpu
        emscripten
        ESIMD
        fmt
        FreeType
        HarfBuzz
        LLVM
        miniz
        Miro
        ResEmbed
        stb
        tree-sitter
        tree-sitter-c
        tree-sitter-cpp
        wasi-libc)

# The page that compiles and runs a program, beside the module.
set(page_files
        Page/index.html
        Page/CompilerWorker.js
        Page/Downloads.js
        Page/OutputLog.js
        Page/Page.css
        Page/Page.js
        Page/RunCompiler.js
        WasmJob/ServeWasmJob.js
        WasmJob/WasiWorker.js
        WasmJob/Wasi.js
        WasmJob/WasmJob.js)
set(staged_files "")

foreach (file IN LISTS page_files)
    string(REGEX REPLACE "^Page/" "" staged "${file}")
    set(staged "${CMAKE_CURRENT_BINARY_DIR}/${staged}")

    add_custom_command(
            OUTPUT "${staged}"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/${file}" "${staged}"
            DEPENDS "${file}"
            VERBATIM)
    list(APPEND staged_files "${staged}")
endforeach ()

set(compiler_files
        "$<TARGET_FILE:WebCompiler>"
        "$<TARGET_FILE_DIR:WebCompiler>/WebCompiler.wasm"
        "$<TARGET_PROPERTY:WebCompiler,SYSROOT_PACKAGE>")
set(manifest "${CMAKE_CURRENT_BINARY_DIR}/WebCompiler.json")

add_custom_command(
        OUTPUT "${manifest}"
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/WriteManifest.cjs" "${manifest}" ${compiler_files}
        DEPENDS WriteManifest.cjs WebCompiler "$<TARGET_PROPERTY:WebCompiler,SYSROOT_PACKAGE>"
        COMMENT "Hashing the web compiler"
        VERBATIM)

add_custom_target(WebCompilerPage ALL DEPENDS ${staged_files} "${manifest}")

# Takes minutes, and only a server needs it.
add_custom_target(WebCompilerCompressed
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
        "${CMAKE_CURRENT_SOURCE_DIR}/CompressFiles.cjs" ${compiler_files}
        COMMENT "Compressing the web compiler"
        VERBATIM)
add_dependencies(WebCompilerCompressed WebCompilerPage)
