# Your first game

A small physics game, built step by step: crates on a floor, and a ball thrown where the mouse points. It is the
[Physics](../../Examples/Physics/README.md) example made from an empty scene, with its scripts as they are in the
example. Start from a project and a scene, as in [Getting started](GettingStarted.md).

## A floor and crates

Bodies are components: a model shows an actor, and a physical body makes it collide and fall.

1. **Actors > Primitives > Cube**, renamed `Floor` in the Inspector. Set its position to (0, -0.5, 0) and its scale to
   (60, 1, 60).
2. **Add Component... > Physical Box**, and tick **Static**: a static body never moves by itself, so its mass does not
   matter. The box's **Size** is its half extent, scaled by its actor: the default, 0.5, fits a unit cube.
3. **Actors > Primitives > Cube** again, renamed `Crate`, at (0, 0.45, 6), with a scale of 0.9 on each axis.
4. **Add Component... > Physical Box**, with a **Mass** of 20. Tick **Interpolated**: the physics runs at a fixed
   step, and an interpolated body is drawn between two steps rather than at the last one, which smooths it.
5. Right-click the crate in the Hierarchy, **Duplicate**, and move the copy. Make a few, side by side and on top of
   each other.

Press **Play**: the crates settle on the floor. A crate placed in the air falls.

## A ball where the mouse points

The ball is thrown by a script on the camera. It needs the ray from the camera through the mouse, which a small module
works out.

1. In the Asset Browser, create a `Scripts` folder in `Assets` (**Create.. > Folder**), and in it a script
   **Create.. > Script** named `ScreenRay`, with this content:

   ```lua
   -- A ray from a camera through a point of the screen: the mouse, for what a click points at. The point is taken
   -- back through the camera's projection and view, from the near plane to the far one
   local ScreenRay = {}

   local function Unproject(mInverse, nX, nY, nDepth)
   	local vPoint = mInverse * Vector4.new(nX, nY, nDepth, 1)
   	return Vector3.new(vPoint.x / vPoint.w, vPoint.y / vPoint.w, vPoint.z / vPoint.w)
   end

   --- Returns the ray's origin and its direction (normalized) through a point of the screen, in pixels from the top
   --- left
   function ScreenRay.Through(oCamera, vScreen)
   	local vSize = Inputs.GetViewportSize()
   	local nX = vScreen.x / vSize.x * 2 - 1
   	local nY = 1 - vScreen.y / vSize.y * 2
   	local mInverse = (oCamera:GetProjectionMatrix() * oCamera:GetViewMatrix()):Inverse()
   	local vNear = Unproject(mInverse, nX, nY, -1)
   	local vFar = Unproject(mInverse, nX, nY, 1)
   	return vNear, (vFar - vNear):Normalize()
   end

   --- Returns the ray through the mouse cursor
   function ScreenRay.FromMouse(oCamera)
   	return ScreenRay.Through(oCamera, Inputs.GetMousePos())
   end

   return ScreenRay
   ```

   This script is a **module**, not a Behaviour: it is attached to no actor, and other scripts load it with
   `require("Scripts/ScreenRay")`. Every script that requires it shares the same table.

2. Create a `Materials` folder in `Assets`, and in it a material **Create.. > Material > Standard** named `Ball`. Give
   it a colour that stands out against the crates.

3. In `Scripts`, create the `Launcher` script:

   ```lua
   -- Throws a ball where the mouse points at each left click, from the camera it sits on. The balls are ordinary
   -- actors made from Lua: a sphere model, a material and a physical sphere, set moving by their velocity
   local ScreenRay = require("Scripts/ScreenRay")

   local Launcher =
   {
   	nSpeed = 26.0,
   	nRadius = 0.3,
   	nMass = 15.0,
   	nMaxBalls = 24,
   	sBallMaterial = "Materials/Ball.lomat"
   }

   function Launcher:OnStart()
   	self.tBalls = {}
   	self.oBallMaterial = Resources.GetMaterial(self.sBallMaterial)
   end

   function Launcher:Throw(vOrigin, vDirection)
   	local oBall = Scenes.GetCurrentScene():CreateActor("Ball", "")
   	local oTransform = oBall:GetTransform()
   	oTransform:SetWorldPosition(vOrigin + vDirection * 1.0)
   	oTransform:SetLocalScale(Vector3.One() * self.nRadius)

   	oBall:AddModelRenderer():SetModel(Resources.GetModel(":Models/Sphere.fbx"))
   	oBall:AddMaterialRenderer():SetMaterial(0, self.oBallMaterial)

   	-- The engine's sphere has a radius of 1, and a physical sphere's radius scales with its actor, as the model does
   	local oBody = oBall:AddPhysicalSphere()
   	oBody:SetRadius(1.0)
   	oBody:SetMass(self.nMass)
   	oBody:SetLinearVelocity(vDirection * self.nSpeed)

   	-- The oldest ball goes when there are too many
   	table.insert(self.tBalls, oBall)
   	if #self.tBalls > self.nMaxBalls then
   		local oOldest = table.remove(self.tBalls, 1)
   		if oOldest:IsAlive() then
   			oOldest:Destroy()
   		end
   	end
   end

   function Launcher:OnUpdate(nDeltaTime)
   	if Inputs.GetMouseButtonDown(MouseButton.BUTTON_LEFT) then
   		self:Throw(ScreenRay.FromMouse(self.owner:GetCamera()))
   	end
   end

   return Launcher
   ```

4. Select the scene's camera, then **Add Component...** in the Inspector and pick `Launcher`. Place the camera so
   that it sees the crates: at (0, 4, -10), looking at them.

Press **Play** and click in the Game View: each click throws a ball at what the mouse points to.

## What happens

- **Paths.** `require("Scripts/ScreenRay")` and `"Materials/Ball.lomat"` are relative to the project's `Assets`;
  `":Models/Sphere.fbx"` starts with a colon, so it is one of the engine's resources.
- **Actors made from Lua** are like those of the editor: `CreateActor`, then the same components the Inspector adds,
  through `Add...` functions. `Destroy` removes one from the scene, and `IsAlive` says whether it is still there.
- **Properties.** The six fields of `Launcher` show in the Inspector: change the speed or the mass of the balls
  without touching the script.
- **Down, not pressed.** `GetMouseButtonDown` is true on the frame the button goes down only, so one click throws one
  ball. `GetMouseButton` would throw one every frame the button is held.

## Going further

The example goes on from here:

- `Lifter.lua` casts a ray with `Physics.CastRay` and lifts the crate under the mouse with an impulse;
- `Hud.lua` writes the controls at the bottom of the screen with the UI library, and reloads the scene on R;
- the first ball is thrown by itself, half a second after the start.

Open the [Physics](../../Examples/Physics/README.md) example to see them, then read [Physics](../Physics.md) for the
bodies, their layers and the queries, and [Input](../Input.md) for the keys, the mouse and gamepads.

Next: [An animated character](AnimatedCharacter.md).
