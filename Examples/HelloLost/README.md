# HelloLost

![HelloLost](Screenshot.jpg)

The smallest game worth running: a scene, a few materials, one Behaviour that turns things, and a greeting written over
the scene.

## What to look at

- **`Assets/Scripts/Spinner.lua`**: a Behaviour is a script that returns a table. Its fields with a default value,
  `nDegreesPerSecond` and `vAxis`, are properties: the inspector shows them, and the scene gives each spinner its
  own values. The cube, the ring and the gear use the same script at three speeds and about two axes. `OnUpdate`
  gets the frame's time and turns `self.owner`, the actor the Behaviour sits on.
- **`Assets/Scripts/Hello.lua`**: text over the scene with the engine's UI library. A canvas scales with the window
  (`SCALE_WITH_SCREEN_SIZE`, laid out for 1280 x 720), and two labels sit on a translucent band.
- **`Assets/Scenes/Main.loscene`**: the scene the editor would make, with a sky, a sun, a reflection probe and a post
  process stack, plus the shapes and their pedestals. Materials are in `Assets/Materials`, on the engine's `Standard`
  shader.

## Try this

- Select the gear in the editor and change its speed in the inspector, then press Play.
- Add `Spinner.lua` to another actor: select the actor, then **Add Component...** in the inspector, and pick the
  script.

## Read more

- [Scripting](../../Docs/Scripting.md): Behaviours, their properties and callbacks, the update order.
- [Rendering](../../Docs/Rendering.md): materials, the post process stack, UI text.
- The UI library's [documentation](../../Resources/Engine/Libraries/UI/Docs).
