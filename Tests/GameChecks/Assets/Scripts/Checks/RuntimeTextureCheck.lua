-- Textures made from Lua (Resources.CreateTexture, Texture:SetPixels) and set on a material (Material:Set): a texture of
-- four quarters, red and green above, blue and white below, a yellow square written in its middle, drawn on a quad
-- built from Lua in front of the camera; a texture made again in place at its path, a handle on it seeing its new size;
-- a "Red" texture of one byte a pixel; what is refused: a path a file holds, a size, an option, a region out of the
-- texture, bytes of another count, a texture loaded from a file, a value of another kind on a sampler. Its first frames
-- hold the view for a screenshot (--frames 20 --screenshot): the quarters in their corners, the yellow in the middle
local Check = require("Scripts/Checks/Check")

local RuntimeTextureCheck = {}
local oCheck = Check.New("RuntimeTexture")
local nFrame = 0

local SIZE = 64
local PATH = "RuntimeTexture/Quarters"

-- The bytes of a region of one colour
local function Fill(nWidth, nHeight, nR, nG, nB, nA)
	return string.rep(string.char(nR, nG, nB, nA), nWidth * nHeight)
end

-- The four quarters, row by row from the top
local function Quarters()
	local nHalf = SIZE // 2
	local sTop = Fill(nHalf, 1, 255, 0, 0, 255) .. Fill(nHalf, 1, 0, 255, 0, 255)
	local sBottom = Fill(nHalf, 1, 0, 0, 255, 255) .. Fill(nHalf, 1, 255, 255, 255, 255)
	return string.rep(sTop, nHalf) .. string.rep(sBottom, nHalf)
end

-- A square of 2 m facing the camera 3 m ahead: the camera sees +X on its left, so the texture's left edge (u = 0) is at
-- +X, and its top (v = 1) above
local function AddQuad(oMaterial)
	local oModel, sError = Resources.CreateModel("RuntimeTexture/Quad", {
		Positions = { 1, 1, 3, -1, 1, 3, 1, -1, 3, -1, -1, 3 },
		Indices = { 0, 2, 3, 0, 3, 1 },
		Normals = { 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1 },
		TexCoords = { 0, 1, 1, 1, 0, 0, 1, 0 }
	})
	oCheck:Expect(oModel ~= nil, "the quad built: " .. tostring(sError))

	local oQuad = Scenes.GetCurrentScene():CreateActor("Quad", "")
	oQuad:AddModelRenderer():SetModel(oModel)
	oQuad:AddMaterialRenderer():SetMaterial(0, oMaterial)
end

function RuntimeTextureCheck:OnStart()
	Scenes.GetCurrentScene():CreateActor("Camera", ""):AddCamera()
end

