# Outdoors

![Outdoors](Screenshot.jpg)

A clearing in a hilly forest at the end of the day: a campfire with flames, smoke and a flickering light, grass,
flowers and stones over a terrain, and fog in the distance. The camera circles the fire.

## Controls

| Input | Action |
| --- | --- |
| Right mouse drag | Turn the camera yourself |
| Mouse wheel | Come closer or go further |

## What to look at

- **`Assets/Textures/Height.png`**: a 16-bit height map, 129 pixels a side, a pixel per metre. The terrain's actor has
  a `PhysicalHeightField`, which reads it and collides, and a `Terrain`, which draws it in chunks with levels of detail,
  coloured by `Assets/Textures/Color.png`.
- **The `Vegetation` component** on the same actor: three instanced layers (grass, flowers and stones) scattered
  by density, slope and seed. The grass and the flowers follow `Assets/Textures/GrassDensity.png`, black on the bare
  earth around the fire.
- **`Assets/Scripts/Forest.lua`**: pines planted from Lua as the scene starts, where `GetHeightAt` says the ground is
  and `GetNormalAt` says it is flat enough, away from the clearing. The same seed plants the same forest.
- **The campfire**: two particle systems, the flames on an additive material and the smoke on a blended one, and a
  point light that `Assets/Scripts/Flicker.lua` makes waver.
- **The post process stack**: distance fog, tonemapping and bloom.

## Read more

- [Terrain](../../Docs/Terrain.md): height maps, terrains, vegetation.
- [Particles](../../Docs/Particles.md): particle systems and their materials.
- [Rendering](../../Docs/Rendering.md): the post process stack and the fog.
