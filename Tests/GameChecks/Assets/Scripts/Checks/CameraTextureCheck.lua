-- Cameras that draw the scene into textures (Camera:SetTargetTexture), read back (Texture:GetPixels): the main camera sees,
-- on its right, a panel of four quarters (red and green above, blue and white below), four times as bright as a screen
-- shows, and, on its left, a screen wearing what a second camera sees of the same scene from further back. A third camera
-- sees that screen as the main one does. Each colour is looked for where the camera has it: the light of the scene kept
-- past 1, whatever effects the scene has, the screen left out of its own image, and shown to the third camera. The second
-- camera never is the main one, though it is the first of the scene; its texture made again at another size is drawn into
-- at that size, and keeps its image once the camera rests. Refused: a texture of bytes, one loaded from a file and a path
-- as a target, pixels written on an "HDR" texture, pixels read out of a texture or from a file's. Its first frames hold
-- the view for a screenshot (--frames 20 --screenshot): the four quarters twice, smaller on the left, over the second
-- camera's dark blue
local Check = require("Scripts/Checks/Check")

local CameraTextureCheck = {}
local oCheck = Check.New("CameraTexture")
local nFrame = 0

local PATTERN = "CameraTexture/Pattern"
local SCREEN = "CameraTexture/Screen"
local THIRD = "CameraTexture/Third"
local FILE = "Textures/Terrain/Hills.png"

-- Where the middles of the panel's quarters are, and what each shows
local LIGHT = 4
local QUARTERS = {
	{ "red", Vector3.new(-0.7, 0.5, 4), { LIGHT, 0, 0 } },
	{ "green", Vector3.new(-1.7, 0.5, 4), { 0, LIGHT, 0 } },
	{ "blue", Vector3.new(-0.7, -0.5, 4), { 0, 0, LIGHT } },
	{ "white", Vector3.new(-1.7, -0.5, 4), { LIGHT, LIGHT, LIGHT } }
}

local SCREEN_MIDDLE = Vector3.new(1.2, 0, 4)
local BACKGROUND = { 0, 0, 0.2 }

local oSecond, oThird = nil, nil

-- A square of 2 m facing the cameras, 4 m ahead of the main one and nX to its left
local function AddPanel(sName, oMaterial, nX)
	local oModel, sError = Resources.CreateModel("CameraTexture/" .. sName, {
		Positions = { 1, 1, 0, -1, 1, 0, 1, -1, 0, -1, -1, 0 },
		Indices = { 0, 2, 3, 0, 3, 1 },
		Normals = { 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1 },
		TexCoords = { 0, 1, 1, 1, 0, 0, 1, 0 }
	})
	oCheck:Expect(oModel ~= nil, "the " .. sName .. " built: " .. tostring(sError))

	local oPanel = Scenes.GetCurrentScene():CreateActor(sName, "")
	oPanel:GetTransform():SetPosition(Vector3.new(nX, 0, 4))
	oPanel:AddModelRenderer():SetModel(oModel)
	oPanel:AddMaterialRenderer():SetMaterial(0, oMaterial)
end

-- The four quarters, two pixels by two
local function MakePattern()
	local oPattern = Resources.CreateTexture(PATTERN, 2, 2, { Filter = "Nearest" })
	local sBytes = string.char(255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255)
	oCheck:Expect(oPattern:SetPixels(0, 0, 2, 2, sBytes), "the pattern written")
	oCheck:Expect(oPattern:GetPixels(0, 0, 2, 2) == sBytes, "and read back")
	oCheck:Expect(oPattern:GetPixels(1, 0, 1, 2) == string.char(0, 255, 0, 255, 255, 255, 255, 255), "its right column read")
	return oPattern
end

