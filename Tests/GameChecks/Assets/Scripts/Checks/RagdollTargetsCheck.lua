-- A driven ragdoll whose pose is not set in every frame. Of three mannequins whose arm a script swings, one has its pose set
-- in each frame, and two at every third one: the arm of the one that calls KeepRagdollTargets in the frames between goes as
-- evenly as the first's, and the other's goes by jerks. Once its pose stays as it is, and is told, the arm stops there. No
-- targets are kept without a driven ragdoll
local Check = require("Scripts/Checks/Check")

local RagdollTargetsCheck = {}
local oCheck = Check.New("RagdollTargets")
local nTime = 0
local nFrame = 0
local bDone = false

-- In how many frames a pose is set once, for the two that do not have it in each
local EVERY = 3

-- How far the arm swings, in degrees each way, and how many times a second
local SWING = 40
local SWINGS = 0.5

-- When the swing is measured, once the arm follows it, and when it stops, in seconds
local SETTLED = 1
local STOPS = 3
local ENDS = 5

-- How much less evenly than the one told in each frame the arm of the one that keeps its targets may go, at most, and how much
-- less evenly the other's goes, at least
local EVEN = 1.5
local JERKS = 4

-- How far from the hand of the one told in each frame that of another may be, in metres
local NEAR = 0.03

-- How fast an arm that has stopped may still go, in metres a second
local STILL = 0.02

local PARTS = {
	{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 40, Twist = 30 },
	{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = 14, Swing = 40, Twist = 30 },
	{ Bone = "upperarm.l", To = "lowerarm.l", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 },
	{ Bone = "lowerarm.l", To = "hand.l", Radius = 0.04, Mass = 1.5, Swing = 120, Twist = 60 }
}

local tBodies = {
	{ sName = "told in each frame", nEvery = 1 },
	{ sName = "kept between", nEvery = EVERY, bKeeps = true },
	{ sName = "told again between", nEvery = EVERY }
}

local function AddMannequin(vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor("Mannequin", "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	return oActor:AddSkinnedMeshRenderer()
end

-- Turns the arm of a body to where the swing has it at a time
local function Swing(tBody, nAt)
	local nHalf = math.rad(SWING * math.sin(2 * math.pi * SWINGS * nAt)) / 2

	tBody.oRenderer:SetBoneLocalRotation(tBody.nArm, tBody.qRest * Quaternion.new(math.sin(nHalf), 0, 0, math.cos(nHalf)))
end

function RagdollTargetsCheck:OnStart()
	for nBody, tBody in ipairs(tBodies) do
		local oRenderer = AddMannequin(Vector3.new((nBody - 2) * 2, 0, 0))

		oCheck:Equal(oRenderer:KeepRagdollTargets(), false, "no targets are kept without a ragdoll")
		oCheck:Expect(oRenderer:StartRagdoll(PARTS), "a ragdoll starts")
		oCheck:Equal(oRenderer:KeepRagdollTargets(), false, "nor those of one that is not driven")
		oCheck:Expect(oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { Driven = true }), "a driven one starts")

		tBody.oRenderer = oRenderer
		tBody.nArm = oRenderer:GetBoneIndex("upperarm.l")
		tBody.nHand = oRenderer:GetBoneIndex("hand.l")
		tBody.qRest = oRenderer:GetBoneLocalRotation(tBody.nArm)
		tBody.nChange, tBody.nFrames, tBody.nApart = 0, 0, 0
	end
end

-- Measures how much the speed of a hand changes from a frame to the next, and how far it is from the first body's
local function Measure(tBody, nDeltaTime)
	local vHand = tBody.oRenderer:GetBoneGlobalPosition(tBody.nHand)
	local vGoes = tBody.vHand and (vHand - tBody.vHand) / nDeltaTime

	if tBody.vGoes and nTime > SETTLED and nTime < STOPS then
		tBody.nChange = tBody.nChange + (vGoes - tBody.vGoes):Length() ^ 2
		tBody.nFrames = tBody.nFrames + 1
		tBody.nApart = math.max(tBody.nApart, Vector3.Distance(vHand, tBodies[1].vHand))
	end

	tBody.vHand, tBody.vGoes = vHand, vGoes
end

local function Finish()
	local function GetChange(tBody)
		return math.sqrt(tBody.nChange / tBody.nFrames)
	end

	for _, tBody in ipairs(tBodies) do
		Debug.Log(string.format("RagdollTargets: %s, the speed of the hand changes by %.3f m/s from a frame to the next", tBody.sName, GetChange(tBody)))
		oCheck:Expect(tBody.vGoes:Length() < STILL, string.format("%s, the hand stops with the pose: it goes at %.3f m/s", tBody.sName, tBody.vGoes:Length()))
		oCheck:Expect(tBody.nApart < NEAR, string.format("%s, the hand swings as the pose does: %.1f mm away at most", tBody.sName, tBody.nApart * 1000))
	end

	local nTold, nKept, nAgain = GetChange(tBodies[1]), GetChange(tBodies[2]), GetChange(tBodies[3])

	oCheck:Expect(nTold > 0, "the hand swings")
	oCheck:Expect(nKept < EVEN * nTold, string.format("an arm whose targets are kept goes evenly: %.2f times what it does with a pose in each frame", nKept / nTold))
	oCheck:Expect(nAgain > JERKS * nTold, string.format("where one that is told the same pose again goes by jerks: %.2f times", nAgain / nTold))
	oCheck:Finish()
	bDone = true
end

function RagdollTargetsCheck:OnLateUpdate(nDeltaTime)
	-- The first frame has no time of its own
	if bDone or nDeltaTime == 0 then
		return
	end

	nTime = nTime + nDeltaTime
	nFrame = nFrame + 1

	for _, tBody in ipairs(tBodies) do
		Measure(tBody, nDeltaTime)

		if nTime >= STOPS then
			Swing(tBody, STOPS)
		elseif nFrame % tBody.nEvery == 0 then
			Swing(tBody, nTime)
		elseif tBody.bKeeps then
			oCheck:Expect(tBody.oRenderer:KeepRagdollTargets(), "the targets of a driven ragdoll are kept")
		end
	end

	if nTime > ENDS then
		Finish()
	end
end

return RagdollTargetsCheck
