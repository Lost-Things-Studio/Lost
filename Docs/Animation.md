# Animation

## Bones

- `GetBoneIndex(name)`, then `GetBoneGlobalPosition/Rotation/Scale(index)`, return values in the model's own space,
  and `nil` until the first pose. Convert them to world space through the model's actor.
- Writing a bone (`SetBoneLocalPosition/Rotation/Scale`) only marks the skeleton: a thousand writes in a frame work it
  out once (see [When the pose is worked out](#when-the-pose-is-worked-out)).
- A mesh hung on a bone without skin weights (a helmet, a hood) follows that bone: the importer binds it to its nearest
  bone ancestor.
  - Under a node that a clip of the same file moves but that is not a bone (a lid on a hinge, a blade on a pivot), the
    mesh follows that node: the importer gives the node a bone of its own, after the model's other bones, so their
    indices stay the same. A node whose track only holds its rest is not counted as moving.
  - That bone hangs under a bone of the rig, so a clip of another rig without the node still plays: the node keeps its
    rest.
  - A mesh with no bone above it stays static, even under a moving node.
  - A prepared model (`.lomodel`) written before keeps the old binding until it is written again.
- A `BoneAttachment` makes an actor ride a bone, placed by the engine after every script.
- **A read places it**: a script that reads the transform of an actor riding a bone, or of one under it, from
  `GetWorldPosition` to `GetLocalForward`, finds it on its bone as the bone stands at that moment. The read places the
  attachments of the actor and of its ancestors first, from the top down; writing a world position, rotation or scale
  does too.
  - In `OnUpdate`, the bone stands where the last frame's pose left it, on the body as it stands now: a body moved
    earlier in the frame carries its riders with it.
  - In `OnLateUpdate`, the bone stands where the frame's clips put it, before the look-at and spring bone constraints.
  - The engine places every attachment again after the scripts, from the frame's final pose, before drawing.
  - A model `WHEN_VISIBLE` out of sight keeps its riders where its last drawn pose put them: reading them works no pose
    out.
- `SetTarget(actor)` makes it ride a bone of another actor than its nearest parent with a skinned mesh; the target is
  saved with the scene and the prefab. Attachments are placed parents first: one that rides an actor placed by another
  attachment, without being its child, may be drawn a frame behind it, and a read of it does not place that other
  attachment first.

## Rays through the skin

`SkinnedMeshRenderer:CastRay(origin, direction, distance)` tells every place where a ray goes through the model **as it is
drawn**, from the nearest to the furthest: what a bullet, a blade or a pointer touches of a character. `Physics.CastRay` meets
colliders, and never the parts of a ragdoll.

```lua
local tHits = oRenderer:CastRay(vFrom, vWay, 50)

for _, tHit in ipairs(tHits) do
	local sBone = tHit.Bone and oRenderer:GetBoneName(tHit.Bone)
	print(tHit.Entering and "in" or "out", sBone, tHit.Point, tHit.Normal, tHit.Distance)
end
```

- **In and out**: a closed model gives them by turns, so the length between both is how far the ray goes in it. A ray that
  starts inside meets the way out first.
- **The bone** is the one that carries the skin the most at that point, by its weights.
- **The pose** is that of the moment of the call, as for a read of a bone: a ragdoll's bodies, the constraints and what a
  script wrote are in it. A model that is not drawn is met as well.
- **The cost**: the skin is kept in parts, one for each bone, and a ray only looks at those whose box it goes through. The
  first one to do so after a pose puts the part's vertices in it. The engine's mannequin, of 17,000 vertices and 14,000
  triangles, takes 0.08 ms for the first ray, through its head, and 0.02 ms for each one of a grid over the whole of it, on a
  server's processor at 2.1 GHz. A ray that goes by all of it takes some 2 microseconds.
- The triangles of a skinned model stay in memory for it, about 50 bytes a vertex and 12 a triangle.

## Layers

- Every animation layer plays clips from one source model (`SetAnimationSourceModel`).
- A layer's settings (`SetLayerWeight`, `SetTime`, `SetAnimation`, `SetLayerMask`, `SetAnimationSourceModel`, `Play`,
  `Stop`) only mark the pose: changed a hundred times in a frame, it is sampled once.
- `SetLayerMask(rootName, layer)` makes a layer drive only the node it names and its descendants; `""` clears it, an
  unknown name warns and leaves the layer whole. Weights are normalised node by node, so a masked clip at full weight
  shares the masked part with the layers below, while the rest stays theirs.

## Clips on other rigs

- **Matching**: each of the model's bones is driven by the clip's bone of the same name, or of the name the layer's
  bone map gives it: `SetAnimationBoneMap({ ModelBone = "ClipBone", ... }, layer)`, `GetAnimationBoneMap(layer)`,
  `bone_map` in a file. A bone the map does not name keeps its own name; an empty map matches every bone by name.
- **What must match**: the parents (the model's bone hangs under the bone that the clip's matching bone hangs under)
  and the rest scales.
- **What may differ**:
  - the rest positions: each bone starts from the model's rest and makes the clip's move away from the clip's rest,
    scaled by the ratio of the two rest lengths (a longer leg dips its hips further);
  - the rest rotations: a key is carried through the two rests, so the bone turns in the model's space as the clip's
    turns in its own. A rig exported with other axes, or with bones rolled another way, plays the clip;
  - scale keys are taken as they are.
- **A refusal names the bone**: the warning says why a source cannot play, and so do
  `GetAnimationSourceError(layer)` and the layer in the inspector. No animation plays from a refused source.
- **The same rig** plays its clips exactly as before: nothing is carried through when the rests are the same.
- **Bones of the model's own** (hair, cloth) may hang under a bone that both its rig and the clip's have. No track
  drives them: they keep their bind pose for scripts to turn, and the engine puts them back at rest whenever it
  evaluates the pose, so a script that turns them writes them every frame. A bone the clip has and the model lacks,
  and bones directly under the armature, are still refused: a renamed bone needs the bone map.

## Animator

The `Animator` component plays an animation graph on its actor's skinned mesh: a JSON file of the project
(`.loanim`, or Overload's `.ovanim`) whose layers hold states and the transitions between them, driven by parameters a script
sets.

- **Setting it up**: `SetGraphPath("Animations/Hero.loanim")`, and the model whose clips the graph plays
  (`SetAnimationSourceModel`, the rendered model by default), with a bone map for clips of another rig (`SetBoneMap`, as
  for a layer, see [Clips on other rigs](#clips-on-other-rigs)). In a file: `graph`, `animation_source`, `bone_map`.
- **While it plays**, the skinned mesh renderer samples the graph's clips instead of its own layers, which come back
  when the animator is disabled or removed. Its pose is worked out at the renderer's evaluation rate (at every frame
  while it drives a ragdoll, see [Driven ragdolls](Physics.md#driven-ragdolls)), and at once when a state changes or a
  script changes the graph.
- **When**: once a frame, after every `OnUpdate` and before every `OnLateUpdate`: a parameter set in `OnUpdate` shows in
  the same frame, and `OnLateUpdate`, the looks and the spring bones see the graph's pose.
- **Parameters**: `SetFloat`, `SetBool`, `SetTrigger` (set until a transition uses it up) and `ResetTrigger`, each
  returning `false` for an unknown name or a parameter of another kind; `GetFloat`, `GetBool`, `GetParameterNames`.
- **Layers**: `GetState(layer)` (the state it is in, or going to while it fades), `GetStateTime(layer)` (normalized, 1
  per loop), `IsInTransition(layer)`, `SetLayerWeight(layer, weight)`, `GetLayerNames`. A layer is given by its index
  from 0 or by its name, the first one when none is given.
- **From a script**: `Play(state[, fade[, layer]])` moves to a state at once, whatever the transitions say; `Reset()`
  puts every parameter and layer back to its default; `Reload()` reads the file again.
- **A file that cannot play** is named, with the JSON path of the mistake, in a warning, in `GetError()` and in the
  inspector, and plays nothing: an unknown member, a missing name, an unknown state or parameter, a clip the model
  lacks (`layers[0].states[1].clip: no clip 'Run' in 'Animations/Rig.fbx'`).
- **The inspector** shows each layer's state and every parameter, which can be changed while the game plays.
- **In the editor**, the Asset Browser lists the graph files: the Graph field picks one or takes one dropped on it,
  "Open" and the inspector's "Edit Graph" edit it in the [graph editor](#the-graph-editor) ("Reload Graph" reads it
  again), and renaming one updates the animators that use it. Create > Animation Graph makes a graph of one layer and
  one empty state, and opens it.

### The graph file

```json
{
	"version": 1,
	"parameters": [
		{ "name": "Speed", "type": "float", "default": 0 },
		{ "name": "Grounded", "type": "bool", "default": true },
		{ "name": "Attack", "type": "trigger" }
	],
	"layers": [
		{
			"name": "Base",
			"states": [
				{ "name": "Locomotion", "blend": { "parameter": "Speed", "motions": [
					{ "clip": "Idle", "position": 0 },
					{ "clip": "Walk", "position": 1.5 },
					{ "clip": "Run", "position": 5 }
				] } },
				{ "name": "Fall", "clip": "Fall" },
				{ "name": "Land", "clip": "Land", "loop": false }
			],
			"transitions": [
				{ "from": "Locomotion", "to": "Fall", "conditions": [ { "parameter": "Grounded", "value": false } ], "duration": 0.15 },
				{ "from": "Fall", "to": "Land", "conditions": [ { "parameter": "Grounded" } ], "duration": 0.05 },
				{ "from": "Land", "to": "Locomotion", "exitTime": 0.8, "duration": 0.2 }
			]
		},
		{
			"name": "UpperBody",
			"mask": "spine_02",
			"states": [
				{ "name": "Rest" },
				{ "name": "Slash", "clip": "Slash", "loop": false, "speed": 1.2 }
			],
			"transitions": [
				{ "from": "*", "to": "Slash", "conditions": [ { "parameter": "Attack" } ], "duration": 0.1 },
				{ "from": "Slash", "to": "Rest", "exitTime": 1, "duration": 0.25 }
			]
		}
	]
}
```

- **Version**: `version`, a whole number, 1 today; a graph without one is version 0, and one newer than the engine
  reads is refused (see [Asset formats](AssetFormats.md)). `editor` belongs to the
  [graph editor](#the-graph-editor), and the engine leaves it alone.
- **Parameters**: `name`, `type` (`"float"`, `"bool"` or `"trigger"`) and `default` (none for a trigger).
- **Layers**, in order, each over the ones before: `name`, `weight` (0 to 1, 1 by default), `mask` (a bone: the layer
  plays on it and the bones under it only), `default` (its first state otherwise), `states`, `transitions`. A layer
  covers the layers before it by its weight, on the bones its clips drive.
- **States**: `name`, then
  - `clip`: one clip of the source model;
  - or `blend`: clips placed along a number `parameter` (`motions`, each a `clip` and a `position`), the two around the
    parameter's value weighed by how near they are, their times kept in step (a walk and a run put their feet down
    together);
  - or neither: an empty state, which plays nothing and lets the layers before show through (an upper body at rest);
  - and `speed` (1 by default), `speedParameter` (a number parameter it is multiplied by), `loop` (true by default; a
    state that does not loop holds its last frame).
- **Transitions**: `from` (a state, or `"*"` for any state but the target), `to`, `conditions`, `duration` (the fade,
  in seconds, 0.25 by default) and `exitTime` (in the state's normalized time: within a loop, it comes back every
  loop; past 1, it counts loops, and a state that does not loop reaches it as it ends). A transition needs conditions,
  an exit time, or both.
  - A **condition** names its `parameter`: a number takes an `op` (`">"`, `">="`, `"<"`, `"<="`, `"=="`, `"!="`) and a
    `value`; a boolean a `value` (true by default) and `"=="` (by default) or `"!="`; a trigger nothing else, and the
    transition uses it up.
  - Each frame, a layer takes the first transition that holds: from any state first, then from its state, in the
    file's order. It may leave a state while still fading into it: the fade then starts from the blend it had
    reached, without a jump.

### The graph editor

The Animation Graph Editor panel edits a graph on a canvas: its states in boxes, its transitions in arrows, and what is
chosen in the properties beside them.

- **Opening a graph**: a double-click on a `.loanim` or an `.ovanim` in the Asset Browser, or "Open"; the Animator's
  "Edit Graph" button; Create > Animation Graph, which opens the graph it makes. Window > Animation Graph Editor shows
  the panel.
- **The canvas** shows a layer: its states, the default one marked on its left, and "Any State", whose transitions are
  tested first. Two states that go to each other have an arrow each, side by side; a state that goes to itself, a loop
  above its box.
  - A click chooses a state or an arrow; dragging a state moves it; Ctrl+drag from a state, or Any State, to another
    adds a transition.
  - The wheel zooms about the mouse; Alt+drag, the middle button or a drag on the empty canvas moves the view; F frames
    the graph.
  - A right-click on the empty canvas adds a state there or frames the graph; on a state, it makes it the default, adds
    a transition to another, or deletes it; on Any State, it adds a transition; on an arrow, it deletes it. Delete
    deletes what is chosen.
- **The properties**:
  - the layers, in tabs ("+" adds one): name, weight, mask, delete;
  - the parameters: name, type, default, delete (with the conditions on it);
  - the state chosen: name, what it plays (nothing, a clip, or a blend along a number parameter), speed, speed
    parameter, loop, and its transitions in their order;
  - the transition chosen: its conditions, each in the form of its parameter's type; duration; exit time (1, once
    through, for a transition the canvas adds); its order (Move Up, Move Down), since the first that holds is taken.
- **Names** are given once their field is let go. Renaming a state, its transitions, the default state and its box
  follow; renaming a parameter, its conditions, blends and speeds follow. A name taken already is refused. A parameter
  given another type gives its conditions the form of the type: `> 0` for a number, `== true` for a boolean, nothing
  for a trigger.
- **Clips**: "Clips from" names a model ("Pick..." chooses one); the clip fields then list its clips, and a clip the
  model lacks says so. Without a model, a clip's name is typed.
- **A graph that cannot play** says why under the header, with the JSON path the engine gives, as each edit is made.
  It can still be saved, to be finished later. A file with a mistake the editor reads past, an unknown member, says so
  as it opens.
- **Save** writes the file, and reloads the animators of the scene that play it, in edit mode as while the game plays.
  The editor's edits are undone on their own: see [Editor](Editor.md#undo-and-redo).
- **While the game plays**, when the actor chosen has an Animator that plays the graph open: the state of the layer
  shown lights up, a fade fills a bar on the state it goes to and lights the transition that started it, and each
  parameter shows its value. The actor is looked for each frame, and stopping the game ends it.
- **What it writes** is the layout above: a parameter, a state, a transition a line; numbers as short as they read
  (`0.15`); the defaults left out (a weight, a speed of 1, a loop, a duration of 0.25); `version`, and the `editor`
  member. A graph it reads and writes plays as it did.
- **The `editor` member** keeps `model`, the model of "Clips from", and `layers`, the boxes' positions by layer name:
  `"Base": { "*": [ 0, -110 ], "Fall": [ 220, 110 ] }`, `*` being Any State. A state without a position takes a
  place in a grid, four a row, and Any State a place above it.

## Look at

The `LookAt` component ("Look At" in the editor) turns a chain of bones of its actor's skinned mesh towards a target,
over the animation.

- **The bones**: `SetBones({ { "spine_02", 0.2 }, { "neck_01", 0.3 }, { "head", 0.5 } })`, from the root to the tip,
  each hanging under the one before; the parts are taken over their sum. Each bone turns its share on top of the
  ones before it, so the tip (the head) looks the whole way and the bones before it make the turn gradual.
- **The target**: an actor (`SetTarget`), or a point in the world (`SetTargetPosition`), plus an offset
  (`SetTargetOffset`, an actor's eyes above its feet). `ClearTarget()` lets the look go back to the front.
- **The look**: a yaw and a pitch in the model's space, from the front (+Z, the engine's forward, as
  `Transform:GetWorldForward`) and up (+Y), measured from the tip's joint.
  - Within bounds: `SetMaxYaw` either side (70 degrees by default), `SetMinPitch` down (-30), `SetMaxPitch` up (40).
    A target behind is looked at as far as the bound on its side goes.
  - On a critically damped spring: `SetTurnTime` (0.22 s by default, 0 turns at once) and `SetMaxTurnSpeed`
    (degrees a second, 0 for no limit). It reaches the target without passing it.
  - While it has a target, the look holds its direction in the world as the body turns under it.
- **The weight**: `SetWeight(0 to 1)` reached over `SetFadeTime` (0.3 s), to switch the look on and off smoothly;
  `GetCurrentWeight()` is where the fade is.
- **Reading it**: `GetYaw()` and `GetPitch()` (degrees, weighted), `GetLookDirection()` (where the eyes point, in the
  world), `IsAtRest()` (at the front and still), `Reset()`, and `GetError()` (no skinned mesh, an unknown bone, bones
  that make no chain), which the inspector shows too.
- In a file: the bones, the bounds and speeds, the weight, the fade time and the offset. The target is set by a
  script.

## Spring bones

The `SpringBones` component ("Spring Bones" in the editor) swings chains of bones of its actor's skinned mesh (hair,
a cape, a tail) as the body moves, over the animation.

- **Groups**: `SetGroup(name, settings)` adds a group or changes the settings given, the others keeping theirs:
  - `stiffness` (how hard a joint is drawn back to its rest, 150), `damping` (how fast its swing dies, 8),
    `gravity` (a share of the world's, 0.3), `radius` (the joints' thickness, metres, 0.025), `maxAngle` (how far a
    bone strays from its rest, degrees, 45), `link` (0 to 1, how much the chains of the group hold their spacing,
    as the columns of a cape, 0);
  - an unknown setting raises an error.
- **Chains**: `SetGroupChains(group, { "cape.a.1", "cape.b.1" })`, each named by the bone it starts at, side by side.
  A chain runs down the only child bone of each of its bones, and needs two bones at least. Its bones point along
  their rests (not along an axis): the rig needs no convention.
- **Colliders**: `SetCollider(name, { from = "hips", to = "chest", radius = 0.22 })`, a capsule from one bone to
  another; or `{ from = "head", away = "chest", start = 0.16, ["end"] = 0.22, radius = 0.24 }`, from a bone outwards
  between two distances. `SetGroupColliders(group, names)` says which a group meets. They follow the body's bones as
  the animation (and the looks) leave them.
- **The ground**: `SetGround(true, offset)` keeps the joints above a plane at the actor's height plus the offset. It
  wins over the colliders.
- **The simulation** (`OvCore::Animation::SpringSolver`): Verlet in the world, in steps of 1/120 s at most (8 in a
  frame at most), damped towards the body's own move; each joint drawn back to its rest, kept at its bone's length,
  pushed out of the capsules, held within its angle, then above the ground. A frame at 30 or at 144 frames a second
  ends nearly in the same place.
- **Rest and reset**: a model no render pass (a view, the shadows, a reflection) drew the frame before rests and does no
  work (`SetSleepWhenHidden`, on by default; `IsAsleep()`), and starts again from rest once seen. In play in the
  editor, the Scene View is a view too. So does a body that jumps further in a frame than a
  run would take it (a respawn, a teleport), and `Reset()`.
- **Reading it**: `GetChainCount()`, `GetJointPosition(chain, bone)` (the end of a bone as simulated, in the world),
  and `GetError()` (an unknown bone or collider, a chain of one bone), which the inspector shows too.

## Two-bone IK

The `TwoBoneIK` component ("Two Bone IK" in the editor) bends chains of three bones of its actor's skinned mesh (an
arm, a leg) so that the last one reaches a target, over the animation: hands on a rifle's grips, a foot on a step.

- **Chains**: `SetChain(name, settings)` adds a chain or changes the settings given, the others keeping theirs. An
  actor has one component and as many chains as it needs (`"LeftHand"`, `"RightHand"`), solved in the order they
  were added.
  - `tip` (the bone that reaches, a new chain needs it), `mid` and `root` (the bones that bend, by default the bone
    above the tip and the one above that; the tip must hang under the mid and the mid under the root);
  - `hingeAxis` (a `Vector3`, none by default): the axis the mid bone turns about, in its own axes, a knee's or an
    elbow's. A positive turn bends the chain;
  - `hingeRest` (a `Quaternion`, none by default): with a hinge, the mid bone's rotation in the root bone's axes from which
    it turns about it, such as that of a straight limb;
  - `weight` (0 to 1, how much of the solved pose replaces the animation's, 1), `positionWeight` (how far the goal
    goes from the animated tip to the target, 1), `rotationWeight` (how much the tip takes the target's rotation, 1),
    `hintWeight` (how much the bend turns towards the hint, 1), `softness` (0 to 0.5, the share of the chain's length
    over which it slows down before it straightens, 0), `fadeTime` (seconds to reach a new weight, 0.2), `enabled`;
  - an unknown setting raises an error that names it, and so does a chain name no chain has.
- **The target**: an actor (`SetChainTarget(name, actor)`), or a point in the world with a rotation or not
  (`SetChainTargetPosition(name, position[, rotation])`), plus an offset in the target's space
  (`SetChainTargetOffset(name, position, rotation)`, a hand's palm from the grip's marker). A target actor gives its
  rotation; a point without one leaves the tip as the animation turns it. `ClearChainTarget` fades the chain out.
- **The hint** (the pole): an actor (`SetChainHint`) or a point (`SetChainHintPosition`) the middle joint bends
  towards (an elbow out, a knee forward). Without one, the chain bends in the plane the animation gives it; a chain
  the animation holds straight bends about its mid bone's own axes. `ClearChainHint`.
- **The hinge**: without a `hingeAxis`, the plane comes from the pose. In a limb that is nearly straight, and off by a
  hair, it may be any plane: the hint then twists the root bone to bring the middle joint to it. With one, the mid turns
  about it alone, one way, and the hint turns the hinge itself. A limb posed by the physics, or one that goes from bent to
  straight, needs it. One that lies along either bone cannot bend the chain, and is left out.
- **Its rest**: with a `hingeAxis` alone, the mid turns from where the pose has it, and keeps what no hinge does: a knee that
  the physics lean by a few degrees still leans. With a `hingeRest`, it turns from there, and the pose's lean and twist go. A
  part of the chain's weight takes that part of them away. A `Vector3` or a `Quaternion` of no length is none.
- **The solve** (`OvCore::Animation::TwoBoneIKSolver`): the analytic one, in the model's space. The middle joint opens
  or closes to the distance of the goal by the law of cosines, then the root turns the tip onto the goal, then the
  chain turns about the line to the goal to bring the middle joint towards the hint. The bones keep their lengths and
  their twists; a target out of reach straightens the chain towards it. With a `softness`, the reach slows down
  smoothly over the last part of the length (soft IK), so an arm never snaps straight.
- **Targets on the body**: a target or a hint riding a bone (a bone attachment, or under one) is placed for the frame
  before the chain is solved, so hands on a rifle carried by the chest follow it without a frame of lag.
- **The weight**: `SetChainWeight(name, 0 to 1)` reached over the chain's `fadeTime`; a chain without a target, or
  disabled, fades to 0. Below 1, the solved rotations are blended with the animation's, bone by bone in their
  parents' space.
- **Reading it**: `GetChainCurrentWeight` (where the fade is), `GetChainReachError` (metres between the tip and the
  goal, in the world), `GetChainState` (`"REACHED"`, `"OUT_OF_REACH"`, `"DEGENERATE"`, `"IDLE"`), `GetChainError`
  (an unknown bone, bones that make no chain, a target or a hint actor that is gone), `GetError` (no skinned mesh),
  `GetChainNames`, `GetChainSettings`, `Reset()` (every chain at its weight at once). The inspector shows them too.
- **What never breaks the pose**: a bone of no length, a goal on the root, a value that is not finite, a straight
  chain without a hint: the chain keeps the animation's pose, its state `"DEGENERATE"`, never a NaN.
- In a file: the chains with their bones, settings, target, hint and offsets; actors by GUID, which a prefab's
  instances remap to their own copies.

## Constraints in the frame

- The looks, the two-bone IK chains and the spring bones apply once a frame, after every script (and the animators)
  (`OnLateUpdate`, `Events.AddLateUpdate`) and before the skeleton is worked out and the bone attachments placed: the
  looks first, then the two-bone IK chains (a chain solved from the bones as the looks and the chains before it left
  them), then the spring bones, which hang from the bones as the others left them.
- They start from the frame's pose, the clips' and the scripts', never from what they wrote the frame before: the
  renderer keeps their rotations apart from that pose, and a script reading a bone in its `OnUpdate` gets the bone
  as they left it the frame before.
- A model whose only motion is theirs (no clip) is skinned while they turn it.

## When the pose is worked out

- **On demand, once per change**: the renderer samples its clips into a pose, then works the skeleton (global
  transforms, skinning matrices) out of it, only when something needs them:
  - a script reading a bone (`GetBoneLocal*`, `GetBoneGlobal*`), or sending a ray through the skin (`CastRay`);
  - the scene, once a frame after every `OnLateUpdate` and `Events.AddLateUpdate` callback and the constraints (the
    looks, the two-bone IK chains, the spring bones), before bone attachments are placed;
  - the drawing, in the editor outside play.
- **In the order a script makes its calls**: a write applies what was set before it. A weight changed and then a
  bone turned gives the bone turned; a bone turned and then a weight changed gives the clips' pose, as the weight's
  pose replaces the bone written before it.
- **The clips are sampled at most 60 times a second** (`Pose Eval Rate` in the inspector), as before.
- **The update mode** (`SetUpdateMode`, "Update Mode" in the inspector, `update_mode` in a file):
  - `AnimationUpdateMode.ALWAYS`, the default: every frame, seen or not.
  - `AnimationUpdateMode.WHEN_VISIBLE`: only while a render pass (a view, the shadows, a reflection) drew the model
    the frame before (`WasVisible()`). Out of sight:
    - its clips' time runs on, so it is where it should be when it comes back;
    - a script reading a bone still gets the right pose, worked out for that read;
    - its bone attachments keep the place they last had;
    - back in view, it is worked out from the next frame: the first frame shows the pose it left with.
  - It plays a part only while the scene runs: in the editor outside play, every model is worked out. In play, the
    editor's Scene View is a view too: a model it shows is visible.
- **Diagnostics**: `GetPoseEvaluationCount()` and `GetSkeletonUpdateCount()` count the poses sampled and the skeletons
  worked out since the component was made.
