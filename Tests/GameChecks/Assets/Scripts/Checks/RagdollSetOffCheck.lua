-- A driven ragdoll that starts on the move. Two mannequins go at the speed of a run, and become ragdolls on the way: the hips of
-- the one that is given its speed go on with it, and those of the one that is given none are braked, and have to catch up. The time
-- of the game is run faster and slower for the frames to last more and less than a step of the physics
local Check = require("Scripts/Checks/Check")

local RagdollSetOffCheck = {}
local oCheck = Check.New("RagdollSetOff")
local nTime = 0
local nPass = 0

-- How fast they go, in metres a second
local SPEED = Vector3.new(0, 0, 5)

-- How fast the time of the game goes, pass after pass: a check has 60 frames a second, which are 30, 60 and 100 a second of it
local SCALES = { 2, 1, 0.6 }

-- When they become ragdolls, which is between two steps of the physics at the last of the scales, and when a pass ends, in
-- seconds of the game
local STARTS = 0.505
local ENDS = 1.5

-- How far from where the pose has them the hips of the one that goes on may be drawn, at most, and how far those of the other are,
-- at least, in metres
local NEAR = 0.005
local BEHIND = 0.03

local PARTS = {
	{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 40, Twist = 30 },
	{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = 14, Swing = 40, Twist = 30 }
}

local tBodies = {
	{ sName = "given its speed", vGiven = SPEED },
	{ sName = "given none", vGiven = Vector3.new(0, 0, 0) }
}

-- Has the mannequins set off again, as the animation has them, with the next of the scales. Returns false past the last
local function Begin()
	nPass = nPass + 1
	nTime = 0

	for nBody, tBody in ipairs(tBodies) do
		tBody.oRenderer:StopRagdoll()
		tBody.oTransform:SetLocalPosition(Vector3.new(nBody * 2, 0, 0))
		tBody.bStarted, tBody.nFurthest = false, 0
	end

	Time.SetScale(SCALES[nPass] or 1)

	return SCALES[nPass] ~= nil
end

function RagdollSetOffCheck:OnStart()
	for _, tBody in ipairs(tBodies) do
		local oActor = Scenes.GetCurrentScene():CreateActor("Mannequin", "")
		oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
		oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))

		tBody.oTransform = oActor:GetTransform()
		tBody.oRenderer = oActor:AddSkinnedMeshRenderer()
		tBody.nHips = tBody.oRenderer:GetBoneIndex("pelvis")
		tBody.vHips = tBody.oRenderer:GetBoneGlobalPosition(tBody.nHips)
	end

	Begin()
end

-- Takes a mannequin on, a ragdoll once it is time, and measures how far from the pose its hips were drawn in the last frame
local function GoOn(tBody, nDeltaTime)
	if tBody.bStarted then
		tBody.nFurthest = math.max(tBody.nFurthest, Vector3.Distance(tBody.oRenderer:GetBoneGlobalPosition(tBody.nHips), tBody.vHips))
	end

	tBody.oTransform:SetLocalPosition(tBody.oTransform:GetLocalPosition() + SPEED * nDeltaTime)

	if nTime > STARTS and not tBody.bStarted then
		tBody.bStarted = true
		oCheck:Expect(tBody.oRenderer:StartRagdoll(PARTS, tBody.vGiven, { Driven = true }), "a driven ragdoll starts on the move")
	end
end

-- Tells what a pass has measured
local function End()
	local sRate = string.format("at %.0f frames a second of the game", 60 / SCALES[nPass])
	local nGiven, nNone = tBodies[1].nFurthest, tBodies[2].nFurthest

	for _, tBody in ipairs(tBodies) do
		Debug.Log(string.format("RagdollSetOff: %s, %s, the hips are drawn %.1f mm from the pose at most", sRate, tBody.sName, tBody.nFurthest * 1000))
	end

	oCheck:Expect(nGiven < NEAR, string.format("%s, one that is given its speed goes on: %.1f mm from the pose", sRate, nGiven * 1000))
	oCheck:Expect(nNone > BEHIND, string.format("%s, where one that is given none is braked: %.1f mm", sRate, nNone * 1000))
end

function RagdollSetOffCheck:OnUpdate(nDeltaTime)
	if nPass > #SCALES then
		return
	end

	nTime = nTime + nDeltaTime

	for _, tBody in ipairs(tBodies) do
		GoOn(tBody, nDeltaTime)
	end

	if nTime > ENDS then
		End()

		if not Begin() then
			oCheck:Finish()
		end
	end
end

return RagdollSetOffCheck
