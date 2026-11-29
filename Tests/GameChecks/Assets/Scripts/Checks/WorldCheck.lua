-- The world's values and a material's values from Lua: a post process stack's WorldSettings, their defaults, a copy
-- that changes nothing until it is set, and the values read back once set; a material's values of each kind set and
-- read, and refused for a property it lacks or of another type, the material unchanged; then a cube drawn for a few
-- frames with a shader that reads ubo_Weather and ubo_Sky, from a material set from Lua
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

local function CheckMaterial(oMaterial)
	for _, sName in ipairs({ "u_Tint", "u_Offset", "u_Scale", "u_Strength" }) do
		oCheck:Expect(oMaterial:Has(sName), "the material has " .. sName)
	end
	oCheck:Expect(not oMaterial:Has("u_Nope"), "the material has no u_Nope")

	oCheck:Near(oMaterial:GetFloat("u_Strength"), 0.5, "a float read from the file")
	oCheck:Equal(oMaterial:GetFloat("u_Tint"), nil, "a vec4 read as a float")
	oCheck:Equal(oMaterial:GetFloat("u_Nope"), nil, "a missing property read as a float")

	oCheck:Equal(oMaterial:SetFloat("u_Strength", 0.75), true, "a float set")
	oCheck:Near(oMaterial:GetFloat("u_Strength"), 0.75, "the float read back")
	oCheck:Equal(oMaterial:SetVector("u_Tint", Vector4.new(0.2, 0.4, 0.6, 1)), true, "a vec4 set from a Vector4")
	oCheck:Equal(oMaterial:SetVector("u_Tint", Vector3.new(0.9, 0.8, 0.7)), true, "a vec4's xyz set from a Vector3")
	oCheck:Equal(oMaterial:SetVector("u_Offset", Vector3.new(0.1, 0, 0)), true, "a vec3 set")
	oCheck:Equal(oMaterial:SetVector("u_Scale", Vector2.new(1.5, 1)), true, "a vec2 set")

	oCheck:Equal(oMaterial:SetFloat("u_Tint", 1), false, "a float on a vec4 refused")
	oCheck:Equal(oMaterial:SetFloat("u_Nope", 1), false, "a float on a missing property refused")
	oCheck:Equal(oMaterial:SetVector("u_Strength", Vector3.new(1, 1, 1)), false, "a vector on a float refused")
	oCheck:Equal(oMaterial:SetVector("u_Offset", Vector2.new(1, 1)), false, "a Vector2 on a vec3 refused")
	oCheck:Equal(oMaterial:SetVector("u_Scale", Vector4.new(1, 1, 1, 1)), false, "a Vector4 on a vec2 refused")
	oCheck:Equal(oMaterial:SetVector("u_Tint", 1), false, "a number as a vector refused")
	oCheck:Equal(oMaterial:SetVector("u_Nope", Vector4.new(1, 1, 1, 1)), false, "a vector on a missing property refused")
	oCheck:Near(oMaterial:GetFloat("u_Strength"), 0.75, "the float unchanged by the refusals")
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
	CheckMaterial(oMaterial)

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
