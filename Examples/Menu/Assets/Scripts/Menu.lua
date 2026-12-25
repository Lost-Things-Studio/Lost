-- A main menu with the engine's UI library: Play, Settings and Quit, and a settings panel with the language, the
-- volume and the controls. Every text comes from Translations/<language>.json by its key, so the menu changes
-- language as soon as the player picks another
local UI = require(":Libraries/UI/Init")
local GameSettings = require("Scripts/GameSettings")

local Menu =
{
	sGameScene = "Scenes/Game.loscene"
}

-- The canvas is laid out for 1280 x 720 and scales to the window
local kWidth, kHeight = 1280, 720
local kAccent = Vector4.new(0.94, 0.63, 0.19, 1)
local kPanel = Vector4.new(0.06, 0.07, 0.09, 0.82)

local function Label(oParent, sKey, sFont, nX, nY, nWidth, nHeight, nAlign)
	local oLabel = oParent:Add("DLabel")
	oLabel:SetFont(sFont)
	oLabel:SetTextKey(sKey)
	oLabel:SetContentAlignment(nAlign or 4)
	oLabel:SetPos(nX, nY)
	oLabel:SetSize(nWidth, nHeight)
	return oLabel
end

local function Button(oParent, sKey, nX, nY, nWidth, nHeight, fClick)
	local oButton = oParent:Add("DButton")
	oButton:SetFont("Button")
	if sKey then
		oButton:SetTextKey(sKey)
	end
	oButton:SetPos(nX, nY)
	oButton:SetSize(nWidth, nHeight)
	oButton.DoClick = fClick
	return oButton
end

function Menu:OnStart()
	GameSettings.Apply()

	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(Vector2.new(kWidth, kHeight))

	self.ui = UI.CreateController(oCanvasActor)
	UI.CreateFont("Title", { size = 68 })
	UI.CreateFont("Heading", { size = 30 })
	UI.CreateFont("Button", { size = 24 })
	UI.CreateFont("Body", { size = 21 })

	-- The left column: the title and the three buttons
	local oRoot = self.ui:Create("DPanel")
	oRoot:SetPaintBackground(false)
	oRoot:SetPos(0, 0)
	oRoot:SetSize(kWidth, kHeight)
	self.oRoot = oRoot

	-- A band behind the left column keeps its text readable over the scene
	local oBand = oRoot:Add("DPanel")
	oBand:SetBackgroundColor(Vector4.new(0.06, 0.07, 0.09, 0.55))
	oBand:SetPos(0, 0)
	oBand:SetSize(520, kHeight)

	local oTitle = Label(oRoot, "menu.title", "Title", 80, 110, 560, 84)
	oTitle:SetTextColor(kAccent)
	Label(oRoot, "menu.subtitle", "Body", 84, 192, 420, 60)

	Button(oRoot, "menu.play", 80, 290, 300, 56, function() Scenes.Load(self.sGameScene) end)
	Button(oRoot, "menu.settings", 80, 362, 300, 56, function() self:ShowSettings(not self.oSettings:IsVisible()) end)
	Button(oRoot, "menu.quit", 80, 434, 300, 56, function() Application.Quit() end)

	self:BuildSettings(oRoot)
	self:ShowSettings(false)
end

function Menu:BuildSettings(oRoot)
	local oPanel = oRoot:Add("DPanel")
	oPanel:SetBackgroundColor(kPanel)
	oPanel:SetPos(560, 80)
	oPanel:SetSize(640, 570)
	self.oSettings = oPanel

	Label(oPanel, "settings.title", "Heading", 28, 16, 400, 44)

	-- The language: a button that goes through the project's tables, each named in its own language
	Label(oPanel, "settings.language", "Body", 28, 80, 300, 44)
	self.oLanguage = Button(oPanel, nil, 340, 80, 272, 44, function() self:NextLanguage() end)

	-- The volume, which the game keeps in its own save file
	Label(oPanel, "settings.volume", "Body", 28, 136, 300, 44)
	Button(oPanel, nil, 340, 136, 56, 44, function() self:ChangeVolume(-0.1) end):SetText("-")
	self.oVolume = oPanel:Add("DLabel")
	self.oVolume:SetFont("Body")
	self.oVolume:SetContentAlignment(5)
	self.oVolume:SetPos(396, 136)
	self.oVolume:SetSize(160, 44)
	Button(oPanel, nil, 556, 136, 56, 44, function() self:ChangeVolume(0.1) end):SetText("+")

	-- The controls: one row per action of Settings/InputActions.json, its first input on a button that rebinds it
	Label(oPanel, "settings.controls", "Heading", 28, 196, 400, 44)
	self.tBindings = {}
	for i, sAction in ipairs(Inputs.GetActionNames()) do
		local nY = 246 + (i - 1) * 48
		Label(oPanel, "action." .. sAction, "Body", 28, nY, 300, 42)
		self.tBindings[sAction] = Button(oPanel, nil, 340, nY, 272, 42, function() self:WaitForInput(sAction) end)
	end

	Button(oPanel, "settings.reset", 28, 500, 300, 46, function()
		Inputs.ResetBindings()
		self:Refresh()
	end)
	Button(oPanel, "settings.back", 452, 500, 160, 46, function() self:ShowSettings(false) end)
end

function Menu:ShowSettings(bVisible)
	self.sWaiting = nil
	self.oSettings:SetVisible(bVisible)
	self:Refresh()
end

function Menu:NextLanguage()
	local tLanguages = Localization.GetLanguages()
	for i, tLanguage in ipairs(tLanguages) do
		if tLanguage.code == Localization.GetLanguage() then
			Localization.SetLanguage(tLanguages[i % #tLanguages + 1].code)
			break
		end
	end
	self:Refresh()
end

function Menu:ChangeVolume(nStep)
	GameSettings.SetVolume(GameSettings.GetVolume() + nStep)
	self:Refresh()
end

function Menu:WaitForInput(sAction)
	self:Refresh()
	self.sWaiting = sAction
	self.tBindings[sAction]:SetTextKey("settings.press")
end

-- Shows the current values: the language's name, the volume, and each action's first input in words
function Menu:Refresh()
	for _, tLanguage in ipairs(Localization.GetLanguages()) do
		if tLanguage.code == Localization.GetLanguage() then
			self.oLanguage:SetText(tLanguage.name)
		end
	end

	self.oVolume:SetText(string.format("%d %%", math.floor(GameSettings.GetVolume() * 100 + 0.5)))

	for sAction, oButton in pairs(self.tBindings) do
		local sInput = Inputs.GetBindings(sAction)[1]
		if sInput == "" then
			oButton:SetTextKey("settings.unbound")
		else
			oButton:SetText(Inputs.GetInputName(sInput))
		end
	end
end

function Menu:OnUpdate()
	if not self.sWaiting then
		return
	end

	-- The next input pressed takes the action's first slot; Escape gives up, and a click is left to the menu
	local sInput = Inputs.GetPressedInput()
	if sInput and sInput ~= "MOUSE_LEFT" then
		if sInput ~= "ESCAPE" then
			Inputs.SetBinding(self.sWaiting, 1, sInput)
		end
		self.sWaiting = nil
		self:Refresh()
	end
end

function Menu:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Menu
