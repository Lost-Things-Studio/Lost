# An animated character

A character that walks, runs and jumps with the player's inputs, animated by a graph: the engine's Mannequin on a
character controller. Every file quoted here is in the [Character](../../Examples/Character/README.md) example, which
adds a punch on an arms layer and a camera that follows.

## Actions, not keys

A game reads **actions**, such as `MoveForward` or `Jump`, and a file of the project says which inputs drive each one.
The player can then rebind them, and a gamepad works without another line of code.

Create `Assets/Settings/InputActions.json`:

```json
{
	"actions": [
		{ "name": "MoveForward", "inputs": ["W", "UP", "GAMEPAD_LEFT_Y+"] },
		{ "name": "MoveBack", "inputs": ["S", "DOWN", "GAMEPAD_LEFT_Y-"] },
		{ "name": "MoveLeft", "inputs": ["A", "LEFT", "GAMEPAD_LEFT_X-"] },
		{ "name": "MoveRight", "inputs": ["D", "RIGHT", "GAMEPAD_LEFT_X+"] },
		{ "name": "Run", "inputs": ["LEFT_SHIFT", "GAMEPAD_LEFT_THUMB"] },
		{ "name": "Jump", "inputs": ["SPACE", "GAMEPAD_A"] }
	]
}
```

Then name it in **Window > Project Settings > Windowing > Input actions**: `Settings/InputActions.json`, relative to
`Assets` (`input_actions` in the `.loproject` file). Scripts read
`Inputs.GetActionValue("MoveForward")` (how far it is pushed, from 0 to 1: a key gives 1, a stick its tilt),
`Inputs.GetAction("Run")` (held) and `Inputs.GetActionDown("Jump")` (just pressed). See [Input](../Input.md).

## The character: two actors

1. **Actors > Physicals > Character Controller**, named `Hero`: a capsule moved by its velocity, which stands on
   slopes, climbs steps and falls under gravity. Place it above the floor.
2. **Actors > Create Empty**, named `Body`, dragged onto `Hero` in the Hierarchy to become its child. Lower it to
   the capsule's feet: the example's is at (0, -0.9, 0).
3. On `Body`, **Add Component...**:
   - a **Model Renderer**, with the engine's `:Models/Mannequin.fbx` as its model (`Engine > Models` in the Asset
     Browser);
   - a **Material Renderer**, for its materials;
   - a **Skinned Mesh Renderer**, which deforms the model with its skeleton;
   - an **Animator**, which plays an animation graph on that skeleton.

The capsule moves and collides; the body only shows the character. Keeping them apart lets the body turn and animate
without disturbing the physics.

## The animation graph

An animation graph is a JSON file of the project (`.loanim`): **parameters** that scripts set, and **layers** of
**states**, each a clip or clips blended along a parameter, with **transitions** between states. Create one with
**Create.. > Animation Graph** in the Asset Browser, and edit it in the Animation Graph Editor, or as text:

```json
{
	"parameters": [
		{ "name": "Speed", "type": "float", "default": 0 },
		{ "name": "Jump", "type": "trigger" }
	],
	"layers": [
		{
			"name": "Base",
			"states": [
				{ "name": "Locomotion", "blend": { "parameter": "Speed", "motions": [
					{ "clip": "root|idle", "position": 0 },
					{ "clip": "root|walk", "position": 1.5 },
					{ "clip": "root|run", "position": 4 }
				] } },
				{ "name": "Jump", "clip": "root|jump_full", "loop": false }
			],
			"transitions": [
				{ "from": "Locomotion", "to": "Jump", "conditions": [ { "parameter": "Jump" } ], "duration": 0.1 },
				{ "from": "Jump", "to": "Locomotion", "exitTime": 0.95, "duration": 0.2 }
			]
		}
	]
}
```

- **Locomotion** blends three clips of the Mannequin along `Speed`: idle at 0, the walk at 1.5 (metres per second),
  the run at 4. A speed between two positions mixes their clips, so the steps match the speed.
- **Jump** is entered when the `Jump` trigger is set, and goes back to Locomotion near the end of its clip
  (`exitTime`, a fraction of the clip), over 0.2 s.

Save it as `Assets/Animations/Mannequin.loanim`, and drop it on the Animator's **Graph** field.

## The script

Create `Hero.lua` and add it to the `Hero` actor:

