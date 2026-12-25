# Coming from Overload

Lost is a community fork of [Overload](https://github.com/Overload-Technologies/Overload) 1.9, and it holds every
change made to Overload since. It keeps Overload's history, its authors' credit and its MIT licence. This page is for
those who know Overload: what stays the same, what a project and its scripts meet when they move, and what Lost adds.

## What stays the same

- **The code**: the same modules under the same names (`OvCore`, `OvRendering`, `OvEditor`…), the same layout of
  `Sources/`, the same [coding conventions](../CONTRIBUTING.md#coding-conventions), and Premake to generate the
  projects.
- **The editor**: the Project Hub, the panels, the play mode, the material editor, prefabs and the profiler.
- **Projects**: a folder with its `Assets` and its project file; scenes, prefabs, materials and shaders, in the same
  XML and GLSL formats.
- **Scripts**: Behaviours are Lua tables with the same callbacks (`OnAwake`, `OnStart`, `OnEnable`, `OnDisable`,
  `OnDestroy`, `OnUpdate`, `OnFixedUpdate`, `OnLateUpdate`, `OnCollision*` and `OnTrigger*`), and the same global
  tables (`Scenes`, `Inputs`, `Physics`, `Resources`, `Debug`…).

## Opening an Overload project

An Overload 1.9 project opens as it is: the engine reads Overload's file names as well as its own.

| Overload | Lost |
| --- | --- |
| `.ovproject` | `.loproject` |
| `.ovscene` | `.loscene` |
| `.ovprefab` | `.loprefab` |
| `.ovmat` | `.lomat` |
| `.ovfx`, `.ovfxh` | `.lofx`, `.lofxh` |
| `:Shaders/Standard.ovfx` | `:Shaders/Standard.lofx` |

- The engine's resources have Lost's names, and a reference by Overload's name still finds them.
- What the editor creates takes the Lost names; a file it opens keeps its own.
- **File > Convert Project to Lost Formats** renames a whole project and rewrites its references, Lua strings
  included, with a report of every change. Commit the project before running it: it changes the files on disk. See
  [Asset formats](AssetFormats.md#moving-a-project-to-the-lost-formats).
- Each format now has a version, and a file from Overload is version 0: it is read, and saved at the latest version.

## What a project meets

### Physics: Jolt instead of Bullet

- The physics runs on [Jolt Physics](https://github.com/jrouwe/JoltPhysics) 5.6, at a fixed 1/60 s step, and the same
  components (`PhysicalBox`, `PhysicalSphere`, `PhysicalCapsule`) keep their settings.
- Bodies settle, slide and bounce as Jolt computes them, so a scene tuned on Bullet may want its masses, frictions and
  bounciness looked at again.
- `OnFixedUpdate` is given the time the steps of the frame simulated, a whole number of steps.
- See [Physics](Physics.md) for the rules, and for what is new: layers, queries, characters, ragdolls, height fields
  and meshes.

### Scripts

- **More of Lua**: `string`, `table`, `coroutine` and `utf8` join `base` and `math`. There is still no `io`, `os` or
  `package`: files go through `Storage`, in the game's save folder, and modules through `require`. See
  [Scripting](Scripting.md#the-lua-sandbox-and-modules).
- **Actors are checked handles**: using a destroyed actor raises an error instead of reaching freed memory, and
  `actor:IsAlive()` tests it. `FindChild` and `GetParent` return `nil` when there is none; `GetChildren` and
  `FindActorsBy*` return plain tables.
- **Behaviours run in the order of their file**, for every callback.
- **The Lua state survives a scene change**: modules keep what they hold across `Scenes.Load`.
- **Gone**: the constructors no script could use (`Scene.new`, `PhysicsHit.new`, `RaycastHit.new`, `AssetRef.new`).
- **The API has a version**: `Application.GetApiVersion()` returns it, and the
  [rules](Scripting.md#api-version-and-deprecation) say what a version may change.

### Rendering, audio and the editor

- **Multisampling**: the project's `multisampling` now works, in the game and in the editor's views.
- **Shaders**: custom text shaders divide their texture coordinates by the atlas size, as `Text.lofx` does. A shader
  can test the version of the [shader API](Shaders.md#version) it was made for.
- **Audio**: up to 64 sounds are heard at once instead of 16, and a sound past its source's maximum distance fades no
  more.
- **The game in the editor** reads the keyboard and the mouse only while the Game View has the focus. F5 starts and
  stops it, and Escape belongs to the game.
- **Undo and redo** now exist in the editor: see [Editor](Editor.md).

The [changelog](../CHANGELOG.md) lists every change, with its reason.

## What Lost adds

Overload's features are all there. On top of them, Lost has:

- **Game UI**: a canvas with text in every script a font has, images, drawing, text input, clipping, lit UI in the
  world, and a UI library.
- **Input**: actions that players can rebind, and gamepads.
- **The world**: terrains, instanced vegetation, GPU particles, navigation meshes and paths.
- **Animation**: layer masks, retargeting, animation graphs with their editor, look at, spring bones, two-bone IK, and
  ragdolls driven towards the animation.
- **Audio**: buses, effects, streamed sounds, the Doppler effect, and sounds played once.
- **A game's data**: localization tables, JSON, sandboxed files, and versioned save files.
- **Building**: packages, prepared models, and a command line to run a game without a window.
- **Tests**: `OvTests` and the in-game checks, run by the CI on Windows and Linux for every change.

The [roadmap](../ROADMAP.md) says what comes next.

## Contributing

Overload no longer takes outside contributions; Lost does, under the same licence and conventions. See
[CONTRIBUTING.md](../CONTRIBUTING.md).
