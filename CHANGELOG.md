# Changelog

What Lost changes from [Overload](https://github.com/Overload-Technologies/Overload), version by version, newest
first. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the versions follow
[Semantic Versioning](https://semver.org/): from 1.0, a script, a shader or a project made for one version keeps
working with any later version of the same major version. Before 1.0, a minor version may break that; its section says
how under "Changed" and "Removed".

## [Unreleased]

### Added

- **A clock for measuring scripts**: `Time.GetPreciseTime()` runs within a frame too, to a microsecond or better, so that
  a script tells how long a part of it takes, in a bench or a check. The Lua API is now 1.44. See
  [Docs/Scripting.md](Docs/Scripting.md).
- **Wide parts for ragdolls**: with a `Width` along its `WidthAxis`, a part of `StartRagdoll` is a slab instead of a
  capsule. A hand, a foot or a chest lies flat and rests on its edge, where a capsule as thick let the skin through the
  ground. A width without an axis across the capsule makes no ragdoll. The Lua API is now 1.45. See
  [Docs/Physics.md](Docs/Physics.md).
- **A mass in parts**: `PhysicalObject:SetMassParts` spreads the mass of a body over parts, each with its place and its size, in
  place of evenly over its shape. A hammer is heavy at its head, a car at its engine: it balances there, and is as hard to turn
  as its parts are far from it. `GetCenterOfMass` tells where that is. The Lua API is now 1.46. See
  [Docs/Physics.md](Docs/Physics.md).
- **A window's size on the command line**: `OvGame --window-size 320x180` opens the window at that size, whatever the project
  asks for. A test on a machine that draws with its processor runs several times faster in a small one. See
  [Docs/CommandLine.md](Docs/CommandLine.md).
- **How finely fast bodies are swept**: `physics_sweep_threshold` and `physics_sweep_penetration` in the project file set
  how far a `CONTINUOUS` body goes in a step before it is swept along its way, and how deep it is let in what stops it.
  A crate carried into a wall at a run went up to 3.6 cm in it, and goes 3 mm with both lowered. A project without them
  keeps what it had. See [Docs/Physics.md](Docs/Physics.md#fast-bodies).
- **Cameras that draw into a texture**: `Camera:SetTargetTexture(texture)` makes a camera draw the scene into a texture
  that a surface wears: a scope, a mirror, a screen, a character on a menu. The texture is made by
  `Resources.CreateTexture` in the new `Format` `"HDR"`, which keeps the light of the scene for the frame's own post
  processing. A camera at rest draws nothing, and its texture keeps the last image. `Texture:GetPixels(x, y, width,
  height)` reads a region of a texture made from Lua back, what a camera drew included. In C++,
  `OvCore::Rendering::CameraTextureRenderer`, `baregl::Texture::DownloadRegion`. The Lua API is now 1.47. See
  [Docs/Rendering.md](Docs/Rendering.md#cameras-that-draw-into-a-texture).
- **Rays through the skin of a character**: `SkinnedMeshRenderer:CastRay(origin, direction, distance)` returns every place
  where a ray goes in and out of a model as it is drawn, with the bone that carries the skin there: a bullet meets the arm
  that is seen, bent as it is, and not a capsule around it. In C++, `OvCore::Animation::PosedSkin`, and
  `Model::GetSkin`, the triangles that a skinned model keeps in memory for it. The Lua API is now 1.48. See
  [Docs/Animation.md](Docs/Animation.md#rays-through-the-skin).
- **How long the physics take**: `Physics.GetUpdateTime()` tells a script how long they took in the frame, steps, characters
  and contacts together, for a bench or a check. In C++, `PhysicsEngine::GetUpdateDuration`. The Lua API is now 1.49. See
  [Docs/Physics.md](Docs/Physics.md#how-much-a-step-holds).
- **Two objects that go through each other**: `Physics.SetObjectsCollide(object1, object2, false)` lets a thing through the one
  who carries it, and nobody else, where a layer could only leave out everyone. `Physics.DoObjectsCollide` tells whether two
  objects collide. In C++, `PhysicalObject::SetIgnored`. The Lua API is now 1.50. See
  [Docs/Physics.md](Docs/Physics.md#collision-layers).
- **A row of rays in one call**: `Physics.CastRow` casts parallel rays from points evenly apart, and returns how far each one
  goes before it meets something, and the normal there. A script reads the ground along a way for a fraction of what a
  `Physics.CastRay` for each point takes. In C++, `PhysicsEngine::CastRow`. The Lua API is now 1.51. See
  [Docs/Physics.md](Docs/Physics.md#queries).
- **What holds a thing that a script moves**: `Physics.SolveRows` finds how a lamp on its chain, a bag on its strap or a rifle
  on its sling goes, from what pushes it at each point that it touches, with frictions. It takes a fifth of
  what the same loop does in a script. In C++, `OvPhysics::Tools::RowSolver`. The Lua API is now 1.52. See
  [Docs/Physics.md](Docs/Physics.md#bodies-that-a-script-moves).
- **Boxes that a script asks**: a `BoxSet` holds the pouches that a character wears or the crates of a cart, in groups that go
  with what moves, and tells how deep a limb is in them, and how far a ball has to go to be out of them. What a script
  moves goes around them without a physical object for each, for a tenth of what it takes in a script. The Lua API is now
  1.53. See
  [Docs/Physics.md](Docs/Physics.md#boxes-to-go-around).
- **Driven ragdolls whose pose is not set in every frame**: in the frames where a script leaves the pose of a far character as
  it is, `SkinnedMeshRenderer:KeepRagdollTargets()` has its parts go on as they were going. They stopped there until now, and
  went twice as fast in the next one. The Lua API is now 1.54. See [Docs/Physics.md](Docs/Physics.md#driven-ragdolls).

### Changed

- **Scripts that make many values are faster**: the memory of the scripts has its own allocator, where the values of a size
  lie together and the first free place is taken again. The scripts of a scene of eight animated characters take 20 to 40 %
  less time, for 4 MB more. Nothing changes for a project.
- **The maths of scripts are faster**: to make a `Vector3` or a `Quaternion`, to read its fields, to add, to scale, to turn and
  the other calls that scripts make by the thousand go straight to the maths library. They take a fifth to four fifths of the
  time they did, and the scripts of a crowd of animated characters 22 to 24 % less. What they give is the same to the bit, and
  so are their errors. Nothing changes for a project.
- **Lua is compiled as one unit**: what its files call of each other, tens of times for each line of a script, is laid in
  place. Scripts take 5 to 9 % less time. Nothing of Lua changes, nor for a project. See `Dependencies/lua/lua_unit.c`.
- **An interface at rest costs less**: the UI library's controller leaves out of its layout and paint passes what nothing has
  changed in, and out of its passes over the world what has nothing there. An update of 120 panels takes 0.04 ms of scripts
  in place of 0.15 where nothing changes, and 0.07 ms in place of 0.16 with twenty models on them. Nothing changes for a
  project: `InvalidateLayout` and `InvalidatePaint` ask for a pass as before.
- **`warn` writes to the log**: once a script has turned it on with `warn("@on")`, what scripts say with it is logged as a
  warning. It went to the console of the process, which a game or the editor does not show. See
  [Docs/Scripting.md](Docs/Scripting.md).
- **Light bodies that are no obstacle to a character**: `CharacterController:SetObstacleMass(mass)` (`obstacle_mass` in a file,
  "Obstacle Mass" in the inspector) tells from which mass a dynamic body stops a character, bears it and takes it along. A can
  that spun under a foot threw a person at 18 m/s. The character's body shoves a lighter one out of its way, and both are told
  that they touch. It is 0 by default: every body is an obstacle, as before. The Lua API is now 1.55. See
  [Docs/Physics.md](Docs/Physics.md#character-controllers).

### Fixed

- **A dynamic body no longer pushes a character controller**: however light, it took it along at its own speed. It stops
  there as against a wall, and what the blow does to the character is the script's, by `AddImpulse`. A kinematic body, as
  a door, still pushes it, and what it stands on still takes it along. See
  [Docs/Physics.md](Docs/Physics.md#character-controllers).
- **A driven ragdoll drawn past what stops it**: in a frame that falls between two physics steps, each part was moved on
  at its speed for up to a step, an elbow straightened past its range, or a hand thrown into the ground, for a frame. A
  part now stops at the end of its joint's range. Once the root is let go, the body is drawn between the last two steps,
  where the physics have stopped it. See [Docs/Physics.md](Docs/Physics.md).
- **An interpolated body that a script moves stays there**: moved, then given its size and its mass, it went back to where
  its last step had left it. A pool of bodies that are used again, each with another size, works with `SetInterpolated`.
- **A driven ragdoll that starts on the move goes on**: for its first frame, its root was pulled to a target that held still,
  which braked it, and between two physics steps it started ahead of its pose. A body that became a ragdoll at a run was
  drawn up to 17 cm from where it belonged at 30 frames a second, then caught up. The target now goes at the velocity given to
  `StartRagdoll`. See [Docs/Physics.md](Docs/Physics.md).
- **A character controller weighs by its own gravity**: it laid its full weight on any dynamic body under it, whatever its
  `gravity_factor`. One of 80 kg that a script holds up, its factor at 0, threw a thing of 90 g that came under it in the air
  down at 60 m/s, and through the ground. It now weighs by that factor, as it falls. See
  [Docs/Physics.md](Docs/Physics.md#character-controllers).
- **Two runs of a game that do the same**: `pairs` went over the strings of a table in another order in each process, so
  that sums over them, and then all that moves by them, were not quite the same from one run to the next. The order is now
  the same in every process. See [Docs/Scripting.md](Docs/Scripting.md#update-order-and-time).

## [0.1.0] - 2026-12-25

Lost's first version: Overload 1.9 and the changes below.

### Added

- **Engine version**: `VERSION.txt` holds Lost's version, `Application.GetEngineVersion()` returns it to scripts,
  and the editor's Help menu shows it beside the Overload version it is based on (`OVERLOAD_VERSION`).
- **Physics on Jolt**: `OvPhysics` is ported from Bullet3 to Jolt Physics 5.6.0.
- **Ragdolls**: `SkinnedMeshRenderer:StartRagdoll(parts, velocity)` hands a skeleton over to capsules joined by
  swing-twist constraints, from its current pose; `StopRagdoll`, `IsRagdoll`, `AddRagdollImpulse`.
- **Static bodies**: `PhysicalObject:SetStatic` and `IsStatic` (`static` in a file), a body that never moves by itself
  and only follows its transform when the transform changes.
- **Debris**: `PhysicalObject:SetDebris` and `IsDebris` (`is_debris` in a file, a box in the inspector), a body that
  rests on static and kinematic bodies but goes through the dynamic ones, the characters, the ragdolls and other
  debris, raises no event, and that queries never meet. The Lua API is now 1.26.
- **Multisample anti-aliasing that works**: with the project's `multisampling`, the scene is drawn with `samples`
  samples per pixel into a buffer of its own, resolved before the post processing, in the game and in the editor's
  views. Before, the setting only multisampled the window's back buffer, which received a frame drawn with one sample,
  and changed nothing. See [Docs/Rendering.md](Docs/Rendering.md).
- **The scene's depth for shaders**: copied after the opaque pass, it is bound as `_SceneDepth` to the materials of the
  transparent and UI passes and to the post process stack's custom effects. `Common/SceneDepth.lofxh` reads it
  (`SceneDepth`, `LinearSceneDepth`, `SceneViewPosition`, `SceneWorldPosition`); the shader API is now 1.2. See
  [Docs/Shaders.md](Docs/Shaders.md).
- **Custom post process effects**: four slots of a post process stack take materials of the project's own, drawn over
  the frame before the built-in effects (`custom_effect_0` to `custom_effect_3`, `PostProcessStack:SetCustomEffect`
  and `GetCustomEffect`), for screen space fog, ambient occlusion or depth of field. The Lua API is now 1.28.
- **UI geometry from Lua**: what the engine draws a UI with, read from scripts rather than worked out again:
  `Canvas:GetScale` and `GetSize` for a view's size; `Transform:GetUICorners`, `GetUIRect` and `IsUIPointInside`, an
  element as it is drawn on its canvas; `Text:GetCaretPosition`, a caret as the text is laid out; `Scene:GetMainCamera`;
  `Camera:GetViewMatrix`, `GetProjectionMatrix` and `WorldToScreen`; `Actor:SetSiblingIndex` and `GetSiblingIndex`,
  the drawing order among siblings; `Transform:SetUISizeFromContent(false)`, a size of zero that stays zero. The UI
  library uses them: its canvas and camera arithmetic is the engine's, a controller follows the main camera, `SetZPos`
  re-attaches nothing, `DLabel:GetTextSize` and `SizeToContents`, and a `DTextEntry` caret drawn between the
  characters and put under a click. The Lua API is now 1.29. See [Docs/Rendering.md](Docs/Rendering.md).
- **Material properties from Lua**: `Material:Get` and `Set` read and write a material's uniforms (booleans, numbers,
  vectors, matrices), `HasProperty` and `GetPath`, for every renderer drawing with it; in the editor, the values the
  game's scripts changed come back when it stops. `Material()` still makes an asset reference. The Lua API is now 1.30.
  See [Docs/Rendering.md](Docs/Rendering.md).
- **Moving sounds**: the audio engine measures how fast each source and the listener move, frame after frame
  (`AudioSource:GetVelocity`), and a sound in the world is heard higher coming closer and lower going away, as much as
  its source's `SetDopplerFactor` says (1 by default, as in the air). A jump faster than sound is no movement. A far
  sound can start as late as it takes to come (`SetDistanceDelay`, at 343 metres a second); `Audio.PlayOneShot` takes
  `dopplerFactor` and `distanceDelay`. Both are an audio source's `doppler_factor` and `distance_delay` in a file and
  in the inspector. In C++, `OvAudio::Data::Motion`, `AudioEngine::GetListenerVelocity` and `GetTravelTime`.
- **Effects on the buses**: `Audio.SetEffect(bus, effect, options)` puts a low pass, a high pass, an echo or a reverb
  (`AudioEffect`) on a bus, or on the Master for every sound; set again, it changes as the sounds play. `GetEffect`
  and `RemoveEffect`; stopping a game in the editor takes them all off. In C++, `AudioEngine::SetEffect` and
  `OvAudio::Settings::AudioEffectSettings`.
- **Long sounds streamed**: a sound of 30 seconds or more keeps its file's bytes and decodes them as it plays, rather
  than taking its whole decoded length in memory (about 21 MB a minute). `Sound:GetLength`, `IsStreamed` and
  `GetPath`; `Sound()` still makes an asset reference. The Lua API is now 1.31. See [Docs/Audio.md](Docs/Audio.md).
- **UI drawing**: a `Drawing` component (`Actor:AddDrawing()`) draws rectangles, gradients, outlines, lines,
  polylines with their joints (mitred, or cut square across), circles and rounded rectangles on a UI element, in its
  space from its top-left corner, each in its colour, above its image and below its text, clipped as they are. The
  shapes stay until `Clear()`; they are not saved. The UI library's `Panel:GetDrawing()` gives a panel's, for its
  `Paint`, and `DPolyline` draws its line with it: its joints filled, a translucent colour the same all along. The Lua
  API is now 1.32. See [Docs/Rendering.md](Docs/Rendering.md).
- **Faster `Resources.CreateModel`**: its arrays are read through Lua's C API, twice as fast for a large mesh.
- **Sleeping bodies**: a dynamic or kinematic body left at rest sleeps and costs nothing until something wakes it: a
  force, an impulse, a velocity, a move, a body moved, added or removed around it, a change of layer, of trigger or of
  gravity. Bodies at rest that touch keep their stay events. `PhysicalObject:IsSleeping()` and `WakeUp()`; the Lua API
  is now 1.27. See [Docs/Physics.md](Docs/Physics.md).
- **Height fields**: the `PhysicalHeightField` component, a static Jolt height field set from Lua with
  `SetHeights(sampleCount, spacing, heights)`; a height of `math.huge` is a hole.
- **Mesh colliders**: the `PhysicalMesh` component, a static body shaped by triangles set from Lua
  (`SetTriangles(positions, indices)`, or `SetMesh` from a `MeshData`), each colliding from its front side.
- **Distance fields**: `DistanceField`, a signed distance field of empty spaces (tubes, ellipsoids, boxes) carved in
  solid ground, roughened by noise, and meshed natively by blocks (`Mesh`) into a `MeshData` that
  `Resources.CreateModel` and `PhysicalMesh:SetMesh` take as they are. `MeshBlocks` meshes a list of blocks on as many
  threads as the machine has cores, the same meshes in the same order.
- **Animation layers**: several clips at once on a skinned mesh, each with its own source, speed, loop and weight; the
  clip sources resolved by path inside the component (`SetAnimationSourceModel`).
- **Layer masks**: `SetLayerMask(rootName, layer)` and `GetLayerMask(layer)`, a layer that only drives a node and its
  descendants (`<mask_root>` in a file, shown in the inspector).
- **Clips on rigs of other bone lengths**: a clip plays on a model whose bones share their names, parents, rest
  rotations and rest scales but not their rest positions; each move is scaled by the ratio of the rest lengths.
- **Skeletons that extend the clip's**: a model may carry bones of its own under a bone both rigs share; no track
  drives them and scripts may turn them.
- **Global bone transforms**: `GetBoneGlobalPosition`, `GetBoneGlobalRotation` and `GetBoneGlobalScale` in Lua.
- **Bone attachments**: the `BoneAttachment` component (`SetBone`, `SetOffsetPosition/Rotation/Scale`, `SetTarget`,
  `IsAttached`), an actor that rides a bone, placed after every script. A script that reads the transform of an actor
  riding a bone, or of one under it, finds it on its bone as the bone stands then, not where the last frame left it:
  the read places it first.
- **Rigid parts bound to bones**: at import, a mesh hung on a bone without skin weights follows its nearest bone
  ancestor; imported normals and tangents are transformed as directions. Under a node that a clip of the file moves
  but that is not a bone (a lid on a hinge, a blade on a pivot), the mesh follows that node: the node gets a bone of
  its own, after the others, which a clip of another rig without it leaves at rest.
- **2D UI**: canvases, `Image`, `Text` and layout components (Overload PR #819), screen and world space canvases, and the
  UI Lua library in `Resources/Engine/Libraries/UI` with its own documentation.
- **Save files**: `Storage` (`Write`, `Read`, `Exists`, `Delete`, `List`) reaches the project's save folder and nothing
  else, and `Json` (`Encode`, `Decode`) turns a table into text and back. See [Docs/Saving.md](Docs/Saving.md).
- **Models built from Lua**: `Resources.CreateModel(path, geometry, materialName)`, a model of one mesh from flat
  arrays, registered under a path that needs no file and rebuilt in place.
- **Script loading**: `Resources.GetScript` (Overload PR #843), sandboxed module loading for Lua.
- **Time**: the `Time` table, `GetScale`, `SetScale` (never below 0), `GetUnscaledDeltaTime` and `GetGameTime`; the scaled
  game time is `ubo_GameTime` in the engine buffer.
- **Lua additions**: `Application.Quit()`; `Inputs.GetKeyName(key)` names a printable key by the keyboard's layout;
  `Inputs.GetViewportSize` and `Inputs.SetCursorShape`; the renderer's visibility flags; the `string`, `table`,
  `coroutine` and `utf8` libraries in the sandbox.
- **Sleeping Behaviours**: `Actor:SetBehaviourUpdating(behaviour, bool)` and `IsBehaviourUpdating`, a Behaviour that
  stops, then resumes, receiving its per-frame callbacks.
- **Rendering**: a draw distance per model renderer (`SetMaxDrawDistance`, `max_draw_distance` in a file); identical
  opaque meshes, and neighbouring blended meshes of one material, drawn as one instanced draw when their shader
  declares `#engine_capability INSTANCING`; colour grading and a vignette in the tonemapping pass; a distance fog on
  the post process stack; cached directional shadow maps; an optional depth pre-pass.
- **Reflection probes**: `ReflectionProbe:SetBrightness` and `GetBrightness`, how bright what a probe captured is for
  the objects it lights.
- **Profiling**: a Tracy zone per Behaviour callback, named `script:function`.
- **Collision layers**: 16 layers, one per physical object (`SetCollisionLayer`, `GetCollisionLayer`,
  `collision_layer` in a file, a list in the inspector). The project names them (`physics_layer_names`) and lists the
  pairs that go through each other (`physics_ignored_layer_pairs`); Lua reads and changes them at run time
  (`Physics.GetLayerIndex`, `GetLayerName`, `DoLayersCollide`, `SetLayersCollide`). See [Docs/Physics.md](Docs/Physics.md).
- **Physics queries**: `Physics.CastRay` and `Physics.CastSphere` return the objects met, nearest first, with the
  point, the normal and the distance; `Physics.OverlapSphere` and `Physics.OverlapBox` return the objects a shape
  overlaps. Each takes a layer mask (`Physics.GetLayerMask`) and leaves triggers out unless asked. `Physics.Raycast`
  is unchanged.
- **Project ID**: the save folder follows the project's `project_id`, or `executable_name` while it is empty, so that
  a game renamed keeps its saves. The editor shows it beside the executable name.
- **Runtime limits in the project**: the save folder's limits (`storage_max_file_mib`, `storage_max_total_mib`,
  `storage_max_entries`), `Json`'s (`json_max_mib`, `json_max_depth`) and the longest frame step (`max_frame_delta`)
  are optional project keys; their defaults are the former fixed values. In C++, `SaveStorageLimits`,
  `Clock::SetMaxDeltaTime` and `OvCore::Scripting::SetJsonLimits`.
- **Play shortcuts**: the editor's keys that start and stop playing are set in Settings > Play Shortcuts (F5 for
  both by default, as before).
- **`OvGame` command line**: `--project` runs a project from its folder, with `--engine`, `--scene`, `--frames`,
  `--screenshot` (a PNG of the last frame), `--hidden-window` and `--fail-on-error`; the exit code tells how the run
  went. Without options, a built game runs as before. See [Docs/CommandLine.md](Docs/CommandLine.md).
- **Engine tests**: `OvTests`, a doctest program built with the engine, tests the command line, the PNG writer, the save
  storage, the Lua `Json` and `Storage` bindings, the project settings, physics layers and queries, and scenes; the
  in-game checks of `Tests/GameChecks` run the engine through `OvGame` (destroyed actors, prefab references, Lua
  queries, project settings). The CI runs both, the in-game checks on Linux. See [Docs/Testing.md](Docs/Testing.md).
- **Lua module contract**: `require(path)` loads a module of the project's assets, or of the engine's with `:`,
  shares `Resources.GetScript`'s cache, and raises an error that says why a module cannot be loaded.
  `Application.GetApiVersion()` returns the version of the Lua API, with a deprecation policy in
  [Docs/Scripting.md](Docs/Scripting.md). `OvGame --dump-lua-api` prints the API, and the engine's tests check it
  against the definitions of `Resources/Engine/Lua`, which now cover every binding (`AssetRef`, the settings'
  constructors, the matrices' call, Tracy's stack-capturing zones).
- **Shader API**: the public includes, their functions and uniforms, the engine buffer and `Standard`'s stages are
  declared in [Docs/Shaders.md](Docs/Shaders.md) and versioned (`SHADER_API_VERSION_MAJOR`/`MINOR`, 1.0, in every
  shader through the engine buffer); the engine's tests check the declaration against the includes.
- **Standard's extension points**: `Standard` is two public includes (`Standard/StandardVertex.lofxh`,
  `Standard/StandardFragment.lofxh`) that a shader includes and extends through `STANDARD_VERTEX`, `STANDARD_CLIP`,
  `STANDARD_SURFACE` and `STANDARD_LIGHTING`, instead of copying `Standard` and falling behind it. `Standard` draws as
  before, pixel for pixel.
- **Global frame events**: `Events.AddUpdate(callback[, owner])`, `Events.AddLateUpdate` and `Events.Remove` run a
  module every frame, before every Behaviour's `OnUpdate` and after every `OnLateUpdate`, without an actor in the scene.
  A callback that fails is logged and removed, one with an owner ends with it. The Lua API is now 1.1. See
  [Docs/Scripting.md](Docs/Scripting.md).
- **Behaviours from the engine's resources**: a Behaviour whose path starts with `:` (`:Behaviours/Spin.lua`) is loaded
  from the engine's resources, as `require` loads a module.
- **Fog as a material option**: `u_Fog` on `Standard` (on by default) and `Unlit` (off by default, now able to take the
  fog), as both behaved before.
- **Character controller**: `CharacterController` (`Actor:AddCharacterController`, the "Character Controller" component)
  moves a character by its velocity on Jolt's `CharacterVirtual`: it stands on the slopes it can walk without sliding,
  climbs steps, keeps to the ground going down and falls under gravity. `GetRealVelocity()` says how fast it really
  went, `IsGrounded()`, `GetGroundState()` and `GetGroundObject()` what holds it. Queries, triggers and collision
  events see it as a body; `physics_ragdoll_ignores_dynamic_bodies` lets ragdolls through it. The Lua API is now 1.2.
  See [Docs/Physics.md](Docs/Physics.md).
- **Physics interpolation**: `PhysicalObject:SetInterpolated(true)` (`interpolated` in a file, a box in the inspector)
  draws a dynamic body or a character controller between its last two physics steps, so that it and what follows it
  move smoothly above 60 FPS. `OnFixedUpdate` still sees the pose of the physics, and a script that moves the transform
  teleports the body. Off by default. The Lua API is now 1.3.
- **Gamepads**: up to 4, through GLFW's gamepad mappings. `Inputs.GetGamepadButton`, `GetGamepadButtonDown`,
  `GetGamepadButtonUp` and `GetGamepadAxis` (sticks with a disc dead zone, up positive; triggers 0 to 1), on a given pad
  or the first connected; `IsGamepadConnected`, `GetGamepadName`, `SetGamepadDeadZone`. They follow the Game View's
  focus in the editor as the keyboard does. The Lua API is now 1.4. See [Docs/Input.md](Docs/Input.md).
- **Input actions**: a project declares its actions and their default inputs (keys, mouse buttons, gamepad buttons,
  triggers, a stick's way) in a JSON file its `input_actions` key names. `Inputs.GetAction`, `GetActionDown`,
  `GetActionUp` and `GetActionValue` read them; `GetBindings`, `SetBinding` (which swaps with the slot that held the
  input), `ResetBindings`, `GetPressedInput` and `GetInputName` make a rebinding menu, and the bindings are saved in the
  save folder. The Lua API is now 1.5. See [Docs/Input.md](Docs/Input.md).
- **JSON in C++**: `OvTools::Utils::Json` reads and writes JSON values, for the engine's own files.
- **Input consumption**: `Inputs.Consume(input[, pad])` hides an input from the game's reads, direct or through the
  actions, until it is released, and releases it for the game if it saw it held; `Inputs.ConsumeMouseScroll()` hides
  the frame's scroll, and `Inputs.SetKeyboardCaptured(captured)` every key, for a text field. Every read takes a last
  `includeConsumed` argument, for the code that consumed. The Lua API is now 1.6. See [Docs/Input.md](Docs/Input.md).
- **Text beyond Latin-1**: a font bakes any character it has the first time a text needs it (Greek and Cyrillic in
  Roboto), its atlas growing up to 4096 pixels a side; a character it lacks is still drawn as `?`.
  `Text:GetContentSize()` measures a text. The Lua API is now 1.7. See [Docs/Rendering.md](Docs/Rendering.md).
- **Typed text**: `Inputs.GetTypedText()` gives the characters typed during the frame, in UTF-8, as the keyboard's
  layout makes them (accents, dead keys, AltGr), and `Inputs.GetKeyRepeatCount(key)` the system's repeats of a key held
  down. The Lua API is now 1.8. See [Docs/Input.md](Docs/Input.md).
- **The UI library takes its input**: `DTextEntry` takes the characters typed, any the font has, instead of a US
  layout guessed from the keys, and repeats at the system's rate. The controller keeps from gameplay a click that
  lands on a panel, the wheel over a panel, and the keyboard while a panel has the focus (`SetConsumesInput(false)`
  lets them through). It updates itself, after every `OnLateUpdate`.
- **UI clipping**: a UI element clips what its children draw to its rectangle (`Transform:SetUIClipChildren(true)`,
  `ui_clip_children` in a file, "Clip Children" in the inspector), on a screen or a world space canvas, turned or not;
  a clip inside another shows what both let through. `DScrollPanel` clips its content. The Lua API is now 1.9. See
  [Docs/Rendering.md](Docs/Rendering.md).
- **A Lua standard library**: `Resources/Engine/Libraries/Std`, loaded with `require(":Libraries/Std/Init")`, gives
  games what they all write: `Class`, `Signal`, `Timers`, `Tween`, `Ease`, `Pool` and `StateMachine`. Timers and tweens
  advance by themselves, on game or real time, and what is given an owner ends with that actor. See
  [Docs/StandardLibrary.md](Docs/StandardLibrary.md).
- **Checked components in Lua**: a component reaches Lua as a handle checked on every use, as actors are. One that was
  removed, or whose actor was freed, raises a clear error instead of being read through a dangling pointer;
  `Component:IsAlive()` tests it, and two handles on one component are equal. A component method called on a value
  that is not that component (`light.SetIntensity(2)`) raises an error instead of reading it as one. The Lua API is
  now 1.10. See [Docs/Scripting.md](Docs/Scripting.md).
- **Material blend modes**: a blendable material is combined with what is already drawn as alpha (as before), additive
  or premultiplied (`blend_mode` in a material file, "Blend Mode" in the material editor, `Material::SetBlendMode` in
  C++). A material saved before them keeps blending as alpha. See [Docs/Rendering.md](Docs/Rendering.md#blend-modes).
- **GPU particles**: the `ParticleSystem` component emits particles the GPU draws in one draw per mesh. Each is
  written once at its birth, and the shader works out the rest on the system's clock: rate and bursts, five shapes,
  gravity and drag, size and colour over life, fades, spin, the world's space or the emitter's, game or real time,
  seeds. Billboards by default (`:Shaders/Particle.lofx`, `:Materials/Particle.lomat`), or any model with a shader
  that reads the particles through the new public include `Common/Particles.lofxh`. Scripts burst particles where they
  want with `Emit(count, overrides)`. In the editor: Add Component and Actors > Others > Particle System. The Lua API is
  now 1.11 (`ParticleSystem`, `ParticleShape`, `ParticleSpace`, `Actor:Get`/`Add`/`RemoveParticleSystem`), and the
  shader API 1.1. See [Docs/Particles.md](Docs/Particles.md).
- **Navigation**: `Navigation.Build([settings])` builds a navigation mesh for the current scene at run time, from its
  static colliders (height fields less their holes, mesh colliders, boxes, spheres and capsules, in the collision layers
  given), for an agent of a radius, a height, a step and a slope. `Navigation.FindPath(from, to)` returns a path's
  corners, and whether it reaches the end or stops at the nearest point it can; `FindNearestPoint`, `Raycast` along the
  mesh and `GetRandomPoint` answer the rest. `Navigation.Rebuild(min, max)` builds again the tiles of a box after a door
  shuts or a wall goes up, and `GetDebugGeometry` gives the mesh to draw. The mesh is the scene's, and goes with it. The
  Lua API is now 1.12. It is built with [Recast & Detour](https://github.com/recastnavigation/recastnavigation) 1.6.0
  (zlib licence), a new dependency. On a generated world of 256 m, about 150000 triangles, it builds in about half a
  second, and a path takes 0.2 ms. See [Docs/Navigation.md](Docs/Navigation.md).
- **Animation update mode**: a skinned mesh renderer set to `AnimationUpdateMode.WHEN_VISIBLE` (`SetUpdateMode`,
  "Update Mode" in the inspector, `update_mode` in a file) works its pose out only while a render pass (a view, the
  shadows, a reflection) drew it the frame before (`WasVisible()`); out of sight, its clips' time runs on, a bone read
  from a script is still right, and its attachments keep their place. `ALWAYS`, the default, is the former behaviour.
  `GetPoseEvaluationCount()` and `GetSkeletonUpdateCount()` count the work done. The Lua API is now 1.13. See
  [Docs/Animation.md](Docs/Animation.md#when-the-pose-is-worked-out).
- **Retargeting**: a layer's clips play on a model whose bones have other names, through the layer's bone map
  (`SetAnimationBoneMap({ ModelBone = "ClipBone" })`, `bone_map` in a file), and whose rests turn otherwise: each key is
  carried through the two rests, so that the bone turns in the model's space as the clip's turns in its own. A source
  that cannot play says why, naming the bone (`GetAnimationSourceError`, the warning, the inspector). The same rig plays
  as before, bit for bit. In C++, `OvCore::Animation::Retarget`. The Lua API is now 1.14. See
  [Docs/Animation.md](Docs/Animation.md#clips-on-other-rigs).
- **Look at**: the `LookAt` component turns a chain of bones (the spine, the neck, the head), each its share, towards an
  actor or a point, over the animation: within yaw and pitch bounds, on a critically damped spring, holding its
  direction as the body turns, faded in and out by a weight. In C++, `OvCore::Animation::LookAtSolver`. See
  [Docs/Animation.md](Docs/Animation.md#look-at).
- **Spring bones**: the `SpringBones` component swings chains of bones (hair, capes, tails) as the body moves, in
  groups with their own settings, linked side by side like a cape's columns, against capsules on the body's bones and
  a ground; out of sight it rests, and a jump starts it again from rest. In C++, `OvCore::Animation::SpringSolver`.
  Both apply after the scripts, from the frame's pose, before the bone attachments. The Lua API is now 1.15. See
  [Docs/Animation.md](Docs/Animation.md#spring-bones).
- **Animation graphs**: the `Animator` component plays a JSON file of the project (`.loanim`): parameters (numbers,
  booleans, triggers), layers over each other under a bone mask, states (a clip, clips blended along a parameter in
  step, or nothing), and transitions on conditions, triggers and exit times, with fades that start from the blend they
  interrupt. The skinned mesh renderer samples the graph instead of its own layers, with the same bone matching. A file
  that cannot play says where, with its JSON path. The editor knows `.loanim` files (`EFileType::ANIMATION_GRAPH`):
  the Asset Browser lists them, the inspector picks them, and a rename follows them. In C++,
  `OvCore::Animation::AnimationGraph`, and `Scene::GetRealAssetPath` is public. The Lua API is now 1.16. See [Docs/Animation.md](Docs/Animation.md#animator).
- **Terrains**: a `PhysicalHeightField` can come from a height map, an image of the project of 8 or 16 bits with a scale
  and an offset, which a scene saves and loads (before, a field's heights were lost with the scene). It answers
  `GetHeightAt` and `GetNormalAt` on the physics' triangles, and gives its heights back to Lua (`GetHeights`, a hole as
  `math.huge`). Over a hole there is no height, and the terrain leaves out the triangles the physics leaves out. The
  `Terrain` component draws it in chunks, each at one of up to 4 levels of detail by its distance to the camera, with
  skirts hiding the gaps; its colour comes from a colour map, an image or a colour per sample from a script, on the
  albedo of `:Materials/Terrain.lomat` or any material. In C++, `OvCore::Terrain::Heightmap` and `TerrainMesher`. The
  Lua API is now 1.17. See [Docs/Terrain.md](Docs/Terrain.md).
- **Levels of detail for models**: a `ModelRenderer` takes up to 7 lighter models, each drawn from its distance on
  with the renderer's materials by slot, the distance measured to the centre of the model's bounds rather than to its
  pivot, with a margin against flicker and a bias per renderer (`lods` and `lod_bias` in a file, a list in the
  inspector; `SetLodModels`, `GetLodModels`, `GetLodLevel`, `GetLodError`, `SetLodBias` and `GetLodBias` in Lua). A
  model with bones takes levels with the same bones. In C++, `OvCore::Rendering::LodSelection`. The Lua API is now
  1.18. See [Docs/Rendering.md](Docs/Rendering.md#levels-of-detail).
- **Vegetation**: a `Vegetation` component covers the height field of its actor with models in layers (up to 8),
  each with its density and density map (an image, or weights from a script), scale, random turn, alignment to the
  ground, steepest slope, height range, draw distance, shadows and seed. Each chunk of the field is scattered the first
  time the camera comes within reach, the same for a seed whatever the order, and drawn as one instanced draw whose
  matrices are prepared once (`InstancingDrawableDescriptor::prepared`, `OvCore::Rendering::PrepareInstance`). A
  material whose shader does not declare `INSTANCING` is refused. In Lua, the `Vegetation` usertype (`AddLayer`,
  `SetLayer`, `GetLayer`, `RemoveLayer`, `SetDensityMap`, `GetInstanceCount`, `GetError`) and
  `Actor:Get/Add/RemoveVegetation`; in C++, `OvCore::Terrain::Scatter`. The Lua API is now 1.19. See
  [Docs/Terrain.md](Docs/Terrain.md#vegetation).
- **Lit UI in the world**: a `Text` or an `Image` under a world space canvas can be lit as the scene is, by its lights,
  the shadows it receives and its fog (`lit` in a file, "Lit" in the inspector, `SetLit` and `IsLit` in Lua;
  `DPanel:SetLit` and `DLabel:SetLit` in the UI library). It is drawn among the transparent surfaces with a copy of the
  host's lit material (`:Materials/TextLit.lomat`, `:Materials/ImageLit.lomat`, through
  `UIResourceRegistry::Definition`), the elements of a canvas in the order of the hierarchy
  (`SceneDrawableDescriptor::sortPosition`). A screen space canvas stays unlit. The Lua API is now 1.20. See
  [Docs/Rendering.md](Docs/Rendering.md#lit-ui-in-the-world).
- **Localization**: translation tables, one JSON file per language in the folder the project's `translations` key
  names, with a `default_language` (two keys the editor adds to older projects and shows in the project settings).
  Texts with `{name}` parameters and plural forms chosen by `count` after CLDR's rules (English, French, Spanish,
  Italian, Portuguese, Russian, Ukrainian, Polish, Czech, Arabic, Hebrew, Japanese, Chinese and more), a missing text
  taken from the default language then shown as its key and warned once, and fonts a language stands for others. The
  language starts as the player's saved choice (`language.json`), else the system's, else the default one. In Lua, the
  `Localization` table (`Get`, `Has`, `GetLanguage`, `SetLanguage`, `GetLanguages`, `GetDefaultLanguage`, `GetFont`,
  `GetRevision`), `Text:SetTextKey` and `GetTextKey` (`text_key` in a file, "Text Key" in the inspector), and
  `DLabel:SetTextKey` in the UI library; in C++, `OvCore::Localization`. The Lua API is now 1.21. See
  [Docs/Localization.md](Docs/Localization.md).
- **Sounds without an audio device**: on a machine without one, the sounds play on SoLoud's null driver, mixed and
  discarded, so that they play, end and loop as with a device; `OvGame --audio null` does the same on a machine that
  has one. In Lua, the `Audio` table (`GetDriver`, `GetVoiceCount`); in C++, `AudioEngine(EDriver)`, and `Mix` for a
  test to hear what is played. FLAC files are sounds. The Lua API is now 1.22. See [Docs/Audio.md](Docs/Audio.md).
- **Audio buses, sounds played once and the attenuation of a source**: the project names its buses (`audio_buses`,
  `Music,Effects,Interface,Ambience` by default, 8 at most; a key the editor adds to older projects and shows in the
  project settings), each with a volume beside the Master's (`Audio.GetBuses`, `Audio.SetVolume`, `Audio.GetVolume`).
  A source plays on a bus (`SetBus`, `bus` in a file, a list in the inspector), draws its pitch at random
  (`SetPitchVariation`), and fades by a model (`SetAttenuationModel` and the `AttenuationModel` enum: none, inverse,
  linear, exponential), a rolloff (`SetRolloff`) and a maximum distance (`SetMaxDistance`), which the inspector draws.
  Sounds played once overlap without a source (`Audio.PlayOneShot(sound, options)`) or from one, following it
  (`AudioSource:PlayOneShot`); one too far to be heard ends at once. Stopping a game in the editor stops them and sets
  the volumes back to 1. In C++, `AudioEngine::SetBuses`, `PlayOneShot`, `VaryPitch`, `ResetVolumes`,
  `OvAudio::Settings::AttenuationSettings` and `ProjectSettings::ReadAudioBuses`. The Lua API is now 1.23.
- **The game's end, for scripts**: `Events.AddQuit(callback[, owner])` calls a function once as the game ends, its scene
  still current: a built game quitting or closed, the end of `--frames`, a game stopped in the editor or the editor
  closed during one. A module writes there what it kept for later (a save). In C++, `ScriptEngine::NotifyQuit`. The Lua
  API is now 1.24.
- **Versioned saves**: the standard library's `SaveFile` keeps a file of the save folder in an envelope with the version
  of its shape (`{"version": n, "data": ...}`), migrates an older file from version to version by the game's
  migrations, and sets aside a file it cannot use (`<name>.broken.json`, `<name>.v<n>.json`, newer than the game) with a
  warning, the defaults standing until the next write. A write asked for again and again is made once (`Schedule`,
  `Flush`, `FlushAll`), and what waits is written as the game ends. A file without the envelope is version 0. In C++,
  `OvCore::Helpers::VersionedSave`. See [Docs/Saving.md](Docs/Saving.md#versions).
- **More Behaviour property types**: vectors (`Vector2`, `Vector3`, `Vector4` defaults), colours (`Color(r, g, b, a)`,
  a `Vector4` to the script), enumerations (`Enum({ ... }, default)`, the chosen string) and lists
  (`List("number" | "string" | "bool", { ... })`, a plain table), each with its inspector widget and its type in
  prefab and scene files. The Lua API is now 1.25 (`Color`, `Enum`, `List`).
- **Undo and redo in the editor**: Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z, and an Edit menu that names the edit. An edit is
  what the inspector or the gizmo changed in the selected actor, one per gesture, or an operation on the scene's
  structure (create, delete, duplicate, paste, rename, move in the hierarchy, prefabs). The material editor has edits
  of its own. The last 200 edits are kept, at most 128 MB. In C++, `OvCore::SceneSystem::SceneHistory`, on
  `OvTools::Utils::StateHistory`. See [Docs/Editor.md](Docs/Editor.md).
- **Unsaved changes**: the editor's title ends with `*` while the scene has changes that are not saved, and the editor
  asks whether to save them before a new scene, another scene, or closing.
- **Lost's file names**: projects, scenes, prefabs, materials, shaders, shader includes and animation graphs are
  `.loproject`, `.loscene`, `.loprefab`, `.lomat`, `.lofx`, `.lofxh` and `.loanim`. Overload's names are still read as
  the same file types, a file asked for by one name is found under the other, and what the editor makes has the Lost
  name: a new scene, prefab, material, shader, project, and Save As. See [Docs/AssetFormats.md](Docs/AssetFormats.md).
- **Format versions**: a project, a scene, a prefab, a material, an animation graph and an asset's metadata are written
  in version 1 (`format_version=1`, `<root version="1">`, `"version": 1`). A file without a version is version 0 and
  reads as before; a file of a newer version is refused with an error that names it, and a newer project is not opened
  (OvGame ends with exit code 1).
- **Converting a project to the Lost formats**: File > Convert Project to Lost Formats renames each file of a project
  under one of Overload's names, its project file included, and changes the references to it and to the engine's
  resources; in Lua scripts, the strings that are exactly such a path, each line listed in a report
  (`LostFormatsConversion.txt`). In C++, `OvCore::Helpers::FormatConversion`.
- **Create > Animation Graph** in the asset browser: a graph of one layer and one empty state, opened in the graph
  editor.
- **The animation graph editor**: a panel that edits a graph on a canvas, its states in boxes and its transitions in
  arrows, with the layers, the parameters, the state and the transition chosen beside it. It writes the file in the
  documented layout and keeps its boxes' positions and the model of its clip lists in the `editor` member; says, with
  the JSON path, why a graph would not play as it is edited; has edits of its own (Ctrl+Z while it has the focus) and
  the unsaved question before another graph or closing; reloads the animators that play the graph on Save; and, while
  the game plays, follows the selected actor's animator: its states, its fades and its parameters. Opened from the
  asset browser, Create > Animation Graph and the Animator's "Edit Graph". In C++, `OvCore::Animation::GraphDocument`
  reads and writes a graph as it is edited, and `AnimationGraph::GetTransitionProgress` and `GetActiveTransition`,
  `CAnimator::GetGraph`, show a graph as it plays. See [Docs/Animation.md](Docs/Animation.md#the-graph-editor).
- **Packages** (`.lopak`, version 1): a project's files in one file, each compressed with deflate when that makes it
  smaller, with a manifest (the Lost version, the `project_id`, a hash of the content), a CRC-32 for the index and for
  each file, and the same bytes for the same files. Not encrypted. In C++, `OvTools::Filesystem::PackageBuilder` and
  `PackageReader`. See [Docs/Packages.md](Docs/Packages.md).
- **LostPack**, a tool built with the engine: `pack`, `list`, `verify` and `extract` a package.
- **A game reads its assets from packages**: `OvGame` mounts `Data/User/Assets.lopak` and `Data/Engine.lopak` when they
  are there (the package of a folder, next to it, with `--project` and `--engine` too), and every asset it reads goes
  through `OvTools::Filesystem::VirtualFileSystem`: a mounted package first, then the disk. A package that cannot be
  read stops the game with exit code 1. `Tests/run_game_checks.sh --packed` runs the checks from packages.
- **A build writes packages and prepared models**: the editor's build writes `Data/User/Assets.lopak`, every asset of
  the project, and `Data/Engine.lopak`, without the engine's editor-only files. Each model is written as a prepared
  model (`<model>.lomodel`, see `Docs/AssetFormats.md`), its import, which the game loads without importing the model
  again; its file is left out. **Packages** in Project Settings > Build (`build_packages`) turns them off, for folders
  as before. `OvEditor --build <project> <folder> [--type <type>]` builds a game without a window, and
  `Tests/run_game_checks.sh --built` runs the checks in a game the editor builds. See `Docs/Building.md`.
- **World values for every shader**: `PostProcessStack:GetWorldSettings` and `SetWorldSettings` hold the world's
  weather and daylight (`WorldSettings`: `WindStrength`, `WindSway`, `WindTravel`, `Wetness`, `Daylight`, `Snow`,
  `Flash`, `Night`), which the engine buffer carries to every shader as `ubo_Weather` and `ubo_Sky`. They are not
  saved with the scene: a script sets them. Without a stack, the defaults (a light breeze, dry, by day, no snow). The
  Lua API is now 1.33 and the shader API 1.3. See [Docs/Shaders.md](Docs/Shaders.md#the-world).
- **Textures made from Lua**: `Resources.CreateTexture(path, width, height, options)` makes a texture, in RGBA or one
  byte a pixel (`Format = "Red"`), registered under a path that needs no file, or made again there in place;
  `Texture:SetPixels(x, y, width, height, bytes)` writes a region of it from a binary string, rows from the top of the
  image. A texture tells its path and size (`GetPath`, `GetWidth`, `GetHeight`), and `Material:Get` and `Set` read and
  set it on a `sampler2D`. `baregl::Texture::UploadRegion` writes a region of a 2D texture. The Lua API is now 1.34. See
  [Docs/Rendering.md](Docs/Rendering.md#textures-made-from-lua).
- **Two-bone IK**: the `TwoBoneIK` component bends named chains of three bones (arms, legs) so that their tips reach
  a target, an actor or a point, over the animation: towards a hint (an elbow out, a knee forward) or in the plane the
  animation gives the chain, the tip taking the target's rotation, with an offset in the target's space, weights for
  the whole, the position, the rotation and the hint, faded in and out, a softness that slows the reach before the
  chain straightens. Targets riding a bone are placed first, without a frame of lag; a chain that cannot be solved
  keeps the animation's pose and says why. It applies after the looks and before the spring bones. In C++,
  `OvCore::Animation::TwoBoneIKSolver`; the editor's actor field is `GUIDrawer::DrawActor`. The Lua API is now 1.35.
  See [Docs/Animation.md](Docs/Animation.md#two-bone-ik).
- **Driven ragdolls**: `StartRagdoll(parts, velocity, { Driven = true, Strength, RootStrength })` starts a ragdoll that
  stays animated: motors pull each joint towards the rotation the pose gives it and the root towards where the pose puts
  it in the world, the pose of the clips, the scripts and the constraints. The body takes a shove and comes back, sags
  as it weakens, and falls when its root lets go; the constraints apply over the physics, so that two-bone IK keeps the
  hands on their grips while the chest is pushed. `SetRagdollStrength(strength[, bone])`, for every part or a bone's
  and those below it, `SetRagdollRootStrength`, `IsRagdollDriven`, and to read the body back
  `GetRagdollCenterOfMass`, `GetRagdollPartVelocity` and `GetRagdollRootOffset`. The targets are taken at the frame's
  time, and the bodies drawn at it; while it drives a ragdoll, the pose is worked out at every frame, whatever the
  renderer's evaluation rate. In C++, `OvPhysics::Entities::Ragdoll::SetDriven` and its strengths and targets, and
  `PhysicsEngine::GetTimeSinceStep`. The Lua API is now 1.36. See [Docs/Physics.md](Docs/Physics.md#driven-ragdolls).
- **Text assets from Lua**: `Resources.GetText(path)` returns a file of the project's assets, or of the engine's with
  `:` in front, as a string, from a package as from the disk, or `nil` and why. With `Json.Decode`, a project keeps its
  data in JSON files its scripts and its tools both read. In C++, `LuaScriptEngine::ReadText`. The Lua API is now 1.37.
  See [Docs/Scripting.md](Docs/Scripting.md#the-lua-sandbox-and-modules).
- **`OvGame --frame-time <seconds>`**: every frame lasts this long in the game, whatever the time it takes, so that a
  test measures the same on a slow machine and on a fast one. `Clock::SetFixedDeltaTime` does it, and the in-game
  checks run with it.
- **Joints made for what they carry**: `JointLoad` in the drive of `SkinnedMeshRenderer:StartRagdoll` makes each motor
  of a driven ragdoll for the parts below its own too, up to that many times its own part's inertia, for a running body
  to keep to its pose. 1 by default, as before. In C++, `Ragdoll::SetJointLoad`. The Lua API is now 1.38.
  See [Docs/Physics.md](Docs/Physics.md#driven-ragdolls).
- **Joints that bend as real ones do**: a part given to `SkinnedMeshRenderer:StartRagdoll` may have a `Rest`, the middle
  of its joint's range, and a `SwingAxis` with a `SwingAcross`, for a knee or an elbow to bend about one axis and one way.
  Without them, the limits stand all around the pose the ragdoll starts in, as before. In C++,
  `RagdollPartSettings::restRotation`, `swingAxis` and `swingAcrossLimit`. The Lua API is now 1.39. See
  [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **Driven joints hold their range**: a light part that a heavy one falls on, such as a hand under a trunk, was thrown far
  past the end of its range. The joints of a driven ragdoll now take eight passes at each step to come back together.
- **A capsule along a direction**: a part of a ragdoll without a bone at its end may have a `Direction`, for the capsule of a
  head not to lean as its neck does. In C++, `RagdollPart::direction`. See [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **A ragdoll that changes layer**: `SkinnedMeshRenderer:SetRagdollCollisionLayer` puts a running ragdoll, or a part and
  those below it, on another collision layer, for a body that stands to go through what the same body falls on. In C++,
  `Ragdoll::SetPartLayer`. See [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **A ragdoll whose joints tighten**: `SkinnedMeshRenderer:SetRagdollRange` leaves the joints of a running ragdoll, or
  that of a part and those below it, a share of their range, for a body to stiffen or to fall within what real joints bear.
  In C++, `Ragdoll::SetPartRange`. See [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **Ragdolls solved as finely as needed**: `SkinnedMeshRenderer:SetRagdollIterations` sets how many times the solver goes
  over a ragdoll's joints at each step, for them to give less under a heavy blow. In C++, `Ragdoll::SetIterations`. See
  [Docs/Physics.md](Docs/Physics.md#driven-ragdolls).
- **Ragdolls that weigh what they are told**: `KeepMasses`, in the third argument of `SkinnedMeshRenderer:StartRagdoll`, has
  each part weigh its `Mass`, for hands and feet as light as real ones. By default the masses are evened out along the
  limbs, as before. In C++, the last argument of `PhysicsEngine::CreateRagdoll`. See
  [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **Two-bone chains with a hinge**: `hingeAxis`, among the settings of a `TwoBoneIK` chain, is the axis its middle bone turns
  about, for a knee or an elbow to bend as it does whatever the pose. Without it, a limb that is nearly straight takes any
  plane, and the hint twists it. In C++, `CTwoBoneIK::Chain::hingeAxis` and `TwoBoneIKInput::hingeAxis`. The Lua API is now
  1.40. See [Docs/Animation.md](Docs/Animation.md#two-bone-ik).
- **The rest of that hinge**: `hingeRest`, in the same settings, is the rotation the middle bone turns from, as a straight knee
  has it. What else the pose has it do, a lean or a twist that the physics leave in a knee, goes. In C++,
  `CTwoBoneIK::Chain::hingeRest` and `TwoBoneIKInput::hingeRest`. The Lua API is now 1.41.
- **Bodies pushed at a point, and turned by a torque**: `PhysicalObject:AddForceAtPoint` and `AddImpulseAtPoint` push a body
  where they are given and turn it as well, `AddTorque` and `AddAngularImpulse` turn it alone, and `GetTorqueFor` tells the
  torque that gives it an angular acceleration, for a script to hold it with a bounded strength. The same names in C++, on
  `CPhysicalObject` and `PhysicalObject`. The Lua API is now 1.42. See [Docs/Physics.md](Docs/Physics.md#moving-bodies).
- **What the parts of a ragdoll carry**: `SkinnedMeshRenderer:SetRagdollLoads(bone, { { Mass, Position }, ... })` fixes masses
  to the part of a bone while the ragdoll runs, a vest or a pack. The part weighs them, its centre of mass goes towards them,
  and it is harder to turn as they are far from it. In C++, `OvPhysics::Entities::Ragdoll::SetPartLoads` and
  `CSkinnedMeshRenderer::SetRagdollLoads`. The Lua API is now 1.43. See [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **Examples**: five projects in `Examples` (HelloLost, Physics, Character, Outdoors and Menu), made of the
  engine's own models and fonts, each with a README and a screenshot. `Tests/run_examples.sh` runs every scene of
  each for a few frames with no error allowed, and the Linux CI runs it.
- **A documentation site and tutorials**: <https://lost-things-studio.github.io/Lost/> gathers the manual, five
  tutorials in `Docs/Tutorials` (from a first scene to a shipped game), the examples, the UI library's pages and a Lua
  API reference generated from `Resources/Engine/Lua` (`Tools/Docs/lua_api.py`). `Tools/Docs/build_site.py` assembles
  it from the repository's own Markdown, and the `Docs` workflow builds it on each pull request, failing on a broken
  link, then publishes it and mirrors it to the wiki from `main`. See [Docs/Site/README.md](Docs/Site/README.md).
- **Releases on GitHub**: a tag `v<version>` that matches `VERSION.txt` attaches the editor for Windows and Linux,
  and the examples (`Lost-<version>-Examples.zip`), to its release, made as a draft when it has none yet. See
  [CONTRIBUTING.md](CONTRIBUTING.md#releasing).

### Changed

- **The editor's Help menu** opens the repository under its name `Lost-Things-Studio/Lost`, the documentation site
  (**Documentation**, which replaces **Manual**), the new issue forms (**Bug Report**, **Feature Request**) and the
  Discussions (**Questions**). The issues take forms for a bug, a feature and the documentation, and `SECURITY.md`
  says how to report a security problem privately.
- **Lost's own icon and name**: the editor, and a game whose project sets no `window_icon`, show Lost's compass
  (`Textures/Lost.png`, and the Windows executables' icons); the Project Hub's title and the editor's messages say
  Lost. `Textures/Overload.png` stays among the engine's resources for the projects that use it. The logo's files
  are in `Docs/Images`.
- **A build that fails says why and leaves nothing behind**: the game executable of the build type and the start scene
  (under either name of its format) are checked before anything is written, the message box gives the reason, and a
  failed step no longer goes on to the next one.
- **Behaviours run in their declared order**, the order of the prefab or the scene file, for every callback.
- **The Lua state is kept across scene changes**: removing a Behaviour no longer rebuilds it, so modules and what they
  hold survive `Scenes.Load`. The editor still rebuilds it on play and on stop.
- **A Behaviour's script is compiled once** per Lua state and run for each Behaviour, which still gets a table of its
  own.
- **Actors are found by GUID in constant time**: a scene keeps its actors in a map by GUID.
- **Lua holds actors as checked handles**: a destroyed actor raises an error when used, `IsAlive()` tests it;
  `FindChild` and `GetParent` return `nil` when there is none; `GetChildren` and `FindActorsBy*` return plain tables.
- **Game input in the editor**: the game reads keys, clicks, scroll and the mouse lock only while the Game View has
  the focus; F5 starts and stops play, and Escape belongs to the game.
- **A minimized window** keeps the game running; only drawing stops.
- **Ragdolls collide by their layer**: their bodies are on `physics_ragdoll_layer` (15 by default). Going through
  dynamic bodies is now the project option `physics_ragdoll_ignores_dynamic_bodies`, off by default. A project that
  relied on it sets it to `true`.
- **Text texture coordinates are in atlas pixels**: a custom text shader divides them by
  `textureSize(u_FontAtlas, 0)`, as `Text.lofx` does, so that a growing atlas moves no glyph.
- **The UI controller updates itself**: a `controller:Update(deltaTime)` from a Behaviour now changes nothing after
  the frame the controller is created in, and can be removed. Panel callbacks run after every `OnLateUpdate`; a
  gameplay script that read clicks meant for the UI no longer sees them.
- **Skinned poses are worked out on demand**: a layer's settings (`SetLayerWeight`, `SetTime`, `SetAnimation`,
  `SetLayerMask`, `Play`, `Stop`…) and bone writes (`SetBoneLocalRotation`…) only mark the pose; it is worked out once,
  when a script reads a bone or after the scripts, before bone attachments are placed. Calls keep their order: a bone
  written after a setting stays written. A bone write fell from about 2.6 µs to 0.5 µs, a weight from about 17 µs (a
  whole pose each time) to a mark.
- **Maths values cost scripts less**: `Vector2`, `Vector3`, `Vector4`, `Quaternion`, `Matrix3` and `Matrix4` have no
  `__gc` any more. They own nothing, and the garbage collector called into the engine for each of them, thousands of
  times a frame. An operation that makes one costs 18 to 45 % less, and the memory is free a collection sooner.
- **No audio device is a warning, and the sounds still play**: the audio engine logs a warning, no longer an error,
  when it cannot open a device, then plays the sounds on the null driver. Before, it played none, each logging a
  warning.
- **Up to 64 sounds are heard at once**, the loudest, instead of 16.
- **A sound in the world fades no more past its source's maximum distance**, 500 metres by default, where it faded
  without end: a source of an older scene, exponential from its threshold, keeps there a five-hundredth of its volume.
- **The engine's and the editor's resources have Lost's names**: `:Shaders/Standard.lofx`, `:Materials/Default.lomat`,
  `Common/Fog.lofxh`... A project or a script that names them by Overload's names still finds them.
- **Files are written in a fixed order**: a material's uniforms and features, and an INI file's keys (a project, an
  asset's metadata, the editor's settings), are written sorted by name. They came in a map's order, which could differ
  from one save to the next.
- **The import dialogs** show `.gltf` models, and shaders under both names.
- **zlib is its own library** (`Dependencies/zlib`, 1.2.13), which Assimp and the packages share. It was built inside
  Assimp's.
- **Unreadable properties are reported**: a property written in a file with an unknown type (`type="boolean"`) is
  logged as an error, and one whose type the script no longer declares as a warning. Both were ignored silently.

- **A sound's data is any SoLoud sound**: `OvAudio::Resources::Sound::audioData` is a `SoLoud::AudioSource`, a
  `WavStream` for a long sound and a `Wav` otherwise; its length is `Sound::GetLength()`. `AudioSource::Update` takes
  the frame's step, from which it measures its velocity.

### Removed

- Bullet3, replaced by Jolt Physics.
- **Constructors no script could use**: `Scene.new`, `PhysicsHit.new`, `RaycastHit.new` and `AssetRef.new`, made by
  sol on its own, are gone. A scene, a hit or a ray's result come from the engine; an asset reference from `Model()`,
  `Prefab()` and the like.

### Fixed

- **An actor property may name an actor written further down its scene**: a Behaviour's reference to an actor that
  comes after it in the scene file came out `nil` when the scene loaded, as the scene read its actors one at a time. In
  a scene saved by the editor, that is any actor made after the one holding the reference. Every actor now gets its
  GUID before any is read, as in an instantiated prefab.
- **Building on Ubuntu 24.04 with libstdc++ 14**: Clang 18 stopped on the actors' Lua bindings, "instantiating fold
  expression with 264 arguments exceeded expression nesting limit of 256".
- **A driven ragdoll's bones keep their lengths**: each part was drawn where its body stood, and a joint the physics
  left apart, under a shove or in a fast motion, showed as a stretched or a shortened limb, by centimetres; an IK chain
  over it could then fall short of its target. Each part is now drawn at its joint, turned as its body is.
- **A ragdoll's short parts sank into the ground**: a part about as long as it is wide, such as a head, was a capsule with
  next to no straight part. The physics took its contacts on its side even as it stood on its end, and a hard fall left
  it in the ground by up to its radius. It is now a ball. See [Docs/Physics.md](Docs/Physics.md#ragdolls).
- **A destroyed actor's callbacks**: an actor destroyed in the middle of a frame still had its update, collision and
  trigger callbacks called until the end of it, while its handles already failed: `self.owner:GetTransform()` logged
  "attempt to use a destroyed actor". They are no longer called; `OnDisable` and `OnDestroy` still are.
- **A script that does not load no longer ends the game**: a scene with a behaviour whose script raised an error as it
  loaded, or could not be read, crashed the game when the scene started. The error is logged once, and the scene goes on
  without that behaviour.
- **`Application.Quit` as the first scene starts**: asked for in its `OnAwake`, `OnEnable` or `OnStart`, it was lost, and
  the game went on. The game now closes before its first frame.
- **`OvGame --project .`**: a project named by a path holding `.` or `..` had every module refused, "outside of the
  assets folders". The path is now made plain, as the engine's is.
- **`OnFixedUpdate` is given the time the physics simulated**: a whole number of steps of 1/60 s, in the game and in
  the editor. It was given the frame's time, whatever the steps: above 60 FPS, a frame that stepped once gave less
  than a step, the frames without a step leaving their time out, so that a script adding up its time fell behind the
  physics; below, a frame's time was no whole number of steps. `PhysicsEngine::Update` returns that time (0 when it
  makes no step) instead of whether it stepped.
- **A hit's vectors are copies**: the `Point` and `Normal` of a `PhysicsHit`, and the `ResultObjects` of the former
  `Physics.Raycast`, were references into the result. A script that changed one changed the result, and one kept after
  the result was collected read freed memory.
- **SoLoud's Doppler effect turned the right way round**: it lowered the pitch of a sound coming closer and raised
  that of one going away, and its divisor could reach zero. Unheard until now, every velocity being zero; each speed is
  now held within half the speed of sound, the pitch within three times its own.
- **Seeking a streamed sound**: SoLoud took every stream for an OGG when it sought in it, and handed stb_vorbis a WAV's,
  a FLAC's or an MP3's decoder. Each type now seeks in its own decoder.
- **A minimized game or editor no longer keeps the processor busy**: nothing drawn, no buffer swap paced the loop.
  The game now waits the rest of a frame at 60 frames a second, going on unseen; the editor stops drawing its views
  and panels, a game playing in it going on too.
- **A game or an editor that cannot open its window says why and quits** with exit code 1 (no display, no OpenGL 4.5:
  GLFW's own reason in the log). Before, the game aborted and the editor quit without a word.
- **The editor's hierarchy stops listening as it goes**: the scene and its actors, destroyed after the editor, called
  it after it was gone.
- **The frame info counts the primitives of each draw's mode**: triangles, strips, fans, lines and points, and a mesh
  without indices by its vertices. Before, every draw counted its indices by threes.
- **A low sun's shadows reach all round the camera**: a directional light whose shadows follow the camera now draws
  them in a box centred on the camera, standing back from it along the light. The box stood above the camera, so the
  lower the sun, the more the shadows on its side were cut short.
- **Destroyed actors are freed in a built game**: `OvGame` collects them at the end of each frame, as the editor did.
- **A game window larger than the screen is reduced**: halved until it fits the work area, as the warning says.
  Before, the warning gave the project's size and the window kept it.
- **`ReflectionProbe:RequestCapture()` without its argument**: the argument `forceImmediate` is optional, as its
  definition and the C++ say. The binding required it, so a call without it raised an error in a Debug build and read
  an undefined value in a Release build.
- **World space UI behind the scene**: a world space canvas is depth-tested against the scene, as
  `Libraries/UI/Docs/WorldSpace.md` says, so a wall in front of it hides it. The depth test it asked for was lost
  when its drawables were prepared for the UI pass, and it was drawn over everything.
- **Culling of mirrored models**: a model with a negative scale is culled where it is drawn. Its bounding sphere goes
  through the world matrix, where the decomposed scale and rotation lost the mirror's sign, and its radius follows
  the largest scale (a scale of -2 on X counted as 0 before).
- **Callbacks when a scene goes**: on a scene change, on quitting and when play stops in the editor, every actor
  receives `OnDisable` and `OnDestroy` while its scene is still the current one, then the actors are deleted. Before,
  the scene was already gone during these callbacks, and any actor handle used there raised
  `ActorRef: no active scene`.
- **Actor references inside a prefab survive instantiation**: an actor property that names another actor of the same
  prefab now names that actor's instance, after Revert to Prefab in the editor too. Before, every instance got new GUIDs
  and such a property came out `nil`.
- **An actor property's GUID may have blanks around it**: a scene or a prefab edited by hand reads it. A text that is
  no GUID references no actor.
- **The editor completes a project file instead of resetting it**: a project file lacking a setting gets that setting's
  default and keeps all its other values. Before, one missing key reset every setting (`start_scene` emptied,
  `executable_name` back to `Game`, which also moved the save folder). The Reset button of Project Settings sets the
  editor's settings back to their defaults and keeps the file's other keys.
- **The save folder's entry limit counts new folders**: a write that makes folders on the way to its file counts them
  against `storage_max_entries`. Before, it counted the file only, so the folder could hold up to three entries too
  many.
- **A destroyed physics engine stops listening for new bodies**: a body made after an engine was destroyed reached it
  in freed memory. The game and the editor keep one engine, so only a program that makes several, such as the tests,
  could meet it.
- **`Component` methods on lights and bodies**: `GetOwner()` and the other `Component` methods answer on a
  `PointLight`, a `SpotLight`, a `DirectionalLight`, the ambient lights, a `PhysicalBox`, a `PhysicalSphere` and a
  `PhysicalCapsule`. Their usertypes named only their direct base, so these methods were `nil` on them.
- **Sounds in the world are heard on their side**: the listener heard behind its actor, so a sound on the left of a
  camera's picture was heard on the right. It now hears along its actor's forward, with its up, and from the start: a
  sound played before the first update no longer begins on the other side.
- **Sounds in the world faded twice over**: SoLoud applied a source's attenuation to its channels and again to its
  volume, so that a sound twice as far as its attenuation threshold was a quarter as loud instead of half, and one four
  times as far a sixteenth instead of a quarter. It is applied once (one line of `Dependencies/soloud`, marked).
- **Resuming leaves paused what the game paused**: after the editor's pause, resuming a game played again every paused
  source, those the game had paused included. A game stopped while paused left the audio suspended for the next one.
- **A sound file that cannot be read gives no sound**: `Resources.GetSound` returns `nil`, as its definition said, with
  a warning naming the file. Before, it gave a sound that played nothing.
- **A sound made spatial or flat while it plays** plays on from where it was. Before, the change waited for the next
  `Play`.
- **A maths argument that is not one raises an error instead of crashing**: in a Release build, sol reads its
  arguments unchecked, so that a binding taking a `Vector2`, `Vector3`, `Vector4`, `Quaternion`, `Matrix3` or
  `Matrix4` read whatever it was given as one. `nil`, a table such as `{ x = 0, y = 0, z = 0 }` or a number crashed
  the game (`Physics.Raycast(nil, ...)`, `Transform:SetLocalPosition({ ... })`), and another maths type was read as
  this one, out of bounds for a smaller one (`Matrix4.Transpose(Matrix3.new())`). It now raises an error in Lua's
  words, `bad argument #2 to 'Distance' (Vector3 expected, got table)`, as a Debug build refused such values already.
  The self of an operator or a field is checked to be a userdata, so that `nil + v` and a table given a vector's
  metatable are refused too. A maths argument costs a read of its metatable, about 30 ns; a field, next to nothing.
  See [Docs/Scripting.md](Docs/Scripting.md).
- **A transform read without UI data stays without**: reading its clip setting gave UI data to every transform read
  from a file, so that a scene saved again wrote UI fields for each of its actors, and an actor read anew by Revert to
  Prefab kept the UI data it had.
- **The UI library's buttons answer a click**: the controller consumes the click it gives a panel, and `DButton` read
  the mouse as gameplay does, so it saw the button up at once and never clicked. Every input read of the library now
  takes what the UI consumed, and a test holds it to that.
- **A UI controller updated by hand is updated once a frame**: in the frame after its creation, a Behaviour's
  `controller:Update` and the controller's own update both ran, so its panels thought twice and a key typed then was
  typed twice.
- **A tween whose curve or values fail stops alone**: its ease and its interpolation run inside the protected call,
  as its `onUpdate` did. Before, such an error stopped the whole advance, and the tweens after it that frame.
- **A tween ends on the frame a timer as long fires**: a tween counted its end within a millionth of its own length,
  a timer within a microsecond. When the steps added up to a fraction of a microsecond short of the end, the timer
  fired while the tween had one frame to go. Both now count it in seconds.
- **A whole number property stays an integer**: every Behaviour property reached the script as a float (`32.0` for
  `nCount = 32`), which a function taking an integer refuses in a Debug build ("not a numeric type that fits exactly
  an integer"). A property keeps the kind of the script's own value.
- **`Std.Timers.Clear()` and `Std.Tween.Clear()` from a callback** stop every timer and tween, those being advanced
  included. Before, the ones still to be advanced that frame went on.
- **An event's owner**: `Events.AddUpdate`, `AddLateUpdate` and `AddQuit` take an actor or a Behaviour's table (its
  actor), and raise an error for any other owner. Before, a Behaviour's table, or a mistake, was taken for no owner,
  and the callback outlived its actor.
- **An animator plays again once its renderer is back**: its skinned mesh renderer removed then added, it never read
  its graph again.
- **An exit time past 1 on a state that does not loop** is reached as the state ends. Such a state holds at its end, so
  the transition never left.
- **An animator's layer index** that is not a whole number, or endless, raises an error; a whole one past the layers
  names none. Before, it was cut to a whole number, and an endless one was undefined.
- **The bones a look at or spring bones turned go back to the animation** once the scene's last of them is removed.
  They stayed turned, as the step that lets them go was skipped without any.
- **A burst at the cycle's duration** comes as the cycle ends. Its time was never reached.
- **`Emit` with a position or a direction on a local system scaled to nothing** leaves them out. It raised an error, as
  the emitter's space has no inverse.
- **A change of a particle system's space clears its particles**, whose places were in the other space and would have
  jumped.
- **A source changed while the editor pauses the game** (its bus, or spatial or flat) plays again on resuming. It
  started again paused, as a new voice the suspension did not know, and stayed silent.
- **Interpolation over a frame of several steps** moves a body between the last two. It moved from the pose before
  the first, so that at a low frame rate a body was drawn up to several steps behind, by a share that changed with
  each frame.
- **An interpolated body made again** (its scale changed) goes on from where the physics has it. It started again from
  where it was drawn, a share of a step behind.
- **Reset keeps the project's content**: `input_actions`, `translations`, `default_language` and `audio_buses` stay,
  as `project_id` does. Reset emptied them, which left the game without its actions, its texts and its buses.
- **A translations folder that cannot be read through** is read as far as it goes, with a warning. The walk could raise
  an exception the engine did not catch.
- **A save file whose size cannot be read** counts as an entry and adds nothing to the folder's total. Its size read
  as the largest number, so every write was refused as "storage full".
- **A scene made in the asset browser** no longer becomes the path of the scene open. It did, so that the next save
  of the open scene wrote over the new file.
- **An editor action that delays another** while the delayed actions run no longer changes their list as it is gone
  through. The new action waits for the next frame.
- **A vegetation layer's seed** is read exactly, up to 4294967295, and a larger one raises an error. It was read as a
  float, which rounds every seed past 16777216, and 4294967296 passed.
- **A game's output sent to a file or a pipe on Windows** gets there. A release build wrote it to the terminal it was
  started from instead, and the file stayed empty.
- **A crowd of ragdolls no longer ends the game**: a step of the physics worked in 10 MiB set aside, and aborted without a
  word when its bodies and joints took more, from some 150 ragdolls of 16 parts. It now takes what it lacks from the heap.
- **Contacts left out are told**: a step that meets more than the 20,480 it can hold logs an error, once. Bodies went
  through one another without a word. See [Docs/Physics.md](Docs/Physics.md#how-much-a-step-holds).

[Unreleased]: https://github.com/Lost-Things-Studio/Lost/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/Lost-Things-Studio/Lost/releases/tag/v0.1.0
