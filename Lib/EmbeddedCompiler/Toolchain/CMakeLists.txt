add_library(embedded-compiler-toolchain STATIC
        Cc1.cpp
        Clang.cpp
        Lld.cpp
        Toolchain.cpp)

target_include_directories(embedded-compiler-toolchain PUBLIC
        "${EmbeddedCompiler_SOURCE_DIR}/Lib")

target_link_libraries(embedded-compiler-toolchain PRIVATE
        embedded-clang-tools
        embedded-compiler-c-library
        embedded-llvm)

# LLVM is built without RTTI, and deriving from its classes needs the same.
target_compile_options(embedded-compiler-toolchain PRIVATE
        $<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/GR-,-fno-rtti>)

set_default_target_setting(embedded-compiler-toolchain)
