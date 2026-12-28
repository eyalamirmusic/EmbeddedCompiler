add_library(embedded-compiler-c-library STATIC CLibrary.cpp)

target_include_directories(embedded-compiler-c-library PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-c-library PRIVATE ${CMAKE_DL_LIBS})

set_default_target_setting(embedded-compiler-c-library)
