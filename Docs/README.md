# Lost manual

What a game made with Lost must know about the engine: its rules, and the pitfalls learned while building games on
it. Each page states the behaviour of the current version; [`CHANGELOG.md`](../CHANGELOG.md) says when it changed.

| Page | What it covers |
| --- | --- |
| [Coming from Overload](ComingFromOverload.md) | What stays the same, opening an Overload project, what a project meets, what Lost adds |
| [Projects](Projects.md) | The project file and its settings |
| [Asset formats](AssetFormats.md) | The rules every Lost file format follows: extensions, versions, how files are read and written, moving a project to the Lost formats |
| [Editor](Editor.md) | Undo and redo, what makes an edit, the unsaved mark, the question before changes are lost |
| [Command line](CommandLine.md) | Running a project with `OvGame`: options, captures, exit codes |
| [Scripting](Scripting.md) | The Lua sandbox, modules, Behaviours and their lifecycle, actors and references, update order, time |
| [Standard library](StandardLibrary.md) | `Class`, `Signal`, `Timers`, `Tween`, `Ease`, `Pool` and `StateMachine`, shipped in Lua with the engine |
| [Navigation](Navigation.md) | Navigation meshes built at run time from static colliders, paths, nearest points, walks along the mesh |
| [Physics](Physics.md) | Bodies, triggers, queries, Jolt specifics, static bodies, height fields, ragdolls |
| [Terrain](Terrain.md) | Height fields from a height map, terrains drawn in chunks with levels of detail, colour maps, height queries, vegetation scattered in instanced layers |
| [Rendering](Rendering.md) | Materials and per-renderer values, the post process stack and fog, culling, UI text and fonts, lit UI in the world |
| [Particles](Particles.md) | Particle systems: their settings, bursts from a script, time, billboards and models, the cost |
| [Shaders](Shaders.md) | The shader API and its version, public includes, `Standard`'s extension points, the fog option, custom shaders |
| [Animation](Animation.md) | Bones, layers and masks, clips on other rigs, extra bones, attachments, animation graphs, look at, spring bones, when the pose is worked out |
| [Building](Building.md) | Building a game: what a build holds, its packages and prepared models, building from the command line |
| [Packages](Packages.md) | The `.lopak` format, what a reader checks, how a game reads its packages, and `LostPack` |
| [Saving](Saving.md) | The save folder, `Storage` and `Json` |
| [Input](Input.md) | Keys, mouse, the editor's focus rules |
| [Audio](Audio.md) | Sounds and their formats, sources, sounds played once, buses and volumes, the listener and how sounds fade in the world, many sounds, playing without an audio device |
| [Localization](Localization.md) | Translation tables, plural forms, fonts by language, texts that follow the player's language |
| [Coordinates](Coordinates.md) | Axes, angles and rotation order |
| [Testing](Testing.md) | The engine's tests (`OvTests`) and the in-game checks, how to run them and add one |

To learn Lost step by step, start with the [tutorials](Tutorials/README.md). Five small projects in
[`Examples/`](../Examples) show the engine at work, each with a README to read it by.

The Lua API reference is in [`Resources/Engine/Lua/`](../Resources/Engine/Lua), one definition file per type, to point a
Lua language server at; the [site](https://lost-things-studio.github.io/Lost/) shows it as pages. The UI library
documents itself in [`Resources/Engine/Libraries/UI/Docs/`](../Resources/Engine/Libraries/UI/Docs).
