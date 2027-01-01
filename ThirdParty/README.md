# Third-party components

The licence texts of what the app folder ships and what the executable links
statically, on ARM64 Linux. The build copies this folder to `licenses` beside the
executable, or in the bundle's `Contents/Resources` on macOS, together with
EmbeddedCompiler's own `LICENSE`.

The macOS app contains less: of the files below it ships only clang's headers and
compiler-rt, and it does not link glslang, volk, Vulkan-Headers,
VulkanMemoryAllocator or wayland-protocols. Its `licenses` leaves out only `glibc`,
`linux` and what only the web compiler has.

The web compiler is LLVM, clang and lld and what [its own section](#the-web-compiler)
lists, and the [web window](#the-web-window) and the
[page for views](#the-web-page-for-views) have one too. The `licenses` of the web build has
the texts of what they all contain.

Every text is copied unchanged from the source named here, except the
`*-notice.txt` files and those of the Wayland protocols: each is the opening comment
of a source file that carries its own notice.

## Shipped as files

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [clang's headers](LLVM/clang) | 23.1.8 | Apache 2.0 with LLVM exceptions | [LLVM source archive][llvm] |
| [libc++](LLVM/libcxx), [libc++abi](LLVM/libcxxabi), [libunwind](LLVM/libunwind) | 23.1.8 | Apache 2.0 with LLVM exceptions; libc++ has parts under the Boost and Unicode licences | same |
| [compiler-rt](LLVM/compiler-rt) | 23.1.8 | Apache 2.0 with LLVM exceptions | same |
| [glibc's](glibc) headers and link-time files | 2.28-10+deb10u4 | LGPL 2.1 or later, and others listed in `LICENSES` | Debian, see below |
| [Linux's headers](linux) | 6.1.176-1 | GPL 2.0 with the Linux syscall note; some files name another licence | Debian, see below |

clang, lld, the runtime libraries' headers and the static libraries are built from the
LLVM archive without changes to its source. libc++ is configured with the inline
namespace `std::__embedded_compiler`.

### Debian packages

`sysroot` holds files from two binary packages, unchanged. Their source packages:

| Binary package | Source package | Source files |
| --- | --- | --- |
| [libc6-dev 2.28-10+deb10u4, arm64][glibc-deb] | [glibc 2.28-10+deb10u4][glibc-page] | [.dsc][glibc-dsc], [orig][glibc-orig], [debian][glibc-debian] |
| [linux-libc-dev 6.1.176-1, arm64][linux-deb] | [linux 6.1.176-1][linux-page] | [.dsc][linux-dsc], [orig][linux-orig], [debian][linux-debian] |

`debian-copyright` is the binary package's copyright file; the other texts are from
the `orig` archives.

## Linked into the executable

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [LLVM](LLVM/llvm), [clang](LLVM/clang), [lld](LLVM/lld) | 23.1.8 | Apache 2.0 with LLVM exceptions; parts of LLVM's support library have their own notices | [LLVM source archive][llvm] |
| [eacp](eacp) | `develop`, 3baf405a | MIT | <https://github.com/eyalamirmusic/eacp> |
| [ECode](ECode) | `main`, 4f27c5a2 | MIT | <https://github.com/eyalamirmusic/ECode> |
| [Miro](Miro) | b986964a | MIT | <https://github.com/eyalamirmusic/Miro> |
| [ea_data_structures](ea_data_structures) | 312c21ac | MIT | <https://github.com/eyalamirmusic/cpp_data_structures> |
| [ResEmbed](ResEmbed) | 64c297eb | MIT | <https://github.com/eyalamirmusic/ResEmbed> |
| [ESIMD](ESIMD) | 78952101 | MIT | <https://github.com/eyalamirmusic/ESIMD> |
| [tree-sitter](tree-sitter) | 0.26.11 | MIT; its ICU headers have the Unicode licence | <https://github.com/tree-sitter/tree-sitter> |
| [tree-sitter-c](tree-sitter-c), highlighting queries only | 0.24.2 | MIT | <https://github.com/tree-sitter/tree-sitter-c> |
| [tree-sitter-cpp](tree-sitter-cpp) | 0.23.4 | MIT | <https://github.com/tree-sitter/tree-sitter-cpp> |
| [fmt](fmt) | 12.2.0 | MIT | eacp's `ThirdParty/fmt` |
| [miniz](miniz) | 3.1.2 | MIT | eacp's `ThirdParty/miniz` |
| [glslang](glslang) | 16.5.0 | BSD, MIT, Apache 2.0, and others in `LICENSE.txt` | <https://github.com/KhronosGroup/glslang> |
| [stb](stb) (stb_image 2.30, stb_image_write 1.16) | 4e9b368b | MIT or public domain | <https://github.com/nothings/stb> |
| [volk](volk) | vulkan-sdk-1.4.313.0 | MIT | <https://github.com/zeux/volk> |
| [Vulkan-Headers](Vulkan-Headers) | 1.4.313 | Apache 2.0 or MIT | <https://github.com/KhronosGroup/Vulkan-Headers> |
| [VulkanMemoryAllocator](VulkanMemoryAllocator) | 3.4.0 | MIT | <https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator> |
| [wayland-protocols](wayland-protocols), as generated code | 1.49 | MIT | the build machine's package |

The build follows eacp's and ECode's branches, so a later build can have newer commits
of them, and of what they fetch, than the table names. The version of
wayland-protocols is whatever the build machine has.

The graphics, font and C++ libraries that the executable loads from the system are
not shipped.

## The web compiler

`WebCompiler.sysroot` holds clang's headers from the LLVM archive above, and unchanged
files of [wasi-sdk 34][wasi-sdk]'s `wasi-sysroot` and `libclang_rt`:

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [wasi-libc](wasi-libc) | 2e6fb9d8 | Apache 2.0 with LLVM exceptions, Apache 2.0 or MIT; parts of [musl](wasi-libc/musl), [cloudlibc](wasi-libc/cloudlibc) and [musl-fts](wasi-libc/musl-fts) have their own, and dlmalloc is in the public domain | <https://github.com/WebAssembly/wasi-libc> |
| [libc++](LLVM/libcxx), [libc++abi](LLVM/libcxxabi), [libunwind](LLVM/libunwind), [compiler-rt](LLVM/compiler-rt) | 23.1.0, 895aa2c8 | as above | <https://github.com/llvm/llvm-project>, with the patches in wasi-sdk's `src` |

`WebCompiler.js` and `WebCompiler.wasm` contain, besides LLVM, clang and lld:

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [Emscripten](emscripten), its C library made from [musl](emscripten/musl) included | 7.0.0 | MIT or University of Illinois/NCSA; musl is MIT | <https://github.com/emscripten-core/emscripten> |
| [libc++](LLVM/libcxx), [libc++abi](LLVM/libcxxabi), [compiler-rt](LLVM/compiler-rt) | Emscripten's copies | as above | same |

The version of Emscripten is whatever the build machine has.

## The web window

`WebWindow.js` contains eacp, ECode and what they need of the first table: Miro,
ea_data_structures, ResEmbed, ESIMD, tree-sitter and its two grammars, fmt, miniz and
stb. It also has Emscripten's libraries, as above, and:

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [DejaVu Sans and DejaVu Sans Mono](DejaVu) | 2.37 | Bitstream Vera and Arev licences; DejaVu's changes are in the public domain | eacp's `ThirdParty/DejaVu` |
| [FreeType](FreeType) | 2.14.3 | FreeType License (or GPL 2.0) | <https://github.com/freetype/freetype> |
| [HarfBuzz](HarfBuzz) | 3.2.0 | MIT | <https://github.com/harfbuzz/harfbuzz> |
| [Dawn's `emdawnwebgpu`](emdawnwebgpu) | 20260423.175430 | BSD 3-Clause; [parts](emdawnwebgpu/webgpu) under Emscripten's licence | <https://dawn.googlesource.com/dawn> |

Emscripten chooses the versions of the last three.

## The web page for views

`WebViewHost.js` and `WebViewHost.wasm` contain eacp and what it needs of the first
table, without ECode and tree-sitter, and Dawn's [`emdawnwebgpu`](emdawnwebgpu) as above.
Of Emscripten's own libraries they have whole ones, [libunwind](LLVM/libunwind) included.

`WebView.sysroot` holds unchanged headers:

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| [eacp](eacp), [Miro](Miro), [ea_data_structures](ea_data_structures), [ResEmbed](ResEmbed), [ESIMD](ESIMD) | those of the web window | MIT | as above |
| [Emscripten](emscripten), its C library made from [musl](emscripten/musl) included | 7.0.0 | MIT or University of Illinois/NCSA; musl is MIT | as above |
| [libc++](LLVM/libcxx), [libc++abi](LLVM/libcxxabi), [libunwind](LLVM/libunwind) | Emscripten's copies | as above | same |
| [wasi-libc](wasi-libc)'s `wasi/api.h` | Emscripten's copy, from 2c2fc9a2 | as above | same |

[llvm]: https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.8
[wasi-sdk]: https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-34
[glibc-deb]: https://snapshot.debian.org/archive/debian-security/20240630T100320Z/pool/updates/main/g/glibc/libc6-dev_2.28-10+deb10u4_arm64.deb
[glibc-page]: https://snapshot.debian.org/package/glibc/2.28-10%2Bdeb10u4/
[glibc-dsc]: https://snapshot.debian.org/archive/debian-security/20240630T100320Z/pool/updates/main/g/glibc/glibc_2.28-10+deb10u4.dsc
[glibc-orig]: https://snapshot.debian.org/archive/debian-security/20240630T100320Z/pool/updates/main/g/glibc/glibc_2.28.orig.tar.xz
[glibc-debian]: https://snapshot.debian.org/archive/debian-security/20240630T100320Z/pool/updates/main/g/glibc/glibc_2.28-10+deb10u4.debian.tar.xz
[linux-deb]: https://snapshot.debian.org/archive/debian/20260704T211317Z/pool/main/l/linux/linux-libc-dev_6.1.176-1_arm64.deb
[linux-page]: https://snapshot.debian.org/package/linux/6.1.176-1/
[linux-dsc]: https://snapshot.debian.org/archive/debian/20260704T211317Z/pool/main/l/linux/linux_6.1.176-1.dsc
[linux-orig]: https://snapshot.debian.org/archive/debian/20260704T211317Z/pool/main/l/linux/linux_6.1.176.orig.tar.xz
[linux-debian]: https://snapshot.debian.org/archive/debian/20260704T211317Z/pool/main/l/linux/linux_6.1.176-1.debian.tar.xz
