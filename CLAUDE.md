# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

kis is a C++20 game engine with a Vulkan renderer that runs on Apple platforms through MoltenVK. Thin Swift apps (macOS, iOS, and a macOS editor) host a `CAMetalLayer` and call into the C++ engine through a C API.

## Build and test

Everything builds through `kis.xcodeproj`; there is no CMake or Makefile for the project's own code. List targets and schemes with:

```bash
xcodebuild -list -project kis.xcodeproj
```

Build a scheme (for example `kisTest`, `kisEditor`, `kis macOS`, `kisBuild`):

```bash
xcodebuild -project kis.xcodeproj -scheme kisTest -configuration Debug build
```

Run the unit tests: `kisTest` is a command-line executable, not an XCTest bundle. Build it, then run the produced binary:

```bash
"$(xcodebuild -project kis.xcodeproj -scheme kisTest -configuration Debug -showBuildSettings | awk '/ BUILT_PRODUCTS_DIR =/{print $3}')/kisTest"
```

- Tests use the bundled UnitCpp header (`kisTest/UnitCpp/UnitCpp.h`): `TEST(Group, Name) { TEST_EQUAL(...); TEST_TRUE(...); }`.
- `kisTest/main.cpp` runs every test. To run one group, temporarily change it to `run_tests("Group")`.
- **A new test `.cpp` must also be added to the `kisTest` target in `kis.xcodeproj/project.pbxproj`**, or it is not compiled.
- `kisTest/main.cpp` initializes kisMem and opens the `Core` memory scope around the tests; closing it asserts that the tests freed everything.
- A failing `KIS_ASSERT` raises `SIGTRAP`, so under a debugger it stops there and outside one it crashes the test run.

Shaders: GLSL sources are compiled to SPIR-V by hand with `glslc`, and the `.spv` files are committed. Each shader folder (`data/triangle`, `data/vertexcolor`, `data/emissive`) has its own script:

```bash
cd data/triangle && ./compile.sh
```

Build the runtime data for a platform with the `kisBuild` tool (build the `kisBuild` scheme first). `--platform` takes Xcode's `PLATFORM_NAME`: `macosx`, `iphoneos` or `iphonesimulator`. Unchanged assets are skipped; `--force` rebuilds everything.

```bash
kisBuild --source data --output /tmp/kis-built/macosx/data --platform macosx
```

## Architecture

Each module is one library target that builds for macOS, iOS and the iOS Simulator (`SUPPORTED_PLATFORMS`), with headers in `src/public/<Module>/` and implementation in `src/private/`. Includes are written as `<kisCore/kisX.h>`, resolved through each target's `HEADER_SEARCH_PATHS`. A static library target bundles the libraries it links into its own archive, so a library that the app links through another one should be a build dependency only, not linked twice.

Layering, from the bottom up:

- **kisCore**: logging, asserts, memory, file IO, hashing, time, math, and fixed-capacity containers (`kisFixedArray`, `kisFixedHashMap`, `kisFixedStack`, `kisStaticArray`, `kisStringANSIStatic`, ...). Shared macros and helpers are in `kisCoreShared.h`.
- **kisGraphics**: the renderer. The public API (`kisGraphics.h`) is handle-based (`kisMeshHandle`, `kisTextureHandle`, `kisMeshInstanceHandle`). The Vulkan backend is in `src/private/kisVk/` and uses VulkanMemoryAllocator. The scene is a list of mesh instances, each with a material and a layer, drawn every frame until removed. A material's type (`kisMaterialType`: `Textured`, `VertexColor`, `Emissive`) picks one pipeline in `kisVk`, with its shaders in `data/<type>/` (`Textured` is in `data/triangle/`). `Emissive` draws its texture unlit, times a per-material intensity (lamps). An instance's material can be swapped at runtime through `kisGraphicsGetMeshInstance`. Layers (`kisRenderLayer`: `Scene`, `Overlay`, then `Screen`) are drawn in order, with depth cleared between them. `Screen` is the user interface: its instances are placed in pixels of the view (from the top left, Y down, Z as depth from 0 to 1), not seen through the camera. Gizmos and other editing aids are ordinary instances in the overlay layer (for example `kisGraphicsCreateAxisGizmoMesh` with a vertex color material).
  The camera is set with `kisGraphicsSetCamera` (view matrix, vertical field of view, depth range); the aspect ratio is the window's.
