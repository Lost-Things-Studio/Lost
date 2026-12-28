# Rendering

## Per-renderer values

- `MaterialRenderer:SetUserMatrixElement(row, col, value)` feeds a per-renderer 4×4 matrix to the shader
  (`ubo_UserMatrix`), so one material can show a different colour or fill on every instance.
- The matrix is stored row-major. Write off-diagonal values in symmetric pairs so the shader reads the same whatever
  the order, and only write a value that changed.
- `ModelRenderer:SetMaxDrawDistance(metres)` (`max_draw_distance` in a file): beyond it, the model is not drawn. It is
  measured from the actor's position, in every pass.
- `SetVisibilityFlags` chooses the passes a renderer takes part in (geometry, shadows, reflections).

## Material properties from Lua

- `Resources.GetMaterial(path)` gives the material itself: `GetPath()`, `HasProperty(name)`, `Get(name)` and
  `Set(name, value)` read and write its properties, the uniforms its shader declares. A value keeps its property's
  kind: a boolean, a number (a whole number for an integer uniform), a `Vector2`, `Vector3` or `Vector4`, a `Matrix3`
  or `Matrix4`, a `Texture` for a `sampler2D` (from `Resources.GetTexture` or `Resources.CreateTexture`, below). `Get`
  returns nil for no texture; a cube map is neither read nor set. `Set` returns false with a warning for a value of
  another kind or a name the material has no uniform of.
- A change is the material's own: every renderer drawing with it sees it, as with a material edited in the editor.
  For one renderer only, use its user matrix (above).
- In the editor, the game draws with the editor's own materials: the properties its scripts changed get their values
  back when the game stops (`OvCore::Resources::MaterialEdits`), as its time scale and volumes do. A material made at
  run time, without a path, is not kept track of.
- `Material()` still makes an empty asset reference, to declare a material property of a script.

## Levels of detail

A `ModelRenderer` can stand lighter models for its own from a distance on, as a far rock or tree costs a few hundred
triangles instead of thousands.

- **The levels**: its own model is level 0, and up to 7 lighter ones follow, each with the distance it starts at, the
  distances rising:
  - in Lua, `SetLodModels({ { Resources.GetModel("Models/Rock_LOD1.fbx"), 15 }, { Resources.GetModel("Models/Rock_LOD2.fbx"), 40 } })`;
  - in a file, `lods` (a `lod` per level, with its `model` and `distance`);
  - in the inspector, under *Levels of Detail*: a model and a distance per level, *Add Level* and *Remove Level*.
- **The materials**: every level draws with the renderer's materials, by slot. A level's meshes should use the slots
  its model's meshes use.
- **The distance**: from the camera to the centre of the model's bounds in the world (its custom bounds when the
  renderer uses them), not to the actor's position. A model whose geometry stands far from its pivot picks the level
  of where it is drawn.
  - Leaving a level needs the distance past its boundary by a tenth, so a model standing at a boundary does not
    flicker.
  - `SetLodBias(factor)` (`lod_bias`, 1 by default) multiplies every distance: above 1 keeps the detail further away.
  - Every pass of a frame (shadows, reflections, the view) draws the same level. In the editor, the scene view keeps a
    level of its own; what the renderer reports (`GetLodLevel()`) follows the scene's main camera.
  - Beyond the last level, the max draw distance keeps its role, measured as before from the actor.
- **Bones**: a model with bones takes levels with the same bones in the same order (lighter meshes skinned to the same
  rig), which share its pose. `SetLodModels` refuses another; set in a file or the inspector, such a level is left out.
- **What it reports**: `GetLodLevel()` (0 for the model itself), and `GetLodError()`, which names a level left out and
  why (no model, not beyond the level before, other bones); the inspector shows both.

## Culling

- Frustum culling places a model's bounding sphere through its world matrix, so a mirrored model (a negative scale on
  any axis) is culled where it is drawn. The sphere's radius grows with the largest scale.
- A renderer whose vertices are moved far by its shader also needs custom bounds that hold them all. A particle system
  keeps its own (see [Particles](Particles.md)).

## Blend modes

- A blendable material is drawn in the transparent pass, after the opaque ones, and combined with what is already
  drawn by its blend mode (`blend_mode` in a material file, "Blend Mode" in the material editor):

  | Mode | `blend_mode` | Result | For |
  | --- | --- | --- | --- |
  | Alpha | 0 (default) | source × alpha + destination × (1 − alpha) | glass, smoke, fades |
  | Additive | 1 | source × alpha + destination | light that adds up: sparks, glows, fire |
  | Premultiplied | 2 | source + destination × (1 − alpha) | a colour already multiplied by its alpha |

