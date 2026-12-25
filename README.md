<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Docs/Images/lost-logo.svg">
    <img alt="Lost" src="Docs/Images/lost-logo-dark-text.svg" width="360">
  </picture>
</p>

<p align="center">
  <b>A free, open-source 3D game engine in C++20, with Lua scripting and an editor.</b><br>
  Windows and Linux. MIT licence. A community fork of Overload.
</p>

<p align="center">
  <a href="https://github.com/Lost-Things-Studio/Lost/actions/workflows/linux.yml"><img alt="Linux build" src="https://github.com/Lost-Things-Studio/Lost/actions/workflows/linux.yml/badge.svg"></a>
  <a href="https://github.com/Lost-Things-Studio/Lost/actions/workflows/windows.yml"><img alt="Windows build" src="https://github.com/Lost-Things-Studio/Lost/actions/workflows/windows.yml/badge.svg"></a>
  <a href="https://github.com/Lost-Things-Studio/Lost/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/Lost-Things-Studio/Lost?include_prereleases&sort=semver"></a>
  <a href="LICENSE"><img alt="MIT licence" src="https://img.shields.io/badge/licence-MIT-blue"></a>
</p>

![The Lost editor with the Character example open](Docs/Images/Editor.jpg)

Lost is a general-purpose engine: nothing in it is tied to a particular game, and features are added because more
than one kind of game needs them. It started as a fork of [Overload](https://github.com/Overload-Technologies/Overload)
1.9 and keeps its editor, runtime and project format, with its physics moved to
[Jolt](https://github.com/jrouwe/JoltPhysics) and a growing set of systems on top.

## Features

| | |
| --- | --- |
| **Scripting** | Sandboxed Lua with a documented, versioned API, `require`, and a standard library: classes, signals, timers, tweens, pools, state machines, save files ([Scripting](Docs/Scripting.md), [Standard library](Docs/StandardLibrary.md)) |
| **Editor** | Scenes, prefabs, a material editor, an animation graph editor, undo and redo, a profiler, building a game ([Editor](Docs/Editor.md), [Building](Docs/Building.md)) |
| **Rendering** | Physically-based materials, shadows, post-processing and fog, custom shaders on a public shader API, levels of detail, render targets ([Rendering](Docs/Rendering.md), [Shaders](Docs/Shaders.md)) |
| **Physics** | Jolt Physics: collision layers, queries, a character controller, ragdolls, height fields, mesh colliders ([Physics](Docs/Physics.md)) |
| **Animation** | Skeletons, layers and masks, retargeting, a state graph, look-at, spring bones, two-bone IK ([Animation](Docs/Animation.md)) |
| **World** | Terrains in chunks with levels of detail, instanced vegetation, GPU particles, navigation meshes ([Terrain](Docs/Terrain.md), [Particles](Docs/Particles.md), [Navigation](Docs/Navigation.md)) |
| **Game UI** | A UI library on canvases: text in every script a font has, text input, clipping, lit text in the world, localization tables ([UI library](Resources/Engine/Libraries/UI/Docs), [Localization](Docs/Localization.md)) |
| **Input and audio** | Actions that players rebind, gamepads; spatial audio with buses, effects and streaming ([Input](Docs/Input.md), [Audio](Docs/Audio.md)) |
| **Saving** | Sandboxed file storage, JSON, versioned save files with migrations ([Saving](Docs/Saving.md)) |
| **Shipping** | Games built into packages, a command line to run a game headless for tests and benchmarks ([Packages](Docs/Packages.md), [Command line](Docs/CommandLine.md)) |

## Examples

Five small projects in [`Examples/`](Examples), each made of the engine's own models and fonts, each with a README.

| [HelloLost](Examples/HelloLost) | [Physics](Examples/Physics) | [Character](Examples/Character) |
| --- | --- | --- |
| [![HelloLost](Examples/HelloLost/Screenshot.jpg)](Examples/HelloLost) | [![Physics](Examples/Physics/Screenshot.jpg)](Examples/Physics) | [![Character](Examples/Character/Screenshot.jpg)](Examples/Character) |
| **[Outdoors](Examples/Outdoors)** | **[Menu](Examples/Menu)** | |
| [![Outdoors](Examples/Outdoors/Screenshot.jpg)](Examples/Outdoors) | [![Menu](Examples/Menu/Screenshot.jpg)](Examples/Menu) | |

## Getting started

1. Get the editor: download it from the [releases](https://github.com/Lost-Things-Studio/Lost/releases), or build it
   (below).
2. Run `OvEditor`. In the Project Hub, open an example's `.loproject`, or create a project.
3. Press Play, then open the example's scripts beside its README.

The [tutorials](Docs/Tutorials/README.md) go step by step from a first scene to a shipped game, and the
[manual](Docs/README.md) explains each feature, its rules and its pitfalls. The
[documentation site](https://lost-things-studio.github.io/Lost/) gathers them with a reference of the Lua API, whose
definition files are in [`Resources/Engine/Lua`](Resources/Engine/Lua): point a Lua language server at them for
completion and documentation in your editor.

## Coming from Overload

An Overload 1.9 project opens in Lost as it is, and its scripts keep working: Lost reads Overload's file names and
formats, and the editor can convert a project to Lost's names. Lost holds every change made to Overload, with its
history and its authors' credit. [Coming from Overload](Docs/ComingFromOverload.md) lists what stays the same, what a
project meets when it moves, and what Lost adds; the [roadmap](ROADMAP.md) says what comes next.

## Building

### Windows (MSVC)

```powershell
git clone https://github.com/Lost-Things-Studio/Lost
cd Lost
.\gen_proj.bat vs2022
.\Lost.sln
```

### Linux (Clang)

```bash
git clone https://github.com/Lost-Things-Studio/Lost
cd Lost
./gen_proj.sh gmake
make config=release_x64 -j$(nproc)
```

The editor needs `zenity` on Linux. The binaries are written to `Bin/<configuration>`.

### Tests

The build also makes `OvTests`, the engine's tests. `Tests/run_game_checks.sh` runs the in-game checks and
`Tests/run_examples.sh` the examples, with a built `OvGame`. The CI runs all three on every pull request; see
[`Docs/Testing.md`](Docs/Testing.md).

## Versions

`VERSION.txt` holds Lost's own version, following semantic versioning, and scripts can read it with
`Application.GetEngineVersion()`. The Overload version Lost is based on is kept as `OVERLOAD_VERSION`.
[`CHANGELOG.md`](CHANGELOG.md) lists the changes from one version to the next.

## Architecture

The engine is split into libraries and two applications:

- `OvDebug`: logging and assertions
- `OvTools`: serialization, file system, platform, events, clock
- `OvMaths`: vectors, matrices, quaternions, transforms
- `OvAudio`: audio engine, on SoLoud
- `OvPhysics`: physics engine, on Jolt Physics
- `OvRendering`: rendering engine, on BareGL
- `OvWindowing`: windows and inputs, on GLFW
- `OvUI`: widget-based UI, on Dear ImGui
- `OvCore`: scenes, components, scripting and resources
- `OvGame`: the data-driven executable that runs a game
- `OvEditor`: the editor
- `OvTests`: the engine's tests
- `LostPack`: the command line tool for packages

## Contributing

Questions, bug reports and pull requests are welcome. One branch and one pull request per change, against `main`. A
change should be generic (it would serve a game of another genre as well), configurable rather than hard-coded,
documented in `Docs/` and the changelog, and keep existing projects working. See [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Dependencies

Lost builds its dependencies from source, in `Dependencies/`, each with its licence:

| Library | Used for | Licence |
| --- | --- | --- |
| [Assimp](https://github.com/assimp/assimp) | Importing models | BSD 3-Clause |
| BareGL | The OpenGL layer of the renderer | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | The editor's interface | MIT |
| [doctest](https://github.com/doctest/doctest) | The engine's tests | MIT |
| [FreeType](https://freetype.org) | Fonts | FreeType License |
| [GLFW](https://www.glfw.org) | Windows, inputs and gamepads | zlib |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | Physics | MIT |
| [Lua](https://www.lua.org) | Scripting | MIT |
| [Premake](https://github.com/premake/premake-core) | Generating the projects | BSD 3-Clause |
| [Recast & Detour](https://github.com/recastnavigation/recastnavigation) | Navigation meshes and paths | zlib |
| [sol2](https://github.com/ThePhD/sol2) | The Lua bindings | MIT |
| [SoLoud](https://github.com/jarikomppa/soloud) | Audio | zlib |
| [stb_image](https://github.com/nothings/stb) | Decoding images | Public domain or MIT |
| [TinyXML-2](https://github.com/leethomason/tinyxml2) | Scene, prefab and material files | zlib |
| [zlib](https://zlib.net) | Packages, and the models Assimp decompresses | zlib |
| [Tracy](https://github.com/wolfpld/tracy) | The profiler | BSD 3-Clause |

Where Lost changes a dependency's code, a `Lost:` comment marks the change.

## License

Lost is released under the MIT license, as Overload is. See [`LICENSE`](LICENSE).

Overload was created by [Benjamin Viranin](https://github.com/BenjaminViranin),
[Max Brun](https://github.com/maxbrundev) and [Adrien Givry](https://github.com/adriengivry). Lost would not exist
without their work and that of Overload's contributors.