-- The place on a camera's texture of a point of the world, in pixels from its top left corner
local function Place(oCamera, vPoint)
	local oTexture = oCamera:GetTargetTexture()
	local vPixel = oCamera:WorldToScreen(vPoint, Vector2.new(oTexture:GetWidth(), oTexture:GetHeight()))
	return math.floor(vPixel.x), math.floor(vPixel.y)
end

-- Compares what a camera drew at a point of the world to a colour
local function ExpectColour(oCamera, vPoint, tColour, sWhat)
	local nX, nY = Place(oCamera, vPoint)
	local sPixel, sError = oCamera:GetTargetTexture():GetPixels(nX, nY, 1, 1)

	if oCheck:Expect(sPixel ~= nil, sWhat .. ": read: " .. tostring(sError)) then
		local tRead = { string.unpack("<ffff", sPixel) }

		for nChannel = 1, 3 do
			oCheck:Near(tRead[nChannel], tColour[nChannel], string.format("%s at (%d, %d), channel %d", sWhat, nX, nY, nChannel), 0.01)
		end
	end
end

local function ExpectSecondImage(sWhen)
	for _, tQuarter in ipairs(QUARTERS) do
		ExpectColour(oSecond, tQuarter[2], tQuarter[3], sWhen .. ", the " .. tQuarter[1] .. " quarter")
	end

	ExpectColour(oSecond, SCREEN_MIDDLE, BACKGROUND, sWhen .. ", nothing where the screen is")
end

-- A camera nZ along the scene
local function AddCamera(sName, nZ)
	local oCamera = Scenes.GetCurrentScene():CreateActor(sName, ""):AddCamera()
	oCamera:GetOwner():GetTransform():SetPosition(Vector3.new(0, 0, nZ))
	return oCamera
end

local function ExpectMain(sName, sWhen)
	oCheck:Equal(Scenes.GetCurrentScene():GetMainCamera():GetOwner():GetName(), sName, "the main camera, " .. sWhen)
end

local function Start()
	local _, nMinor = Application.GetApiVersion()
	oCheck:Expect(nMinor >= 47, "the Lua API at 1.47 at least")

	local oTexture, sError = Resources.CreateTexture(SCREEN, 256, 256, { Format = "HDR" })
	oCheck:Expect(oTexture ~= nil, "an HDR texture made: " .. tostring(sError))
	oCheck:Expect(oTexture:GetPixels(0, 0, 1, 1) == string.pack("<ffff", 0, 0, 0, 1), "black and opaque at first")
	oCheck:Expect(not oTexture:SetPixels(0, 0, 1, 1, "\0\0\0\0"), "no pixels written on it")
	oCheck:Expect(oSecond:GetTargetTexture() == nil, "no target at first")

	-- Refused, the camera keeping what it had
	oCheck:Expect(not oSecond:SetTargetTexture(MakePattern()), "a texture of bytes refused")
	oCheck:Expect(not oSecond:SetTargetTexture(Resources.GetTexture(FILE)), "a texture from a file refused")
	oCheck:Expect(not oSecond:SetTargetTexture(SCREEN), "a path refused")
	oCheck:Expect(oSecond:GetTargetTexture() == nil, "still no target")

	for sWhat, tRead in pairs({
		["a texture from a file"] = { Resources.GetTexture(FILE):GetPixels(0, 0, 1, 1) },
		["a region out of the texture"] = { oTexture:GetPixels(250, 0, 10, 1) },
		["an empty region"] = { oTexture:GetPixels(0, 0, 0, 1) },
		["a region at no whole pixel"] = { oTexture:GetPixels(0.5, 0, 1, 1) }
	}) do
		oCheck:Expect(tRead[1] == nil and type(tRead[2]) == "string", sWhat .. " not read: " .. tostring(tRead[2]))
	end

	oCheck:Expect(oSecond:SetTargetTexture(oTexture), "the texture taken")
	oCheck:Equal(oSecond:GetTargetTexture():GetPath(), SCREEN, "the camera's target")
	oCheck:Expect(oThird:SetTargetTexture(Resources.CreateTexture(THIRD, 128, 128, { Format = "HDR" })), "another one for the third")
	ExpectMain("Main", "the two others with a target")

	local oPatternMaterial = Resources.GetMaterial("Materials/CameraTexturePattern.lomat")
	local oScreenMaterial = Resources.GetMaterial("Materials/CameraTextureScreen.lomat")
	oCheck:Expect(oPatternMaterial:Set("u_DiffuseMap", Resources.GetTexture(PATTERN)), "the pattern set")
	oCheck:Expect(oPatternMaterial:Set("u_Diffuse", Vector4.new(LIGHT, LIGHT, LIGHT, 1)), "its light set")
	oCheck:Expect(oScreenMaterial:Set("u_DiffuseMap", oTexture), "the target set on a material")
	AddPanel("Panel", oPatternMaterial, -1.2)
	AddPanel("Screen", oScreenMaterial, 1.2)
