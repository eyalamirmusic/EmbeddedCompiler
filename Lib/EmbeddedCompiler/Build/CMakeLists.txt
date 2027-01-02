add_library(embedded-compiler-build STATIC
        CacheDirectory.cpp
        LineBuffer.cpp)

if (EMSCRIPTEN)
    target_sources(embedded-compiler-build PRIVATE
            Builder-Web.cpp
            ProgramRunner-Web.cpp)

    # What the web's build jobs run in their workers.
    res_embed_add(embedded-compiler-build
            FILES     CompileWorker.js DownloadWorker.js
            NAMESPACE BuildWorkers
            CATEGORY  BuildWorkers)
else ()
    target_sources(embedded-compiler-build PRIVATE
            Builder.cpp
            PrivateFolder.cpp
            ProgramRunner-Default.cpp)
endif ()

target_include_directories(embedded-compiler-build PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-build PUBLIC eacp-core)

set_default_target_setting(embedded-compiler-build)
