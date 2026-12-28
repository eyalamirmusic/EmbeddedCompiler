# Third-party components

The licence texts of what the app folder ships and what the executable links
statically, on ARM64 Linux. The build copies this folder to `licenses` beside the
executable, or in the bundle's `Contents/Resources` on macOS, together with
EmbeddedCompiler's own `LICENSE`.

The macOS app contains less: of the files below it ships only clang's headers and
compiler-rt, and it does not link glslang, volk, Vulkan-Headers,
VulkanMemoryAllocator or wayland-protocols. Its `licenses` leaves out only `glibc` and
`linux`.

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

[llvm]: https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.8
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
