-- The engine's shaders compile, every variant of them (a shader compiles all its variants when it loads, and logs an
-- error for one that fails); a shader built on Standard's extension points compiles and draws; the fog is a material
-- option of Standard and Unlit; an additive and a premultiplied material draw in the transparent pass; the scene's
-- depth reaches a transparent material and a custom effect of the post process stack, in their slots
local Check = require("Scripts/Checks/Check")

local ShadersCheck = {}
local oCheck = Check.New("Shaders")
local nFrame = 0

local tEngineShaders = {
	"Atmosphere", "Image", "Particle", "ShadowFallback", "Skysphere", "Standard", "Text", "Unlit",
	"PostProcess/ApplyExposure", "PostProcess/AutoExposure", "PostProcess/Blit", "PostProcess/Bloom",
	"PostProcess/BloomDownsampling", "PostProcess/BloomUpsampling", "PostProcess/FXAA", "PostProcess/Luminance",
	"PostProcess/Tonemapping",
}

local function Object(sName, sModel, sMaterial, vPosition, vScale)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:GetTransform():SetLocalScale(vScale or Vector3.new(1, 1, 1))
	oActor:AddModelRenderer():SetModel(Resources.GetModel(sModel))
	local oMaterial = Resources.GetMaterial(sMaterial)
	oCheck:Expect(oMaterial ~= nil, sMaterial .. " loads")
	oActor:AddMaterialRenderer():SetMaterial(0, oMaterial)
end

function ShadersCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 3, -9))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(15, 0, 0)))
	oCamera:AddCamera()

	local oSun = oScene:CreateActor("Sun", "")
	oSun:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(50, -30, 0)))
	oSun:AddDirectionalLight()

	local oStack = oScene:CreateActor("PostProcess", ""):AddPostProcessStack()
	local oFog = oStack:GetFogSettings()
	oFog.Enabled = true
	oFog.Color = Vector3.new(0.7, 0.75, 0.8)
	oFog.Start = 6
	oFog.Density = 0.08
	oFog.MaxOpacity = 0.9
	oFog.Intensity = 1
	oStack:SetFogSettings(oFog)

	Object("Ground", ":Models/Cube.fbx", "Materials/Ground.lomat", Vector3.new(0, -0.5, 6), Vector3.new(30, 0.2, 30))
	Object("Hooked", ":Models/Sphere.fbx", "Materials/Hooked.lomat", Vector3.new(0, 0.8, 1))
	Object("Fogged", ":Models/Sphere.fbx", "Materials/Standard.lomat", Vector3.new(-3, 1, 14))
	Object("NotFogged", ":Models/Sphere.fbx", "Materials/StandardNoFog.lomat", Vector3.new(3, 1, 14))
	Object("UnlitFogged", ":Models/Cube.fbx", "Materials/UnlitFog.lomat", Vector3.new(0, 0.5, 18))
	Object("Additive", ":Models/Cube.fbx", "Materials/Additive.lomat", Vector3.new(-2.2, 1.6, 2), Vector3.new(1.6, 1.6, 0.1))
	Object("Premultiplied", ":Models/Cube.fbx", "Materials/Premultiplied.lomat", Vector3.new(2.2, 1.6, 2), Vector3.new(1.6, 1.6, 0.1))
	Object("SoftEdge", ":Models/Cube.fbx", "Materials/SoftEdge.lomat", Vector3.new(0, -0.4, 4), Vector3.new(3, 0.6, 0.1))

	-- The custom effects: four slots from 1, one filled, the rest empty, and nothing out of range
	local oDepthFog = Resources.GetMaterial("Materials/DepthFog.lomat")
	oCheck:Expect(oStack:GetCustomEffectCount() == 4, "a post process stack has four custom effect slots")
	oCheck:Expect(oStack:GetCustomEffect(1) == nil, "a slot starts empty")
	oStack:SetCustomEffect(1, oDepthFog)
	oStack:SetCustomEffect(0, oDepthFog)
	oStack:SetCustomEffect(5, oDepthFog)
	oCheck:Expect(oDepthFog ~= nil and oStack:GetCustomEffect(1) ~= nil, "a material in slot 1")
	oCheck:Expect(oStack:GetCustomEffect(0) == nil and oStack:GetCustomEffect(2) == nil and oStack:GetCustomEffect(5) == nil, "nothing in slot 2, nor out of range")

	-- A stack read from the scene file keeps its slots (custom_effect_1 is the second): switched off, it draws nothing
	local oSaved = oScene:FindActorByName("SavedStack"):GetPostProcessStack()
	oCheck:Expect(oSaved:GetCustomEffect(2) ~= nil and oSaved:GetCustomEffect(1) == nil, "a slot read from the scene file")
end

function ShadersCheck:OnUpdate(nDelta)
	nFrame = nFrame + 1

	if nFrame == 2 then
		for _, sName in ipairs(tEngineShaders) do
			oCheck:Expect(Resources.GetShader(":Shaders/" .. sName .. ".lofx") ~= nil, sName .. " loads")
		end
		oCheck:Expect(Resources.GetShader("Shaders/Hooked.lofx") ~= nil, "a shader built on Standard's extension points loads")
		oCheck:Expect(Resources.GetShader("Shaders/DepthFog.lofx") ~= nil, "a custom effect reading the scene's depth loads")
		oCheck:Expect(Resources.GetShader("Shaders/SoftEdge.lofx") ~= nil, "a transparent shader reading the scene's depth loads")
	elseif nFrame == 10 then
		-- Ten frames drawn: every pass (shadows, depth pre-pass, opaque, transparent) has used the materials above
		oCheck:Finish()
	end
end

return ShadersCheck
