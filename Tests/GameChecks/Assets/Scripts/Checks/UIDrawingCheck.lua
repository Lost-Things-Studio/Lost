-- Shapes drawn on UI elements, from Lua: a drawing's shapes and their count, what it refuses, and, drawn for a
-- screenshot (--frames 4 --screenshot), a panel of every shape, translucent lines over each other, a clipping panel
-- whose drawing runs past its edges (none of the red may show outside it), a drawing on a world space canvas, and the
-- UI library's lines (DPolyline), drawn with their panel's drawing
local Check = require("Scripts/Checks/Check")
local UI = Resources.GetScript(":Libraries/UI/Init.lua")

local UIDrawingCheck = {}
local oCheck = Check.New("UIDrawing")
local nFrame = 0
local t = {}

local kGrey = Vector4.new(0.35, 0.35, 0.35, 1)
local kRed = Vector4.new(0.9, 0.15, 0.15, 1)
local kBlue = Vector4.new(0.2, 0.4, 0.9, 1)
local kYellow = Vector4.new(0.95, 0.8, 0.2, 1)
local kWhite = Vector4.new(1, 1, 1, 1)
local kGlass = Vector4.new(1, 1, 1, 0.5)

local function AddElement(oParent, sName, vPosition, vSize, vTint)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	local oTransform = oActor:GetTransform()
	oTransform:EnableUIData()
	oTransform:SetUIAnchorPreset(AnchorPreset.TOP_LEFT)
	oTransform:SetUIPivot(Vector2.new(-1, -1))
	oTransform:SetUIPosition(vPosition)
	oTransform:SetUISize(vSize)
	oActor:SetParent(oParent)

	if vTint then
		oActor:AddImage():SetTint(vTint)
	end

	return oActor
end

local function Fails(fCall)
	local bOk, sError = pcall(fCall)
	return not bOk, tostring(sError)
end

function UIDrawingCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()
	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:AddCamera()

	local oCanvas = oScene:CreateActor("Canvas", "")
	oCanvas:AddCanvas()

	-- Every shape on a grey panel, over its image
	local oPanel = AddElement(oCanvas, "Shapes", Vector2.new(60, -60), Vector2.new(700, 420), kGrey)
	local oDrawing = oPanel:AddDrawing()
	t.oDrawing = oDrawing
	oDrawing:DrawGradient(20, 20, 200, 120, kBlue, kRed)
	oDrawing:DrawGradient(240, 20, 200, 120, kYellow, kBlue, true)
	oDrawing:DrawOutline(460, 20, 220, 120, 8, kWhite)
	oDrawing:DrawRect(480, 40, 60, 80, kRed)
	oDrawing:DrawCircle(110, 250, 70, kYellow)
	oDrawing:DrawRoundedRect(220, 180, 200, 140, 30, kBlue)
	oDrawing:DrawLine(440, 180, 680, 320, 6, kWhite)
	-- A zigzag, mitred, and a turn too sharp, cut square across
	oDrawing:DrawPolyline({ Vector2.new(30, 400), Vector2.new(120, 340), Vector2.new(210, 400), Vector2.new(300, 340) }, 12, kYellow)
	oDrawing:DrawPolyline({ Vector2.new(330, 400), Vector2.new(520, 360), Vector2.new(340, 345) }, 12, kRed)
	-- A closed frame whose width grows round it
	oDrawing:DrawPolyline({ { x = 560, y = 340, w = 2 }, { x = 680, y = 340, w = 6 }, { x = 680, y = 400, w = 10 }, { x = 560, y = 400, w = 14 } }, 4, kWhite, true)

	-- Translucent lines crossing: where they cross is lighter, each line the same all along
	local oGlass = AddElement(oCanvas, "Glass", Vector2.new(800, -60), Vector2.new(300, 300), kGrey)
	local oGlassDrawing = oGlass:AddDrawing()
	oGlassDrawing:DrawLine(20, 150, 280, 150, 30, kGlass)
	oGlassDrawing:DrawLine(150, 20, 150, 280, 30, kGlass)
	oGlassDrawing:DrawPolyline({ Vector2.new(40, 40), Vector2.new(260, 40), Vector2.new(260, 260) }, 20, kGlass)

	-- A clipping panel, its drawing running past its edges in red
	local oClip = AddElement(oCanvas, "Clip", Vector2.new(60, -520), Vector2.new(400, 200), kGrey)
	oClip:GetTransform():SetUIClipChildren(true)
	local oInside = AddElement(oClip, "Inside", Vector2.new(0, 0), Vector2.new(400, 200))
	local oInsideDrawing = oInside:AddDrawing()
	oInsideDrawing:DrawRect(300, 100, 300, 200, kRed)
	oInsideDrawing:DrawCircle(0, 0, 80, kRed)
	oInsideDrawing:DrawRect(150, 50, 100, 100, kBlue)

	-- A drawing on a world space canvas, in front of the camera
	local oPlate = oScene:CreateActor("Plate", "")
	local oWorld = oPlate:AddCanvas()
	oWorld:SetRenderMode(CanvasRenderMode.WORLD_SPACE)
	oWorld:SetReferenceResolution(Vector2.new(400, 300))
	oWorld:SetWorldScale(0.004)
	oPlate:GetTransform():SetWorldPosition(Vector3.new(0.6, -0.8, 4))
	oPlate:GetTransform():SetWorldRotation(Quaternion.new(Vector3.new(0, 200, 0)))
	local oWorldPanel = AddElement(oPlate, "WorldPanel", Vector2.new(20, -20), Vector2.new(250, 150), kGrey)
	oWorldPanel:AddDrawing():DrawRoundedRect(20, 20, 210, 110, 20, kYellow)

	-- The UI library's lines: a translucent one with a sharp turn, a closed one, a part of an arc, and one textured
	local oUI = UI.CreateController()
	t.oLine = oUI:Create("DPolyline")
	t.oLine:SetPos(1200, 60)
	t.oLine:SetSize(400, 300)
	t.oLine:SetPoints({ { x = 20, y = 280 }, { x = 200, y = 20 }, { x = 380, y = 280, w = 40 } })
	t.oLine:SetThickness(16)
	t.oLine:SetColor(kGlass)

	t.oFrame = oUI:Create("DPolyline")
	t.oFrame:SetPos(1200, 400)
	t.oFrame:SetSize(300, 200)
	t.oFrame:SetPoints({ { x = 20, y = 20 }, { x = 280, y = 20 }, { x = 280, y = 180 }, { x = 20, y = 180 } })
	t.oFrame:SetClosed(true)
	t.oFrame:SetThickness(10)
	t.oFrame:SetColor(kBlue)

	t.oArc = oUI:Create("DPolyline")
	t.oArc:SetPos(1550, 400)
	t.oArc:SetSize(300, 300)
	t.oArc:SetArc(150, 150, 120, 90, -360, 48)
	t.oArc:SetThickness(14)
	t.oArc:SetColor(kYellow)
	t.oArc:SetFraction(0.6)

	t.oTextured = oUI:Create("DPolyline")
	t.oTextured:SetPos(800, 700)
	t.oTextured:SetSize(300, 200)
	t.oTextured:SetPoints({ { x = 20, y = 180 }, { x = 150, y = 20 }, { x = 280, y = 180 } })
	t.oTextured:SetThickness(12)
	t.oTextured:SetTexture(Resources.GetTexture(":Textures/Overload.png"))
