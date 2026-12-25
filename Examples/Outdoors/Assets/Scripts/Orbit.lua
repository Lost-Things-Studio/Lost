-- Circles a point slowly, looking at it: the campfire, here. Drag with the right mouse button to turn it yourself, and
-- use the wheel to come closer
local Orbit =
{
	vFocus = Vector3.new(0, 4, 0),
	nDistance = 12.0,
	nPitch = 16.0,
	nYaw = 210.0,
	nSpeed = 4.0,
	nMouseSpeed = 0.25
}

function Orbit:OnStart()
	self.vLastMouse = Inputs.GetMousePos()
end

function Orbit:OnUpdate(nDeltaTime)
	local vMouse = Inputs.GetMousePos()
	if Inputs.GetMouseButton(MouseButton.BUTTON_RIGHT) then
		self.nYaw = self.nYaw + (vMouse.x - self.vLastMouse.x) * self.nMouseSpeed
		self.nPitch = math.max(-5, math.min(60, self.nPitch + (vMouse.y - self.vLastMouse.y) * self.nMouseSpeed))
	else
		self.nYaw = self.nYaw + self.nSpeed * nDeltaTime
	end
	self.vLastMouse = vMouse
	self.nDistance = math.max(5, math.min(40, self.nDistance - Inputs.GetMouseScroll().y))

	local qRotation = Quaternion.new(Vector3.new(self.nPitch, self.nYaw, 0))
	local oTransform = self.owner:GetTransform()
	oTransform:SetWorldPosition(self.vFocus + qRotation * Vector3.new(0, 0, -self.nDistance))
	oTransform:SetWorldRotation(qRotation)
end

return Orbit
