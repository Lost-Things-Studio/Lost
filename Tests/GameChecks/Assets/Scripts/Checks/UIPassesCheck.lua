-- The passes that the UI library's controller makes over its panels in an update: a panel is laid out and painted once
-- for each change of it, wherever it is and however it changed, and a tree where nothing changed is left out of the
-- passes that are for changes, but not of what panels do in the world
local Array = Resources.GetScript(":Libraries/UI/Core/Array.lua")
local Check = require("Scripts/Checks/Check")
local UI = Resources.GetScript(":Libraries/UI/Init.lua")

local UIPassesCheck = {}
local oCheck = Check.New("UIPasses")

-- How many groups the large tree has, and how many panels each of them
local kGroups, kEach = 20, 5

-- A panel that counts its layouts and its paints, and does something in them when it is told to
local ProbePanel = {}

function ProbePanel:Init()
	self.nLayouts, self.nPaints = 0, 0
end

function ProbePanel:PerformLayout()
	self.nLayouts = self.nLayouts + 1

	if self.fOnLayout then
		self.fOnLayout(self)
	end
end

function ProbePanel:Paint()
	self.nPaints = self.nPaints + 1

	if self.fOnPaint then
		self.fOnPaint(self)
	end
end

-- One that counts what it is asked to do in the world
local WorldProbe = {}

function WorldProbe:Init()
	self.nUpdates, self.nPlaced = 0, 0
end

function WorldProbe:UpdateWorld()
	self.nUpdates = self.nUpdates + 1
end

function WorldProbe:PlaceInWorld()
	self.nPlaced = self.nPlaced + 1
end

UI.Register("ProbePanel", ProbePanel, "Panel")
UI.Register("WorldProbe", WorldProbe, "Panel")

-- How many times a panel was laid out and painted since it was last asked for
local function Count(oPanel)
	local nLayouts, nPaints = oPanel.nLayouts, oPanel.nPaints
	oPanel.nLayouts, oPanel.nPaints = 0, 0
	return nLayouts .. " layouts, " .. nPaints .. " paints"
end

-- A panel in a panel in a panel, all up to date, and the controller they are of
local function NewTree()
	local oUi = UI.CreateController()
	local oTop = oUi:Create("ProbePanel")
	local oMiddle = oTop:Add("ProbePanel")
	local oLow = oMiddle:Add("ProbePanel")

	oUi:Update(0)
	oCheck:Equal(Count(oLow), "1 layouts, 1 paints", "a new panel, in its first update")
	oUi:Update(0)
	Count(oTop)
	Count(oMiddle)
	oCheck:Equal(Count(oLow), "0 layouts, 0 paints", "a panel that nothing has changed")
	return oUi, oTop, oMiddle, oLow
end

local function ExpectChanges()
	local oUi, oTop, oMiddle, oLow = NewTree()

	oLow:InvalidatePaint()
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 1 paints", "a panel whose paint is asked for")
	oLow:InvalidateLayout()
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "1 layouts, 0 paints", "a panel whose layout is asked for")
	oCheck:Equal(Count(oMiddle), "0 layouts, 0 paints", "its parent, all the while")
	oLow:InvalidatePaint()
	oMiddle:InvalidatePaint()
	oTop:InvalidatePaint()
	oUi:Update(0)
	oCheck:Equal(Count(oTop) .. ", " .. Count(oMiddle) .. ", " .. Count(oLow),
		"0 layouts, 1 paints, 0 layouts, 1 paints, 0 layouts, 1 paints", "three panels asked for from the lowest up")
	oUi:Destroy()
end

-- Changed while they are not seen, panels are brought up to date once they are
local function ExpectHidden()
	local oUi, oTop, oMiddle, oLow = NewTree()

	oMiddle:SetVisible(false)
	oUi:Update(0)
	Count(oTop)
	oLow:InvalidatePaint()
	oUi:Update(0)
	oLow:InvalidateLayout()
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 0 paints", "a panel changed under a hidden one")
	oMiddle:SetVisible(true)
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "1 layouts, 1 paints", "the same one, once that is shown")
	oCheck:Equal(Count(oTop), "1 layouts, 0 paints", "the parent of one that is shown")
	oUi:Destroy()
end

local function ExpectMoved()
	local oUi, oTop, oMiddle, oLow = NewTree()
	local oOther = oTop:Add("ProbePanel")
	oUi:Update(0)
	Count(oOther)

	-- Changed where nothing comes to it, then put where the passes do
	oOther:SetVisible(false)
	oUi:Update(0)
	oLow:SetParent(oOther)
	oLow:InvalidatePaint()
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 0 paints", "a panel moved under a hidden one")
	oLow:SetParent(oMiddle)
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 1 paints", "the same one, moved back under one that is seen")
	oCheck:Equal(Count(oMiddle), "2 layouts, 0 paints", "the parent that it left, then came back to")
	local oNew = oLow:Add("ProbePanel")
	oUi:Update(0)
	oCheck:Equal(Count(oNew), "1 layouts, 1 paints", "a panel added under one that nothing had changed")
	oUi:Destroy()
