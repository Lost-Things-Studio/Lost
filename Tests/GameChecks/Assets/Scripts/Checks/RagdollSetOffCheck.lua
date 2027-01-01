-- A driven ragdoll that starts on the move. Two mannequins go at the speed of a run, and become ragdolls on the way: the hips of
-- the one that is given its speed go on with it, and those of the one that is given none are braked, and have to catch up
local Check = require("Scripts/Checks/Check")

local RagdollSetOffCheck = {}
local oCheck = Check.New("RagdollSetOff")
local nTime = 0
local bDone = false

-- How fast they go, in metres a second
local SPEED = Vector3.new(0, 0, 5)

-- When they become ragdolls, and when the check ends, in seconds
local STARTS = 0.5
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
	{ sName = "given its speed", vGiven = SPEED, nFurthest = 0 },
	{ sName = "given none", vGiven = Vector3.new(0, 0, 0), nFurthest = 0 }
}

function RagdollSetOffCheck:OnStart()
	for nBody, tBody in ipairs(tBodies) do
		local oActor = Scenes.GetCurrentScene():CreateActor("Mannequin", "")
		oActor:GetTransform():SetLocalPosition(Vector3.new(nBody * 2, 0, 0))
		oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
		oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))

		tBody.oTransform = oActor:GetTransform()
		tBody.oRenderer = oActor:AddSkinnedMeshRenderer()
		tBody.nHips = tBody.oRenderer:GetBoneIndex("pelvis")
		tBody.vHips = tBody.oRenderer:GetBoneGlobalPosition(tBody.nHips)
	end
end

function RagdollSetOffCheck:OnUpdate(nDeltaTime)
	if bDone then
		return
	end

	nTime = nTime + nDeltaTime

	for _, tBody in ipairs(tBodies) do
		-- Where the hips were drawn in the last frame, before the mannequin goes on
		if tBody.bStarted then
			tBody.nFurthest = math.max(tBody.nFurthest, Vector3.Distance(tBody.oRenderer:GetBoneGlobalPosition(tBody.nHips), tBody.vHips))
		end

		tBody.oTransform:SetLocalPosition(tBody.oTransform:GetLocalPosition() + SPEED * nDeltaTime)

		if nTime > STARTS and not tBody.bStarted then
			tBody.bStarted = true
			oCheck:Expect(tBody.oRenderer:StartRagdoll(PARTS, tBody.vGiven, { Driven = true }), "a driven ragdoll starts on the move")
		end
	end

	if nTime > ENDS then
		for _, tBody in ipairs(tBodies) do
			Debug.Log(string.format("RagdollSetOff: %s, the hips are drawn %.1f mm from the pose at most", tBody.sName, tBody.nFurthest * 1000))
		end

		oCheck:Expect(tBodies[1].nFurthest < NEAR, string.format("one that is given its speed goes on: %.1f mm from the pose", tBodies[1].nFurthest * 1000))
		oCheck:Expect(tBodies[2].nFurthest > BEHIND, string.format("where one that is given none is braked: %.1f mm", tBodies[2].nFurthest * 1000))
		oCheck:Finish()
		bDone = true
	end
end

return RagdollSetOffCheck
