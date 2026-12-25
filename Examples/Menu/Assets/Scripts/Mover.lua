-- Moves its actor with the project's actions, so the controls chosen in the menu are the ones that move it, and makes
-- it hop on Jump
local Mover =
{
	nSpeed = 3.0,
	nHop = 4.0,
	nGravity = 12.0,
	nBounds = 4.0
}

function Mover:OnStart()
	self.nRise = 0
	self.nHeight = 0
end

function Mover:OnUpdate(nDeltaTime)
	local oTransform = self.owner:GetTransform()
	local vPosition = oTransform:GetLocalPosition()

	-- The camera looks along +Z, so its right is -X (see Docs/Coordinates.md)
	local nX = Inputs.GetActionValue("MoveLeft") - Inputs.GetActionValue("MoveRight")
	local nZ = Inputs.GetActionValue("MoveForward") - Inputs.GetActionValue("MoveBack")
	vPosition.x = math.max(-self.nBounds, math.min(self.nBounds, vPosition.x + nX * self.nSpeed * nDeltaTime))
	vPosition.z = math.max(-self.nBounds, math.min(self.nBounds, vPosition.z + nZ * self.nSpeed * nDeltaTime))

	if self.nHeight <= 0 and Inputs.GetActionDown("Jump") then
		self.nRise = self.nHop
	end
	self.nRise = self.nRise - self.nGravity * nDeltaTime
	self.nHeight = math.max(0, self.nHeight + self.nRise * nDeltaTime)

	vPosition.y = 0.5 + self.nHeight
	oTransform:SetLocalPosition(vPosition)
end

return Mover
