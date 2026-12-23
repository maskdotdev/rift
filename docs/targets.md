# Targets and distribution

Run `./rift doctor` to see the host, architecture and detected tools,
including local toolchain caches. Run `./rift export TARGET`, then
`./rift verify TARGET`. Both accept `--project DIR` for a game. The SDK
is independent of the selected game.

The CLI builds into `out/` below the checkout for the default example or
below the selected project. It stages each result, inventories sizes and
SHA-256 digests and replaces `out/packages/TARGET` only after packaging.
Verification compares the directory to its local manifest, compares the game
ID with the selected project and checks the Mac code signature on macOS.
It reports the packaged version and build even after the source has changed.
The manifest detects accidental drift. It is unsigned and provides no
publisher authentication. Keep your edits in source folders. The next
export replaces generated files.

## Reusing compiled files

For standalone native Ninja and Makefile builds with GCC or Clang, Rift
uses ccache when installed. Without it, Rift builds normally. Explicit CMake
compiler launchers take priority. Choose `RIFT_COMPILER_CACHE=off` to disable automatic selection, or
`RIFT_COMPILER_CACHE=ccache` or `sccache` to require one. A CMake
`-DRIFT_COMPILER_CACHE=...` setting overrides the environment.

```sh
RIFT_JOBS=4 ./rift check
RIFT_COMPILER_CACHE=off ./rift check --core
```

`RIFT_JOBS` sets the number of parallel build jobs per CLI invocation. It takes
priority over `CMAKE_BUILD_PARALLEL_LEVEL`. The default is the CPU count
up to eight. Each active checkout needs its own output directory.

When embedding with `add_subdirectory`, configure the parent with
`-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache`.
For disposable containers, persist `CCACHE_DIR` on the host and mount
each checkout, SDK and build tree at consistent paths inside its container.
Use `ccache -s` to inspect reuse after building in a second clean tree.

## Build matrix

| Target | Result under the target folder | Requirements and limits |
| --- | --- | --- |
| `sdk` | Headers, static libraries, CMake config and optional [panel author](panels.md) | Native compiler, CMake 3.22+, Ninja. No SDL or network. Build for the architecture of the consumer. |
| `macos` | `Rift.app` | macOS and Xcode. Universal arm64 and x86_64, macOS 13+. Locally ad-hoc signed. Distribution needs release signing and notarization or the appropriate store process. |
| `windows` | `Rift.exe` and `assets/` | Windows host, a CMake toolchain, or a Zig cross-build. The x86-64 cross-build includes `SDL3.dll`. |
| `linux` | `Rift` and `assets/` | Native Linux with SDL build prerequisites or a configured toolchain. The Mac cross-build targets x86-64 glibc 2.28 and X11. It disables Wayland, PipeWire, ALSA, PulseAudio, JACK, libudev and HIDAPI libusb. |
| `web` | `index.html`, `Rift.js`, `Rift.wasm` and `Rift.data` | Emscripten with Node and WebGL 2. Uses a fixed 64 MiB WebAssembly memory. Serve the folder over HTTP. |
| `ios-sim` | `Rift.app` | macOS, Xcode and an installed iOS Simulator runtime. Targets the host CPU. |
| `ios` | `Rift.app` | Xcode, arm64, iOS 15+. This is a device build without distribution signing, provisioning or an IPA. |
| `android` | `Rift-debug.apk` and `Rift-release.aab` | Android SDK 36, NDK 29.0.14206865, CMake 3.22.1, AGP 8.13.0, Gradle 8.14.3 and a compatible JDK. Minimum API 26. Debug APK and unsigned release bundle for arm64-v8a and x86_64. |

Python 3.12+ is recommended for the CLI. C++20, CMake and Ninja are required.
A system SDL3 3.4 installation is sufficient for local play, captures and
tests. Set `SDL3_DIR` to its CMake config directory if automatic detection
misses it. Native exports and cross-builds normally use the pinned upstream
SDL3 3.4.20 release. Downloaded source and MinGW archives are checked against
the digests in [build.py](../tools/build.py) and unpacked in `.work/`. To use
a trusted local source checkout, set `RIFT_SDL_SOURCE` to the SDL root.
Rebuilding a font or the example atlas additionally requires FreeType.

* **Web** Activate Emscripten, or point `EMSDK` at an installed SDK. A checkout
  under `.work/tools/emsdk` also works. Try `python3 -m http.server 8080 --bind
  127.0.0.1 --directory out/packages/web` and visit `http://127.0.0.1:8080/`.
