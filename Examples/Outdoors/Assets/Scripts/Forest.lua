-- Plants a forest of pines on the terrain when the scene starts. Each tree stands where the height field says the
-- ground is (GetHeightAt), away from the clearing and from slopes too steep for it (GetNormalAt). The same seed plants
-- the same forest
local Forest =
{
	oTerrain = Actor(),
	nCount = 90,
	nSeed = 11,
	nClearing = 14.0,
	nReach = 58.0,
	nMaxSlope = 24.0,
	sBark = "Materials/Bark.lomat",
	sNeedles = "Materials/Needles.lomat"
}

local function Part(oParent, sName, sModel, oMaterial, vPosition, vScale)
	local oPart = Scenes.GetCurrentScene():CreateActor(sName, "")
	oPart:SetParent(oParent)
	local oTransform = oPart:GetTransform()
	oTransform:SetLocalPosition(vPosition)
	oTransform:SetLocalScale(vScale)
	oPart:AddModelRenderer():SetModel(Resources.GetModel(sModel))
	oPart:AddMaterialRenderer():SetMaterial(0, oMaterial)
	return oPart
end

-- A pine: a trunk and three cones, narrower as they go up. The engine's cylinder and cone are 2 m tall, 1 m in radius
function Forest:Plant(vGround, nSize, nYaw)
	local oTree = Scenes.GetCurrentScene():CreateActor("Pine", "")
	oTree:SetParent(self.owner)
	local oTransform = oTree:GetTransform()
	oTransform:SetWorldPosition(vGround)
	oTransform:SetLocalRotation(Quaternion.new(Vector3.new(0, nYaw, 0)))
	oTransform:SetLocalScale(Vector3.One() * nSize)

	Part(oTree, "Trunk", ":Models/Cylinder.fbx", self.oBark, Vector3.new(0, 1.0, 0), Vector3.new(0.18, 1.0, 0.18))
	for i = 0, 2 do
		local nWidth = 1.5 - i * 0.38
		Part(oTree, "Needles", ":Models/Cone.fbx", self.oNeedles, Vector3.new(0, 2.4 + i * 1.25, 0),
			Vector3.new(nWidth, 1.25, nWidth))
	end
end

function Forest:OnStart()
	local oField = self.oTerrain:GetPhysicalHeightField()
	self.oBark = Resources.GetMaterial(self.sBark)
	self.oNeedles = Resources.GetMaterial(self.sNeedles)
	math.randomseed(self.nSeed)

	local nPlanted, nTries = 0, 0
	while nPlanted < self.nCount and nTries < self.nCount * 20 do
		nTries = nTries + 1
		local nX = (math.random() * 2 - 1) * self.nReach
		local nZ = (math.random() * 2 - 1) * self.nReach

		if math.sqrt(nX * nX + nZ * nZ) > self.nClearing then
			local nHeight = oField:GetHeightAt(nX, nZ)
			local vNormal = oField:GetNormalAt(nX, nZ)

			if nHeight and vNormal and math.deg(math.acos(vNormal.y)) <= self.nMaxSlope then
				-- A little lower than the ground, so that a trunk on a slope never shows its foot
				self:Plant(Vector3.new(nX, nHeight - 0.15, nZ), 0.8 + math.random() * 0.7, math.random() * 360)
				nPlanted = nPlanted + 1
			end
		end
	end
end

return Forest
