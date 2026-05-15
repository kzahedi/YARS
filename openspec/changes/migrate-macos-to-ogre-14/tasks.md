# Tasks

## 1. Header includes

- [x] 1.1 `OgreHandler.h`: collapsed the `#if __APPLE__ / #else` include block. Both platforms now use the single `<OGRE/...>` form (commit a09255a)
- [x] 1.2 Dropped `Ogre::STBIPlugin *_stbiPlugin;` (a09255a). Also removed the unused `Ogre::GL3PlusPlugin *_GLPlugin;` and `Ogre::ParticleFXPlugin *_particlePlugin;` members since no code now constructs them
- [x] 1.3 `ShaderManager.h`: removed the `OgreShaderFFPTransform.h` + `OgreShaderFFPTexturing.h` includes entirely; neither is needed once the FFPFactory registration is gone (a09255a)

## 2. Plugin / codec loading

- [x] 2.1 `OgreHandler.cpp`: dropped the macOS-only `new Ogre::GL3PlusPlugin(); install();` block. Single code path on both platforms now: `_root = new Ogre::Root("plugins.cfg", "ogre.cfg", "")` (a09255a)
- [x] 2.2 `ShaderManager.cpp`: dropped the macOS-only FFP factory registration block (a09255a). RTSS auto-registers FFP_Transform + FFP_Texturing in Ogre 14. The GLSL 150 shader profile call is now unconditional (was previously `#if !defined(__APPLE__)`)

## 3. CMake / link

- [x] 3.1 `src/yars/CMakeLists.txt`: dropped the `if(APPLE)` static-link block and the separate `if(NOT APPLE …)` dynamic-link block. Single block now uses `${OGRE_ROOT}/lib/libOgreMain${CMAKE_SHARED_LIBRARY_SUFFIX}` (resolves to `.so` on Linux, `.dylib` on macOS)
- [x] 3.2 Kept the macOS `-framework Cocoa -framework OpenGL -framework IOKit -framework CoreVideo` link flags. SDL2's framework dependencies cover Cocoa indirectly but Ogre's GL3+ context creation needs the others explicitly
- [x] 3.3 Verified — macOS CI green on `a9b9a5f` confirms `SDL2::SDL2` resolves correctly via Homebrew's `pkg-config sdl2`. The earlier `INTERFACE_LINK_DIRECTORIES` fix (commit cc1a018) was the change that made this work on macOS; bare `-lSDL2` wasn't enough because `/opt/homebrew/lib` isn't on Apple's default linker search path.

## 4. Plugin config

- [x] 4.1 `plugins.cfg.in` already lists `RenderSystem_GL3Plus`, `Plugin_ParticleFX`, `Codec_STBI` — verified during the Linux work. `Codec_FreeImage` is not currently listed and may need to be added if any material script needs FreeImage's format support beyond what stb_image covers. **Defer until needed.**
- [x] 4.2 `OGRE_PLUGINS_DIR` resolution via `cmake/CreateConfigFiles.cmake` falls back to `${OGRE_ROOT}/lib/OGRE` when the variable isn't otherwise defined; same path on both platforms

## 5. macOS local verification (pending — needs your Mac)

- [x] 5.1 Deleted `ext/ogre/install/` (Ogre 13.6 static frameworks) on 2026-05-15
- [x] 5.2 Built Ogre 14 from the submodule with the same flags as `macos-build.yml`. One extra flag needed beyond Linux: `-DOGRE_BUILD_PLUGIN_ASSIMP=OFF` (the Assimp plugin's link depends on `pugixml` which isn't a Homebrew dep). Added to CI workflow + `docs/macOS_Build.md`.
- [x] 5.3 Configure + build of YARS itself succeeded after one cmake patch: Ogre's `OGREConfig.cmake` hard-codes `OGRE_PLUGIN_DIR = ${OGRE_ROOT}/lib/OGRE` but macOS Ogre 14 installs plugins as frameworks under `lib/macosx/Release/`. `cmake/IncludePackages.cmake` now creates a `lib/OGRE -> macosx/Release` symlink under `${OGRE_ROOT}/lib/` on Apple before `find_package(OGRE)` runs; `plugins.cfg` also resolves through that symlink at runtime.
- [x] 5.4 GUI launched and verified: window opens, scene renders correctly (textures, robot, sensors, OSD), mouse drag rotates camera, scroll-zoom works, simulation stable. Close-button + Escape quit cleanly. **`Ctrl-X` does not quit on macOS** — this is by design: the existing `#ifdef __APPLE__` in `SdlWindow::__processKeyEvent` maps the shortcut's `cmd` modifier to `KMOD_GUI` (Cmd key) per macOS convention, so the `<C-x>` Quit binding becomes Cmd-X on Mac. User confirmed Cmd-X works and chose to keep the Mac-idiomatic mapping unchanged.
- [x] 5.5 Screenshot captured to `docs/planning/macos-screenshots/braitenberg.png`

## 6. CI update

- [x] 6.1 `macos-build.yml`: removed `OGRE_MACOS_TAG` env var and the "Pin Ogre submodule to v13.6.4" step (a09255a)
- [x] 6.2 macOS CI runs green against the unpinned submodule. Confirmed on every push since commit `8a2340f` (the include-path fix); the latest green run before this update was on `a9b9a5f` (Observer-pattern removal).
- [x] 6.3 Reconciled cache keys: Linux uses `ogre14-ubuntu22-glx-…-v2`, macOS uses `ogre14-macos14-glx-…-v1`. Both keyed on `.gitmodules` + Ogre's OgreMain CMakeLists hash, so a submodule bump invalidates both

## 7. Documentation

- [x] 7.1 Updated the Ogre integration section of the project notes: now reads Ogre 14.x dynamic linking with plugins.cfg, `OGRE_GLSUPPORT_USE_EGL=OFF`, `find_package(OGRE CONFIG)`, GLSL 1.50 RTSS target (commit de42dfa)
- [x] 7.2 Wrote `docs/macOS_Build.md` parallel to `docs/Linux_Build.md`. Covers Homebrew deps, Ogre 14 build with the framework-install layout note, `find_package(OGRE CONFIG)` rationale, `OGRE_BUILD_PLUGIN_DOT_SCENE=OFF`, Metal renderer choice, and a "refreshing a stale Ogre install" section for upgrading from 13.6.4