```lua
local Hero =
{
	nWalkSpeed = 1.5,
	nRunSpeed = 4.0,
	nJumpSpeed = 5.0,
	nTurnSpeed = 10.0,
	oCamera = Actor(),
	oBody = Actor()
}

function Hero:OnStart()
	self.oController = self.owner:GetCharacterController()
	self.oAnimator = self.oBody:GetAnimator()
	self.nYaw = 0
	self.nSpeed = 0
end

-- The way the stick or the keys push, in the camera's frame flattened on the ground (a camera's right is forward x up,
-- see Docs/Coordinates.md)
function Hero:GetWish()
	local nX = Inputs.GetActionValue("MoveRight") - Inputs.GetActionValue("MoveLeft")
	local nZ = Inputs.GetActionValue("MoveForward") - Inputs.GetActionValue("MoveBack")
	local nLength = math.sqrt(nX * nX + nZ * nZ)
	if nLength < 0.01 then
		return Vector3.Zero(), 0
	end

	local oView = self.oCamera:GetTransform()
	local vForward = oView:GetWorldForward()
	vForward = Vector3.new(vForward.x, 0, vForward.z):Normalize()
	local vRight = vForward:Cross(Vector3.Up())
	local vWish = vRight * nX + vForward * nZ
	return vWish:Normalize(), math.min(nLength, 1)
end

function Hero:OnUpdate(nDeltaTime)
	local vWish, nPush = self:GetWish()
	local nTarget = nPush * (Inputs.GetAction("Run") and self.nRunSpeed or self.nWalkSpeed)

	-- The speed eases towards what is asked, so the blend from idle to walk to run is smooth
	self.nSpeed = self.nSpeed + (nTarget - self.nSpeed) * math.min(1, nDeltaTime * 8)

	local vVelocity = self.oController:GetLinearVelocity()
	local vMove = nPush > 0 and vWish * self.nSpeed or Vector3.Zero()
	local nRise = vVelocity.y

	if self.oController:IsGrounded() and Inputs.GetActionDown("Jump") then
		nRise = self.nJumpSpeed
		self.oAnimator:SetTrigger("Jump")
	end
	self.oController:SetLinearVelocity(Vector3.new(vMove.x, nRise, vMove.z))

	-- The body turns the short way towards where it goes; the mannequin faces +Z, so its yaw is math.atan(x, z)
	if nPush > 0 then
		local nWanted = math.deg(math.atan(vWish.x, vWish.z))
		local nDelta = (nWanted - self.nYaw + 180) % 360 - 180
		self.nYaw = self.nYaw + nDelta * math.min(1, nDeltaTime * self.nTurnSpeed)
	end
	self.oBody:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(0, self.nYaw, 0)))

	self.oAnimator:SetFloat("Speed", self.nSpeed)
end

return Hero
```

`oCamera` and `oBody` are **actor references**: `Actor()` makes them properties that hold an actor of the scene. In
the Inspector, drag the camera and `Body` from the Hierarchy onto them. The scene file keeps the actors' IDs, so the
references survive a rename or a move in the Hierarchy.

Press **Play**: the Mannequin walks where the keys push, runs with Shift, and jumps.

## What happens

- **The controller keeps the vertical speed.** `SetLinearVelocity` sets the horizontal speed the player asks for, and
  passes on the vertical one the controller already had (`vVelocity.y`), so gravity goes on acting. A jump replaces
  it with `nJumpSpeed`, only when the character stands on something (`IsGrounded`).
- **The animation follows the motion, not the keys.** The animator gets the speed the character really has, eased,
  so stopping blends the run back to the idle.
- **Directions come from the camera.** Forward is where the camera looks, flattened on the ground. In Lost, Y is up,
  forward is +Z, and right is forward × up: see [Coordinates](../Coordinates.md).

## Going further

The example adds:

- an **Arms** layer, masked from `spine_02` up, that plays a punch over whatever the legs do;
- `OrbitCamera.lua`, a camera that turns around the character, updated in `OnLateUpdate`, after the character has
  moved, so that it never lags a frame behind.

The [Animation](../Animation.md) page explains layers and masks, clips taken from other rigs, look-at, spring bones,
two-bone IK, bone attachments and ragdolls.

Next: [Menus and UI](MenusAndUI.md).