end

-- Two panels that ask each other for a layout get a number of them in an update, and the rest in the next ones
local function ExpectFromLayout()
	local oUi, oTop, _, oLow = NewTree()
	local nLeft = 20

	oTop.fOnLayout = function()
		oLow:InvalidateLayout()
	end
	oLow.fOnLayout = function()
		nLeft = nLeft - 1

		if nLeft > 0 then
			oTop:InvalidateLayout()
		end
	end
	oTop:InvalidateLayout()

	for _ = 1, 20 do
		oUi:Update(0)
	end

	oCheck:Equal(Count(oLow), "20 layouts, 0 paints", "a panel that another one asks for a layout, twenty times over")
	oUi:Destroy()
end

-- What is changed by a paint, before and after the panel that it is done to has had its own, is for the next update at
-- the latest, and an error in one leaves the others to be painted
local function ExpectFromPaint()
	local oUi, oTop, oMiddle, oLow = NewTree()
	local oLast = oTop:Add("ProbePanel")
	oUi:Update(0)
	Count(oLast)

	oLast.fOnPaint = function(self)
		self.fOnPaint = nil
		oLow:InvalidatePaint()
		oLow:InvalidateLayout()
	end
	oLast:InvalidatePaint()
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 0 paints", "a panel that the paint of a later one changes, in that update")
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "1 layouts, 1 paints", "the same one, in the next update")

	Count(oLast)
	oMiddle.fOnPaint = function(self)
		self.fOnPaint = nil
		error("on purpose")
	end
	oMiddle:InvalidatePaint()
	oLow:InvalidatePaint()
	oLast:InvalidatePaint()
	oCheck:Expect(not pcall(oUi.Update, oUi, 0), "the error of a paint does not come out of the update")
	Count(oMiddle)
	oUi:Update(0)
	oCheck:Equal(Count(oMiddle) .. ", " .. Count(oLow) .. ", " .. Count(oLast),
		"0 layouts, 1 paints, 0 layouts, 1 paints, 0 layouts, 1 paints", "three panels, in the update after an error in the first")
	oLow:InvalidatePaint()
	oUi:Update(0)
	oUi:Update(0)
	oCheck:Equal(Count(oLow), "0 layouts, 1 paints", "one of them that changes again")
	oUi:Destroy()
end

-- What panels do in the world is asked of them in every update, wherever they are put
local function ExpectInWorld()
	local oUi, _, oMiddle, oLow = NewTree()
	local oProbe = oLow:Add("WorldProbe")

	oUi:Update(0)
	oUi:Update(0)
	oCheck:Equal(oProbe.nUpdates, 2, "how many times it is asked in two updates, for its place")
	oCheck:Equal(oProbe.nPlaced, 2, "how many times it is asked in two updates, for what it carries")

	local oElsewhere = oUi:Create("ProbePanel"):Add("ProbePanel")
	oUi:Update(0)
	oLow:SetParent(oElsewhere)
	oProbe.nUpdates, oProbe.nPlaced = 0, 0
	oUi:Update(0)
	oCheck:Equal(oProbe.nUpdates, 1, "the same for its place, once its parent is moved")
	oCheck:Equal(oProbe.nPlaced, 1, "the same for what it carries, once its parent is moved")
	oMiddle:Remove()
	oUi:Destroy()
end

-- How many lists of children the controller goes through in an update
local function CountWalks(oUi)
	local fCopy, nCopies = Array.Copy, 0

	Array.Copy = function(...)
		nCopies = nCopies + 1
		return fCopy(...)
	end
	oUi:Update(0)
	Array.Copy = fCopy
	return nCopies
end

local function ExpectRest()
	local oUi = UI.CreateController()
	local oLast

	for _ = 1, kGroups do
		local oGroup = oUi:Create("ProbePanel")

		for _ = 1, kEach do
			oLast = oGroup:Add("ProbePanel")
		end
	end

	oUi:Update(0)

	-- Think comes to every panel: the list of the root, and that of each group
	local nAtRest = CountWalks(oUi)
	oCheck:Equal(nAtRest, kGroups + 1, "how many lists an update goes through with nothing changed")
	oLast:InvalidatePaint()
	oCheck:Expect(CountWalks(oUi) <= nAtRest + 6, "a change of one panel has the passes go through all of them")
	oUi:Destroy()
end

function UIPassesCheck:OnStart()
	ExpectChanges()
	ExpectHidden()
	ExpectMoved()
	ExpectFromLayout()
	ExpectFromPaint()
	ExpectInWorld()
	ExpectRest()
	oCheck:Finish()
end

return UIPassesCheck