end

local function CheckShapes()
	local nMajor, nMinor = Application.GetApiVersion()
	oCheck:Expect(nMajor == 1 and nMinor >= 32, "the Lua API is 1.32 or a later 1.x: " .. nMajor .. "." .. nMinor)

	local oDrawing = t.oDrawing
	oCheck:Equal(oDrawing:GetShapeCount(), 10, "every shape drawn")
	oCheck:Expect(oDrawing:GetOwner():GetDrawing() == oDrawing, "the actor's drawing")

	-- A shape too small to be seen is none
	local oSpareActor = Scenes.GetCurrentScene():CreateActor("Spare", "")
	local oSpare = oSpareActor:AddDrawing()
	oSpare:DrawRect(0, 0, 0, 10, kRed)
	oSpare:DrawLine(0, 0, 10, 0, 0, kRed)
	oSpare:DrawPolyline({ Vector2.new(5, 5) }, 2, kRed)
	oCheck:Equal(oSpare:GetShapeCount(), 0, "nothing too small to be seen")

	local bFailed, sError = Fails(function() oSpare:DrawPolyline({ Vector2.new(0, 0), "far" }, 2, kRed) end)
	oCheck:Expect(bFailed and sError:find("point 2 is a Vector2, or a table with x, y and w", 1, true) ~= nil, "a point of another kind: " .. sError)

	oSpare:DrawRect(0, 0, 10, 10, kRed)
	oSpare:Clear()
	oCheck:Equal(oSpare:GetShapeCount(), 0, "cleared")
	oSpareActor:RemoveDrawing()
	oCheck:Expect(oSpareActor:GetDrawing() == nil, "removed")

	-- The library's lines are one shape each on their panel's drawing, with no segment panel
	oCheck:Equal(t.oLine:GetDrawing():GetShapeCount(), 1, "a DPolyline drawn as one shape")
	oCheck:Equal(#t.oLine.m_Segments, 0, "without segment panels")
	oCheck:Equal(t.oFrame:GetDrawing():GetShapeCount(), 1, "a closed one too")
	oCheck:Equal(t.oArc:GetDrawing():GetShapeCount(), 1, "and a part of an arc")
	oCheck:Expect(t.oTextured:GetDrawing():GetShapeCount() == 0 and #t.oTextured.m_Segments == 2, "a textured one drawn as its segments")

	-- Without its texture, it goes back to its drawing at the controller's next update
	t.oTextured:SetTexture(nil)
end

local function CheckUntextured()
	oCheck:Equal(t.oTextured:GetDrawing():GetShapeCount(), 1, "drawn again without its texture")
	oCheck:Expect(not t.oTextured.m_Segments[1]:IsVisible(), "its segments hidden")
end

function UIDrawingCheck:OnUpdate()
	nFrame = nFrame + 1

	if nFrame == 4 then
		CheckShapes()
	elseif nFrame == 6 then
		CheckUntextured()
		oCheck:Finish()
	end
end

return UIDrawingCheck
