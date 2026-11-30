# UI library: engine features to expose to Lua

Features that already exist in the engine but aren't reachable from Lua, and what exposing them
would bring to the UI library. Missing engine primitives are listed in
[EngineLimitations.md](EngineLimitations.md).

## 1. `string`, `table` and `utf8` standard libraries (opened)

- **Done:** `LuaScriptEngine::CreateContext` opens them, with `coroutine`, and the generated
  `.luarc.json` enables them (#246). None of them gives access to files or to the operating system.
- **Done in the library:** `DTextEntry` splits its text into UTF-8 characters.
- **Left for the library:** `Core/Array.lua`, which reimplements insertion, removal and sorting, could
  be removed.

## 2. Resolved canvas scale and size (exposed)

- **Done:** `Canvas:GetScale(renderSize)` and `Canvas:GetSize(renderSize)`. `Core/CanvasSpace.lua` reads them
  instead of repeating the scaling formulas.

## 3. Resolved element geometry (exposed)

- **Done:** `Transform:GetUICorners(renderSize)`, `GetUIRect(renderSize)` and `IsUIPointInside(point, renderSize)`
  give an element as the engine draws it, on its canvas: anchors, stretching, layouts, pivots, rotations and scales.
- **Left for the library:** hit-testing still uses the panels' own geometry, which only knows top-left anchoring
  (the panels the library makes). A panel placed by another anchor, or under a `HorizontalLayout` /
  `VerticalLayout`, could test the engine's instead.

## 4. Text measurement (exposed)

- **Done:** `Text:GetContentSize()` and `Text:GetCaretPosition(characters)`, the caret as the text is laid out.
- **Done in the library:** `DLabel:GetTextSize()` and `SizeToContents()`; `DTextEntry` draws its caret as a thin
  panel there rather than as a `|` inserted in the text, and puts it under a click.
- **Left for the library:** horizontal scrolling of a `DTextEntry` value longer than the entry.

## 5. Main camera (exposed)

- **Done:** `Scene:GetMainCamera()`. A controller follows it unless `controller:SetCamera` names another.

## 6. Camera matrices (exposed)

- **Done:** `Camera:GetViewMatrix()`, `Camera:GetProjectionMatrix(renderSize)` and `Camera:WorldToScreen(position,
  renderSize)`. `Core/WorldSpace.lua` takes the camera's axes and projection from the engine's matrices.