function RuntimeTextureCheck:OnUpdate()
	nFrame = nFrame + 1

	if nFrame == 2 then
		local _, nMinor = Application.GetApiVersion()
		oCheck:Expect(nMinor >= 34, "the Lua API at 1.34 at least")

		-- Made, written, and set on a material
		local oTexture, sError = Resources.CreateTexture(PATH, SIZE, SIZE, { Filter = "Nearest" })
		oCheck:Expect(oTexture ~= nil and sError == nil, "a texture made: " .. tostring(sError))

		if oTexture ~= nil then
			oCheck:Equal(oTexture:GetPath(), PATH, "its path")
			oCheck:Equal(oTexture:GetWidth(), SIZE, "its width")
			oCheck:Equal(oTexture:GetHeight(), SIZE, "its height")
			oCheck:Expect(Resources.GetTexture(PATH) ~= nil and Resources.GetTexture(PATH):GetWidth() == SIZE, "found at its path")
			oCheck:Expect(oTexture:SetPixels(0, 0, SIZE, SIZE, Quarters()), "the quarters written")
			oCheck:Expect(oTexture:SetPixels(24, 24, 16, 16, Fill(16, 16, 255, 255, 0, 255)), "the yellow square written")

			oCheck:Expect(not oTexture:SetPixels(60, 60, 8, 8, Fill(8, 8, 0, 0, 0, 255)), "a region out of the texture refused")
			oCheck:Expect(not oTexture:SetPixels(-1, 0, 1, 1, Fill(1, 1, 0, 0, 0, 255)), "a region before its edge refused")
			oCheck:Expect(not oTexture:SetPixels(0, 0, 0, 4, ""), "an empty region refused")
			oCheck:Expect(not oTexture:SetPixels(0, 0, 2, 2, Fill(1, 1, 0, 0, 0, 255)), "bytes of another count refused")
			oCheck:Expect(not oTexture:SetPixels(0, 0, 1, 1, 5), "pixels that are no string refused")
			oCheck:Expect(not oTexture:SetPixels(0.5, 0, 1, 1, Fill(1, 1, 0, 0, 0, 255)), "a region at no whole pixel refused")

			local oMaterial = Resources.GetMaterial("Materials/RuntimeTexture.lomat")
			oCheck:Expect(oMaterial ~= nil, "the material loads")

			if oMaterial ~= nil then
				oCheck:Expect(oMaterial:Get("u_DiffuseMap") == nil, "no texture on it at first")
				oCheck:Expect(oMaterial:Set("u_DiffuseMap", oTexture), "the texture set on its sampler")
				local oHeld = oMaterial:Get("u_DiffuseMap")
				oCheck:Expect(oHeld ~= nil and oHeld:GetPath() == PATH, "and read back")

				oCheck:Expect(not oMaterial:Set("u_DiffuseMap", 1.0), "a number on the sampler refused")
				oCheck:Expect(not oMaterial:Set("u_DiffuseMap", nil), "nil on the sampler refused")
				oCheck:Expect(not oMaterial:Set("u_Diffuse", oTexture), "the texture on a colour refused")
				oCheck:Expect(oMaterial:Get("u_DiffuseMap"):GetPath() == PATH, "the refused leaving the texture on")

				AddQuad(oMaterial)
			end
		end

		-- Made again in place: a handle on it sees the new size
		local oFirst = Resources.CreateTexture("RuntimeTexture/Again", 8, 8)
		local oAgain = Resources.CreateTexture("RuntimeTexture/Again", 16, 4, { Wrap = "Repeat", Mipmaps = true })
		oCheck:Expect(oFirst ~= nil and oAgain ~= nil, "a texture made twice at a path")

		if oFirst ~= nil and oAgain ~= nil then
			oCheck:Equal(oFirst:GetWidth(), 16, "the first handle's width, after")
			oCheck:Equal(oFirst:GetHeight(), 4, "the first handle's height, after")
			oCheck:Expect(oAgain:SetPixels(0, 0, 16, 4, Fill(16, 4, 10, 20, 30, 255)), "written, with its mipmaps")
		end

		-- One byte a pixel
		local oMask = Resources.CreateTexture("RuntimeTexture/Mask", 4, 2, { Format = "Red", Filter = "Linear", Wrap = "Clamp", Mipmaps = false })
		oCheck:Expect(oMask ~= nil, "a Red texture made")

		if oMask ~= nil then
			oCheck:Expect(oMask:SetPixels(0, 0, 4, 2, string.rep("\128", 8)), "one byte a pixel written")
			oCheck:Expect(not oMask:SetPixels(0, 0, 4, 2, Fill(4, 2, 0, 0, 0, 255)), "four bytes a pixel refused")
			oCheck:Expect(oMask:SetPixels(1, 1, 2, 1, "\0\255"), "a region of one row written")
		end

		-- Refused
		local oFile = Resources.GetTexture("Textures/Terrain/Hills.png")
		oCheck:Expect(oFile ~= nil, "a texture loaded from a file")

		if oFile ~= nil then
			local oNone, sWhy = Resources.CreateTexture("Textures/Terrain/Hills.png", 4, 4)
			oCheck:Expect(oNone == nil and type(sWhy) == "string", "its path refused: " .. tostring(sWhy))
			oCheck:Expect(oFile:GetWidth() > 0 and oFile:GetPath() == "Textures/Terrain/Hills.png", "its size and path read")
			oCheck:Expect(not oFile:SetPixels(0, 0, 1, 1, Fill(1, 1, 0, 0, 0, 255)), "its pixels not written")
		end

		local tRefused = {
			{ "", 4, 4, nil, "an empty path" },
			{ "RuntimeTexture/Zero", 0, 4, nil, "a width of 0" },
			{ "RuntimeTexture/Big", 4097, 4, nil, "a height past 4096" },
			{ "RuntimeTexture/Half", 2.5, 4, nil, "a width of no whole pixel" },
			{ "RuntimeTexture/Odd", 4, 4, { Filter = "Smooth" }, "an unknown filter" },
			{ "RuntimeTexture/Odd", 4, 4, { Format = "RG" }, "an unknown format" },
			{ "RuntimeTexture/Odd", 4, 4, { Mipmaps = "yes" }, "mipmaps that are no boolean" },
			{ "RuntimeTexture/Odd", 4, 4, { Colour = "Red" }, "an unknown option" },
			{ "RuntimeTexture/Odd", 4, 4, "Nearest", "options that are no table" }
		}

		for _, tCase in ipairs(tRefused) do
			local oNone, sWhy = Resources.CreateTexture(tCase[1], tCase[2], tCase[3], tCase[4])
			oCheck:Expect(oNone == nil and type(sWhy) == "string", tCase[5] .. " refused")
		end


		local oReference = Texture()
		oCheck:Expect(type(oReference) == "userdata" and oReference.path == "", "Texture() still an asset reference")
	elseif nFrame == 25 then
		oCheck:Finish()
	end
end

return RuntimeTextureCheck
