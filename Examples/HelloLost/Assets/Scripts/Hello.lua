-- Writes a greeting over the scene with the engine's UI library: a canvas that scales with the window, and two labels
local UI = require(":Libraries/UI/Init")

local Hello =
{
	sGreeting = "Hello, Lost!",
	sHint = "Open Scripts/Spinner.lua, change a speed, and press Play again"
}

-- The canvas is laid out for 1280 x 720 and scales to the window
local kReference = Vector2.new(1280, 720)

function Hello:OnStart()
	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(kReference)

	self.ui = UI.CreateController(oCanvasActor)
	UI.CreateFont("Title", { size = 64 })
	UI.CreateFont("Body", { size = 22 })

	-- A band behind the text keeps it readable over the sky
	local oBand = self.ui:Create("DPanel")
	oBand:SetPos(0, 36)
	oBand:SetSize(kReference.x, 140)
	oBand:SetBackgroundColor(Vector4.new(0.05, 0.06, 0.08, 0.45))

	local oTitle = self.ui:Create("DLabel")
	oTitle:SetFont("Title")
	oTitle:SetText(self.sGreeting)
	oTitle:SetContentAlignment(5)
	oTitle:SetPos(0, 48)
	oTitle:SetSize(kReference.x, 80)

	local oHint = self.ui:Create("DLabel")
	oHint:SetFont("Body")
	oHint:SetText(self.sHint)
	oHint:SetTextColor(Vector4.new(0.88, 0.88, 0.88, 1))
	oHint:SetContentAlignment(5)
	oHint:SetPos(0, 132)
	oHint:SetSize(kReference.x, 32)
end

function Hello:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Hello
