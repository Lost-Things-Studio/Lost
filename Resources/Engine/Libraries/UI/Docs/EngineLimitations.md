# UI library: engine limitations

Features of the UI library that are missing or incomplete because the engine lacks the primitive,
not just its Lua binding. Features that only need a binding are listed in
[LuaExposureGaps.md](LuaExposureGaps.md).

## 1. Drawing shapes (solved)

- **Done:** a `Drawing` component draws rectangles, gradients, outlines, lines, polylines with their joints, circles
  and rounded rectangles on an element, in the panel's own space (the engine's Docs/Rendering.md, "UI drawing").
  `Panel:GetDrawing()` gives a panel's, added at the first call: a `Paint(width, height)` clears it and draws, as with
  `surface.Draw*` in Garry's Mod. Borders, rounded corners and gradients no longer need textures.
- **Done in the library:** `DPolyline` draws its line with its drawing, the joints filled and a translucent colour the
  same all along. With a texture, which a drawing does not draw, it keeps its segment panels.
- **Left as it is:** the shapes stay until cleared, and `Paint` still runs when the visual state changes rather than
  at every frame. Text at a position is a `DLabel` placed there.

## 2. A zero size axis means "intrinsic size" (solved)

- **Done:** `Transform:SetUISizeFromContent(false)` makes a zero size axis mean zero. Every panel sets it, so an
  empty panel is no longer sent 0.001 to keep it from growing to its image or its text.

## 3. Sibling index (solved)

- **Done:** `Actor:SetSiblingIndex(index)` and `GetSiblingIndex()`. `SetZPos` moves each child to its place without
  re-attaching it: no Attach or Detach event, and the actors that are not panels stay where they were.

## 4. World space canvases and the lit scene

- **Feature:** world space canvases, and panels in the 3D world (`DWorldPanel`, `DWorldPath`,
  `DWorldArc`, see [WorldSpace.md](WorldSpace.md)).
- **What the engine does:** an element of a world space canvas that asks to be lit (`Text:SetLit(true)`,
  `Image:SetLit(true)`, see the engine's Docs/Rendering.md, "Lit UI in the world") is drawn among the transparent
  surfaces, lit, shadowed, fogged and tonemapped. The others are drawn by the UI pass, after post-processing, depth
  tested against the scene but never writing depth.
- **Impact:**
  - an unlit element keeps its exact colours, and is drawn over every lit one;
  - two world space canvases overlapping on screen are drawn in the order of the scene, not from the
    farthest to the nearest;
  - world panels on a screen space canvas are still projected on it every frame: a flat panel can't
    be tilted in perspective, and the scene doesn't hide them. `SetOcclusionCheck` hides a
    `DWorldPanel` when a raycast hits another collider, and `SetFrontOnly` hides the far half of a path
    around a character. Only a `DWorldLayer` sorts them between themselves.
