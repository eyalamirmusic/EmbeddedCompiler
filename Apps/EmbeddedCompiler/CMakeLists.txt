eacp_add_app(EmbeddedCompiler Main.cpp
        BUNDLE_ID com.eyalamir.embeddedcompiler
        DISPLAY_NAME "EmbeddedCompiler"
        DESCRIPTION "A C++ compiler and linker in one executable.")

target_link_libraries(EmbeddedCompiler PRIVATE
        embedded-compiler-command-line
        embedded-compiler-toolchain
        embedded-compiler-window)

set_target_properties(EmbeddedCompiler PROPERTIES MACOSX_BUNDLE TRUE)

embedded_compiler_stage_clang_headers(EmbeddedCompiler)
embedded_compiler_stage_licenses(EmbeddedCompiler)

if (LINUX)
    embedded_compiler_stage_sysroot(EmbeddedCompiler)
endif ()

# The runtime libraries are not built on Windows yet.
if (NOT WIN32)
    embedded_compiler_stage_runtimes(EmbeddedCompiler)
endif ()

if (APPLE)
    embedded_compiler_sign_bundle(EmbeddedCompiler)
endif ()

# clang and lld recurse deeply; this is the stack that LLVM gives its own tools.
if (MSVC)
    target_link_options(EmbeddedCompiler PRIVATE "LINKER:/STACK:10000000")
endif ()

eacp_set_gui_subsystem(EmbeddedCompiler)
set_default_target_setting(EmbeddedCompiler)
