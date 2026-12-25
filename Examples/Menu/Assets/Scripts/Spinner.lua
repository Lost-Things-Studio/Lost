-- Turns its actor about an axis at a steady speed. Its two fields are properties: the inspector shows them, and the
-- scene gives each spinner its own values
local Spinner =
{
	nDegreesPerSecond = 45.0,
	vAxis = Vector3.new(0, 1, 0)
}

function Spinner:OnUpdate(nDeltaTime)
	local oTransform = self.owner:GetTransform()

	-- A small turn about the axis, applied after the actor's own rotation: the axis is the parent's, not the actor's
	local qStep = Quaternion.new(self.vAxis * (self.nDegreesPerSecond * nDeltaTime))
	oTransform:SetLocalRotation(qStep * oTransform:GetLocalRotation())
end

return Spinner
