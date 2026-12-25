-- Makes the campfire's light flicker: its intensity wanders around its value from the scene, by two waves and a
-- little noise
local Flicker =
{
	nAmount = 0.25,
	nSpeed = 9.0
}

function Flicker:OnStart()
	self.oLight = self.owner:GetPointLight()
	self.nBase = self.oLight:GetIntensity()
	self.nTime = 0
end

function Flicker:OnUpdate(nDeltaTime)
	self.nTime = self.nTime + nDeltaTime * self.nSpeed
	local nWave = math.sin(self.nTime) * 0.5 + math.sin(self.nTime * 2.7 + 1.3) * 0.35 + (math.random() - 0.5) * 0.3
	self.oLight:SetIntensity(self.nBase * (1 + nWave * self.nAmount))
end

return Flicker
