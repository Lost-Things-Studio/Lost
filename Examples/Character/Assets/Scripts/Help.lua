-- The controls, written in a corner of the screen
local UI = require(":Libraries/UI/Init")

local Help = {}

local LINES =
{
	"WASD or arrows: walk     Shift: run     Space: jump",
	"Left click: punch     Right drag: turn the camera     Wheel: zoom"
}

function Help:OnStart()
	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(Vector2.new(1280, 720))

	-- The help lets the clicks through to the character and the camera
	self.ui = UI.CreateController(oCanvasActor)
	self.ui:SetConsumesInput(false)
	UI.CreateFont("Help", { size = 19 })

	local oPanel = self.ui:Create("DPanel")
	oPanel:SetPos(16, 16)
	oPanel:SetSize(560, 64)
	oPanel:SetBackgroundColor(Vector4.new(0, 0, 0, 0.45))

	for i, sLine in ipairs(LINES) do
		local oLabel = oPanel:Add("DLabel")
		oLabel:SetFont("Help")
		oLabel:SetText(sLine)
		oLabel:SetContentAlignment(4)
		oLabel:SetPos(14, 6 + (i - 1) * 26)
		oLabel:SetSize(540, 26)
	end
end

function Help:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Help
