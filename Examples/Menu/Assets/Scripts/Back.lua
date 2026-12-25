-- The game scene's hint, and Escape to go back to the menu
local UI = require(":Libraries/UI/Init")

local Back =
{
	sMenuScene = "Scenes/Main.loscene"
}

function Back:OnStart()
	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(Vector2.new(1280, 720))

	self.ui = UI.CreateController(oCanvasActor)
	self.ui:SetConsumesInput(false)
	UI.CreateFont("Hint", { size = 22 })

	local oBar = self.ui:Create("DPanel")
	oBar:SetPos(0, 664)
	oBar:SetSize(1280, 56)
	oBar:SetBackgroundColor(Vector4.new(0, 0, 0, 0.5))

	local oLabel = oBar:Add("DLabel")
	oLabel:SetFont("Hint")
	oLabel:SetTextKey("game.hint")
	oLabel:SetContentAlignment(5)
	oLabel:SetSize(1280, 56)
end

function Back:OnUpdate()
	if Inputs.GetKeyDown(Key.ESCAPE) then
		Scenes.Load(self.sMenuScene)
	end
end

function Back:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Back
