-- How long the physics take in a frame, told to scripts: nothing to speak of in an empty world, more with boxes that fall in a
-- heap, and never more than the whole frame
local Check = require("Scripts/Checks/Check")

local PhysicsTimeCheck = {}
local oCheck = Check.New("PhysicsTime")

local SIDE = 8
local HIGH = 6
local FRAMES = 40

local t = { nFrame = 0, bStepped = false, nLast = nil, tTimes = { empty = {}, heap = {} } }

local function NewBox(vPosition, vHalf, bStatic)
	local oActor = Scenes.GetCurrentScene():CreateActor("Box", "")
	oActor:GetTransform():SetLocalPosition(vPosition)

	local oBox = oActor:AddPhysicalBox()
	oBox:SetSize(vHalf)
	oBox:SetStatic(bStatic)
end

local function MakeHeap()
	NewBox(Vector3.new(0, -0.5, 0), Vector3.new(20, 0.5, 20), true)

	for nBox = 0, SIDE * SIDE * HIGH - 1 do
		local nX, nZ = nBox % SIDE, nBox // SIDE % SIDE
		NewBox(Vector3.new(nX - SIDE / 2, 0.5 + nBox // (SIDE * SIDE) * 1.05, nZ - SIDE / 2), Vector3.new(0.45, 0.5, 0.45), false)
	end
end

local function GetMedian(tTimes)
	table.sort(tTimes)
	return tTimes[#tTimes // 2 + 1]
end

function PhysicsTimeCheck:OnFixedUpdate()
	t.bStepped = true
end

function PhysicsTimeCheck:OnUpdate()
	local nNow = Time.GetPreciseTime()
	local nTime = Physics.GetUpdateTime()

	t.nFrame = t.nFrame + 1
	oCheck:Expect(nTime >= 0, "the physics take " .. tostring(nTime) .. " s")

	if t.nLast then
		oCheck:Expect(nTime < nNow - t.nLast, string.format("the physics take %f s in a frame of %f", nTime, nNow - t.nLast))
	end

	t.nLast = nNow

	if t.bStepped then
		table.insert(t.nFrame <= FRAMES and t.tTimes.empty or t.tTimes.heap, nTime)
	end

	t.bStepped = false

	if t.nFrame == FRAMES then
		MakeHeap()
	elseif t.nFrame == FRAMES * 2 then
		local nEmpty, nHeap = GetMedian(t.tTimes.empty), GetMedian(t.tTimes.heap)

		Debug.Log(string.format("PhysicsTime: %.3f ms in an empty world, %.3f with %d boxes", nEmpty * 1000, nHeap * 1000, SIDE * SIDE * HIGH))
		oCheck:Expect(nEmpty > 0, "a step of an empty world takes no time")
		oCheck:Expect(nHeap > nEmpty * 3, string.format("a heap takes %f s, and an empty world %f", nHeap, nEmpty))
		oCheck:Finish()
	end
end

return PhysicsTimeCheck
