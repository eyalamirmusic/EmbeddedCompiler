# EmbeddedCompiler

A C++ compiler and linker in one executable, built on
[eacp](https://github.com/eyalamirmusic/eacp) and LLVM's clang and lld. It has two
modes: with arguments it is a command-line tool, and with none it opens a window with
a code editor. The machine that runs it needs no compiler and no development
packages.

> **Early stage.** ARM64 Linux with glibc only. See [Limits](#limits).

## Usage

```bash
EmbeddedCompiler c++ -std=c++20 -O2 -shared file.cpp -o libfile.so
EmbeddedCompiler cc main.c other.c -o program
EmbeddedCompiler c++ -c -fPIC file.cpp -o file.o
EmbeddedCompiler ld -shared file.o -o libfile.so
```

`c++` and `cc` take the arguments of `clang++` and `clang`, and `ld` those of
`ld.lld`. Everything runs inside EmbeddedCompiler: no other compiler, assembler or
linker is started. Linking always uses the built-in lld, for ELF files only, so
asking for another linker with `-fuse-ld=` or `--ld-path=` is an error.

A one-command `-shared` build compiles with `-fPIC` unless you pass a PIC or PIE
option yourself. Objects compiled separately with `-c` need `-fPIC` for a shared
library.

### The window

Edit the C++ source, press Build (or Ctrl+B or Ctrl+Enter) and read the compiler's
output below it. The result is a shared library, or a program when Executable is
ticked. The toolbar shows its path; the file is deleted by the next build that
succeeds and when the window closes, so copy it to keep it.

### What ships beside the executable

These folders have to stay beside the executable. Together they work from any
location:

- `include` and `lib`: clang's own headers; libc++, libc++abi and libunwind as static
  libraries; and compiler-rt's helper routines and start files, in place of GCC's.
  `c++` uses them by default, so what it builds needs no C++ library to run.
- `sysroot`: glibc 2.28's headers and link-time files (`crt1.o`, `Scrt1.o`, `crti.o`,
  `crtn.o`, `libc_nonshared.a`), and Linux 6.1's headers.
- `licenses`: the licence texts of all of it and of what the executable contains.

In the build folder CMake's own files are there too, and need not be copied.

The C library itself is the machine's own, which every program already uses:
EmbeddedCompiler links with the `libc.so.6` it is itself running with.

### Options that differ from clang

- `--system-toolchain`, which clang does not have, turns the shipped defaults off, so
  that clang looks for the machine's GCC, C++ library and C library headers, which
  must then be installed. clang's own headers are still the shipped ones, and lld
  still links.
- `-stdlib=libstdc++`, `--rtlib=libgcc` and `--unwindlib=libgcc` need
  `--system-toolchain` or a `--sysroot=` that has GCC's libraries.
- Your own `--sysroot=` replaces the shipped one and its C library, but not libc++ and
  compiler-rt.
- The defaults override `--sysroot=`, `-stdlib=`, `--rtlib=` and `--unwindlib=` when
  they come from a `--config=` file.
- `-static` is an error, because there is no static C library.

`-nostdlib++`, `-nostdinc++` and `-nostdlib` work as in clang.

## Limits

- ARM64 Linux with glibc only: no x86_64, macOS or Windows.
- What it builds runs on the glibc version of the machine it was built on, or a newer
  one.
- EmbeddedCompiler itself needs a glibc about as new as that of the machine it was
  compiled on, and the desktop's graphics and font libraries (Wayland, X11, FreeType,
  HarfBuzz, Fontconfig) even as a command-line tool.
- The window cannot open or save files.
- The shipped libc++ has the inline namespace `std::__embedded_compiler` instead of
  `std::__1`, which keeps it apart from another libc++ in the same process. Objects
  compiled against another libc++ therefore do not link with it. A library built here
  and a program that uses another C++ library can share a plain C interface, but not
  C++ types or exceptions.

## Building

Needs an ARM64 Linux machine with CMake 3.31, Ninja, Git, pkg-config, a C++20 compiler
and the libraries of [eacp's Linux backend][eacp-linux].

Fedora (built and tested on 45, with GCC 16):

```bash
sudo dnf install gcc-c++ cmake ninja-build git pkgconf-pkg-config \
    wayland-devel wayland-protocols-devel libxkbcommon-devel libxkbcommon-x11-devel \
    libdecor-devel libxcb-devel xcb-util-cursor-devel xcb-util-wm-devel \
    freetype-devel harfbuzz-devel fontconfig-devel libcurl-devel \
    mesa-vulkan-drivers dejavu-sans-fonts dejavu-sans-mono-fonts
```

Debian and Ubuntu (the packages eacp names; their CMake can be older than 3.31):

```bash
sudo apt install g++ cmake ninja-build git pkg-config \
    libwayland-dev wayland-protocols libwayland-bin libxkbcommon-dev libdecor-0-dev \
    libxcb1-dev libxcb-xkb-dev libxkbcommon-x11-dev libxcb-randr0-dev \
    libxcb-xfixes0-dev libxcb-cursor-dev libxcb-icccm4-dev libxcb-xinput-dev \
    libfreetype-dev libharfbuzz-dev libfontconfig-dev libcurl4-openssl-dev \
    mesa-vulkan-drivers fonts-dejavu-core
```

Then, in the repository:

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The app is `build/Apps/EmbeddedCompiler/EmbeddedCompiler`.

The first build compiles the parts of clang and lld that the app links, always
optimised. It took 35 to 41 minutes on a busy 10-core ARM64 machine, and a build folder
takes about 6 GB. Later builds are short, so keep the build folder.

The finished executable then compiles the runtime libraries itself. They are rebuilt
when LLVM's version, the shipped C headers or their settings change, not when the
executable does.

### Downloads

The first configure downloads the LLVM source archive (179 MB), two Debian packages
with glibc's and Linux's headers (5 MB), eacp, ECode and their dependencies. To use
local copies, set these when configuring, as in `-DCPM_eacp_SOURCE=<path>`:

| Option | Value |
| --- | --- |
| `CPM_LLVMProject_SOURCE` | An unpacked `llvm-project` |
| `CPM_eacp_SOURCE`, `CPM_ECode_SOURCE` | A checkout |
| `EMBEDDED_COMPILER_GLIBC_PACKAGE` | A `libc6-dev` `.deb`; its hash is not checked |
| `EMBEDDED_COMPILER_LINUX_HEADERS_PACKAGE` | A `linux-libc-dev` `.deb`; its hash is not checked |
| `EMBEDDED_COMPILER_RUNTIMES_SYSROOT` | A sysroot to compile the runtime libraries against, in place of the shipped one |

### Container check

```bash
cmake --build build --target ContainerCheck
```

This checks that the app works in a Fedora container with no compiler and no
development packages. It needs podman and downloads the image, so `ctest` does not run
it. `Tests/Container/run.sh <app folder>` does the same for an app that is already
built.

## License

EmbeddedCompiler is under the MIT licence, see [LICENSE](LICENSE). What it ships and
links has licences of its own: [ThirdParty](ThirdParty/README.md) lists each
component with its version, licence and source.

[eacp-linux]: https://github.com/eyalamirmusic/eacp/blob/develop/Docs/Linux.md#dependencies
