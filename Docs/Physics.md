# Physics

The physics is Jolt Physics 5.6.0. It steps at a fixed 1/60 s, as many steps in a frame as the time gathered makes,
ten at most (the rest is dropped, so that a slow frame does not make the next slower). `OnFixedUpdate` runs once in a
frame that stepped, after its steps, and is given the time they simulated: a whole number of steps, not the frame's
time. Above 60 FPS, some frames make no step and have no `OnFixedUpdate`; below, a frame can make two or more.

## Bodies

- `PhysicalBox`, `PhysicalSphere`, `PhysicalCapsule`, `PhysicalHeightField` and `PhysicalMesh` are the colliders.
- A capsule's `height` is its straight part: the body is `height + 2 × radius` tall, centred on its actor.
- A collider scales with its actor: a capsule's radius follows the X scale and its straight part the Y scale.
- A negative scale mirrors what is drawn, not what collides: a mesh collider or a height field under a mirrored actor
  collides as the unmirrored shape, as with Bullet before. Mirror their data instead. The navigation mesh, a terrain's
  heights (`GetHeightAt`) and its vegetation follow the mirror, so that they and the collisions part ways under a
  mirrored actor: keep such an actor's scale positive.
- A linear or angular factor only frees or locks an axis: 0 locks it, anything else frees it whole. A body with no axis
  free is simulated as kinematic.
- A static body (`SetStatic(true)`, `static` in a file) never moves by itself and only follows its transform when the
  transform changes; it ignores the kinematic setting. Level geometry and props stand on static bodies.
