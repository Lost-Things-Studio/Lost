# Examples

Five small projects, each made of the engine's own models and fonts and of files written for it: open one, press
Play, then read its scripts. Every example runs headless in the CI, with no error allowed.

| | Example | What it shows |
| --- | --- | --- |
| <img src="HelloLost/Screenshot.jpg" width="240"> | [HelloLost](HelloLost) | A scene, materials, one Behaviour used three times with its own values, text over the scene |
| <img src="Physics/Screenshot.jpg" width="240"> | [Physics](Physics) | Static and dynamic bodies, bodies made from Lua, a ray from the mouse, impulses, reloading the scene |
| <img src="Character/Screenshot.jpg" width="240"> | [Character](Character) | The Mannequin on a character controller, an animation graph, input actions, a third person camera |
| <img src="Outdoors/Screenshot.jpg" width="240"> | [Outdoors](Outdoors) | A terrain from a height map, vegetation, a forest planted from Lua, particles, a flickering light, fog |
| <img src="Menu/Screenshot.jpg" width="240"> | [Menu](Menu) | A main menu with the UI library: languages, controls the player rebinds, a saved setting, a second scene |

## Opening an example

- **In the editor**: in the Project Hub, open the example's `.loproject` (for instance
  `Examples/HelloLost/HelloLost.loproject`), then press Play.
- **From the command line**, from the root of a Lost checkout (see [Command line](../Docs/CommandLine.md)):

  ```sh
  OvGame --project Examples/HelloLost --engine Resources/Engine
  ```

  In a release of Lost, `OvGame` is next to the editor and the examples are in their own archive.

An example saves what a player would (the language, the controls, its settings) in its own save folder, named after
its `project_id` (see [Saving](../Docs/Saving.md)), apart from any other game's.

## Reading an example

Each one has a README that says what to look at first. The Lua API is described by the definition files of
[`Resources/Engine/Lua`](../Resources/Engine/Lua): point a Lua language server at them, and each script gets
completion and documentation. The [manual](../Docs/README.md) explains the rules behind each feature.
