-- Two boxes falling side by side, one interpolated (from the scene file) and one not: the fixed update sees the same
-- physics for both, and is given the time it simulated; the rest of the frame sees the interpolated one between its
-- last two steps; moving it teleports it
local Check = require("Scripts/Checks/Check")

local InterpolationCheck = {}
local oCheck = Check.New("Interpolation")
local STEP = 1 / 60
local nStep = 0
local nFirstClock, nSimulated = nil, 0
local nUneven, nOffClock = 0, 0
local tSteps = {}
local nFrames, nOutside, nPlainOff = 0, 0, 0
local nTeleportStep = nil

local function Height(sName)
	return Scenes.GetCurrentScene():FindActorByName(sName):GetTransform():GetWorldPosition().y
end

function InterpolationCheck:OnFixedUpdate(nDelta)
	nStep = nStep + 1

	-- Its time is the physics's: whole steps, however long the frame, adding up to the game's time (the project's
	-- max_frame_delta of 0.05 s drops none). The time gathered toward the next step keeps the two a step apart at most
	local nSteps = nDelta / STEP
	if nSteps < 0.5 or math.abs(nSteps - math.floor(nSteps + 0.5)) > 1e-3 then
		nUneven = nUneven + 1
	end

	local nClock = Time.GetGameTime()
	if nFirstClock == nil then
		nFirstClock = nClock
	else
		nSimulated = nSimulated + nDelta
		if math.abs(nSimulated - (nClock - nFirstClock)) > STEP + 1e-4 then
			nOffClock = nOffClock + 1
		end
	end

	local oScene = Scenes.GetCurrentScene()
	local oSmooth = oScene:FindActorByName("Smooth")

	if nStep == 1 then
		oCheck:Expect(oSmooth:GetPhysicalObject():IsInterpolated(), "interpolated from the scene file")
		oCheck:Expect(not oScene:FindActorByName("Plain"):GetPhysicalObject():IsInterpolated(), "off when the file says nothing")
	end

	if nTeleportStep == nil then
		-- The fixed update sees the pose of the physics, interpolated or not
		oCheck:Near(Height("Smooth"), Height("Plain"), "same physics at step " .. nStep, 1e-4)
		table.insert(tSteps, Height("Smooth"))
	end

	if nStep == 45 then
		-- Moved from a script, the box starts again from there
		oSmooth:GetTransform():SetPosition(Vector3.new(-2, 30, 0))
		nTeleportStep = nStep
	elseif nTeleportStep ~= nil and nStep == nTeleportStep + 1 then
		-- It keeps its velocity: one step of its fall, some 7 m/s, below where it was put
		oCheck:Near(Height("Smooth"), 30, "teleported where the script put it", 0.2)
	elseif nTeleportStep ~= nil and nStep == nTeleportStep + 10 then
		oCheck:Expect(nFrames > 0, "frames between the steps were seen")
		oCheck:Equal(nOutside, 0, "frames outside the last two steps")
		oCheck:Equal(nPlainOff, 0, "frames where the plain box left its last step")
		oCheck:Equal(nUneven, 0, "fixed updates given other than whole steps")
		oCheck:Equal(nOffClock, 0, "fixed updates more than a step from the game's time")
		oCheck:Finish()
	end
end

function InterpolationCheck:OnUpdate(nDelta)
	if nTeleportStep ~= nil or #tSteps < 2 then return end

	-- On screen, the interpolated box is between its last two steps, the plain one at its last step
	local nPrevious, nLast = tSteps[#tSteps - 1], tSteps[#tSteps]
	local nHeight = Height("Smooth")
	nFrames = nFrames + 1

	if nHeight > math.max(nPrevious, nLast) + 1e-4 or nHeight < math.min(nPrevious, nLast) - 1e-4 then
		nOutside = nOutside + 1
	end

	if math.abs(Height("Plain") - nLast) > 1e-4 then
		nPlainOff = nPlainOff + 1
	end
end

return InterpolationCheck
