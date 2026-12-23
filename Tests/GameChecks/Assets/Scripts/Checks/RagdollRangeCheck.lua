-- The range of a ragdoll's joint, set from a script. A driven mannequin whose left elbow is given a narrow range around
-- 90 degrees keeps it bent there, though the animation has the arm nearly straight, and closer to its middle once it is
-- left a share of that range; a twin without the range follows the animation. What is not a range is refused, or makes no ragdoll. The capsule of a head goes along its direction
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

-- The share of that range it is left then
local SHARE = 0.2

-- How long the capsule of the part at the end of the neck is, in metres
local LENGTH = 0.4

-- How far the animation takes the middle of that capsule from where the rest pose has it, at most
local NODS = 0.05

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

-- Where the middle of the capsule of a ragdoll of one part stands from its bone, in the bone's space
local function GetCapsule(oRenderer, vDirection)
	local nBone = oRenderer:GetBoneIndex("head")
	local vBone = oRenderer:GetOwner():GetTransform():GetWorldPosition() + oRenderer:GetBoneGlobalPosition(nBone)
	local qBone = oRenderer:GetBoneGlobalRotation(nBone):Normalize()
	local bStarted = oRenderer:StartRagdoll({ { Bone = "head", Length = LENGTH, Direction = vDirection, Radius = 0.05, Mass = 5 } })
	local vMiddle = bStarted and Quaternion.RotatePoint(oRenderer:GetRagdollCenterOfMass() - vBone, qBone:Inverse())
	oRenderer:StopRagdoll()
	return vMiddle
end

local function CheckDirection(oRenderer)
	local nHead, nNeck = oRenderer:GetBoneIndex("head"), oRenderer:GetBoneIndex("neck_01")
	local vOn = oRenderer:GetBoneGlobalPosition(nHead) - oRenderer:GetBoneGlobalPosition(nNeck)
	vOn = Quaternion.RotatePoint(vOn, oRenderer:GetBoneGlobalRotation(nHead):Normalize():Inverse()):Normalize()

	for sWhat, vAsked in pairs({ ["ahead"] = Vector3.new(0, 0, 2), ["aside"] = Vector3.new(1, 1, 0) }) do
		local vWanted = vAsked:Normalize() * (LENGTH / 2)
		oCheck:Expect(Vector3.Distance(GetCapsule(oRenderer, vAsked), vWanted) < 0.001, "a capsule goes along its direction, " .. sWhat)
	end

	-- The way on is the rest pose's: the walk nods the head by a few degrees
	oCheck:Expect(Vector3.Distance(GetCapsule(oRenderer), vOn * (LENGTH / 2)) < NODS, "or on from the bone's parent without one")
	oCheck:Expect(GetCapsule(oRenderer, Vector3.new(0, 0, 0)) == false, "a direction of no length makes no ragdoll")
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
	oCheck:Expect(Refuses({ Direction = "up" }, "Direction"), "and a Direction that is no vector")
	oCheck:Expect(Refuses({ SwingAcross = "5" }, "SwingAcross"), "and a SwingAcross that is no number")
	oCheck:Expect(not Start(oRenderer, { SwingAxis = vAlong }), "a swing axis along the capsule makes no ragdoll")
	oCheck:Expect(not oRenderer:IsRagdoll(), "none of them does")
	CheckDirection(oRenderer)

	oCheck:Expect(Start(oRenderer, { Rest = t.qRest, SwingAxis = vAcross, Swing = SWING, SwingAcross = ACROSS, Twist = SWING }), "a ragdoll with a range starts")
	oCheck:Expect(Start(t.oTwin), "and one without")
end

-- The elbow, once left a share of its range, and what is no share
local function FinishTightened(nRanged)
	t.nTightened = nWaited > 2.5 and math.max(t.nTightened or 0, nRanged) or nil

	if nWaited < 3 then
		return
	end

	local nMost = math.sqrt(2) * SWING * SHARE + SLACK
	oCheck:Expect(t.nTightened < nMost, string.format("it stays within that share: %.1f degrees from its middle, %.1f allowed", t.nTightened, nMost))
	oCheck:Expect(not pcall(t.oRanged.SetRagdollRange, t.oRanged, "0.5"), "a share that is no number is refused")
	oCheck:Expect(not pcall(t.oRanged.SetRagdollRange, t.oRanged, 0.5, 2), "as is a bone that is no name")
	oCheck:Expect(not t.oRanged:SetRagdollRange(0.5, "tail"), "an unknown bone has no range")
	t.oRanged:StopRagdoll()
	t.oTwin:StopRagdoll()
	oCheck:Expect(not t.oRanged:SetRagdollRange(0.5), "nor has a mannequin without a ragdoll")
	bDone = true
	oCheck:Finish()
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

	if t.bTightened then
		FinishTightened(nRanged)
		return
	end

	Debug.Log(string.format("RagdollRange: the elbow %.1f degrees from the middle of its range, %.1f without one", nRanged, nTwin))
	t.nWorst = math.max(t.nWorst or 0, nRanged)
	t.nLeast = math.min(t.nLeast or 360, nTwin)

	if nWaited > 2 then
		-- At worst, at the end of its swing and of its twist together
		local nMost = math.sqrt(2) * SWING + SLACK
		oCheck:Expect(t.nWorst < nMost, string.format("the elbow stays in its range: %.1f degrees from its middle at worst, %.1f allowed", t.nWorst, nMost))
		oCheck:Expect(t.nLeast > BENT / 2, string.format("where the animation does not have it: %.1f degrees away at least", t.nLeast))
		oCheck:Expect(t.oRanged:SetRagdollRange(SHARE, "lowerarm.l"), "a running ragdoll's joint is left a share of its range")
		t.bTightened = true
	end
end

return RagdollRangeCheck
