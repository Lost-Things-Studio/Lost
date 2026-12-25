# Physics

![Physics](Screenshot.jpg)

A pyramid of crates and two towers on a floor, a ball thrown at them as the scene starts, and the mouse to throw more.

## Controls

| Input | Action |
| --- | --- |
| Left click | Throw a ball where the mouse points |
| Right click | Lift the crate under the mouse |
| R | Set the scene up again |

## What to look at

- **`Assets/Scenes/Main.loscene`**: every crate is a cube model with a `PhysicalBox` of mass 20; the floor and the
  wall are static boxes. A box's size is its half extent, scaled by its actor, so a unit cube has a size of 0.5.
- **`Assets/Scripts/Launcher.lua`**: a ball is an ordinary actor made from Lua: a sphere model, a material and a
  `PhysicalSphere`, set moving by its velocity. The oldest ball goes when there are too many.
- **`Assets/Scripts/ScreenRay.lua`**: the ray through a point of the screen, taken back through the camera's
  projection and view matrices. A module returns its table, and `require("Scripts/ScreenRay")` shares it.
- **`Assets/Scripts/Lifter.lua`**: `Physics.CastRay` returns the hits nearest first; an impulse on the first dynamic
  body sends it up, whatever its mass.
- **`Assets/Scripts/Hud.lua`**: the controls at the bottom of the screen, a UI that lets the clicks through
  (`SetConsumesInput(false)`), and `Scenes.Load` to start again.

## Read more

- [Physics](../../Docs/Physics.md): bodies, layers, queries, how Jolt is used.
- [Input](../../Docs/Input.md): the mouse and the keys, and what the UI consumes.
- [Coordinates](../../Docs/Coordinates.md): axes and rotations.
