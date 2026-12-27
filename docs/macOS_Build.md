# Building YARS on macOS

> The quick way: `scripts/release/macos.sh` fetches and builds everything, runs the tests and packs a folder that works on other Macs
> (into `build-release/`). It needs Xcode's command line tools, cmake and pkg-config, and nothing else from Homebrew.

> Status: verified on macOS 14 (Sonoma) Apple Silicon. Earlier Intel
> macOS versions are likely fine too — Homebrew package names and the
> Ogre build flags are the same.

YARS targets **OpenGL 3.3+ core profile** via the Ogre3D 14 GL3+
renderer. Ogre is built from the bundled submodule rather than a
Homebrew formula (there isn't one).

## 1. Prerequisites

### Homebrew packages

```bash
brew install \
  cmake pkg-config ninja \
  sdl2 bullet xerces-c boost \
  freeimage freetype \
  ffmpeg catch2
```

> Note: `zziplib` was removed from Homebrew core. Ogre treats ZZip as
> optional; the build is configured to skip the ZIP archive codec.

### Clone with submodules

```bash
git clone --recursive https://github.com/kzahedi/YARS.git
cd YARS
# or, if you already cloned without --recursive:
git submodule update --init --recursive
```

The `ext/ogre-source` submodule is large (~135 MB checked out).

## 2. Build Ogre 14

With Xcode 27, first repair the way Ogre reads its list of plugins. Without this YARS has no window ("No render systems available"):

```bash
git -C ext/ogre-source apply ../../scripts/release/ogre-first-entry.patch
```

```bash
cmake -S ext/ogre-source -B ext/ogre/build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=$(pwd)/ext/ogre/install \
  -DOGRE_BUILD_COMPONENT_BITES=ON \
  -DOGRE_BUILD_COMPONENT_OVERLAY=ON \
  -DOGRE_BUILD_COMPONENT_RTSHADERSYSTEM=ON \
  -DOGRE_BUILD_SAMPLES=OFF \
  -DOGRE_BUILD_TOOLS=OFF \
  -DOGRE_BUILD_PLUGIN_STBI=ON \
  -DOGRE_BUILD_PLUGIN_DOT_SCENE=OFF \
  -DOGRE_BUILD_PLUGIN_ASSIMP=OFF \
  -DOGRE_BUILD_RENDERSYSTEM_GL3PLUS=ON \
  -DOGRE_BUILD_RENDERSYSTEM_GL=OFF \
  -DOGRE_BUILD_RENDERSYSTEM_METAL=OFF \
  -DOGRE_INSTALL_PDB=OFF \
  -DOGRE_INSTALL_SAMPLES=OFF \
  -DOGRE_BUILD_DEPENDENCIES=OFF

cmake --build ext/ogre/build -j 4
cmake --install ext/ogre/build
```

The build takes 15–25 minutes on a 4-core machine.

### Install layout

On macOS, Ogre 14 dynamic libraries install as **frameworks** under
`ext/ogre/install/lib/macosx/Release/`:

```
ext/ogre/install/
├── CMake/OgreTargets.cmake              # find_package config
├── include/OGRE/                         # public headers
├── lib/macosx/Release/
│   ├── Ogre.framework
│   ├── OgreOverlay.framework
│   ├── OgreRTShaderSystem.framework
│   └── ...
└── share/OGRE-14.4/Media/                # RTShaderLib + shaders
```

YARS's CMake uses `find_package(OGRE CONFIG)` to consume the
exported `OgreTargets.cmake`, so the framework layout is handled
transparently — you don't need to point at individual `.dylib` files.

### Why `OGRE_BUILD_PLUGIN_DOT_SCENE=OFF`

`Plugin_DotScene` requires `pugixml`, which isn't a Homebrew package
YARS depends on. The DotScene format isn't used by YARS, so the
plugin is disabled.

### Why `OGRE_BUILD_RENDERSYSTEM_METAL=OFF`

YARS uses GL3+ on macOS for code-sharing with Linux. Metal would be
nominally faster on Apple Silicon but the YARS rendering pipeline
isn't ready for it.

## 3. Build YARS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
```

Resulting binary: `build/bin/yars`. Controller libraries are at
`build/lib/libYarsController*.dylib`.

## 4. Running

YARS resolves controller libraries from `cwd/lib/` by default, so
launch from the `build/` directory:

```bash
cd build
./bin/yars --xml ../xml/braitenberg.xml
```

Common flags:

| Flag | Meaning |
|---|---|
| `--nogui` | Headless mode. Required for batch / CI. |
| `--iterations N` | Cap simulation steps. |
| `--xml path/to/scene.xml` | Scene configuration. |
| `--lib <path>` | Look for controllers under `<path>/lib` or `<path>`. Falls back to `cwd/lib`, `~/.yars/lib`, `/usr/local/lib`. |
| `--framesDirectory <dir>` | Save one PNG for each physics step, `frame_00000001.png` and so on. A second window saves its pictures in the subfolder `window-1`. |
| `--capture` | Record a video (H.264). Only if built with `-DYARS_USE_CAPTURE_VIDEO=ON`, which needs FFmpeg. |
| `--captureFrameRate N` | Pictures per second of the video, 50 by default and at most one for each physics step. The movement is most even if the physics frequency can be divided by it. |
| `--captureDirectory <dir>`, `--captureName <name>` | Where the video goes. A number is added to the name: `yars-0001.mp4`. |

## 5. CI reference

The workflows in `.github/workflows` are switched off since December 2026.
Releases are built and tested on a Mac with `scripts/release/macos.sh`; if
this document drifts from that script, the script wins.

## 6. Refreshing a stale Ogre install

If you previously built Ogre 13.x (e.g. before the macOS migration to
Ogre 14), delete the cached install and rebuild:

```bash
rm -rf ext/ogre/install ext/ogre/build
# re-run the cmake invocation from section 2
```

## 7. See also

- `docs/Linux_Build.md` — same instructions for Linux. Most steps are
  identical; the differences are confined to the Homebrew vs apt
  package list and Ogre's install layout.
- `docs/planning/linux-port-verification-status.md` — consolidated
  verification evidence for both platforms.
