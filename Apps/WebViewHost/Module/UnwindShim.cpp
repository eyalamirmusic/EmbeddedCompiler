#include <emscripten/em_macros.h>

// What a landing pad calls differs between LLVM 23, which WebCompiler is, and the LLVM 24
// of Emscripten 7. LLVM 23 calls _Unwind_CallPersonality(), which used to be in libunwind,
// and LLVM 24 calls __gxx_wasm_personality_v0() in libc++abi. Both pass the result through
// __wasm_lpad_context, whose layout is the same.
extern "C" int __gxx_wasm_personality_v0(void* exception);

extern "C" EMSCRIPTEN_KEEPALIVE int _Unwind_CallPersonality(void* exception)
{
    return __gxx_wasm_personality_v0(exception);
}
