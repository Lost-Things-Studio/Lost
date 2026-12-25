-- Walks, runs and jumps the character with the project's input actions, relative to where the camera looks. The
-- character controller moves the capsule; the animator on the body plays the clip the speed asks for, and the body
-- turns to face the way it goes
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

	if Inputs.GetActionDown("Punch") then
		self.oAnimator:SetTrigger("Punch")
	end
	self.oAnimator:SetFloat("Speed", self.nSpeed)
end

return Hero
