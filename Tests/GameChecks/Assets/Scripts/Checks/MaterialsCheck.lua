-- A material's properties read and written from a script (Material:Get, Material:Set), on the engine's Default
-- material as Standard's shader gives it its uniforms: a colour, numbers, a pair of numbers; no texture read where it
-- has none (RuntimeTexture sets one); a value of another kind, or a name it has no uniform of, refused; Material() still
-- an asset reference
local Check = require("Scripts/Checks/Check")

local MaterialsCheck = {}
local oCheck = Check.New("Materials")
local nFrame = 0

function MaterialsCheck:OnUpdate()
	nFrame = nFrame + 1

	if nFrame ~= 2 then return end

	local oMaterial = Resources.GetMaterial(":Materials/Default.lomat")
	oCheck:Expect(oMaterial ~= nil, "Default.lomat loads")

	if oMaterial ~= nil then
		oCheck:Equal(oMaterial:GetPath(), ":Materials/Default.lomat", "its path")
		oCheck:Expect(oMaterial:HasProperty("u_Albedo") and oMaterial:HasProperty("u_Roughness") and not oMaterial:HasProperty("u_Nothing"), "its shader's uniforms, and no other")

		local vAlbedo = oMaterial:Get("u_Albedo")
		oCheck:Expect(vAlbedo ~= nil and vAlbedo.x == 1 and vAlbedo.w == 1, "a colour read")
		oCheck:Near(oMaterial:Get("u_Roughness"), 0.5, "a number read")
		oCheck:Expect(oMaterial:Get("u_TextureTiling").x == 1, "a pair of numbers read")
		oCheck:Expect(oMaterial:Get("u_AlbedoMap") == nil and oMaterial:Get("u_Nothing") == nil, "no texture where it has none, nor unknown name, read")

		oCheck:Expect(oMaterial:Set("u_Albedo", Vector4.new(1, 0, 0, 1)), "a colour set")
		oCheck:Expect(oMaterial:Get("u_Albedo").y == 0, "and read back")
		oCheck:Expect(oMaterial:Set("u_Roughness", 0.25), "a number set")
		oCheck:Near(oMaterial:Get("u_Roughness"), 0.25, "and read back")
		oCheck:Expect(oMaterial:Set("u_TextureTiling", Vector2.new(2, 3)) and oMaterial:Get("u_TextureTiling").y == 3, "a pair of numbers set")

		oCheck:Expect(not oMaterial:Set("u_Roughness", Vector3.new(1, 1, 1)), "a value of another kind refused")
		oCheck:Expect(not oMaterial:Set("u_AlbedoMap", 1.0), "a number on a texture refused")
		oCheck:Expect(not oMaterial:Set("u_Nothing", 1.0), "an unknown name refused")
		oCheck:Near(oMaterial:Get("u_Roughness"), 0.25, "the refused leaving it as it was")
	end

	local oReference = Material()
	oCheck:Expect(type(oReference) == "userdata" and oReference.path == "", "Material() still an asset reference")

	oCheck:Finish()
end

return MaterialsCheck
