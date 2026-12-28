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

embedded_compiler_stage_runtimes(EmbeddedCompiler)

if (APPLE)
    embedded_compiler_sign_bundle(EmbeddedCompiler)
endif ()

eacp_set_gui_subsystem(EmbeddedCompiler)
set_default_target_setting(EmbeddedCompiler)
