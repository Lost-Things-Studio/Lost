-- The UI's geometry from Lua, as the engine draws it: a canvas's scale and size for a view's size, an element's
-- corners, rectangle and the points on it (anchored, turned, under a layout), a text's carets, the scene's main
-- camera and its matrices, siblings put in order, and a size of zero that stays zero; then the UI library on them: its
-- controller following the main camera, a label's text size, the Z order of panels, a text entry's caret
local Check = require("Scripts/Checks/Check")
local UI = Resources.GetScript(":Libraries/UI/Init.lua")

local UIApiCheck = {}
local oCheck = Check.New("UIApi")
local nFrame = 0
local t = {}

local kFont = ":Fonts/Roboto-Regular.ttf"
local kView = Vector2.new(1280, 720)

local function Near(a, b, nTolerance)
	return a ~= nil and b ~= nil and math.abs(a - b) <= (nTolerance or 0.01)
end

local function NearVector(vA, vB, nTolerance)
	return vA ~= nil and Near(vA.x, vB.x, nTolerance) and Near(vA.y, vB.y, nTolerance)
end

local function Show(v)
	return v and string.format("(%.2f, %.2f)", v.x, v.y) or "nil"
end

local function AddElement(oParent, sName, vPosition, vSize)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	local oTransform = oActor:GetTransform()
	oTransform:EnableUIData()
	oTransform:SetUIAnchorPreset(AnchorPreset.TOP_LEFT)
	oTransform:SetUIPivot(Vector2.new(-1, -1))
	oTransform:SetUIPosition(vPosition)
	oTransform:SetUISize(vSize)
	oActor:SetParent(oParent)
	return oActor
end

function UIApiCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	t.oCamera = oScene:CreateActor("Camera", "")
	t.oCamera:AddCamera()

	-- A canvas of constant pixel size: a canvas unit is a pixel of the view
	t.oCanvasActor = oScene:CreateActor("Canvas", "")
	t.oCanvas = t.oCanvasActor:AddCanvas()
	t.oCanvas:SetScalerMode(CanvasScalerMode.CONSTANT_PIXEL_SIZE)
	t.oCanvas:SetScaleFactor(1)
	t.oCanvas:SetReferenceResolution(kView)

	-- 60 right of and 40 below the canvas's top-left corner, 200 by 100
	t.oBox = AddElement(t.oCanvasActor, "Box", Vector2.new(60, -40), Vector2.new(200, 100))
	t.oBox:AddImage()

	-- The same box turned by 90 degrees
	t.oTurned = AddElement(t.oCanvasActor, "Turned", Vector2.new(600, -300), Vector2.new(200, 100))
	t.oTurned:GetTransform():SetUIRotation(90)
	t.oTurned:AddImage()

	-- Three siblings, then a text
	t.tSiblings = {}
	for i = 1, 3 do
		t.tSiblings[i] = AddElement(t.oBox, "Sibling" .. i, Vector2.new(0, 0), Vector2.new(10, 10))
	end

	t.oLabel = AddElement(t.oCanvasActor, "Label", Vector2.new(100, -500), Vector2.new(0, 0))
	t.oText = t.oLabel:AddText()
	t.oText:SetFontPath(kFont)
	t.oText:SetFontSize(32)
	t.oText:SetText("Ab\nCdé")

	-- An empty element whose size is zero, and an image whose zero size stays zero
	t.oEmpty = AddElement(t.oCanvasActor, "Empty", Vector2.new(0, 0), Vector2.new(0, 0))
	t.oEmptyText = t.oEmpty:AddText()
	t.oEmptyText:SetFontPath(kFont)
	t.oEmptyText:SetText("Some text")
	t.oEmpty:GetTransform():SetUISizeFromContent(false)
	t.oFlat = AddElement(t.oCanvasActor, "Flat", Vector2.new(0, 0), Vector2.new(0, 30))
	t.oFlatImage = t.oFlat:AddImage()
	t.oFlat:GetTransform():SetUISizeFromContent(false)

	-- The UI library
	t.oUI = UI.CreateController()
	t.oLibLabel = t.oUI:Create("DLabel")
	t.oLibLabel:SetText("Hello there")
	t.oParent = t.oUI:Create("Panel")
	t.tPanels = {}
	for i = 1, 3 do
		t.tPanels[i] = t.oParent:Add("Panel")
	end
	t.oEntry = t.oUI:Create("DTextEntry")
	t.oEntry:SetPos(10, 400)
	t.oEntry:SetSize(300, 40)
	t.oEmptyPanel = t.oUI:Create("DLabel")
	t.oEmptyPanel:SetText("Not drawn wider than nothing")
	t.oEmptyPanel:SetSize(0, 0)
end

