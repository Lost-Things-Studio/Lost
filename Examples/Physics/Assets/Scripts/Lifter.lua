-- Lifts what the mouse points at on a right click: a ray cast from the camera finds the first body on its way, and an
-- upward impulse, with a little spin, sends it flying. Static bodies (the floor) are left alone
local ScreenRay = require("Scripts/ScreenRay")

local Lifter =
{
	nLift = 9.0,
	nReach = 200.0
}

function Lifter:OnUpdate()
	if not Inputs.GetMouseButtonDown(MouseButton.BUTTON_RIGHT) then
		return
	end

	local vOrigin, vDirection = ScreenRay.FromMouse(self.owner:GetCamera())
	local tHits = Physics.CastRay(vOrigin, vDirection, self.nReach)
	local tHit = tHits[1]

	if tHit and not tHit.Object:IsStatic() then
		-- An impulse is a change of momentum: times the mass, every body jumps alike
		local nMass = tHit.Object:GetMass()
		tHit.Object:AddImpulse(Vector3.new(0, self.nLift * nMass, 0))
		tHit.Object:SetAngularVelocity(Vector3.new(Math.RandomFloat(-3, 3), 0, Math.RandomFloat(-3, 3)))
	end
end

return Lifter