* **Android** Set `ANDROID_HOME` and `JAVA_HOME`. On macOS the CLI checks the
  usual SDK and Android Studio JBR locations. Use `RIFT_GRADLE` for a Gradle
  executable outside PATH and the wrapper cache. The Android host uses the
  SDL Java activity from the selected source tree. Install the APK on a test
  device. The [release bundle](https://developer.android.com/build/building-cmdline)
  still needs your release checks and signing. `python3 tests/android.py`
  compares the packaged assets with the project, checks the two CPU
  architectures and verifies [16 KiB ELF alignment](https://developer.android.com/guide/practices/page-sizes).
  Supply `--project DIR` for an external project.
* **Cross-builds** Set `RIFT_ZIG` to Zig 0.14.1 or put `zig` on PATH. Linux
  cross-builds on macOS use `bsdtar` and the [pinned Debian X11 headers](../cmake/linux-x64.lock).
  `RIFT_LINUX_SYSROOT` can point to a compatible existing root. To select
  your own Windows or Linux CMake toolchain, pass `--toolchain FILE`. Use
  a fresh output directory when switching compilers or SDKs.

## An independent platform host

The core can be built directly, including in a disconnected checkout.

```sh
cmake -S . -B out/core -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/core
ctest --test-dir out/core --output-on-failure
```

To consume an installed SDK set `CMAKE_PREFIX_PATH` to `out/packages/sdk`.

```cmake
find_package(Rift 0.1 CONFIG REQUIRED)
target_link_libraries(my_client PRIVATE rift::rift)
```

For inspection and scripted input, link `rift::agent` alone. It brings in
`rift::rift` automatically. To bring a full game into a different host, use
a source build with that platform's compiler and an absolute project path.

```cmake
set(RIFT_PROJECT_DIR "/path/to/game" CACHE PATH "Game")
add_subdirectory("/path/to/rift" rift-build EXCLUDE_FROM_ALL)
target_link_libraries(my_client PRIVATE rift::project)
```

Keep `RIFT_EXAMPLES` and `RIFT_SDL` off for a custom renderer. The host owns
texture loading, lifecycle, display scale, input translation, persistence and
presentation. Read `project::pages` in order. Submit each consecutive batch
with the specified clip, texture page, UVs and four vertices per quad. Apply
the viewport scale once. [The external host test](../tests/external_host/main.cpp)
links the example game with no SDL dependency and drives real inventory input.

### Connect the export command

```sh
./rift export external --host tests/external_host/export.py
./rift verify external --host tests/external_host/export.py
```

This [working host example](../tests/external_host/export.py) builds, tests
and packages a headless consumer. Run `python3 tests/ports.py` to also
exercise a host outside the checkout, rejected receipts, build interruption,
hash verification and preservation of the prior build.

Choose a trusted packaging executable or Python script explicitly. Rift runs
it locally, in its own directory, with the path to a UTF-8 JSON request as
its only argument. The program has your normal user permissions. It is
responsible for invoking the target's compiler, checking the result and
assembling a package. No command is discovered or executed from `rift.json`.

| Request key | Meaning |
| --- | --- |
| `schema`, `target` | Protocol version 1 and the exact requested target |
| `runtime`, `project` | Absolute source directories for Rift and the selected project |
| `package` | Empty staging directory for build outputs |
| `receipt` | File to write after successfully building and validating the package |

Write a receipt of at most 4,096 bytes. For example, the external host on a
Unix machine returns `{"schema":1,"target":"external","entry":"external_host"}`.
Use a nonempty regular file path relative to the staging directory, with
forward slashes. Exit nonzero to abort. Rift checks the receipt and indexes
the files before replacing `out/rift-packages/TARGET` beside the host program.
Keep only generated content there. `verify` reads the existing files without
running the program. It verifies the inventory, not vendor certification.

## Consoles

The public tree has no console SDKs, devkit packages or certification claim.
Without a licensed `--host` program, `xbox`, `ps5`, `switch` and `switch2`
exit with code 3. Bring the same source project into a licensed build outside
this tree. Use the same protocol, for example `./rift export ps5 --host
/private/port/build.py --project /games/mygame`. The adapter must accept
that specific target and return its own package receipt. Keep the host
program and output in the private workspace.

| Platform | What the private host needs |
| --- | --- |
| Xbox One and Series | Licensed GDKX libraries. The [SDL GDK guide](https://wiki.libsdl.org/SDL3/README-gdk) distinguishes the console toolchain from the Windows GDK. |
| PlayStation 5 | The Sony development agreement and SDK. The [SDL PS5 port](https://wiki.libsdl.org/SDL3/README-ps5) is in a separate restricted repository. |
| Switch and Switch 2 | The Nintendo development agreement and SDK. Both [Nintendo SDL ports](https://wiki.libsdl.org/SDL3/README-switch) are restricted. |

Use the same traces and model tests on the platform host. Then qualify
input ownership, text entry, suspend and resume, graphics reset, storage,
network interruptions, platform UI and performance on the target devkits.
Keep proprietary dependencies and outputs in the licensed workspace.

## Updates and stores

Unity can deliver changes to remote assets via
[Addressables content updates](https://docs.unity3d.com/Packages/com.unity.addressables@2.7/manual/content-update-builds-overview.html).
Its asset bundles carry content data. Compiled gameplay changes need a new player build.

Rift's [local reload workflow](hot-reload.md) is for development. It ships
no network updater. A future content service should use versioned,
authenticated data packs, compatibility checks, staged validation and a
fallback to bundled assets. Keep executable changes in the supported release
channel. Apple's [review guideline 2.5.2](https://developer.apple.com/app-store/review/guidelines/#software-requirements)
restricts downloaded code that changes app functionality. Google Play's
[device and network abuse policy](https://support.google.com/googleplay/android-developer/answer/16559646)
also restricts self-updates and downloaded executable code. Confirm the
rules for your specific distribution channel before release.