end

-- What the third camera sees on the screen, at the place of the red quarter in the second camera's image
local function ExpectScreen()
	local nX, nY = Place(oSecond, QUARTERS[1][2])
	local vOnScreen = Vector3.new(SCREEN_MIDDLE.x + 1 - 2 * nX / 256, 1 - 2 * nY / 256, SCREEN_MIDDLE.z)
	ExpectColour(oThird, vOnScreen, QUARTERS[1][3], "the red quarter on the screen, by the third camera")
	ExpectColour(oThird, Vector3.new(2, 0.8, 4), BACKGROUND, "the second camera's background on it")
end

function CameraTextureCheck:OnStart()
	-- The second camera first, so that it would be the main one without its texture
	oSecond = AddCamera("Second", -2)
	oSecond:SetClearColor(Vector3.new(table.unpack(BACKGROUND)))
	oThird = AddCamera("Third", 0)
	-- Its effects, tone mapping among them, are for the frame that is shown
	AddCamera("Main", 0):GetOwner():AddPostProcessStack()
	ExpectMain("Second", "before any has a target")
end

function CameraTextureCheck:OnUpdate()
	nFrame = nFrame + 1

	if nFrame == 2 then
		Start()
	elseif nFrame == 22 then
		ExpectSecondImage("256 by 256")
		ExpectScreen()
	elseif nFrame == 23 then
		-- Made again in place, it is drawn into at its new size and proportions
		local oAgain = Resources.CreateTexture(SCREEN, 128, 64, { Format = "HDR", Mipmaps = true })
		oCheck:Equal(oSecond:GetTargetTexture():GetWidth(), 128, "the target's width, made again")
		oCheck:Equal(oAgain:GetHeight(), 64, "its height")
	elseif nFrame == 25 then
		ExpectSecondImage("128 by 64")
		-- At rest: not drawn, its texture as it was
		oSecond:GetOwner():SetActive(false)
		oSecond:SetClearColor(Vector3.new(1, 0, 0))
		ExpectMain("Main", "the second at rest")
	elseif nFrame == 28 then
		ExpectSecondImage("at rest")
		oSecond:GetOwner():SetActive(true)
	elseif nFrame == 30 then
		ExpectColour(oSecond, SCREEN_MIDDLE, { 1, 0, 0 }, "drawn again")
		oCheck:Expect(oSecond:SetTargetTexture(nil), "no target again")
		oCheck:Expect(oSecond:GetTargetTexture() == nil, "none read")
		ExpectMain("Second", "without a target")
	elseif nFrame == 32 then
		-- A target made again as another kind of texture: a warning, and the game goes on
		Resources.CreateTexture(THIRD, 16, 16)
	elseif nFrame == 35 then
		oCheck:Expect(oThird:GetTargetTexture():GetPixels(0, 0, 1, 1) == "\0\0\0\255", "a target of bytes left as it was made")
		oCheck:Finish()
	end
end

return CameraTextureCheck