- The blend mode does nothing on a material that is not blendable.
- Alpha keeps the blend function of the pass, which is alpha blending in every scene pass. A post process effect that
  sets its own, as bloom does, keeps it for its alpha materials.
- A material saved before blend modes has none, and blends as it always did.
- A blendable material usually writes no depth (`depth_writing` false). Blended objects are sorted by their centres,
  so two that cross each other would otherwise hide parts of one another. Additive ones add up in any order.

## Particles

Particle systems, drawn by the GPU in one draw each, have a page of their own: [Particles](Particles.md).

## The post process stack

- A scene's render settings live on its post process stack: tonemapping, auto exposure, bloom, FXAA; colour grading
  (`grading_temperature`, `grading_tint`, `grading_saturation`, `grading_contrast`) and the vignette
  (`vignette_intensity`, `vignette_smoothness`), applied in the tonemapping pass; the distance fog (`fog_enabled`,
  `fog_color`, `fog_intensity`, `fog_start`, `fog_density`, `fog_max_opacity`).
- From Lua, they are read and written as a whole with `Get`/`SetFogSettings`, `Get`/`SetTonemappingSettings` and
  `Get`/`SetAutoExposureSettings`. A key missing from a scene keeps the neutral default: no fog, no grading.
- The stack also holds the world's weather and daylight (`Get`/`SetWorldSettings`: wind, wetness, daylight, snow,
  lightning, night), carried to every shader through the engine buffer as `ubo_Weather` and `ubo_Sky` (see
  [Shaders](Shaders.md#the-world)). They are not saved with the scene: a script sets them, from its first frame.

- **Custom effects**: a post process stack has four slots for materials of the project's own (`custom_effect_0` to
  `custom_effect_3` in a file, "Custom Effect 1" to 4 in the inspector, `PostProcessStack:SetCustomEffect(index,
  material)` and `GetCustomEffect(index)` from Lua, from 1). Each is drawn over the whole frame, slot after slot,
  before the built-in effects (auto exposure, bloom, tonemapping, FXAA), so on the frame's linear colours: screen space
  fog, ambient occlusion, depth of field. Its shader reads the frame from `_InputTexture` and the scene's depth from
  `_SceneDepth` (see [Shaders](Shaders.md)). A slot whose material has no valid shader is skipped.

## Multisampling and the scene's depth

- **Multisample anti-aliasing**: with the project's `multisampling`, the scene is drawn into a buffer of `samples`
  samples per pixel (no more than the driver allows), then resolved into the frame before the post processing, which
  sees a smoothed frame. The editor's views draw as the game does. FXAA, a post process effect, can be added to it or
  used alone. Off, the scene is drawn into the frame directly, as before.
- **The scene's depth** is copied once the opaque pass is drawn into a texture of the render size, resolved when the
  scene is multisampled. The engine binds it as `_SceneDepth` to a material of the transparent pass and of the UI pass
  that declares it (soft particles, the depth of water), and to the post process stack's custom effects. The opaque
  pass does not see it: it is the depth being written. See [Shaders](Shaders.md) for the functions that read it.

## Custom shaders

The shader API, its version, the public includes, `Standard`'s extension points, the fog's material option and the
rules of a custom shader are in [Shaders](Shaders.md).

- A directional light renders its shadow map only when the light or something drawn into it changes
  (`ShadowMapUpdateMode.ON_CHANGE`, the default). It sees a change through the resource managers: a caster whose
  texture or mesh is rewritten in place (a render target, a mesh rebuilt by a script) asks for a new map with
  `RequestShadowMapUpdate()`, or its light renders one every frame (`ShadowMapUpdateMode.REALTIME`).

## Models built from Lua

- `Resources.CreateModel(path, geometry, materialName)` builds a model of one mesh from flat arrays (`Positions`,
  `Indices` from 0 and counter-clockwise, and optional `Normals`, `TexCoords`, `Tangents`, `Bitangents`), registered
  under a path that needs no file. Built again at the same path, it is replaced in place under every renderer using it.
- The arrays are read through Lua's C API, about twice as fast as through sol: a mesh of 50 000 vertices with normals
  and texture coordinates takes 7 ms instead of 15 ms, uploading included.

## Textures made from Lua

- `Resources.CreateTexture(path, width, height, options)` makes a texture of black and opaque pixels, 1 to 4096 on
  each side, registered under a path that needs no file (`Resources.GetTexture(path)` returns it too), or returns nil
  and why. Made again at the same path, it is made again in place, at the new size and with the new options: every
  material using it draws the new one. A path held by a texture loaded from a file is refused.
- Its options, each optional: `Filter`, `"Linear"` or `"Nearest"`; `Wrap`, `"Clamp"` or `"Repeat"`; `Mipmaps`, made
  again after each write; `Format`, `"RGBA"` (four bytes a pixel), `"Red"` (one, sampled as grey and opaque, as a
  grey image is) or `"HDR"` (four half floats, for a camera to draw into, below). By default: linear, clamped, without
  mipmaps, in RGBA.
- `Texture:SetPixels(x, y, width, height, bytes)` writes a region of it: `x` and `y` from 0 at the top-left corner of
  the image, as an image file's (at texture coordinates (0, 1)), and its pixels in a binary string, row by row from its
  top (`string.char`, `string.pack`, or `table.concat` of their pieces). It returns false with a warning for a texture
  loaded from a file, a region out of the texture, or bytes of another count. The bytes are read where Lua keeps them,
  their rows turned over (a texture's rows go up from the bottom of the image) and uploaded with `glTextureSubImage2D`
  (`baregl::Texture::UploadRegion`).
- `Texture:GetPixels(x, y, width, height)` reads a region back, for a photograph or a test: the bytes `SetPixels`
  takes, or four 32-bit floats a pixel for an `"HDR"` texture (`string.unpack("<ffff", pixels)`). The game waits for the
  GPU to have drawn it. It returns nil and why for a texture loaded from a file or a region out of the texture.
- `GetPath()`, `GetWidth()` and `GetHeight()` work on every texture; `Texture()` still makes an asset reference.
- `Material:Set(name, texture)` puts it on a material (above). A texture made from Lua is never saved to a file; in
  the editor, the materials the game gave one get their own texture back when it stops, as their other values.

## Cameras that draw into a texture

A scope, a mirror, a screen in a guard's room, a character shown on a menu: a camera draws the scene into a texture, and
a surface of the scene wears it.

- `Camera:SetTargetTexture(texture)` makes the camera draw the scene into a texture made by `Resources.CreateTexture`
  with the `Format` `"HDR"`, before the frame that shows it. The texture gives the image its size and its proportions;
  made again at its path, it is drawn into at its new size. `nil` makes the camera draw the frame again, and
  `GetTargetTexture()` returns the texture or nil. The target is not saved with the scene: a script sets it.

  ```lua
  local oImage = Resources.CreateTexture("Scope/Image", 512, 512, { Format = "HDR" })
  oCamera:SetTargetTexture(oImage)
  oLensMaterial:Set("u_DiffuseMap", oImage)
  ```

- **The main camera** (`Scene:GetMainCamera()`) is never one that has a target: it is the first active camera of the
  others.
- **What it costs** is a view more: what the camera sees is sorted, shadowed and drawn as the frame is, with the project's
  multisampling. While the camera's actor is inactive, nothing is drawn, and the texture keeps its last image: a scope
  nobody looks through costs nothing. A light whose shadows follow the camera draws its shadow map for each view.
- **The image is the light of the scene**, past what a screen shows, as the frame is before its post processing. Worn by
  an unlit surface (`Unlit.lofx`), it goes through the frame's own exposure, bloom, tone and antialiasing, once, with
  what is around it. The fog and the weather are in it.
- **Left out of the image**: what wears the texture itself, as a texture cannot be read while it is drawn into (a mirror
  is not in its own reflection; two screens show each other, a frame late for the one drawn first); the user interface,
  but for the lit elements of a world space canvas, which are part of the scene. The reflection probes are not captured
  again for it.
- Its top is at the texture coordinate `v = 1` and its left at `u = 0`, as for an image file. Its levels of detail follow
  the distance to this camera, whatever its field of view.
- What a camera drew for the last frame can be read back (`Texture:GetPixels`, above).
- Several cameras draw in the order of the scene. In the editor, they draw for the game view and the scene view.
- In C++, `OvCore::Rendering::CameraTextureRenderer` draws them all.

## UI text

- A `Text` component draws a UTF-8 string with a TrueType font, Roboto (`:Fonts/Roboto-Regular.ttf`) by default.
- **Glyphs**:
  - a font keeps one glyph atlas for each whole pixel size it is drawn at, from 1 to 256: a game that uses few sizes
    keeps few atlases;
  - Basic Latin and Latin-1 are baked with an atlas; any other character the font has (Latin Extended, Greek,
    Cyrillic in Roboto) is baked the first time a text needs it, and the atlas grows, up to 4096 pixels a side;
  - a character the font lacks is drawn as `?`, and a byte that starts no valid UTF-8 sequence as U+FFFD (or `?`
    when the font lacks that too). Roboto has no CJK and no emoji: a project that needs them sets a font that has
    them.
- `Text:GetContentSize()` gives the size the lines take, in canvas pixels, wrapped at the element's width when it has
  one: what a label sizes itself to.
- `Text:GetCaretPosition(characters)` gives where a caret stands after that many characters, as the text is laid out
  (wrapped, aligned): the top of its line from the text box's top-left corner, X right and Y down, and the line's
  height. A text entry draws its caret there, and puts it under a click.

## UI geometry from Lua

- **Size**: an axis of `Transform:SetUISize` left to zero takes the element's own size (its image's, its text's).
  `Transform:SetUISizeFromContent(false)` ("Size From Content" in the inspector) makes zero mean zero: an empty panel
  stays empty. A layout group without a size still takes its content's.
- **Canvas**: `Canvas:GetScale(renderSize)` and `GetSize(renderSize)` give the scale and the size the engine draws a
  canvas with for a view of that size, the game's view (`Inputs.GetViewportSize()`) by default.
- **Elements**: `Transform:GetUICorners(renderSize)` gives the four corners of an element as it is drawn, on its
  canvas, from the canvas's top-left corner, Y down, in canvas units: anchors, stretching, layouts, pivots, rotations
  and scales applied. `GetUIRect` gives the upright rectangle holding them, and `IsUIPointInside(point)` whether a point
  of the canvas lies on the element, turned as it is.
- **Order**: `Actor:SetSiblingIndex(index)` moves an actor among its siblings, from 0, and `GetSiblingIndex()` reads its
  place: a later sibling is drawn over an earlier one. An actor without a parent is placed among the scene's roots. The
  order is saved with the scene; no attach or detach event is raised.
- **Camera**: `Scene:GetMainCamera()` gives the camera the game draws the scene with (its first active one that has no
  target texture).
  `Camera:GetViewMatrix()` and `GetProjectionMatrix(renderSize)` are the engine's own, from the camera as it stands now,
  and `Camera:WorldToScreen(position, renderSize)` gives where a world position falls on the view, in pixels from its
  top-left corner, and its depth.
- **A custom text shader** samples `u_FontAtlas` at the texture coordinates divided by
  `textureSize(u_FontAtlas, 0)`. They are in atlas pixels, which stay put when the atlas grows.

## UI drawing

A `Drawing` component (`Actor:AddDrawing()`) draws shapes on a UI element, from a script:

```lua
local drawing = self.owner:AddDrawing()
drawing:Clear()
drawing:DrawRoundedRect(0, 0, 200, 60, 12, Vector4.new(0.1, 0.1, 0.1, 0.8))
drawing:DrawGradient(8, 8, 184 * health, 20, Vector4.new(0.8, 0.1, 0.1, 1), Vector4.new(0.4, 0, 0, 1), true)
drawing:DrawOutline(8, 8, 184, 20, 2, Vector4.new(1, 1, 1, 1))
drawing:DrawPolyline({ Vector2.new(10, 50), Vector2.new(60, 40), { x = 110, y = 50, w = 6 } }, 3, Vector4.new(1, 1, 0, 1))
```

- **Shapes**: `DrawRect`, `DrawGradient` (from top to bottom, or from left to right), `DrawOutline` (the border inside
  a rectangle), `DrawLine` (square ends), `DrawPolyline` (through points, open or closed), `DrawCircle` and
  `DrawRoundedRect`, each filled with a colour (`Vector4`, alpha included).
- **Their space** is the element's: from its top-left corner, X right and Y down, in UI units, as a panel's
  `Paint(width, height)` of the UI library sees it. They follow the element as it moves, turns and scales; built at its
  size, they are not stretched when it changes, only placed.
- **They stay until `Clear()`**: a panel draws them again when it changes, not at every frame. A script that draws at
  every frame clears first. `GetShapeCount()` counts them; a shape too small to be seen (no width, no thickness) or
  with a value that is not a number is not drawn, and not counted.
- **A polyline's joints are filled**: mitred where the line turns, cut square across where the corner is narrower than
  about 29 degrees, whose tip would reach past four times half the width. A point is a `Vector2`, or a table with `x`, `y`
  and its own width `w`; the width goes from one point's to the next along the segment. A point at the place of the
  one before is left out. A translucent line is the same all along, its mitred corners drawn once; only a corner cut
  square across overlaps on its inner side.
- **Drawn** above the element's `Image` and below its `Text`, clipped as they are (see below), in one draw call for all
  of an element's shapes. Never lit: on a world space canvas, a drawing is drawn by the UI pass, over the lit elements.
- **Not saved**: a drawing in a scene comes back empty, its scripts draw its shapes. Text at a position is a `Text`
  element placed there (the UI library's `DLabel`).
- **How it is drawn**: with a copy of the host's `:Materials/Drawing.lomat`
  (`UIResourceRegistry::Definition::drawingMaterialPath`), whose shader `Drawing.lofx` takes each corner's colour from
  its normal (red, green, blue) and its tangent's X (alpha), and clips as `Image.lofx` does.

## UI clipping

- An element with `Transform:SetUIClipChildren(true)` ("Clip Children" in the inspector) hides what its descendants
  draw outside its rectangle. It is not clipped itself, and a canvas below it starts afresh.
- **Clips inside clips**: upright elements of a canvas show what all their clips let through. A turned element, or one
  inside a turned clip, clips to its own rectangle: the innermost cuts.
- The test is made by the `Image`, `Text` and `Drawing` shaders, pixel by pixel, rather than by a scissor rectangle: it holds on a
  world space canvas, on a turned element, and in the editor's views. A drawable entirely outside an upright clip is not
  drawn at all.
- **A custom image or text shader** clips when it declares `uniform mat4 u_ClipMatrix` and `uniform bool
  u_ClipEnabled`, takes `(u_ClipMatrix * ubo_Model * vec4(geo_Pos, 1.0)).xy` to the fragment stage, and discards there
  when it is enabled and either coordinate is beyond -1 or 1, as `Image.lofx` does. Without them, its drawables are
  only left out when entirely outside.
- **Limit**: the editor's picking still sees the clipped part of an element.

## Lit UI in the world

- `Text:SetLit(true)` and `Image:SetLit(true)` ("Lit" in the inspector, `lit` in a file) light an element under a
  world space canvas as the scene is: by its lights, ambient ones included, with the shadows it receives and the
  distance fog, tonemapped with the rest. A sign, a name over a head or a price tag then darkens in the shade and at
  night.
- **Under a screen space canvas** the setting is kept and has no effect: the HUD stays drawn over the scene, unlit,
  also when the editor's scene view shows such a canvas in the world.
- **How it is drawn**:
  - with a copy of the host's lit material, `:Materials/TextLit.lomat` or `:Materials/ImageLit.lomat`
    (`UIResourceRegistry::Definition::litTextMaterialPath` and `litImageMaterialPath`), given the text's atlas and
    colour, or the image's texture and tint. The copy is made again when the material manager's resources change. A
    host that gives no lit material draws a lit element as any other;
  - among the scene's transparent surfaces, before the post processing, depth tested without writing depth;
  - sorted by the distance of its canvas: the elements of a canvas keep the order of the hierarchy between them, and
    a canvas nearer the camera is drawn over a farther one.
  - before every unlit element, which the UI pass draws after the post processing: an unlit element covers a lit one
    wherever they meet. Light a text and the background it stands on together (`DLabel:SetLit` does).
- **The shaders**, `TextLit.lofx` and `ImageLit.lofx`, light through `PBRLightingModel` (`Lighting/PBR.lofxh`) and keep
  the clip of `Text.lofx` and `Image.lofx`. The side the camera sees is lit as the front. Their materials set:
  - `u_Metallic` (0) and `u_Roughness` (0.8);
  - `u_EmissiveIntensity` (0): how much of its own colour the element gives off whatever the light, for a sign that
    stays readable in the dark;
  - `u_Fog` (on).
- **Limits**:
  - a flat element casts no shadow, and has neither thickness nor outline: lettering in relief stays a model;
  - reflection probes neither light it nor see it;
  - the engine's ambient lights add the same light whatever a surface's colour, `Standard` included: in full shadow, a
    lit text and its lit background turn the same colour. A lamp, or `u_EmissiveIntensity`, keeps it readable.

## Textures

- Textures wrap in `REPEAT` by default. A UI texture needs a `.png.meta` that switches it to clamp, or seams appear:

  ```ini
  HORIZONTAL_WRAP=1
  VERTICAL_WRAP=1
  ```
