-- Throws a ball where the mouse points at each left click, from the camera it sits on. The balls are ordinary actors
-- made from Lua: a sphere model, a material and a physical sphere, set moving by their velocity
local ScreenRay = require("Scripts/ScreenRay")

local Launcher =
{
	nSpeed = 26.0,
	nRadius = 0.3,
	nMass = 15.0,
	nMaxBalls = 24,
	bThrowOnStart = true,
	sBallMaterial = "Materials/Ball.lomat"
}

function Launcher:OnStart()
	self.tBalls = {}
	self.oBallMaterial = Resources.GetMaterial(self.sBallMaterial)
	self.nThrowIn = self.bThrowOnStart and 0.5 or nil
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
	local oCamera = self.owner:GetCamera()

	-- The first ball goes at the stack by itself, a moment after the start
	if self.nThrowIn then
		self.nThrowIn = self.nThrowIn - nDeltaTime
		if self.nThrowIn <= 0 then
			self.nThrowIn = nil
			local vSize = Inputs.GetViewportSize()
			self:Throw(ScreenRay.Through(oCamera, Vector2.new(vSize.x * 0.5, vSize.y * 0.42)))
		end
	end

	if Inputs.GetMouseButtonDown(MouseButton.BUTTON_LEFT) then
		self:Throw(ScreenRay.FromMouse(oCamera))
	end
end

return Launcher
