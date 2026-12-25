-- The controls, written at the bottom of the screen, and R to set the scene up again
local UI = require(":Libraries/UI/Init")

local Hud =
{
	sScene = "Scenes/Main.loscene"
}

function Hud:OnStart()
	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(Vector2.new(1280, 720))

	-- The HUD lets the clicks through to the launcher and the lifter
	self.ui = UI.CreateController(oCanvasActor)
	self.ui:SetConsumesInput(false)
	UI.CreateFont("Hud", { size = 20 })

	local oBar = self.ui:Create("DPanel")
	oBar:SetPos(0, 676)
	oBar:SetSize(1280, 44)
	oBar:SetBackgroundColor(Vector4.new(0, 0, 0, 0.45))

	local oLabel = oBar:Add("DLabel")
	oLabel:SetFont("Hud")
	oLabel:SetText("Left click: throw a ball     Right click: lift a crate     R: start again")
	oLabel:SetContentAlignment(5)
	oLabel:SetSize(1280, 44)
end

function Hud:OnUpdate()
	if Inputs.GetKeyDown(Key.R) then
		Scenes.Load(self.sScene)
	end
end

function Hud:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Hud
