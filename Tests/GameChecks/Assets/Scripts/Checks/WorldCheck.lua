-- The world's values: a post process stack's WorldSettings, their defaults, a copy that changes nothing until it is
-- set, and the values read back once set; then a cube drawn for a few frames with a shader that reads ubo_Weather and
-- ubo_Sky
local Check = require("Scripts/Checks/Check")

local WorldCheck = {}
local oCheck = Check.New("World")
local nFrame = 0
local oStack

local tDefaults = {
	WindStrength = 0.45, WindSway = -1, WindTravel = -1, Wetness = 0, Daylight = 1, Snow = 0, Flash = 0, Night = 0,
}

local tSet = {
	WindStrength = 1.25, WindSway = 12.5, WindTravel = 30, Wetness = 0.4, Daylight = 0.3, Snow = 0.5, Flash = 0.9, Night = 0.75,
}

local function Matches(tSettings, tValues, sWhat)
	for sField, nValue in pairs(tValues) do
		oCheck:Near(tSettings[sField], nValue, sWhat .. ": " .. sField)
	end
end

local function CheckWorld()
	Matches(oStack:GetWorldSettings(), tDefaults, "a new stack's world")
	Matches(WorldSettings.new(), tDefaults, "new world settings")

	local tCopy = oStack:GetWorldSettings()
	tCopy.Snow = 1
	oCheck:Near(oStack:GetWorldSettings().Snow, 0, "a copy changed and not set leaves the stack alone")

	local tSettings = WorldSettings.new()
	for sField, nValue in pairs(tSet) do
		tSettings[sField] = nValue
	end
	oStack:SetWorldSettings(tSettings)
	Matches(oStack:GetWorldSettings(), tSet, "the world set and read back")
end

function WorldCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.5, -4))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(15, 0, 0)))
	oCamera:AddCamera()

	oStack = oScene:CreateActor("PostProcess", ""):AddPostProcessStack()
	CheckWorld()

	local oMaterial = Resources.GetMaterial("Materials/WorldValues.lomat")
	if not oCheck:Expect(oMaterial ~= nil, "Materials/WorldValues.lomat loads") then
		return
	end

	local oCube = oScene:CreateActor("Cube", "")
	oCube:GetTransform():SetLocalPosition(Vector3.new(0, 0.5, 0))
	oCube:AddModelRenderer():SetModel(Resources.GetModel(":Models/Cube.fbx"))
	oCube:AddMaterialRenderer():SetMaterial(0, oMaterial)
end

function WorldCheck:OnUpdate(nDelta)
	nFrame = nFrame + 1

	if nFrame == 2 then
		oCheck:Expect(Resources.GetShader("Shaders/WorldValues.lofx") ~= nil, "a shader reading the world's values loads")
	elseif nFrame == 10 then
		-- Ten frames drawn with the world's values in the engine buffer
		oCheck:Finish()
	end
end

return WorldCheck