- Debris (`SetDebris(true)`, `is_debris` in a file, the inspector's Debris box) is for the pieces an effect scatters,
  which must never get in the way:
  - it rests on static and kinematic bodies, on the layers it collides with, and goes through the dynamic bodies, the
    characters, the ragdolls and the other debris;
  - it raises no collision nor trigger event, and no query meets it;
  - its body is made again when the setting changes, so set it once, as the body is created. A character is never
    debris.
- A height field (`Actor:AddPhysicalHeightField`, then `SetHeights(sampleCount, spacing, heights)`) is static. The heights
  are row-major, along +X first, then +Z: the sample (x, z) is at index `z * sampleCount + x + 1`, at
  `(x * spacing, height, z * spacing)` from the actor, each cell cut along its (x, z)–(x + 1, z + 1) diagonal. It
  returns `true`, or `false` and why. Bodies rest about 2 cm into it. A height of `math.huge` is a hole: no triangle
  touching that sample collides, so a body falls through (a cave's mouth, a pit).
- A mesh collider (`Actor:AddPhysicalMesh`, then `SetTriangles(positions, indices)`, or `SetMesh` with a `MeshData`)
  is static too. Its triangles are in the actor's space and collide from their front only, the side their
  counter-clockwise winding faces: a ray or a body coming from behind passes through. Build it once; changing its
  triangles rebuilds the whole shape.
- A height field can also come from a height map image, which a scene saves and loads, and a `Terrain` draws it; it
  answers `GetHeightAt` and `GetNormalAt` without a ray. See [Terrain](Terrain.md).
- Static colliders are also what a navigation mesh is built from: see [Navigation](Navigation.md).

## Collision layers

- Every physical object is on one of 16 collision layers, 0 to 15: `SetCollisionLayer(layer)` and
  `GetCollisionLayer()`, `collision_layer` in a file (0 when absent), a list in the inspector. Out of range, a layer is
  clamped, with a warning.
- By default every layer collides with every other. The project names the layers and says which pairs go through each
  other (see [Projects](Projects.md)):

  ```ini
  physics_layer_names=Default,Player,Enemy,Projectile,Debris
  physics_ignored_layer_pairs=Player:Projectile, Debris:Debris, Debris:Player
  ```

  A pair names its layers by name or by index. An entry that cannot be read is logged and skipped.
- From Lua: `Physics.GetLayerIndex(name)` (`nil` when no layer has that name), `Physics.GetLayerName(layer)`,
  `Physics.DoLayersCollide(a, b)` and `Physics.SetLayersCollide(a, b, collide)`, which applies from the next physics
  step and wakes the bodies of both layers. Stopping play in the editor puts back the project's settings.
- **Two objects alone** go through each other once `Physics.SetObjectsCollide(object1, object2, false)` told them to,
  whatever their layers: a crate and the one who carries it, which still meets everyone else. A character controller is one
  of them as any other. It applies from the next physics step, lasts until one of the two is destroyed, and no scene keeps
  it. In C++, `PhysicalObject::SetIgnored`.
- `Physics.Raycast` sees every layer. A trigger only reports the objects of the layers it collides with.
- Heights given by `SetHeights` and a mesh collider's triangles come from scripts and are not saved with the scene or
  the prefab: the script that sets them sets them again when the scene loads.

## How much a step holds

- A step holds 20,480 contacts at most, between all the bodies awake. Beyond, some are left out and bodies may go through
  one another: an error tells it once in the log. Boxes in a heap make about three each.
- There can be 65,536 bodies, ragdolls' parts included. A step takes the memory they and their joints need.
- `Physics.GetUpdateTime()` tells how long the physics took in the frame, in seconds of a real clock: its steps, the
  character controllers, and what the scripts did as bodies touched. It is known from the fixed update on. A frame without
  a step takes next to nothing, so measure over many frames, and look at the worst as well as at the mean.

## Triggers and contacts

- A trigger has no collision response. A collider can be switched to a trigger and back at run time
  (`PhysicalObject:SetTrigger`).
- `OnTriggerStay` comes once in a frame that steps the physics, so not every frame above 60 FPS, for every collider
  in the trigger that is not itself a trigger: a test of who stands in a trigger must allow for gaps.

## Moving bodies

- The physics step runs before the `OnFixedUpdate` that sets a velocity: reading the velocity back returns the order
  given, even against a wall. Measure real speed from displacement, or move the body with a character controller,
  whose `GetRealVelocity()` gives it.
- A script that rewrites the linear velocity every step wipes any impulse; apply pushes through the same script.
- `AddForce(force)` pushes a dynamic body at its centre of mass over the next step, and `AddImpulse(impulse)` at once.
  `AddForceAtPoint(force, point)` and `AddImpulseAtPoint(impulse, point)` push it at a point of the world, and so turn it
  as well: a door by its handle, a crate by its corner. `AddTorque(torque)` and `AddAngularImpulse(impulse)` turn it
  alone. All are in world space, wake the body, and do nothing to a static or kinematic one. Forces and torques add up
  until the next step, which uses them up; `ClearForces` drops them.
- `GetTorqueFor(angularAcceleration)` is the torque that gives a body an angular acceleration, in radians a second squared,
  as its mass is spread and it is turned now; `GetMass()` times an acceleration is the same for a force. To hold a body
  to a place with a strength that gives way, work out in `OnFixedUpdate` the acceleration that takes it there, turn it into a
  force and a torque, and bound them.
- The mass of a body is spread evenly over its shape, which seldom has it as the real thing does. `SetMassParts` spreads it
  over parts instead, each a table of a `Mass` in kilograms, a `Position`, its middle in the actor's space, and
  `HalfExtents`, half of the box it fills there:

  ```lua
  hammer:SetMassParts({
      { Mass = 3, Position = Vector3.new(0.35, 0, 0), HalfExtents = Vector3.new(0.05, 0.12, 0.05) },
      { Mass = 1, Position = Vector3.new(-0.05, 0, 0), HalfExtents = Vector3.new(0.35, 0.02, 0.02) }
  })
  ```

  - The body weighs what they weigh together, falls and turns about their centre of mass, and is as hard to turn as they
    are far from it. What collides stays its shape. The parts follow the actor's scale.
  - A part without `HalfExtents` is as spread as over the whole shape. So a single one, with no more than a mass and a place,
    puts the centre of mass there, for a vehicle that must not roll over.
  - Give a part the size it has. A mass that is next to a point, far from where its body touches others, hardly opposes a
    turn, and the body goes through what bears it.
  - `GetCenterOfMass()` is where that centre is, in world space. `GetLinearVelocity` and `AddForce` are about it, not about
    the actor's position.
  - They can be told again at any time, for a tank that empties: the body's motion, its forces and its contacts go on. An
    empty list, or `SetMass`, spreads the mass over the shape again. Scenes do not keep them: a script gives them.
  - A static body has them once it moves, and a character controller never does.
- A body only moves on physics steps, 60 a second: above 60 FPS, it and whatever follows it (a camera, a model) move
  in jerks, unless it is interpolated.
- A kinematic body follows its transform by jumping to it at each step, at no speed: it pushes what is in its way but
  does not carry what stands on it. A moving platform carries its riders in script, or moves them as it moves.

## Fast bodies

- A body meets what is in its way where a step takes it: at 10 m/s it goes 17 cm in a step, and through a thinner wall.
  `SetCollisionDetectionMode(CollisionDetectionMode.CONTINUOUS)` has it swept along its way instead, once it goes further
  in a step than a share of its inner radius: how far its middle is from its nearest face. The project's
  `physics_sweep_threshold` is that share, 0.75 by default.
- A slower one is not swept: it is found in the wall, up to a step's way deep, then pushed out. A crate 30 cm wide goes
  up to 3.6 cm in at 3.4 m/s. Lower the threshold when that shows, for a crate that a character runs into a wall with:
  each body that is swept costs a cast in each step.
- A body that is swept stops up to a share of its inner radius in what it meets: the project's
  `physics_sweep_penetration`, 0.25 by default. With both at a few hundredths, that crate goes 3 mm in, whatever its
  speed.
- Only the bodies that ask for it are swept, and the parts of ragdolls, against static bodies and others alike.
- A turn is not swept. A long body that runs into a wall by one end first swings the other round, which may go a few
  centimetres in for the time of a step.

## Sleep

- A dynamic or kinematic body left at rest for half a second sleeps: it is no longer simulated, and costs nothing, until
  something wakes it. `PhysicalObject:IsSleeping()` says so, and `WakeUp()` wakes it. A static body and a character
  never sleep.
- What wakes a body:
  - a force, an impulse, or a velocity that is not zero, given to it;
  - its transform moved by a script;
  - a body moved, added, removed or switched off where it rests or touches, a static or kinematic one included: a crate
    falls when the floor under it goes;
  - a change of layer, of a layer pair (`Physics.SetLayersCollide`) or of the trigger flag, its own or a neighbour's;
  - a change of gravity, which wakes every body.
- A body asleep keeps its contacts: two bodies at rest that touch, a crate on the floor or in a trigger, keep raising
  `OnCollisionStay` and `OnTriggerStay` at each physics step, and no stop until one of them moves away.
- Debris and ragdolls sleep too, under the same rules.

## Interpolation

- `SetInterpolated(true)` (`interpolated` in a file, a box in the inspector; off by default) draws a body the physics
  moves, a dynamic body or a character controller, between its last two physics steps, so that it moves smoothly at
  any frame rate. The simulation is the same with or without it.
- Each frame, once the fixed update is done, the engine moves the transform to the point between the two steps that the
  time gathered toward the next step gives. On screen, the body is thus up to one step, 1/60 s, behind the physics. A
  frame that takes several steps moves it between the last two of them, as if they were even, and a body made again (its
  scale or its shape changed) goes on from where the physics has it, not from where it is drawn.
- During `OnFixedUpdate`, the transform holds the pose of the physics, as without interpolation; during `OnUpdate`,
  `OnLateUpdate` and on screen, the interpolated one. Code that steers a body reads it in `OnFixedUpdate`; a camera that
  follows it, in `OnLateUpdate`.
- A transform moved by a script, at any time, teleports the body there: it starts again from that pose, with its
  velocity, without sliding from where it was.
- A character controller is interpolated on its position only: its rotation is its actor's. A static or kinematic body,
  which its transform moves, is never interpolated.

## Character controllers

- A `CharacterController` (`Actor:AddCharacterController()`, "Character Controller" in the inspector) moves a character
  by its velocity, on Jolt's `CharacterVirtual`, where a frictionless capsule would be pushed about by its contacts. It
  is the actor's physical object: an actor has a controller or a collider, not both.
- Its capsule is a `PhysicalCapsule`'s: `radius`, `height` its straight part, centred on the actor and scaled with it.
  It stays upright whatever way the actor faces: only the actor's position follows the physics, its rotation is the
  script's. Standing, the bottom of the capsule is on the ground; it keeps 2 cm from walls.
- On ground no steeper than `max_slope_angle` (50° by default) it stands without sliding. It climbs steps up to
  `step_height` (0.3 m), and follows the ground down by up to `ground_snap_distance` (0.3 m) when it walks off it,
  instead of hopping down. Steeper ground it slides down, as a body would.
- `SetLinearVelocity` and `GetLinearVelocity` are the velocity it moves at. The horizontal part is the one it was
  given: walls never change it. The vertical part is the controller's: the ground's while it stands, growing with
  `gravity_factor` times the world's gravity (1 by default) while it falls; a ceiling ends a rise, and the ground or
  anything that holds it up ends a fall. A jump sets the vertical velocity.
- `GetRealVelocity()` is how fast it really moved over the last step: 0 into a wall, the slope it climbs included.
- `IsGrounded()` is true on ground it can stand on. `GetGroundState()` tells more (`CharacterGroundState`: `ON_GROUND`,
  `ON_STEEP_GROUND`, `NOT_SUPPORTED`, `IN_AIR`), and `GetGroundNormal()`, `GetGroundPoint()`, `GetGroundVelocity()` and
  `GetGroundObject()` describe the ground. A moving body it stands on carries it along.
- `AddImpulse(impulse)` changes the velocity by the impulse over its `mass` (70 kg by default), `AddForce(force)` over
  the next step.
- It moves before each physics step, against the world as it is, then its body follows it: it pushes dynamic bodies
  with up to `push_strength` newtons (100 by default); bodies meet it as they would a kinematic body, and cannot push
  it, however heavy or fast: what a blow does to it is the script's, by `AddImpulse`. A kinematic body, as a door, pushes
  it, and what it stands on takes it along.
- It weighs on a dynamic body it stands on, a raft or a seesaw, by its `mass` times the gravity it falls with. One whose
  `gravity_factor` is 0, as a script holds it up by itself, weighs nothing there: what its weight does is the script's too.
- **Light bodies**: every dynamic body is an obstacle by default, a can as a car: one that rolls under a character takes it
  along, and one that comes up under it lifts it. `SetObstacleMass(mass)` (`obstacle_mass` in a file) has it that only
  the bodies of at least that mass, in kilograms, stop it, bear it and take it along. Its body shoves the lighter ones out of
  its way at the speed it goes at, whatever its `push_strength`. They still meet it, and both are told by `OnCollision...`.
- Its collision layer works as a body's, for what it stands on and walks into. Queries meet it, triggers see it come
  in and go, and it raises collision events with what it touches, static bodies included. Those events come from its
  own moves: standing still, it raises none with a dynamic body that comes to rest against it.
- Moving its actor's transform takes it there at once. A disabled controller stays where it is.
- The settings of a body (friction, bounciness, factors, collision mode, trigger, kinematic, static) mean nothing to a
  controller, and its file only holds its own. A setting missing from a file keeps its default.

## Queries

- `Physics.CastRay(origin, direction, distance[, layerMask, includeTriggers])` returns the objects the ray meets,
  nearest first, each once, as a table of `PhysicsHit`: `Object`, `Point`, `Normal` (out of the object) and
  `Distance`. `Point` and `Normal` are copies, to keep or change freely. Nothing met gives an empty table. A ray that
  starts inside a box, a sphere or a capsule meets it at distance 0. A distance of `math.huge` reaches 100 km.
- `Physics.CastRow(origin, step, count, direction, distance[, layerMask, includeTriggers])` casts parallel rays from
  points evenly apart, to read the ground along a way, or a wall across it. It returns two lists with a value for each
  ray: how far the first object it meets is, and its normal there, both `false` when it meets none. Each ray meets what
  `CastRay` would, for a fraction of its cost: the objects met are not told.
- `Physics.CastSphere(origin, radius, direction, distance[, layerMask, includeTriggers])` sweeps a sphere the same way.
  A box, a sphere or a capsule that the sphere overlaps at its origin is met at distance 0, whichever way it goes.
- A mesh or a height field is met only by a ray or a sphere that goes into the side its faces look to: a ray cast up
  from under the ground goes through it.
- `Physics.OverlapSphere(center, radius[, layerMask, includeTriggers])` and
  `Physics.OverlapBox(center, halfExtents[, rotation, layerMask, includeTriggers])` return the physical objects that
  overlap the shape, each once, in no particular order.
- A query sees every layer unless given a mask: `Physics.GetLayerMask("Default", "Enemy")` builds one from names or
  indices. The collision matrix plays no part in queries. Triggers are left out unless `includeTriggers` is `true`.
  A mask that is not an integer, or an `includeTriggers` that is not a boolean, is logged and the default used. A query
  given a point that is not finite returns an empty table.
- Queries never return a ragdoll's bodies, nor debris.
- `Physics.Raycast(origin, direction, distance)`, the older query, returns `nil` or a `RaycastHit` with
  `FirstResultObject` and `ResultObjects`: every object crossed, triggers included, in no particular order and without
  distances. `ResultObjects` is a copy, as a hit's vectors are. It does not normalize its direction: it reaches the
  direction's length times `distance`.

## Bodies that a script moves

Some things are not for the engine to move: a lamp on its chain, a bag on its strap, a rifle on its sling. They follow a
body that is animated, and have to go with it in the same frame. A script then tells how each touches the rest, and
`Physics.SolveRows(rows, count, body, velocity, rounds[, kept, keptRounds])` finds how it goes.

- A **row** asks the thing to go along a way, and to turn about an axis, at a speed at the least. It pushes no more than
  that takes, and never pulls: a floor, a strap drawn tight, a wall. The rows are gone through one after the other,
  `rounds` times, until they agree.
- It is 11 numbers, and the rows follow each other in one list:

| Numbers | What they are |
| --- | --- |
| 1 to 3 | The way, a unit vector |
| 4 to 6 | How a push along it turns the thing: the arm of the point, from the middle of the mass, across the way |
| 7 | The speed that it has in this step, in metres a second |
| 8 | The speed that it keeps after it |
| 9 | How much slower it may go for each newton second that the row pushes: 0 for something hard |
| 10 | For a friction, the number of the row that presses it, from 1 and before it; 0 for any other |
| 11 | For a friction, the share of that push that it holds, either way |

- `body` is how the thing yields to a push of one newton second: how much faster it goes, then the `xx`, `xy`, `xz`, `yy`,
  `yz` and `zz` of how much faster it turns about the axes of the world.
- `velocity` is how it would go without them, in metres a second, and turn, in radians a second. It becomes the one that it
  has in this step. `kept`, when it is given, is filled with the one that it goes on with: a thing that is in a wall comes
  out of it at some speed, and has none of it left once it is out.
- All the lists are plain numbers, to be kept from a frame to the next: the call makes no value. A row that is not made of
  numbers, or a friction that is pressed by nothing, raises an error.

### Boxes to go around

A `BoxSet` holds boxes that nothing else than the script knows of: the pouches that a character wears, the crates of a
cart. What the script moves goes around them, an arm or a hand, in the same frame, without a physical object for each.

```lua
local oWorn = BoxSet.new()
oWorn:Add(Vector3.new(0.1, 0, 0.15), Vector3.new(0.04, 0.08, 0.03), nil, 1)

-- Each frame: where the bone of this group is, then how far an elbow has to go to the left
oWorn:Place(1, vChest, qChest)
local nGoes = oWorn:GetWayOut(vElbow, 0.05, vLeft)
```

- `Add(center, halfExtents[, rotation, group])` adds a box to a group, in the axes of that group. The groups are numbered
  from 1 to 1024, and a box goes to the first one when none is told.
- `Place(group, position, rotation)` places a group with all its boxes. It may be told in any axes, as long as what is
  asked is told in the same ones: those of the world, or those of a chest.
- `GetDepth(from, to, radius)` returns how deep a capsule goes into the box that it is the deepest in, 0 for none.
- `GetWayOut(center, radius, direction)` returns how far a ball goes that way to be out of all of them, 0 for one that is
  in none where it is.

## Ragdolls

- `SkinnedMeshRenderer:StartRagdoll(parts, velocity)` hands the skeleton over to capsules joined by swing-twist
  constraints, from its current pose; `StopRagdoll`, `IsRagdoll`, `AddRagdollImpulse`.
- A ragdoll's bodies are on the project's `physics_ragdoll_layer`, 15 (`Ragdoll`) by default, and collide as that
  layer does. They raise no collision event, and raycasts never return them.
- `SetRagdollCollisionLayer(layer[, bone])` puts a running ragdoll, or the part of a bone and those below it, on another
  layer, from the next step on. A driven body whose feet stand on the ground has them on a layer that goes through it, and
  its parts on one that does not collide with itself; as it falls, all go to one that collides with everything. Two parts
  that touch as the ragdoll starts go through each other all along, on any layer.
- With `physics_ragdoll_ignores_dynamic_bodies=true`, they also go through every dynamic body and every character
  controller, so that a falling body never pushes nor trips a living one; they still fall on static and kinematic bodies
  and on each other. The option is off by default.
- While a ragdoll drives a skeleton, the animation does not; the bones it does not move keep their pose relative to
  their parent. A driven ragdoll is the exception: see below.
- A part's `Radius` and `Length` are in metres in the world, whatever the scale of the actor and its bones: a smaller
  character passes smaller values.
- **The capsule** goes from the part's bone to the bone `To`. A part at the end of a limb has none to go to: its capsule is
  `Length` long, along its `Direction`, a vector in the bone's space, or on from the bone's parent without one. A head
  leans over its neck: its `Direction` is up. A capsule hardly longer than it is wide, its straight part under a third of
  its width, is a ball in its middle.
- **A slab**: a hand, a foot or a chest is wider than it is thick. With a `Width` in metres over the capsule's own, a part is
  a slab with rounded edges, as long and as thick as its capsule and `Width` wide along its `WidthAxis`, a vector in the
  bone's space, across the capsule. It lies flat, and on its edge it stands as high as it is wide, where a capsule would
  let the skin through the ground. A width without an axis makes no ragdoll.
- **The masses**: by default they are evened out along the limbs, the whole weighing the same, for no part to weigh less than
  four fifths of the one it hangs from: the joints are steadier, and a hand is nearly as heavy as its forearm. With
  `{ KeepMasses = true }` as the third argument of `StartRagdoll`, each part weighs its `Mass`. A body driven to a pose keeps
  closer to it with hands and feet as light as real ones; a heavy part on a light one takes it past its limits further.
- **What a part carries**: `SetRagdollLoads(bone, { { Mass = 12, Position = Vector3.new(0, 0.1, 0.15) }, ... })` fixes masses
  to the part of a bone, in place of those it carried, while the ragdoll runs: a vest on a chest, a pack, tools on a belt.
  Each is at a point of the bone's space, in metres whatever the bone's scale. The part weighs them too, its centre of mass
  goes towards them, and it is as much harder to turn as they are far from it; its capsule stays as it is. The joints of a
  driven ragdoll are made for them, up to their `JointLoad`. An empty list takes them away, and a ragdoll starts without any.
  The bone must have a part of its own: false for another one, or without a ragdoll.
- **The range of a joint**: a part swings away from the middle of its range by `Swing` degrees at most, and twists about
  its capsule by `Twist` either way. The middle is the pose the ragdoll starts in, or the part's `Rest`: the rotation of
  its bone over that of the part it hangs from. With a `SwingAxis`, a vector in the bone's space, across the capsule,
  `Swing` is about that axis alone and `SwingAcross` (0 by default) about the one across it. A knee that goes from
  straight to 140 degrees has the rotation of 70 degrees as its `Rest`, the axis it bends about as its `SwingAxis`,
  `Swing = 70` and a few degrees across. A part that a blow throws past the end of its range comes back within a few steps.
  `SetRagdollRange(share[, bone])` leaves the joints of a running ragdoll, or that of the part of a bone and those below
  it, a share of their range, around the same middle. A joint gives a little under a heavy body: a limp one stays within
  what a real one bears with a little less than its whole range, which it needs while an animation drives it.
- A ragdoll collides with the kinematic body of its own character, which still stands where the character fell: turn
  that body off, or make it a trigger, before starting the ragdoll.

## Driven ragdolls

A driven ragdoll stays animated: its motors pull each part towards the pose the animation asks, and the physics moves
the parts from there. The body takes a shove and comes back, sags as it weakens, and falls when its root lets go.

- `StartRagdoll(parts, velocity, { Driven = true, Strength = 1, RootStrength = 1, JointLoad = 1 })` starts one:
  the settings are optional, and one of the wrong type, or an unknown one, is an error that names it. `IsRagdollDriven`
  tells one from a passive ragdoll, which goes on as before.
- **The targets**: each joint turns its part towards the rotation the pose gives it over its parent part; the root, the
  first part, is pulled towards where the pose puts it in the world, in position and rotation. The pose is the one drawn
  without the ragdoll: the clips, the rotations a script sets in `OnLateUpdate`, the look-ats and the two-bone IK. A target
  goes, between two poses, at the speed it had since the last ones; the root's first one goes at the `velocity` given, so that
  a body that starts at a run runs on.
- **The drawing**: the root's bone is drawn where its body stands, and each other part's turned as its body is over its
  parent's, at the place the pose gives it there: the bones keep their lengths, even while a shove or a limit leaves
  the bodies apart at their joint. The constraints apply over that pose. A bone a constraint turns is drawn as the
  constraint has it, under its parent as the physics has it: the IK keeps the hands on their grips and the feet on the
  ground while the pelvis and the chest take the shove. The bones no part moves keep the animation's pose under their
  parent.
- **The strengths**, from 0 to 1, clamped, and numbers only (a string of digits is an error):
  - `SetRagdollStrength(strength[, bone])` sets every joint's, or that of the part moving the bone (or the nearest part
    above it) and of every part below. At 1, a joint's motor is a critically damped spring of 15 Hz for the part's
    inertia about its joint; the strength scales the frequency, and 0 turns the motor off: the part is limp.
  - `SetRagdollRootStrength(strength)`: at 1, a 20 Hz spring for the whole body's mass, scaled the same way. At 0 the
    root is free, and the body falls, its joints still holding the pose as hard as they are strong.
  - A part is held up against its weight as much as it is strong and the root holds: a strong body standing at its
    target does not sag; a limp part, or a body whose root is let go, does.
  - Both return false without a ragdoll, and `SetRagdollStrength` also when no part moves the bone.
- **The load of a joint**: at `JointLoad = 1`, a motor is made for its own part alone, and gives way to the parts it
  carries as much as they are heavier. Where a short part carries heavy ones (the lower back under the chest, the head
  and the arms), the body lags behind a fast motion by ten to twenty degrees. Higher, a motor is made for its part and all
  that hangs below it, up to that many times the part's own inertia: a running body keeps closer to its pose, and a
  shove throws it about half as far. It is set at the start alone, and under 1 it is 1.
- **Reading it back**: `GetRagdollCenterOfMass()` and `GetRagdollPartVelocity(bone)` (world space, nil without a
  ragdoll), and `GetRagdollRootOffset()`, how far the root stands from its target (nil unless driven). The offset grows
  as the body is pushed, sags or falls: a balance can be read from it and from the centre of mass.
- **In time**: a target is taken to move on as it moved since the previous one, so that a part following a moving pose
  does not trail behind it, and one that jumps further than a body could move (a teleport) is taken as still. The pose
  is the frame's, ahead of the simulation by the time gathered toward its next step: the targets are set for that time,
  and the bodies are drawn at it, moved on from the last step by their velocities. A camera on the head moves smoothly
  at any frame rate, and the drawn body stays with its animation. A part moved on so is stopped where its joint's range
  ends, as the next step stops it. Once the root is let go, the body has no animation to stay with: it is drawn a step
  later, between the last two steps, where the ground and what it falls on have stopped it. It goes from one to the other
  over a fifth of a second. While it drives a ragdoll, the pose is worked out at every frame, whatever the renderer's
  pose evaluation rate: a frame left out would send the last pose again, as if the animation had stopped.
- **A pose that is not set in every frame**: a script that sets the pose of a far character at every other frame, to take
  less time, calls `KeepRagdollTargets()` in the others. The targets go on as they were going until the next pose, in place
  of stopping there, and the parts move as evenly as they would with a pose in each frame. It is for the frame that it is
  called in alone: a body whose pose stays as it is stops there. It returns false without a driven ragdoll.
- **The joint limits** stand around the pose the ragdoll starts in or each part's `Rest`, as for a passive one. A motion
  that would take a joint past its limit cannot be followed: limits for a driven ragdoll allow both ends of the motions
  it plays, from wherever it starts (a walk twists the chest over the pelvis both ways).
- **In a character**: a driven ragdoll inside its own character controller would push it and be pushed by it, as by
  the character's kinematic body. Set `physics_ragdoll_ignores_dynamic_bodies=true`, so that the ragdolls and the
  characters go through each other.
- **The cost**: while driven, the ragdoll's joints are solved with 30 velocity iterations and 8 position ones, against the
  world's 10 and 2: stiff springs along a chain of light parts need them to settle. `SetRagdollIterations(velocity,
  position)` changes them, for a passive ragdoll too, 0 being the default. A trunk that falls on its forearm bends the
  elbow aside: at a run, by up to 17 degrees past its range with the defaults, and by up to 11 with 50 and 40.
- `StopRagdoll` gives the skeleton back to the animation at once.
- In C++, `OvPhysics::Entities::Ragdoll::SetDriven`, `SetPartStrength`, `SetRootStrength`, `SetJointLoad`,
  `SetPartLayer`, `SetPartRange`, `SetPartLoads`, `SetIterations`, `SetPartTarget`, `SetRootTarget`, `GetRootOffset` and
  `GetDrawnTime`, `CSkinnedMeshRenderer::KeepRagdollTargets` and `PhysicsEngine::GetTimeSinceStep`.
