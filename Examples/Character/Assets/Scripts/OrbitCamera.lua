-- A third person camera: it orbits its target at a distance, turned by the mouse with the right button held or by the
-- right stick, and brought closer or further with the wheel. It runs after the character has moved (OnLateUpdate), so
-- it never lags a frame behind
local OrbitCamera =
{
	oTarget = Actor(),
	nDistance = 4.5,
	nMinDistance = 2.0,
	nMaxDistance = 9.0,
	nHeight = 1.4,
	nYaw = 35.0,
	nPitch = 18.0,
	nMouseSpeed = 0.25,
	nStickSpeed = 120.0
}

local function Clamp(nValue, nMin, nMax)
	return math.max(nMin, math.min(nMax, nValue))
end

function OrbitCamera:OnStart()
	self.vLastMouse = Inputs.GetMousePos()
end

function OrbitCamera:OnLateUpdate(nDeltaTime)
	local vMouse = Inputs.GetMousePos()
	if Inputs.GetMouseButton(MouseButton.BUTTON_RIGHT) then
		self.nYaw = self.nYaw + (vMouse.x - self.vLastMouse.x) * self.nMouseSpeed
		self.nPitch = self.nPitch + (vMouse.y - self.vLastMouse.y) * self.nMouseSpeed
	end
	self.vLastMouse = vMouse

	self.nYaw = self.nYaw + Inputs.GetGamepadAxis(GamepadAxis.RIGHT_X) * self.nStickSpeed * nDeltaTime
	self.nPitch = self.nPitch - Inputs.GetGamepadAxis(GamepadAxis.RIGHT_Y) * self.nStickSpeed * nDeltaTime
	self.nPitch = Clamp(self.nPitch, -10, 70)

	local nScroll = Inputs.GetMouseScroll().y
	self.nDistance = Clamp(self.nDistance - nScroll * 0.5, self.nMinDistance, self.nMaxDistance)

	-- The camera sits behind the target along its yaw and above it along its pitch, and looks at it
	local qRotation = Quaternion.new(Vector3.new(self.nPitch, self.nYaw, 0))
	local vFocus = self.oTarget:GetTransform():GetWorldPosition() + Vector3.new(0, self.nHeight - 0.9, 0)
	local vBack = qRotation * Vector3.new(0, 0, -self.nDistance)

	local oTransform = self.owner:GetTransform()
	oTransform:SetWorldPosition(vFocus + vBack)
	oTransform:SetWorldRotation(qRotation)
end

return OrbitCamera
