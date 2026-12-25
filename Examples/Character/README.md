# Character

![Character](Screenshot.jpg)

The engine's Mannequin walks, runs, jumps and punches, on a character controller that climbs steps and ramps and
pushes crates, followed by a third person camera.

## Controls

| Input | Action |
| --- | --- |
| WASD, arrows or the left stick | Walk |
| Left Shift or the left stick's button | Run |
| Space or pad A | Jump |
| Left click or pad X | Punch |
| Right mouse drag or the right stick | Turn the camera |
| Mouse wheel | Come closer or go further |

## What to look at

- **`Assets/Settings/InputActions.json`**: the actions the game reads, each with its default inputs; the project file
  names it (`input_actions`). Scripts read `MoveForward` or `Jump`, never a key, so a player can rebind them.
- **`Assets/Scripts/Hero.lua`**: the movement is relative to where the camera looks. `SetLinearVelocity` gives the
  character controller its horizontal speed and, for a jump, its rise. The body turns towards where it goes, and the
  animator gets the speed and the triggers.
- **`Assets/Animations/Mannequin.loanim`**: an animation graph. A locomotion state blends the idle, the walk and the
  run along `Speed`; a jump state is taken on its trigger; an arms layer, masked above `spine_02`, punches over
  whatever the legs do.
- **`Assets/Scripts/OrbitCamera.lua`**: a camera that runs in `OnLateUpdate`, after the character has moved, so it
  never lags a frame behind.
- **`Assets/Scenes/Main.loscene`**: the hero is two actors, the capsule (`CharacterController`) and its child, the
  body, which carries the model, a `SkinnedMeshRenderer` and an `Animator`. Behaviours reference the actors they need
  through `Actor()` properties.

## Read more

- [Animation](../../Docs/Animation.md): animation graphs, layers and masks.
- [Physics](../../Docs/Physics.md): the character controller.
- [Input](../../Docs/Input.md): actions and bindings.