function UIApiCheck:OnUpdate()
	nFrame = nFrame + 1
	if nFrame ~= 3 then return end

	-- Canvas: constant pixel size, then scaled with the view
	oCheck:Near(t.oCanvas:GetScale(kView), 1, "constant pixel size: scale")
	oCheck:Expect(NearVector(t.oCanvas:GetSize(kView), kView), "constant pixel size: size " .. Show(t.oCanvas:GetSize(kView)))
	local oScaled = Scenes.GetCurrentScene():CreateActor("Scaled", ""):AddCanvas()
	oScaled:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oScaled:SetReferenceResolution(Vector2.new(640, 360))
	oScaled:SetMatchWidthOrHeight(0)
	oCheck:Near(oScaled:GetScale(kView), 2, "scaled with the view: scale")
	oCheck:Expect(NearVector(oScaled:GetSize(kView), Vector2.new(640, 360)), "scaled with the view: size " .. Show(oScaled:GetSize(kView)))
	oScaled:SetScreenMatchMode(CanvasScreenMatchMode.EXPAND)
	oCheck:Near(oScaled:GetScale(Vector2.new(1280, 360)), 1, "expanded: the smaller of the two scales")
	oCheck:Expect(type(oScaled:GetScale()) == "number", "the game's view by default")

	-- The box: its corners, its rectangle, the points on it
	local tCorners = { t.oBox:GetTransform():GetUICorners(kView) }
	oCheck:Equal(#tCorners, 4, "four corners")
	oCheck:Expect(NearVector(tCorners[1], Vector2.new(60, 40)), "top-left corner " .. Show(tCorners[1]))
	oCheck:Expect(NearVector(tCorners[2], Vector2.new(260, 40)), "top-right corner " .. Show(tCorners[2]))
	oCheck:Expect(NearVector(tCorners[3], Vector2.new(260, 140)), "bottom-right corner " .. Show(tCorners[3]))
	oCheck:Expect(NearVector(tCorners[4], Vector2.new(60, 140)), "bottom-left corner " .. Show(tCorners[4]))
	local vAt, vSize = t.oBox:GetTransform():GetUIRect(kView)
	oCheck:Expect(NearVector(vAt, Vector2.new(60, 40)) and NearVector(vSize, Vector2.new(200, 100)), "the box's rectangle " .. Show(vAt) .. " " .. Show(vSize))
	oCheck:Expect(t.oBox:GetTransform():IsUIPointInside(Vector2.new(100, 100), kView), "a point on the box")
	oCheck:Expect(not t.oBox:GetTransform():IsUIPointInside(Vector2.new(300, 100), kView), "a point beside the box")

	-- Turned by 90 degrees: its rectangle stands 100 wide and 200 tall, and a point beside the unturned box lies on it
	local vTurnedAt, vTurnedSize = t.oTurned:GetTransform():GetUIRect(kView)
	oCheck:Expect(NearVector(vTurnedSize, Vector2.new(100, 200)), "the turned box's rectangle " .. Show(vTurnedSize))
	local vCentre = vTurnedAt + vTurnedSize * 0.5
	oCheck:Expect(t.oTurned:GetTransform():IsUIPointInside(vCentre + Vector2.new(0, 90), kView), "turned: a point 90 below its centre lies on it")
	oCheck:Expect(not t.oTurned:GetTransform():IsUIPointInside(vCentre + Vector2.new(90, 0), kView), "turned: a point 90 beside its centre does not")
	oCheck:Expect(t.oCamera:GetTransform():GetUIRect(kView) == nil, "no rectangle for an actor that is no UI element")

	-- Carets: the start, the end of the first line, the second line below it
	local vStart, nLine = t.oText:GetCaretPosition(0)
	local vEnd = t.oText:GetCaretPosition(2)
	local vSecond = t.oText:GetCaretPosition(3)
	local vLast = t.oText:GetCaretPosition(6)
	local vClamped = t.oText:GetCaretPosition(99)
	oCheck:Expect(vStart ~= nil and Near(vStart.x, 0, 2) and Near(vStart.y, 0, 2), "the first caret at the box's top-left " .. Show(vStart))
	oCheck:Expect(nLine ~= nil and nLine > 20 and nLine < 60, "a line's height for 32 px: " .. tostring(nLine))
	oCheck:Expect(vEnd ~= nil and vEnd.x > 20 and Near(vEnd.y, vStart.y, 0.5), "after 'Ab', further right on the same line " .. Show(vEnd))
	oCheck:Expect(vSecond ~= nil and Near(vSecond.x, vStart.x, 2) and Near(vSecond.y - vStart.y, nLine, 2), "the second line starts one line below " .. Show(vSecond))
	oCheck:Expect(vLast ~= nil and Near(vLast.y, vSecond.y, 0.5) and vLast.x > vSecond.x + 20, "the last caret ends the second line " .. Show(vLast))
	oCheck:Expect(vLast ~= nil and vLast.x <= t.oText:GetContentSize().x + 2, "within the text's width")
	oCheck:Expect(NearVector(vClamped, vLast), "a count past the end gives the last caret")

	-- The main camera and its matrices
	local oMain = Scenes.GetCurrentScene():GetMainCamera()
	oCheck:Expect(oMain ~= nil and oMain:GetOwner():GetName() == "Camera", "the scene's main camera")
	t.oCamera:GetTransform():SetWorldPosition(Vector3.new(0, 0, 0))
	local vScreen, nDepth = oMain:WorldToScreen(t.oCamera:GetTransform():GetWorldForward() * 5, kView)
	oCheck:Expect(NearVector(vScreen, Vector2.new(640, 360), 0.5) and Near(nDepth, 5, 0.01), "a point 5 m ahead falls on the view's centre " .. Show(vScreen))
	oCheck:Expect(oMain:WorldToScreen(t.oCamera:GetTransform():GetWorldForward() * -5, kView) == nil, "a point behind falls nowhere")
	local mView, mProjection = oMain:GetViewMatrix(), oMain:GetProjectionMatrix(kView)
	oCheck:Expect(mView ~= nil and mProjection ~= nil and Near(mProjection:Get(3, 2), -1, 1e-4), "a perspective projection matrix")

	-- Siblings: the third put first, then the first put last
	local tKids = t.tSiblings
	tKids[3]:SetSiblingIndex(0)
	oCheck:Expect(tKids[3]:GetSiblingIndex() == 0 and tKids[1]:GetSiblingIndex() == 1 and tKids[2]:GetSiblingIndex() == 2, "the third moved first")
	tKids[1]:SetSiblingIndex(99)
	oCheck:Expect(tKids[3]:GetSiblingIndex() == 0 and tKids[2]:GetSiblingIndex() == 1 and tKids[1]:GetSiblingIndex() == 2, "the first moved past the end, last")
	local nRoot = t.oCanvasActor:GetSiblingIndex()
	oCheck:Expect(nRoot ~= nil, "a root's place among the scene's roots")
	t.oCanvasActor:SetSiblingIndex(0)
	oCheck:Equal(t.oCanvasActor:GetSiblingIndex(), 0, "a root moved first")

	-- Zero stays zero once the size no longer comes from the content
	oCheck:Expect(not t.oEmpty:GetTransform():IsUISizeFromContent(), "the flag set")
	local _, vEmptySize = t.oEmpty:GetTransform():GetUIRect(kView)
	oCheck:Expect(NearVector(vEmptySize, Vector2.new(0, 0), 0.01), "a text's zero size stays zero " .. Show(vEmptySize))
	oCheck:Expect(NearVector(t.oFlatImage:GetSize(), Vector2.new(0, 30)), "an image's zero width stays zero " .. Show(t.oFlatImage:GetSize()))
	t.oFlat:GetTransform():SetUISizeFromContent(true)
	oCheck:Expect(t.oFlatImage:GetSize().x > 0, "back from the content, the width is the image's own")

	-- The library: the controller follows the scene's camera without being given one
	local oFollowed = t.oUI:GetCamera()
	oCheck:Expect(oFollowed ~= nil and oFollowed:GetName() == "Camera", "the controller follows the main camera")

	-- A label measured by the engine, then sized to its text
	local nWidth, nHeight = t.oLibLabel:GetTextSize()
	oCheck:Expect(nWidth > 50 and nHeight > 5, string.format("a label's text size: %.1f x %.1f", nWidth, nHeight))
	t.oLibLabel:SizeToContents()
	local nLabelWidth, nLabelHeight = t.oLibLabel:GetSize()
	oCheck:Expect(Near(nLabelWidth, nWidth) and Near(nLabelHeight, nHeight), "sized to its text")

	-- Z order through the siblings' places: the third below the others, then the first above them
	local tPanels = t.tPanels
	tPanels[3]:SetZPos(-1)
	oCheck:Expect(tPanels[3].m_Actor:GetSiblingIndex() < tPanels[1].m_Actor:GetSiblingIndex(), "a lower Z drawn first")
	tPanels[1]:SetZPos(5)
	oCheck:Expect(tPanels[1].m_Actor:GetSiblingIndex() > tPanels[2].m_Actor:GetSiblingIndex(), "a higher Z drawn last")

	-- A text entry's caret: a panel where the engine lays the caret out, not a character in the text
	t.oEntry:SetText("abc")
	t.oEntry:RequestFocus()
	t.oEntry:SetCaretPos(1)
	oCheck:Equal(t.oEntry.m_TextComponent:GetText(), "abc", "the text shows no caret character")
	local vCaret = t.oEntry.m_TextComponent:GetCaretPosition(1)
	local nCaretX = t.oEntry.m_CaretPanel:GetPos()
	oCheck:Expect(t.oEntry.m_CaretPanel:IsVisible() and vCaret ~= nil and Near(nCaretX, vCaret.x - 1, 0.01), "the caret panel after the first character")
	t.oEntry:KillFocus()
	oCheck:Expect(not t.oEntry.m_CaretPanel:IsVisible(), "no caret without the focus")

	-- An empty panel stays empty: its text takes no room
	local _, vEmptyPanel = t.oEmptyPanel.m_Actor:GetTransform():GetUIRect()
	oCheck:Expect(vEmptyPanel ~= nil and Near(vEmptyPanel.x, 0) and Near(vEmptyPanel.y, 0), "a panel of size 0 is drawn 0 wide")

	oCheck:Finish()
end

return UIApiCheck
