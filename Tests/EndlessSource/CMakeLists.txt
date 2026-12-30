if (WIN32)
    set(source EndlessSource-Windows.cpp)
else ()
    set(source EndlessSource-Posix.cpp)
endif ()

add_library(endless-source STATIC ${source})

target_include_directories(endless-source PUBLIC "${EmbeddedCompiler_SOURCE_DIR}/Tests")
target_link_libraries(endless-source PUBLIC eacp-core NanoTest)

set_default_target_setting(endless-source)
