-- The range of a ragdoll's joint, set from a script. A driven mannequin whose left elbow is given a narrow range around
-- 90 degrees keeps it bent there, though the animation has the arm nearly straight; a twin without the range follows the
-- animation. What is not a range is refused, or makes no ragdoll
local Check = require("Scripts/Checks/Check")

local RagdollRangeCheck = {}
local oCheck = Check.New("RagdollRange")
local nWaited = 0
local bDone = false

local t = {}

-- The elbow's middle, how far it may turn from there, and how far past it a driven joint may stand, in degrees
local BENT = 90
local SWING = 10
local ACROSS = 5
local SLACK = 3

local function Mannequin(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	return oRenderer
end

local function GetParts(tElbow)
	local tForearm = { Bone = "lowerarm.l", To = "hand.l", Radius = 0.04, Mass = 1.5, Swing = 120, Twist = 60 }
	for sKey, vValue in pairs(tElbow or {}) do
		tForearm[sKey] = vValue
	end
	return {
		{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 40, Twist = 30 },
		{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = 14, Swing = 70, Twist = 70 },
		{ Bone = "upperarm.l", To = "lowerarm.l", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 },
		tForearm
	}
end

-- The rotation of the left forearm over the upper arm
local function GetElbow(oRenderer)
	local qUpper = oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex("upperarm.l")):Normalize()
	return qUpper:Inverse() * oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex("lowerarm.l")):Normalize()
end

local function Angle(qA, qB)
	local qTurn = qA:Inverse() * qB
	return math.deg(2 * math.atan(math.sqrt(qTurn.x * qTurn.x + qTurn.y * qTurn.y + qTurn.z * qTurn.z), math.abs(qTurn.w)))
end

local function Start(oRenderer, tElbow)
	return oRenderer:StartRagdoll(GetParts(tElbow), Vector3.new(0, 0, 0), { Driven = true })
end

local function Refuses(tElbow, sPart)
	local bOk, sError = pcall(Start, t.oRanged, tElbow)
	return not bOk and tostring(sError):find("'" .. sPart .. "'", 1, true) ~= nil
end

function RagdollRangeCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(1.5, 1.2, 4.5))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	t.oRanged = Mannequin("Ranged", Vector3.new(0, 0, 0))
	t.oTwin = Mannequin("Twin", Vector3.new(3, 0, 0))
end

local function Begin()
	-- The forearm in its bone's space, and an axis across it
	local oRenderer = t.oRanged
	local vElbow = oRenderer:GetBoneGlobalPosition(oRenderer:GetBoneIndex("lowerarm.l"))
	local vHand = oRenderer:GetBoneGlobalPosition(oRenderer:GetBoneIndex("hand.l"))
	local qForearm = oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex("lowerarm.l")):Normalize()
	local vAlong = Quaternion.RotatePoint(vHand - vElbow, qForearm:Inverse()):Normalize()
	local vAcross = vAlong:Cross(math.abs(vAlong.x) < 0.7 and Vector3.new(1, 0, 0) or Vector3.new(0, 1, 0)):Normalize()
	local nHalf = math.rad(BENT) / 2
	local qBend = Quaternion.new(vAcross.x * math.sin(nHalf), vAcross.y * math.sin(nHalf), vAcross.z * math.sin(nHalf), math.cos(nHalf))
	t.qRest = GetElbow(oRenderer) * qBend

	oCheck:Expect(Refuses({ Rest = 90 }, "Rest"), "a Rest that is no rotation is refused by its name")
	oCheck:Expect(Refuses({ SwingAxis = { 1, 0, 0 } }, "SwingAxis"), "as is a SwingAxis that is no vector")
	oCheck:Expect(Refuses({ SwingAcross = "5" }, "SwingAcross"), "and a SwingAcross that is no number")
	oCheck:Expect(not Start(oRenderer, { SwingAxis = vAlong }), "a swing axis along the capsule makes no ragdoll")
	oCheck:Expect(not oRenderer:IsRagdoll(), "none of them does")

	oCheck:Expect(Start(oRenderer, { Rest = t.qRest, SwingAxis = vAcross, Swing = SWING, SwingAcross = ACROSS, Twist = SWING }), "a ragdoll with a range starts")
	oCheck:Expect(Start(t.oTwin), "and one without")
end

function RagdollRangeCheck:OnUpdate(nDt)
	if bDone then
		return
	elseif t.qRest == nil then
		if t.oRanged:GetPoseEvaluationCount() > 0 and t.oTwin:GetPoseEvaluationCount() > 0 then
			Begin()
		end
		return
	end

	nWaited = nWaited + nDt

	if nWaited < 1 then
		return
	end

	local nRanged, nTwin = Angle(GetElbow(t.oRanged), t.qRest), Angle(GetElbow(t.oTwin), t.qRest)
	Debug.Log(string.format("RagdollRange: the elbow %.1f degrees from the middle of its range, %.1f without one", nRanged, nTwin))
	t.nWorst = math.max(t.nWorst or 0, nRanged)
	t.nLeast = math.min(t.nLeast or 360, nTwin)

	if nWaited > 2 then
		-- At worst, at the end of its swing and of its twist together
		local nMost = math.sqrt(2) * SWING + SLACK
		oCheck:Expect(t.nWorst < nMost, string.format("the elbow stays in its range: %.1f degrees from its middle at worst, %.1f allowed", t.nWorst, nMost))
		oCheck:Expect(t.nLeast > BENT / 2, string.format("where the animation does not have it: %.1f degrees away at least", t.nLeast))
		t.oRanged:StopRagdoll()
		t.oTwin:StopRagdoll()
		bDone = true
		oCheck:Finish()
	end
end

return RagdollRangeCheck
