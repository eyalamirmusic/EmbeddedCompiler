# EmbeddedCompiler

A C++ compiler and linker in one executable, built on
[eacp](https://github.com/eyalamirmusic/eacp) and LLVM's clang and lld. It has two
modes: with arguments it is a command-line tool, and with none it opens a window with
a code editor. A Linux machine that runs it needs no compiler and no development
packages. A Mac needs Apple's SDK, which cannot be shipped: install the Command Line
Tools (`xcode-select --install`) or Xcode. A Windows PC needs Visual Studio Build Tools
with the workload "Desktop development with C++", and a Windows SDK.

> **Early stage.** Linux with glibc and macOS on ARM64, and Windows on x64. See
> [Limits](#limits).

## Usage

```bash
EmbeddedCompiler c++ -std=c++20 -O2 -shared file.cpp -o libfile.so
EmbeddedCompiler cc main.c other.c -o program
EmbeddedCompiler c++ -c -fPIC file.cpp -o file.o
EmbeddedCompiler ld -shared file.o -o libfile.so
```

`c++` and `cc` take the arguments of `clang++` and `clang`, and `ld` those of
`ld.lld`, or of `ld64.lld` on macOS and `lld-link` on Windows. Everything runs inside
EmbeddedCompiler: no other compiler, assembler or linker is started. Linking always uses
the built-in lld, and only for the system it runs on, so asking for another linker with
`-fuse-ld=` or `--ld-path=` is an error.

The `ld` line above is for Linux. On macOS `ld` needs `-arch` and `-platform_version`,
which `c++` and `cc` pass by themselves.

A one-command `-shared` build compiles with `-fPIC` unless you pass a PIC or PIE
option yourself. Objects compiled separately with `-c` need `-fPIC` for a shared
library.

On macOS, compiling and linking with `-g` in one command also writes
`<output>.dSYM`, which holds the debug information. Keep it beside the output for the
debugger to find.

### The window

Edit the C++ source, press Build (or Ctrl+B or Ctrl+Enter, with Command in place of
Ctrl on macOS) and read the compiler's output below it. The result is a shared
library, or a program when Executable is ticked. The last line of the log shows its
path; the file is deleted by the next build that succeeds and when the window closes,
so copy it to keep it. On Windows, a file that is still loaded or running then stays in
the temporary folder.

### Plugins that reload while the app runs

An app in this CMake project can have a plugin that EmbeddedCompiler compiles, not
CMake: when the app starts, and again each time you save the plugin's source. While
the source does not compile, the last plugin that did stays in use.
`Apps/PluginDemo` shows the text of its `Plugin.cpp` this way: start it, edit the text
in its window and press Ctrl+S (Command+S on macOS). You can also save the file from
another editor.

```cpp
// Plugin.cpp
#include <EmbeddedCompiler/Plugin/Plugin.h>

std::string getMessage() { return "Hello"; }

EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)
```

```cpp
// The app, with an event loop running
#include <EmbeddedCompiler/HotReload/PluginTarget.h>

auto plugin = EmbeddedCompiler::ReloadablePlugin {EmbeddedCompiler::getPluginSettings()};

plugin.onStateChanged = [&]
{
    if (const auto result = plugin.callText("getMessage"); result.succeeded)
        show(result.text);

    showError(plugin.getError());
};
```

```cmake
embedded_compiler_add_hot_reload(MyApp MyPlugin SOURCES Plugin.cpp)
target_include_directories(MyPlugin INTERFACE Include)
```

A plugin can also use eacp's Core library, `eacp::Strings` for example. Say so with
`EACP`:

```cmake
embedded_compiler_add_hot_reload(MyApp MyPlugin EACP SOURCES Plugin.cpp)
```

```cpp
// Plugin.cpp
#include <EmbeddedCompiler/Plugin/Plugin.h>
#include <eacp/Core/Utils/Format.h>

std::string getMessage() { return eacp::Strings::format("{} parts", 3); }

EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)
```

The plugin has its own copy of eacp, apart from the app's: what one of them sets in
eacp, the other does not see. Such a plugin exports only the functions named with
`EMBEDDED_COMPILER_PLUGIN_TEXT`. The plugin's linker cannot use the app's own eacp in
every case, so the first build with `EACP` also builds eacp's Core with
EmbeddedCompiler, which takes about half a minute. On Windows the plugin links with the
app's, and nothing is built twice.

`CMake/HotReload.cmake` lists what else `MyPlugin` takes. An exported function has no
parameters and returns a `std::string`; only its characters cross to the app, and an
exception arrives as a failed result. The plugin runs inside the app, so one that
crashes or never returns takes the app with it. The app reads the plugin's source and
EmbeddedCompiler from the folders it was built with, so this is for development and
not for an app you ship.

### What ships beside the executable

These folders have to stay beside the executable. Together they work from any
location:

- `include` and `lib`: clang's own headers; libc++, libc++abi and libunwind as static
  libraries; and compiler-rt's helper routines and start files, in place of GCC's.
  `c++` uses them by default, so what it builds needs no C++ library to run.
- `sysroot`: glibc 2.28's headers and link-time files (`crt1.o`, `Scrt1.o`, `crti.o`,
  `crtn.o`, `libc_nonshared.a`), and Linux 6.1's headers.
- `licenses`: the licence texts of all of it and of what the executable contains.

On macOS they are in `Contents/Resources` of `EmbeddedCompiler.app`, which is signed as
a whole: copy all of it, and change nothing inside. There is no `include` or `sysroot`,
and `lib` has only clang's own headers and compiler-rt's helper routines, which
`__builtin_available` needs. The rest, Apple's C++ library included, comes from the
SDK. That is the first found of `SDKROOT`, the developer tools chosen with
`DEVELOPER_DIR` or `xcode-select`, the Command Line Tools, and Xcode.

On Windows there are only clang's own headers in `lib`, and `licenses`. The C and C++
libraries come from the Build Tools and the Windows SDK.

In the build folder on Linux and Windows, CMake's own files are there too, and need not
be copied.

The C library itself is the machine's own, which every program already uses: on Linux,
EmbeddedCompiler links with the `libc.so.6` it is itself running with.

### Options that differ from clang

These are for Linux. On macOS `--system-toolchain` has no effect, and your own
`-isysroot` or `--sysroot=` replaces the SDK that EmbeddedCompiler found. On Windows
`--system-toolchain` has no effect either.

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

- Linux with glibc and macOS on ARM64, and Windows on x64. Intel Macs are untested.
- The window cannot open or save files.

On Linux:

- What it builds runs on the glibc version of the machine it was built on, or a newer
  one.
- EmbeddedCompiler itself needs a glibc about as new as that of the machine it was
  compiled on, and the desktop's graphics and font libraries (Wayland, X11, FreeType,
  HarfBuzz, Fontconfig) even as a command-line tool.
