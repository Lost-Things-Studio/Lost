# Projects

A project is a folder holding an `Assets` folder and a project file, `<name>.loproject`: plain `key=value` lines that
the editor and the built game read. An Overload project's `<name>.ovproject` is read the same way (see
[Asset formats](AssetFormats.md)).

- **Its version** is the key `format_version`, 1 today. A project without it is version 0, and the editor adds it.
- **A project of a newer version** than the engine reads is refused: the editor says so and does not open it, and the
  game ends with exit code 1 (see [Command line](CommandLine.md)).
- **The editor writes the keys sorted by name**, so that a project saved twice is the same file.

## Keys the editor writes

| Key | Default | What it sets |
| --- | --- | --- |
| `format_version` | 1 | The project file's version (see [Asset formats](AssetFormats.md)). Reset keeps the latest |
| `executable_name` | `Game` | The built game's name and window title. It names the save folder when `project_id` is empty |
| `project_id` | empty | The name of the save folder (see [Saving](Saving.md)): set it once, and renaming the game keeps its saves |
| `start_scene` | empty | The scene a built game opens, relative to `Assets` (`--scene` replaces it, see [Command line](CommandLine.md)) |
| `x_resolution`, `y_resolution` | 1280, 720 | The window's size |
| `fullscreen` | `false` | A full-screen window |
| `resizable` | `false` | Whether the player may resize the window |
| `vsync` | `true` | Vertical synchronisation |
| `multisampling`, `samples` | `false`, 4 | Multisample anti-aliasing: the scene is drawn with that many samples per pixel (no more than the graphics driver allows), in the game and in the editor's views (see [Rendering](Rendering.md)) |
| `gravity` | -9.81 | The physics' gravity along Y |
| `window_icon` | empty | The window's icon, relative to `Assets` (the engine's icon when empty) |
| `input_actions` | empty | The project's input actions, a JSON file relative to `Assets` (see [Input](Input.md)); none when empty |
| `translations` | empty | The project's translations, a folder of `<language>.json` tables relative to `Assets` (see [Localization](Localization.md)); none when empty |
| `default_language` | `en` | The language a text missing from the current one is taken from, and the first one when neither the player nor the system chose |
| `audio_buses` | `Music,Effects,Interface,Ambience` | The project's audio buses, comma-separated, 8 at most, each with a volume of its own beside the Master's (see [Audio](Audio.md)); none when empty. A name given twice, and `Master`, are left out with a warning |
| `build_type` | the platform's | The build's configuration: 0 Debug, 1 Release, 2 Publish, the most optimized one the editor has by default (see [Building](Building.md)) |
| `build_packages` | `true` | A build's assets in packages, its models prepared; `false` copies them as folders (see [Building](Building.md#without-packages)) |

## Optional keys

The editor never adds these: a missing one keeps its default, and a number out of range is logged and brought within
it.

| Key | Default | What it sets |
| --- | --- | --- |
| `physics_layer_names` | `Default` for 0, `Ragdoll` for 15 | The collision layers' names, comma-separated, from layer 0 (see [Physics](Physics.md)) |
| `physics_ignored_layer_pairs` | empty | The pairs of layers that go through each other, comma-separated, as `a:b` |
| `physics_ragdoll_layer` | 15 | The layer of the ragdolls' bodies, by name or index |
| `physics_ragdoll_ignores_dynamic_bodies` | `false` | Ragdolls go through dynamic bodies |
| `physics_sweep_threshold` | 0.75 | How far a `CONTINUOUS` body goes in a step before it is swept, as a share of its inner radius (0 to 1); see [Physics](Physics.md#fast-bodies) |
| `physics_sweep_penetration` | 0.25 | How deep a body that is swept is let in what stops it, as a share of its inner radius (0 to 1) |
| `storage_max_file_mib` | 4 | The largest saved file, in MiB (1 to 1024) |
| `storage_max_total_mib` | 64 | The most the save folder holds, in MiB (`storage_max_file_mib` to 16384) |
| `storage_max_entries` | 1024 | The most files and folders the save folder holds (1 to 1000000) |
| `json_max_mib` | 4 | The longest text `Json` encodes or decodes, in MiB (1 to 1024) |
| `json_max_depth` | 64 | The deepest nesting `Json` accepts (1 to 256) |
| `max_frame_delta` | 0.1 | The longest step a frame hands the game, in seconds (0.001 to 1); see [Scripting](Scripting.md) |

## Editing

- When the editor opens a project whose file lacks a key, for instance one added by a newer version of the engine, it
  adds the key with its default and keeps every other value. The file is written back, its lines possibly in another
  order, without its comments and the lines it cannot read (a line needs one `=`). It leaves the optional keys out.
- The editor's Project Settings panel edits these values; its Reset button sets them all back to their defaults but
  those that name the project's own content (`project_id`, `input_actions`, `translations`, `default_language` and
  `audio_buses`), and keeps the file's other keys, which other parts of the engine read (the optional keys among them).
  Reset, like any change in the panel, takes effect with Apply.
