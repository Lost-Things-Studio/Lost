---
title: A free, open-source 3D game engine
hide:
  - navigation
  - toc
---

# Lost { .lost-title }

<div class="lost-hero" markdown>

![Lost](../Images/lost-logo.svg#only-dark){ width="360" }
![Lost](../Images/lost-logo-dark-text.svg#only-light){ width="360" }

**A free, open-source 3D game engine in C++20, with Lua scripting and an editor.**
Windows and Linux. MIT licence. A community fork of Overload.

[Get started](../Tutorials/GettingStarted.md){ .md-button .md-button--primary }
[Download](https://github.com/Lost-Things-Studio/Lost/releases){ .md-button }
[Source code](https://github.com/Lost-Things-Studio/Lost){ .md-button }

</div>

![The Lost editor with the Character example open](../Images/Editor.jpg)

## What is in it

<div class="grid cards" markdown>

- **Scripting**

    Sandboxed Lua 5.4 with a documented, versioned API, modules, and a standard library: classes, signals, timers,
    tweens, pools, state machines, save files.

    [Scripting](../Scripting.md) · [Lua API](../../Resources/Engine/Lua)

- **Editor**

    Scenes, prefabs, a material editor, an animation graph editor, undo and redo, a profiler, and a game built in
    one click.

    [Editor](../Editor.md) · [Building](../Building.md)

- **Rendering**

    Physically-based materials, shadows, post-processing and fog, custom shaders on a public shader API, levels of
    detail, render targets.

    [Rendering](../Rendering.md) · [Shaders](../Shaders.md)

- **Physics**

    Jolt Physics: collision layers, queries, a character controller, ragdolls, height fields, mesh colliders.

    [Physics](../Physics.md)

- **Animation**

    Skeletons, layers and masks, retargeting, a state graph with blends, look-at, spring bones, two-bone IK.

    [Animation](../Animation.md)

- **World**

    Terrains in chunks with levels of detail, instanced vegetation, GPU particles, navigation meshes.

    [Terrain](../Terrain.md) · [Particles](../Particles.md) · [Navigation](../Navigation.md)

- **Game UI**

    A UI library on canvases: Unicode text, text input, clipping, panels in the 3D world, localization tables.

    [Localization](../Localization.md) · [Menus and UI](../Tutorials/MenusAndUI.md)

- **Input, audio and saving**

    Actions players rebind and gamepads; spatial audio with buses and effects; versioned save files.

    [Input](../Input.md) · [Audio](../Audio.md) · [Saving](../Saving.md)

</div>

## Examples

Five small projects, made of the engine's own models and fonts, each with a README to read it by.

<div class="grid cards" markdown>

- [![HelloLost](../../Examples/HelloLost/Screenshot.jpg)](../../Examples/HelloLost/README.md)
  **[HelloLost](../../Examples/HelloLost/README.md)**: a scene, a Behaviour, a text over the scene

- [![Physics](../../Examples/Physics/Screenshot.jpg)](../../Examples/Physics/README.md)
  **[Physics](../../Examples/Physics/README.md)**: bodies, balls thrown at the mouse, rays

- [![Character](../../Examples/Character/Screenshot.jpg)](../../Examples/Character/README.md)
  **[Character](../../Examples/Character/README.md)**: a character controller and an animation graph

- [![Outdoors](../../Examples/Outdoors/Screenshot.jpg)](../../Examples/Outdoors/README.md)
  **[Outdoors](../../Examples/Outdoors/README.md)**: a terrain, vegetation, a campfire, fog

- [![Menu](../../Examples/Menu/Screenshot.jpg)](../../Examples/Menu/README.md)
  **[Menu](../../Examples/Menu/README.md)**: the UI library, two languages, rebinding, settings saved

</div>

## Coming from Overload

Lost started as a fork of [Overload](https://github.com/Overload-Technologies/Overload) 1.9 and keeps its history, its
editor, its runtime and its project format. An Overload project opens in Lost as it is, and its scripts keep working.
[Coming from Overload](../ComingFromOverload.md) lists what stays the same, what a project meets when it moves, and
what Lost adds; the [roadmap](../../ROADMAP.md) says what comes next.

## Join in

Questions and projects go to the [Discussions](https://github.com/Lost-Things-Studio/Lost/discussions), bugs and
proposals to the [issues](https://github.com/Lost-Things-Studio/Lost/issues). Pull requests are welcome: see
[Contributing](../../CONTRIBUTING.md). Lost is released under the MIT licence, as Overload is, and credits Overload's
creators and contributors, without whom it would not exist.