- The shipped libc++ has the inline namespace `std::__embedded_compiler` instead of
  `std::__1`, which keeps it apart from another libc++ in the same process. Objects
  compiled against another libc++ therefore do not link with it. A library built here
  and a program that uses another C++ library can share a plain C interface, but not
  C++ types or exceptions.

On macOS:

- EmbeddedCompiler is built for macOS 11.0 or newer, but tested only on macOS 27.
- What it builds needs the macOS version of the machine it was built on, or the SDK's
  if that is older. `-mmacosx-version-min=` sets another.
- One command builds for one architecture.
- The app is signed ad hoc and not notarized.
- Linking with `-fsave-optimization-record` fails.

On Windows:

- `c++`, `cc`, `ld`, plugins that reload and building in EmbeddedCompiler's own window are
  tested, the window without showing it on a display.
- A DLL exports only functions marked `__declspec(dllexport)`, as in the window's sample.
- EmbeddedCompiler is a windowed program, so a command typed in cmd or PowerShell may
  show no output.
- What it builds needs Microsoft's Visual C++ runtime DLLs.

## Building

Needs CMake 3.31, Ninja and Git, on an ARM64 machine or, for Windows, an x64 one.

macOS (built and tested on 27) also needs Xcode, which has Git. The rest can come from
Homebrew:

```bash
brew install cmake ninja
```

Linux also needs pkg-config, a C++20 compiler and the libraries of
[eacp's Linux backend][eacp-linux].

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

Windows (built and tested with Visual Studio 2026) also needs the Build Tools and SDK
named at the top. Run the commands below in the "x64 Native Tools Command Prompt".

Then, in the repository:

```bash
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The app is `build/Apps/EmbeddedCompiler/EmbeddedCompiler`, or on macOS
`EmbeddedCompiler.app` in the same folder, with the executable in its
`Contents/MacOS`. On Windows it is `EmbeddedCompiler.exe` there, and the plugin demo is
`build\Apps\PluginDemo\PluginDemo.exe`.

The first build compiles the parts of clang and lld that the app links, always
optimised. It took 35 to 41 minutes on a busy 10-core ARM64 machine, and a build folder
takes about 6 GB. Later builds are short, so keep the build folder.

Except on Windows, the finished executable then compiles the runtime libraries itself.
They are rebuilt when LLVM's version, the shipped C headers or their settings change, not
when the executable does.

### Downloads

The first configure downloads the LLVM source archive (179 MB), on Linux two Debian
packages with glibc's and Linux's headers (5 MB), eacp, ECode and their dependencies.
The last three options below are for Linux. To use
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