- **kisEngine**: what every game shares, and nothing game-specific. In C++:
  - `kisWorld` (`kisWorld.h`): entities, each a model drawn where its `kisTransform` puts it (`kisWorldAddModel`, `kisWorldGetTransform`, `kisWorldGetModel`), and the world's `kisCamera`. Entities of the same `.kmesh` path share its meshes, materials and textures (loaded with the first, freed with the last); each has its own mesh instances, so change an instance's material, never a shared one. `kisWorldUpdate(world, dt)` runs the game's update, then hands the camera and every transform to kisGraphics.
  - `kisTransform` (position, `kisQuat` rotation, scale) and `kisCamera` (position, target, Z up). World units are metres, Z up. `kisCameraRay` / `kisWorldViewRay` and `kisRayHitHorizontalPlane` turn a point of the view into a point of the ground (picking).
  - `kisInput` (`kisInput.h`), from `kisWorldGetInput`: the pointer's position in the view (0 to 1 from the top left), primary and secondary buttons (down, pressed or released this frame), the keys typed this frame and the keys held down, and this frame's camera gestures (`m_pan` in view heights, `m_zoom` as a factor, `m_rotate` in radians), and a one-finger drag (`m_drag`), which pans only if the game calls `kisInputDragPans`. The engine fills it from the app's events and clears the per-frame events after each update.
  - `kisCameraOrbit` (`kisCameraOrbit.h`, header-only, tested): a camera orbiting a point of the ground at a distance, yaw and pitch, moved by the gestures and by keys (W A S D or the arrows pan, Q and E turn, + and - zoom), within distance limits and ground bounds. A game updates it before reading the pointer, so picking sees the moved camera.
  - `kisToolbar` (`kisToolbar.h`, layout maths tested in `kisToolbarLayout.h`): a row of icon buttons (`.ktex` icons drawn with emissive materials, dimmed when disabled) on a bar at the bottom of the view, sized in points with `kisWorldGetContentScale` and shrunk to fit a narrow view, centred or at a side (`m_align`), or at the top (`m_bTop`) below the inset the app sets (`kisEngineSetTopInset`). A momentary one (`m_bMomentary`) has buttons that act when pressed instead of being selected. `kisToolbarUpdate` selects a pressed button and sets `kisInput::m_bPointerCaptured` while the pointer is over the bar; game code checks `kisInputPointerForGame`, and updates the toolbar before reading the pointer.
  - `kisGameInterface` (`kisGame.h`): how a game plugs in, as `m_init(world)`, `m_update(world, dt)` and `m_shutdown(world)`. The engine owns the world and the frame loop.
  - The `extern "C"` facade for the game apps (`engine.h`: `kisEngineInit/Render/Resize/Shutdown`, the input events `kisEnginePointerMove/PointerExit/PointerButton/Key/KeyState/ReleaseKeys`, the camera gestures `kisEnginePan/Zoom/Rotate`, the one-finger drag `kisEngineDragBegin/Move/End`, and `kisEngineSetContentScale`). Init initializes kisCore then kisGraphics and creates the world with the game passed in `kisEngineInitParams::m_game`. Each `kisEngineRender` updates the world with the time since the previous frame, then renders. Shutdown runs in reverse order. Swift imports it as `KisEngine`.
- **kisRail**: the railway game, and everything railway-specific. It depends on kisEngine, never the reverse. It has `kisSignal` (a UK four-aspect colour-light signal: create, destroy, set aspect), its lamp rules in `kisSignalAspect.h` (header-only, tested in `kisTest`), track, trains, and the game in `kisRail.cpp` (a demo loop with a two-track station, laid by `kisRailDemo.h`, a train running round it, signals round it (`kisRailDemoSignals`), and a `kisCameraOrbit` the player moves). Track is laid like a wooden toy set, without a grid: pieces join end to end in 8 directions. The track is chunky, like a toy's: its bed is half a unit wide. The pieces (`data/track/`, generated by `make_track.py` in Blender) are a straight one unit long (20 m), a 45° arc of radius one unit (left, plus its mirror image on the right), and switches (left and right): a straight and an arc from the same origin, with three ends. Stations are pieces too (`Station1` to `Station4`, `data/station/`, generated by `make_station.py`): 1 to 4 parallel tracks about 3 units long, each with its own two ends and a platform on its left, and no points: switches on the track around them lead to them. A station's tracks are (2 − √2/2) units apart, as far sideways as a switch's arc, a diagonal straight and an arc back take track (track can never step sideways by exactly one unit), so each starts and ends a little further in than the last. `data/track/track_geometry.py` holds the dimensions and sweep helpers both Blender scripts share. Every piece end is then at x and y of the form unit × (a + b·√2/2): `kisTrackPoint` stores the whole numbers a and b, so ends meet exactly and loops close exactly. The ground's grid of 20 m cells is only a background: a free piece starts at a cell centre. `kisTrack.h` (header-only, tested) holds the exact points, the piece dimensions (which must match the Blender scripts) and continues track from an end, ahead, left or right; `kisTrackPieceEnds` gives every end of a piece (up to 8). `kisStation.h` (header-only) holds the stations' shape, which must match `make_station.py`. `kisTrackNetwork.h` (header-only, tested) holds the placed pieces: a piece fits if its ends meeting other ends join them, and its footprint (points sampled along its lines, and across a station's platforms) keeps 8 m from other pieces except near its joins (less than the bed's width, so the two pieces going on from a switch fit). It also picks the piece, switch or station to lay where the pointer is: on from the nearest open end (a switch facing or trailing, a station by any end of any track; one closing a gap first), or free away from track. Each switch is set straight or diverging (`kisTrackNetwork::Slot::m_bDiverging`); `kisTrackLayout` keeps the network and an entity per piece in step, plus a two-headed yellow arrow (two `track/switch_arrow.kmesh`, tail to tail) on the route each switch is set to, open both ways (`kisTrackLayoutSetDiverging`). `kisTrackBuilder` builds with the pointer: in Lay mode it previews the piece floating where it would go; primary lays it, secondary removes the piece under the pointer, 'r' turns a free piece by 45°; in Switch and Station mode it lays a switch or a station instead; in Remove mode the piece under the pointer lifts and primary removes it. Trains: `kisTrain.h` (header-only, tested) moves a `kisTrackPosition` (piece, line, distance, direction) along lines and on through joined ends (`kisTrackNetworkJoinedEnd`): from a switch's origin the way it is set, from the branch it is set to back to its origin; it stops at open ends. The other branch is closed (`kisTrackSwitchAdmits`): a train on it is held 4 m short of the switch, still running, until the switch is set for it. A train is a diesel locomotive (12 m) and 1 to 4 carriages (10 m), each on two bogie positions advanced alike; a placed train starts stopped (the demo's starts running), speeds up to 12 m/s when started, stops at an open end, and a click there turns it round. Models are `data/train/` (generated by `make_train.py` in Blender; lengths must match `kisTrain.h`). `kisTrainFleet` keeps the trains and their entities: with the Select tool it starts or stops a clicked train, and sets a clicked switch the other way unless a train is on it, lifting the train or raising the switch's arrow (`kisTrackLayoutHighlightSwitch`) under the pointer; with the Train tool it previews a train at the pointer ('r' turns it round) and places it; the secondary button (or Remove) removes a train, and a train on removed track goes. It runs before the track builder and captures the clicks it uses; it picks a train on a plane halfway up the vehicles. Signals: `kisSignalling.h` (header-only, tested) puts a signal at a track position, governing the trains heading its way. Its block is the route ahead the way the switches are set (`kisTrackWalkAhead`), up to the next signal facing the same way, a switch closed to its trains or an open end; a train is in a block if a bogie or an end of it is (on a switch, on any of its lines). A signal shows red while a train is in its block, otherwise one step more than the next signal (yellow before an open end or a closed switch), up to green. A train stops 4 m short of a signal whose block another train is in (`kisTrainStopDistance`, passed to `kisTrainUpdate`), still running, and sets off when it clears; it is never held by itself. `kisSignalBox` keeps the signals' positions and their `kisSignal` models (standing 7.5 m to the left of the trains they govern, lamps towards them) and sets their aspects each frame; with the Signal tool it previews and places a signal beside the nearest track, facing along it the way that turns its lamps most towards the camera (`kisSignalPositionFacing`; 'r' turns it round, for that one signal); the secondary button (or Remove) removes one, and signals on removed track go. The fleet then the signal box run before the track builder. The game's toolbar (keys 1 to 7 too) picks the tool: Select (the one at the start, and Escape goes back to it), Track, Switch, Station, Train, Signal and Remove; while Switch, Station or Train is selected a second toolbar (`kisToolbar::m_row` 1, shown with `kisToolbarSetVisible`) above it picks a left or right switch, 1 to 4 tracks, or 1 to 4 carriages; buttons at the view's top corners turn the camera by 45° (`kisCameraOrbitTurn`), and one between them turns what is being placed, as 'r' does, keeping its preview where the pointer last was on the layout; the icons are `data/ui/*.tga`, drawn by `data/ui/make_icons.py` (plain Python). It exports the game through `kisRailGetGame()` (`rail.h`), which Swift imports as `KisRail`.
- **kisEditor** (macOS only): an `extern "C"` facade (`kisEditorInit/Render/Resize/Shutdown`). It builds the data, initializes kisCore and kisGraphics, and runs a kisEngine world with the rail game, like the game apps. Swift imports it as `KisEditor`.
- **Swift hosts** (`kis macOS/`, `kis iOS/`, `kis Editor macOS/`, shared code in `kis Shared/`): an `MTKViewDelegate` forwards draw and resize calls to the C API. The game apps' view controllers forward input: on macOS mouse moves, the left and right buttons, typed and held keys, scrolling (pan; with Command, zoom), trackpad pinch (zoom) and rotation; on iOS a tap (primary, not after the finger moved), a long press (secondary), a two-finger tap (the 'r' key), a one-finger drag (pans with the Select tool, moves the preview with the others), and two-finger drag, pinch and twist (pan, zoom, rotate). The editor forwards no input yet. Each host passes its screen's content scale (`kisEngineSetContentScale`, `kisEditorSetContentScale`). At init the game apps pass the Metal layer, the data path and `kisRailGetGame()`. The game apps never call `kisEngineShutdown`; the editor calls `kisEditorShutdown` when it quits.

Linking: kisEngine bundles kisCore and kisGraphics, and kisRail bundles kisEngine. The game apps link only `libkisRail.a`; kisEditor links `libkisRail.a` and `libkisBuilder.a`. A new game library follows kisRail: a static library target that links kisEngine, with its own `module.modulemap` and a `...GetGame()` function.

Game code finds a model's parts by submesh index, in the order of the objects in the Blender scene: `.kmesh` stores no submesh names. For example, `kisSignal.cpp` lists the signal's submeshes.

### Asset pipeline

`data/` holds **source** assets. The runtime only loads **built** data produced for its platform by **kisBuilder** (`kisBuilder/`, macOS-only static library, plus the `kisBuild` command-line tool in `src/tool/`):

- Processors, chosen by file extension, turn a source into an output with the same relative path: `.fbx`/`.obj` → `.kmesh` through assimp; `.tga` → `.ktex`; `.spv` is copied. Other files (`.blend`, `.vert`, ...) are not shipped.
- **Source textures are always TGA** (true color or grayscale, uncompressed or RLE), never an already-compressed format: compression is lossy and done per platform. The texture processor generates the full mip chain (2x2 box filter) and compresses it according to the platform profile: BC1 (opaque) or BC7 (with alpha) on macOS, ASTC 6x6 (opaque) or 4x4 (with alpha) on iOS and the Simulator, which have no BC support. The encoders (`external/astcenc-5.7.1`, `external/bc7enc_rdo-b943862`) are compiled into kisBuilder with `-O3` even in Debug, or ASTC takes ~50x longer.
- A mesh material's texture reference, whatever its extension, resolves to the `.tga` with the same name and is stored as the `.ktex` path; a missing `.tga` fails the mesh.
- Each output's build key hashes the source bytes, the processor's version and the platform profile; `kisBuilder.manifest` in the output folder records the keys, so unchanged assets are skipped and outputs of deleted sources are removed. Bump a processor's version when its output changes.
- `.kmesh` and `.ktex` are defined and validated in `kisCore/kisMeshFile.h` and `kisCore/kisTextureFile.h` (shared by the builder, the runtime and the tests). Bump `k_kisMeshFileVersion` / `k_kisTextureFileVersion` when a layout changes.
- kisBuilder is the only code that links assimp; runtime code never reads source formats. It is host-only (macOS) and uses POSIX for the file system, but the same kisCore containers as the engine, and allocates through kisMem: callers must have initialized it (`kisBuild` and the editor do).
- The game apps (`kis macOS`, `kis iOS`) depend on the `kisBuild` target and run `kisBuilder/scripts/kisBuildData.sh` as a "Build Data" Run Script phase: it builds `data/` for `PLATFORM_NAME` into the target's temp folder and copies the result into the bundle's `data/`. Xcode builds `kisBuild` for the Mac even when the app targets iOS; `kisBuild` and `kisBuilder` are built for the host architecture only (`ARCHS = $(NATIVE_ARCH_ACTUAL)`), because the vendored assimp is arm64-only.
- The editor bundles the source `data/` and runs kisBuilder at startup, building it into the user cache folder (`…/C/com.hi.kis.kis/kis/macosx/data`), then points kisCore at the built data.
- At runtime, `kisGraphicsLoadModel` loads a `.kmesh` and its diffuse `.ktex` textures into a `kisModel` (meshes, instances, textures); `kisGraphicsLoadTexture` loads one `.ktex` and fails cleanly if the GPU cannot sample its format.

`kisNet/` and `kisEngineiOS/` exist but contain no source yet.

## Conventions

- Everything is prefixed `kis`: types (`kisFixedArray`), free functions (`kisGraphicsCreateMesh`), constants (`k_kisCore...`), macros (`KIS_...`). Members are `m_`, statics `s_`, thread-locals `tl_`.
- Allocate memory through kisMem, not raw `new`/`malloc`: `KIS_ALLOC` / `KIS_FREE`, `KIS_NEW(tag, name)` / `KIS_DELETE`. These are backed by rpmalloc and, in debug, tracked per `kisMemTag`. Threads that allocate must call `kisMemThreadInit()`. Add new tags both to `kisMemTag` and to the tag-name table in `kisMem.cpp`.
- Use `KIS_ASSERT` / `KIS_CHECK` rather than `assert`. `KIS_CHECK` still evaluates its expression when `KIS_DEBUG` is off. `KIS_DEBUG` is currently hard-defined in `kisCoreShared.h`.
- Use the kisCore containers and strings (`kisArray`, `kisFixedHashMap`, `kisStringANSIStatic`, ...), not `std::vector`, `std::map`, `std::string` or other STL containers, including in kisBuilder and the tests. When a container lacks a feature, add it to the container (with a test) rather than reaching for the STL.
- Every function (and struct) is preceded by a pair of `//----...` separator lines. A comment describing it goes **between** the two separators, never after them:

  ```cpp
  //--------------------------------------------------------------------------
  // A valid .kmesh with one triangle: 3 vertices of 3 floats, 3 16-bit indices.
  //--------------------------------------------------------------------------
  static std::vector<uint8_t> makeTriangleMeshFile()
  ```

  Without a comment the two separators are adjacent.

## Third-party code

`external/` contains vendored dependencies (Eigen, glm, MoltenVK, VulkanMemoryAllocator, assimp, astcenc, bc7enc_rdo, nng, rpmalloc, zlib, ios-cmake). Their folder names carry the pinned version or commit. Don't edit them. They are added as source or prebuilt static libraries through the Xcode project. `build/` is ignored build output.
