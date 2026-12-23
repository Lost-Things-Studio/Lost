-- Two-bone IK over the animation, on the engine's mannequin walking (root|walk), against a twin that plays the same walk
-- without. A rifle (a long box) rides spine_02 through a bone attachment, and both hands go to its grips frame after
-- frame, as the body walks, moves and turns, with no frame of lag. A hint puts the right elbow on its side, either
-- side; a point out of reach straightens the left arm towards it; a weight fades a chain out and back, and so does a
-- target taken away; the hand takes its grip's rotation and offsets, or keeps its own; with a look at turning the spine
-- first, the hands still reach. A knee with a hinge, on a leg nearly straight that leans by a degree, turns about it
-- alone and does not twist the thigh; one with its rest as well leaves a lean of eight degrees. Wrong settings, unknown
-- bones, bones that make no chain, a target that is gone and an actor without a skinned mesh are named; a prefab's
-- instances follow their own grips. Once removed, the arms are the animation's again. It also draws the rig from the
-- front, for a screenshot (--frames 30 --screenshot)
local Check = require("Scripts/Checks/Check")

local TwoBoneIKCheck = {}
local oCheck = Check.New("TwoBoneIK")
local nFrame = 0
local nPhase = 0
local nWaited = 0
local bDone = false

local t = {}

-- How close a hand must come to its goal in the world, measured on the bones as drawn
local REACH = 0.002
local ARM_BONES = { "upperarm.r", "lowerarm.r", "hand.r", "upperarm.l", "lowerarm.l", "hand.l" }

local function Fails(fCall)
	local bOk = pcall(fCall)
	return not bOk
end

local function Mentions(sText, sPart)
	return type(sText) == "string" and sText:find(sPart, 1, true) ~= nil
end

local function SameRotation(qA, qB, nTolerance)
	return math.abs(qA:Normalize():Dot(qB:Normalize())) > 1 - (nTolerance or 1e-5)
end

local function Mannequin(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	return oActor, oRenderer
end

local function Box(sName, oParent, vPosition, qRotation, vScale)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:SetParent(oParent)
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:GetTransform():SetLocalRotation(qRotation)
	oActor:GetTransform():SetLocalScale(vScale)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Cube.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	return oActor
end

local function Bone(sName)
	return t.oRenderer:GetBoneIndex(sName)
end

-- A bone of the soldier, in the world
local function WorldBone(sName)
	local oTransform = t.oActor:GetTransform()
	local vModel = t.oRenderer:GetBoneGlobalPosition(Bone(sName))
	return oTransform:GetWorldPosition() + Quaternion.RotatePoint(vModel, oTransform:GetWorldRotation())
end

local function WorldBoneRotation(sName)
	return t.oActor:GetTransform():GetWorldRotation() * t.oRenderer:GetBoneGlobalRotation(Bone(sName))
end

-- A bone's rotation in its parent's space, the soldier's or the twin's
local function LocalTurn(oRenderer, sBone, sParent)
	return oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex(sParent)):Inverse() * oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex(sBone))
end

local function ChainLength(sSide)
	local vRoot = t.oRenderer:GetBoneGlobalPosition(Bone("upperarm." .. sSide))
	local vMid = t.oRenderer:GetBoneGlobalPosition(Bone("lowerarm." .. sSide))
	local vTip = t.oRenderer:GetBoneGlobalPosition(Bone("hand." .. sSide))
	return Vector3.Distance(vRoot, vMid) + Vector3.Distance(vMid, vTip)
end

-- Where a hand should be: on its grip, moved by the chain's offset in the grip's axes
local function Goal(oGrip, sChain)
	local oTransform = oGrip:GetTransform()
	local vOffset = t.oIK:GetChainTargetOffset(sChain)
	return oTransform:GetWorldPosition() + Quaternion.RotatePoint(vOffset, oTransform:GetWorldRotation())
end

-- How far each hand is from its goal, as drawn
local function Misses()
	return Vector3.Distance(WorldBone("hand.r"), Goal(t.oGripR, "RightHand")), Vector3.Distance(WorldBone("hand.l"), Goal(t.oGripL, "LeftHand"))
end

-- The elbow's way off the line from the shoulder to the hand, and a point's
local function Across(vRoot, vTip, vPoint)
	local vLine = (vTip - vRoot):Normalize()
	local v = vPoint - vRoot
	return v - vLine * v:Dot(vLine)
end

local function ElbowAcross()
	return Across(WorldBone("upperarm.r"), WorldBone("hand.r"), WorldBone("lowerarm.r"))
end

local function ArmsAreTheAnimation()
	for _, sBone in ipairs(ARM_BONES) do
		local nBone = Bone(sBone)
		if not SameRotation(t.oRenderer:GetBoneGlobalRotation(nBone), t.oTwin:GetBoneGlobalRotation(nBone)) then
			return false, sBone
		end
	end
	return true
end

function TwoBoneIKCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(-0.4, 1.3, 2.6))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()
	local oSun = oScene:CreateActor("Sun", "")
	oSun:AddDirectionalLight()
	oSun:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(30, 160, 0)))
	oScene:CreateActor("Ambient", ""):AddAmbientSphereLight():SetRadius(100)

	t.oActor, t.oRenderer = Mannequin("Soldier", Vector3.new(0, 0, 0))
	t.oTwinActor, t.oTwin = Mannequin("Twin", Vector3.new(-1.2, 0, 0))
	t.oIK = t.oActor:AddTwoBoneIK()

	-- The rifle rides the chest; its grips are put on it once the pose is there
	t.oRifle = oScene:CreateActor("Rifle", "")
	t.oAttachment = t.oRifle:AddBoneAttachment()
	t.oAttachment:SetTarget(t.oActor)
	t.oAttachment:SetBone("spine_02")
end

-- The grips: the right one ahead of the right shoulder and below it, the left one further ahead, across the body, each
-- turned as the hand stands now; made children of the rifle, in its space
local function MakeRifle()
	local oRifle = t.oRifle:GetTransform()
	local vRiflePosition, qRifle, nRifleScale = oRifle:GetWorldPosition(), oRifle:GetWorldRotation(), oRifle:GetWorldScale().x
	local qInverse = qRifle:Inverse()
	local function InRifle(v) return Quaternion.RotatePoint(v - vRiflePosition, qInverse) / nRifleScale end

	t.nLengthR, t.nLengthL = ChainLength("r"), ChainLength("l")
	local vShoulderR, vShoulderL = WorldBone("upperarm.r"), WorldBone("upperarm.l")
	local vInward = vShoulderR - vShoulderL
	vInward = Vector3.new(vInward.x, 0, vInward.z):Normalize()
	local vForward, vDown = Vector3.new(0, 0, 1), Vector3.new(0, -1, 0)

	local vGoalR = vShoulderR + (vForward * 0.55 + vDown * 0.25) * t.nLengthR
	local vGoalL = vShoulderL + (vForward * 0.75 + vInward * 0.3 + vDown * 0.1) * t.nLengthL

	t.oGripR = Box("RightGrip", t.oRifle, InRifle(vGoalR), qInverse * WorldBoneRotation("hand.r"), Vector3.new(0.03, 0.03, 0.03) / nRifleScale)
	t.oGripL = Box("LeftGrip", t.oRifle, InRifle(vGoalL), qInverse * WorldBoneRotation("hand.l"), Vector3.new(0.03, 0.03, 0.03) / nRifleScale)
	local vMiddle = (vGoalR + vGoalL) * 0.5
	Box("Body", t.oRifle, InRifle(vMiddle), qInverse, Vector3.new(0.04, 0.07, 0.8) / nRifleScale)
end

-- Measures the hands against their grips each frame, the worst kept
local function Measure()
	local nMissR, nMissL = Misses()
	t.nWorst = math.max(t.nWorst, nMissR, nMissL)
	t.nWorstReported = math.max(t.nWorstReported, t.oIK:GetChainReachError("RightHand"), t.oIK:GetChainReachError("LeftHand"))
	t.bReached = t.bReached and t.oIK:GetChainState("RightHand") == "REACHED" and t.oIK:GetChainState("LeftHand") == "REACHED"
	t.nMeasured = t.nMeasured + 1
end

local function StartMeasure()
	t.nWorst, t.nWorstReported, t.bReached, t.nMeasured = 0, 0, true, 0
end

-- Sends the foot under the hip and a little ahead, as far as 98 % of the leg, the knee towards a point ahead of the body
local function AimLeg()
	local qBody = t.oActor:GetTransform():GetWorldRotation()
	local vHip = WorldBone("thigh.l")
	t.vFoot = vHip + Quaternion.RotatePoint(Vector3.new(0, -1, 0.2):Normalize(), qBody) * (0.98 * t.nLeg)
	t.oIK:SetChainTargetPosition("Leg", t.vFoot)
	t.oIK:SetChainHintPosition("Leg", vHip + Quaternion.RotatePoint(Vector3.new(0, -0.4, 2), qBody))
end

local function AboutAxis(vAxis, nDegrees)
	local nHalf = math.rad(nDegrees) / 2
	local v = vAxis:Normalize() * math.sin(nHalf)
	return Quaternion.new(v.x, v.y, v.z, math.cos(nHalf))
end

-- Gives the left knee the hinge it bends about, read once the walk bends it well. From then on the knee is posed straight,
-- but for a shin that leans aside by a degree: the plane of that pose is square to the one a knee bends in. t.qFrom is the
-- pose its turns are measured from
local function HingeKnee()
	local function Position(sBone) return t.oTwin:GetBoneGlobalPosition(Bone(sBone)) end
	local vThigh, vShin = Position("calf.l") - Position("thigh.l"), Position("foot.l") - Position("calf.l")
	local vAxis = vThigh:Normalize():Cross(vShin:Normalize())

	if vAxis:Length() > 0.5 then
		local qThigh = t.oTwin:GetBoneGlobalRotation(Bone("thigh.l"))
		local qKnee = LocalTurn(t.oTwin, "calf.l", "thigh.l")
		local vInThigh = Quaternion.RotatePoint(vAxis:Normalize(), qThigh:Inverse())
		local vAcross = Quaternion.RotatePoint(vAxis:Cross(vThigh), qThigh:Inverse())
		local nBend = math.deg(math.asin(vAxis:Length()))
		t.vHinge = Quaternion.RotatePoint(vInThigh, qKnee:Inverse())
		t.vAcross, t.qRest = vAcross, (AboutAxis(vInThigh, -nBend) * qKnee):Normalize()
		t.qKnee = (AboutAxis(vAcross, 1) * t.qRest):Normalize()
		t.qFrom = t.qKnee
		t.nLeg = vThigh:Length() + vShin:Length()
		t.oIK:SetChain("Leg", { tip = "foot.l", hingeAxis = t.vHinge })
		StartMeasure()
		t.nLeastHinge, t.nLeastAside = 1, 1
		AimLeg()
		nPhase, nWaited = 19, 0
	end
end

-- Leans the shin of the pose further aside, and gives the hinge its rest, the straight leg: the lean has to go
local function RestKnee()
	t.qKnee, t.qFrom = (AboutAxis(t.vAcross, 8) * t.qRest):Normalize(), t.qRest
	t.oIK:SetChain("Leg", { hingeRest = t.qRest })
	StartMeasure()
	t.nLeastHinge, t.nLeastAside = 1, 1
	nPhase, nWaited = 20, 0
end

-- What the knee did over the pose it was given, or its rest, and which way its hinge points: aside, for a knee that goes
-- ahead
local function MeasureKnee()
	local qTurn = (LocalTurn(t.oRenderer, "calf.l", "thigh.l") * t.qFrom:Inverse()):Normalize()
	local vTurn = Vector3.new(qTurn.x, qTurn.y, qTurn.z)
	local vAside = Quaternion.RotatePoint(Vector3.new(1, 0, 0), t.oActor:GetTransform():GetWorldRotation())

	t.nLeastHinge = math.min(t.nLeastHinge, math.abs(vTurn:Normalize():Dot(Quaternion.RotatePoint(t.vHinge, t.qFrom))))
	t.nLeastAside = math.min(t.nLeastAside, Quaternion.RotatePoint(t.vHinge, WorldBoneRotation("calf.l")):Dot(vAside))
	t.nWorst = math.max(t.nWorst, t.oIK:GetChainReachError("Leg"))
	t.bReached = t.bReached and t.oIK:GetChainState("Leg") == "REACHED"
	t.nMeasured = t.nMeasured + 1
end

local function Step(nDt)
	local oIK = t.oIK
	nWaited = nWaited + nDt

	if nPhase == 0 then
		MakeRifle()

		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { mid = "lowerarm.r" }) end), "a new chain without a tip is refused")
		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { tip = "hand.r", stiffness = 1 }) end), "an unknown setting is refused")
		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { tip = 3 }) end), "a bone that is no name is refused")
		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { tip = "hand.r", weight = "full" }) end), "a weight that is no number is refused")
		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { tip = "hand.r", hingeAxis = "x" }) end), "a hinge that is no Vector3 is refused")
		oCheck:Expect(Fails(function() oIK:SetChain("RightHand", { tip = "hand.r", hingeRest = Vector3.new(0, 0, 0) }) end), "a rest that is no Quaternion is refused")
		oCheck:Expect(Fails(function() oIK:SetChainTarget("Nope", t.oGripR) end), "a chain the component lacks is refused")
		oCheck:Expect(Fails(function() oIK:GetChainState("Nope") end), "and read")
		oCheck:Equal(#oIK:GetChainNames(), 0, "nothing refused made a chain")

		oIK:SetChain("RightHand", { tip = "hand.r" })
		oIK:SetChain("LeftHand", { tip = "hand.l", mid = "lowerarm.l", root = "upperarm.l", softness = 0.9 })
		local tNames = oIK:GetChainNames()
		oCheck:Expect(#tNames == 2 and tNames[1] == "RightHand" and tNames[2] == "LeftHand", "the chains read back in their order")
		local tSettings = oIK:GetChainSettings("RightHand")
		oCheck:Expect(tSettings.tip == "hand.r" and tSettings.mid == "" and tSettings.root == "", "a chain's bones read back, the mid and root left to the tip's parents")
		oCheck:Expect(tSettings.weight == 1 and tSettings.positionWeight == 1 and tSettings.rotationWeight == 1 and tSettings.hintWeight == 1, "the weights are 1 by default")
		oCheck:Expect(tSettings.softness == 0 and math.abs(tSettings.fadeTime - 0.2) < 1e-6 and tSettings.enabled, "no softness, a fade of 0.2 s, enabled")
		oCheck:Near(oIK:GetChainSettings("LeftHand").softness, 0.5, "a softness past its range is brought back to 0.5", 1e-6)
		oIK:SetChain("LeftHand", { softness = 0 })
		oCheck:Equal(oIK:GetChainSettings("LeftHand").mid, "lowerarm.l", "a chain set again keeps the settings not given")
		oCheck:Equal(tSettings.hingeAxis, nil, "no hinge by default")
		oIK:SetChain("LeftHand", { hingeAxis = Vector3.new(0, 0, 2) })
		oCheck:Expect(Vector3.Distance(oIK:GetChainSettings("LeftHand").hingeAxis, Vector3.new(0, 0, 1)) < 1e-6, "a hinge reads back, of unit length")
		oIK:SetChain("LeftHand", { hingeAxis = Vector3.new(0, 0, 0) })
		oCheck:Equal(oIK:GetChainSettings("LeftHand").hingeAxis, nil, "one of no length takes it away")
		oCheck:Equal(tSettings.hingeRest, nil, "no rest by default")
		oIK:SetChain("LeftHand", { hingeRest = Quaternion.new(0, 2, 0, 0) })
		oCheck:Expect(SameRotation(oIK:GetChainSettings("LeftHand").hingeRest, Quaternion.new(0, 1, 0, 0), 1e-6), "a rest reads back, of unit length")
		oIK:SetChain("LeftHand", { hingeRest = Quaternion.new(0, 0, 0, 0) })
		oCheck:Equal(oIK:GetChainSettings("LeftHand").hingeRest, nil, "one of no length takes it away too")
		oCheck:Expect(not oIK:HasChainTarget("RightHand"), "a chain starts without a target")
		oCheck:Equal(oIK:GetChainCurrentWeight("RightHand"), 0, "and at no weight")

		oIK:SetChainTarget("RightHand", t.oGripR)
		oIK:SetChainTarget("LeftHand", t.oGripL)
		oCheck:Expect(oIK:GetChainTarget("RightHand") == t.oGripR, "the target reads back")
		nPhase, nWaited = 1, 0
	elseif nPhase == 1 and nWaited >= 0.05 and not t.bFadingIn then
		t.bFadingIn = true
		local nWeight = oIK:GetChainCurrentWeight("RightHand")
		oCheck:Expect(nWeight > 0 and nWeight < 1, "the chain fades in: " .. string.format("%.2f", nWeight))
	elseif nPhase == 1 and nWaited >= 0.5 and nFrame >= 40 then
		oCheck:Equal(oIK:GetError(), nil, "nothing is wrong")
		oCheck:Equal(oIK:GetChainError("RightHand"), nil, "nothing is wrong with the chain")
		oCheck:Near(oIK:GetChainCurrentWeight("RightHand"), 1, "the chain has faded in", 1e-6)

		-- The soldier walks on, moves at 2 m/s and turns at 40 degrees a second: the hands stay on the grips, which
		-- ride its chest, frame after frame
		StartMeasure()
		nPhase, nWaited = 2, 0
	elseif nPhase == 2 then
		Measure()
		local oTransform = t.oActor:GetTransform()
		oTransform:SetLocalPosition(oTransform:GetLocalPosition() + Vector3.new(2 * nDt, 0, 0))
		oTransform:SetLocalRotation(Quaternion.new(Vector3.new(0, 40 * nWaited, 0)))

		if t.nMeasured >= 60 then
			oCheck:Expect(t.nWorst < REACH, "over 60 frames of walking, moving and turning, the hands stay on their grips: " .. string.format("%.2f", t.nWorst * 1000) .. " mm off at worst")
			oCheck:Expect(t.nWorstReported < 0.001, "and the chains say so: " .. string.format("%.3f", t.nWorstReported * 1000) .. " mm")
			oCheck:Expect(t.bReached, "every frame, both chains reached")
			oCheck:Near(ChainLength("r"), t.nLengthR, "the arm keeps its bones' lengths", 1e-4)

			-- A hint out and below the elbow
			local vShoulderR, vShoulderL = WorldBone("upperarm.r"), WorldBone("upperarm.l")
			t.oHint = Scenes.GetCurrentScene():CreateActor("Hint", "")
			t.oHint:SetParent(t.oActor)
			t.vOutward = Quaternion.RotatePoint(vShoulderR - vShoulderL, t.oActor:GetTransform():GetWorldRotation():Inverse()):Normalize()
			t.oHint:GetTransform():SetLocalPosition(t.oRenderer:GetBoneGlobalPosition(Bone("lowerarm.r")) + t.vOutward * 0.3 - Vector3.new(0, 0.2, 0))
			oIK:SetChainHint("RightHand", t.oHint)
			oCheck:Expect(oIK:HasChainHint("RightHand") and oIK:GetChainHint("RightHand") == t.oHint, "the hint reads back")
			nPhase, nWaited = 3, 0
		end
	elseif nPhase == 3 and nWaited >= 0.1 then
		local vElbow = ElbowAcross()
		local vHint = Across(WorldBone("upperarm.r"), WorldBone("hand.r"), t.oHint:GetTransform():GetWorldPosition())
		oCheck:Expect(vElbow:Normalize():Dot(vHint:Normalize()) > 0.999, "the elbow bends towards the hint")
		t.vElbowOut = vElbow
		local nMissR = Misses()
		oCheck:Expect(nMissR < REACH, "and the hand still reaches")

		-- Now inwards and above
		t.oHint:GetTransform():SetLocalPosition(t.oRenderer:GetBoneGlobalPosition(Bone("lowerarm.r")) - t.vOutward * 0.3 + Vector3.new(0, 0.3, 0))
		nPhase, nWaited = 4, 0
	elseif nPhase == 4 and nWaited >= 0.1 then
		local vElbow = ElbowAcross()
		local vHint = Across(WorldBone("upperarm.r"), WorldBone("hand.r"), t.oHint:GetTransform():GetWorldPosition())
		oCheck:Expect(vElbow:Normalize():Dot(vHint:Normalize()) > 0.999, "the elbow bends towards a hint on the other side")
		oCheck:Expect(vElbow:Dot(t.vElbowOut) < 0, "which puts it on the other side")

		oIK:ClearChainHint("RightHand")
		oCheck:Expect(not oIK:HasChainHint("RightHand"), "the hint is cleared")
		oIK:SetChainHintPosition("RightHand", Vector3.new(1, 2, 3))
		oCheck:Expect(Vector3.Distance(oIK:GetChainHintPosition("RightHand"), Vector3.new(1, 2, 3)) < 1e-6 and oIK:GetChainHint("RightHand") == nil, "a hint point reads back, and replaces the hint actor")
		oIK:ClearChainHint("RightHand")

		-- The left hand sent three arms' lengths ahead
		local oTransform = t.oActor:GetTransform()
		t.vFar = WorldBone("upperarm.l") + Quaternion.RotatePoint(Vector3.new(0, 0, 3 * t.nLengthL), oTransform:GetWorldRotation())
		oIK:SetChainTargetPosition("LeftHand", t.vFar)
		oCheck:Expect(oIK:GetChainTarget("LeftHand") == nil and oIK:GetChainTargetRotation("LeftHand") == nil, "a point replaces the target actor, without a rotation")
		nPhase, nWaited = 5, 0
	elseif nPhase == 5 and nWaited >= 0.2 then
		local vShoulder, vHand = WorldBone("upperarm.l"), WorldBone("hand.l")
		oCheck:Equal(oIK:GetChainState("LeftHand"), "OUT_OF_REACH", "out of reach, the chain says so")
		oCheck:Near(oIK:GetChainReachError("LeftHand"), Vector3.Distance(t.vFar, vShoulder) - t.nLengthL, "its error is the gap left", 0.002)
		oCheck:Expect(Vector3.Distance(vShoulder, vHand) > t.nLengthL * 0.999, "the arm is straight")
		oCheck:Expect((vHand - vShoulder):Normalize():Dot((t.vFar - vShoulder):Normalize()) > 0.9999, "and points at the target")

		oIK:SetChainTarget("LeftHand", t.oGripL)
		oIK:SetChainWeight("LeftHand", 0)
		oCheck:Equal(oIK:GetChainWeight("LeftHand"), 0, "the weight reads back")
		nPhase, nWaited = 6, 0
	elseif nPhase == 6 and nWaited >= 0.1 and not t.bFadingOut then
		t.bFadingOut = true
		local nWeight = oIK:GetChainCurrentWeight("LeftHand")
		oCheck:Expect(nWeight > 0 and nWeight < 1, "the weight fades out: " .. string.format("%.2f", nWeight))
	elseif nPhase == 6 and nWaited >= 0.5 then
		oCheck:Equal(oIK:GetChainCurrentWeight("LeftHand"), 0, "the weight has faded out")
		oCheck:Equal(oIK:GetChainState("LeftHand"), "IDLE", "a chain at no weight is idle")
		oCheck:Near(t.oRenderer:GetTime(), t.oTwin:GetTime(), "the soldier and the twin walk in step", 1e-4)
		local bSame = true
		for _, sBone in ipairs({ "upperarm.l", "lowerarm.l", "hand.l" }) do
			bSame = bSame and SameRotation(t.oRenderer:GetBoneGlobalRotation(Bone(sBone)), t.oTwin:GetBoneGlobalRotation(Bone(sBone)))
		end
		oCheck:Expect(bSame, "faded out, the left arm is the animation's")

		oIK:SetChainWeight("LeftHand", 1)
		oIK:ClearChainTarget("RightHand")
		oCheck:Expect(not oIK:HasChainTarget("RightHand"), "the target is cleared")
		nPhase, nWaited = 7, 0
	elseif nPhase == 7 and nWaited >= 0.5 then
		oCheck:Equal(oIK:GetChainCurrentWeight("RightHand"), 0, "without a target, the chain fades out")
		oCheck:Near(oIK:GetChainCurrentWeight("LeftHand"), 1, "the other fades back in", 1e-6)
		oIK:SetChainTarget("RightHand", t.oGripR)

		-- The right hand turned 30 degrees about its grip's Z and 2 cm along its X
		t.qOffset = Quaternion.new(Vector3.new(0, 0, 30))
		oIK:SetChainTargetOffset("RightHand", Vector3.new(0.02, 0, 0), t.qOffset)
		local vOffset, qOffset = oIK:GetChainTargetOffset("RightHand")
		oCheck:Expect(Vector3.Distance(vOffset, Vector3.new(0.02, 0, 0)) < 1e-6 and SameRotation(qOffset, t.qOffset), "the offsets read back")
		nPhase, nWaited = 8, 0
	elseif nPhase == 8 and nWaited >= 0.5 then
		local nMissR, nMissL = Misses()
		oCheck:Expect(nMissR < REACH and nMissL < REACH, "both hands are back on their grips, the right one offset: " .. string.format("%.2f and %.2f mm", nMissR * 1000, nMissL * 1000))
		local qWanted = t.oGripR:GetTransform():GetWorldRotation() * t.qOffset
		oCheck:Expect(SameRotation(WorldBoneRotation("hand.r"), qWanted, 1e-4), "the hand takes its grip's rotation and the offset's")

		oIK:SetChain("RightHand", { rotationWeight = 0 })
		nPhase, nWaited = 9, 0
	elseif nPhase == 9 and nWaited >= 0.1 then
		oCheck:Expect(SameRotation(LocalTurn(t.oRenderer, "hand.r", "lowerarm.r"), LocalTurn(t.oTwin, "hand.r", "lowerarm.r")), "with no rotation weight, the hand keeps the animation's turn on its forearm")
		local nMissR = Misses()
		oCheck:Expect(nMissR < REACH, "and still reaches")
		oIK:SetChain("RightHand", { rotationWeight = 1 })
		oIK:SetChainTargetOffset("RightHand", Vector3.new(0, 0, 0))

		-- A look at on the same body, turning the spine (and the rifle on it) towards the right
		t.oLook = t.oActor:AddLookAt()
		t.oLook:SetBones({ { "spine_02", 0.5 }, { "neck_01", 0.25 }, { "head", 0.25 } })
		local oTransform = t.oActor:GetTransform()
		t.oLook:SetTargetPosition(oTransform:GetWorldPosition() + Quaternion.RotatePoint(Vector3.new(-3, 1.5, 3), oTransform:GetWorldRotation()))
		nPhase, nWaited = 10, 0
	elseif nPhase == 10 and nWaited >= 1.5 then
		oCheck:Expect(not SameRotation(t.oRenderer:GetBoneGlobalRotation(Bone("spine_02")), t.oTwin:GetBoneGlobalRotation(Bone("spine_02")), 1e-3), "the look turns the spine")
		StartMeasure()
		nPhase, nWaited = 11, 0
	elseif nPhase == 11 then
		Measure()
		if t.nMeasured >= 30 then
			oCheck:Expect(t.nWorst < REACH, "solved after the look, the hands stay on the grips it moved: " .. string.format("%.2f", t.nWorst * 1000) .. " mm off at worst")

			-- Mistakes, named
			oIK:SetChain("Bad", { tip = "nope" })
			oIK:SetChainTargetPosition("Bad", Vector3.new(0, 0, 0))
			nPhase, nWaited = 12, 0
		end
	elseif nPhase == 12 then
		oCheck:Expect(Mentions(oIK:GetChainError("Bad"), "'nope'"), "an unknown bone is named: " .. tostring(oIK:GetChainError("Bad")))
		oCheck:Equal(oIK:GetChainState("Bad"), "IDLE", "and the chain does nothing")
		oCheck:Equal(oIK:GetChainError("RightHand"), nil, "the other chains go on")
		oIK:SetChain("Bad", { tip = "hand.r", mid = "hand.l" })
		nPhase = 13
	elseif nPhase == 13 then
		oCheck:Expect(Mentions(oIK:GetChainError("Bad"), "hang under"), "bones that make no chain are named: " .. tostring(oIK:GetChainError("Bad")))
		oIK:SetChain("Bad", { tip = "foot.l", mid = "", root = "" })
		t.oGone = Scenes.GetCurrentScene():CreateActor("Gone", "")
		t.oGone:GetTransform():SetLocalPosition(WorldBone("foot.l"))
		oIK:SetChainTarget("Bad", t.oGone)
		nPhase = 14
	elseif nPhase == 14 then
		oCheck:Equal(oIK:GetChainError("Bad"), nil, "a leg is a chain too")
		t.oGone:Destroy()
		t.oNoMesh = Scenes.GetCurrentScene():CreateActor("NoMesh", "")
		local oBare = t.oNoMesh:AddTwoBoneIK()
		oBare:SetChain("Hand", { tip = "hand.r" })
		oBare:SetChainTargetPosition("Hand", Vector3.new(0, 1, 0))
		nPhase, nWaited = 15, 0
	elseif nPhase == 15 and nWaited >= 0.1 then
		oCheck:Expect(Mentions(oIK:GetChainError("Bad"), "gone"), "a target actor that is gone is named: " .. tostring(oIK:GetChainError("Bad")))
		oCheck:Expect(Mentions(t.oNoMesh:GetTwoBoneIK():GetError(), "skinned mesh"), "an actor without a skinned mesh is named: " .. tostring(t.oNoMesh:GetTwoBoneIK():GetError()))
		oCheck:Expect(oIK:RemoveChain("Bad") and not oIK:HasChain("Bad"), "a chain is removed")
		oCheck:Expect(not oIK:RemoveChain("Bad"), "and only once")

		-- A prefab's instances follow their own grips; a reference outside the prefab is kept as written
		local oPrefab = Prefab()
		oPrefab.path = "Prefabs/TwoBoneIK.loprefab"
		local tGrips = {}
		for i = 1, 2 do
			local oInstance = Scenes.GetCurrentScene():InstantiatePrefab(oPrefab)
			local oRigIK = oInstance and oInstance:GetTwoBoneIK()
			if oCheck:Expect(oRigIK ~= nil, "instance " .. i .. " has its two-bone IK") then
				local tChainNames = oRigIK:GetChainNames()
				oCheck:Expect(#tChainNames == 2 and tChainNames[1] == "Hand" and tChainNames[2] == "Foot", "instance " .. i .. " reads its chains in order")
				local oGrip, oElbow = oRigIK:GetChainTarget("Hand"), oRigIK:GetChainHint("Hand")
				oCheck:Expect(oGrip ~= nil and oGrip:GetName() == "Grip" and oGrip:GetParent() == oInstance, "instance " .. i .. " follows its own grip")
				oCheck:Expect(oElbow ~= nil and oElbow:GetName() == "Elbow" and oElbow:GetParent() == oInstance, "instance " .. i .. " bends towards its own elbow")
				tGrips[i] = oGrip
				local vOffset, qOffset = oRigIK:GetChainTargetOffset("Hand")
				oCheck:Expect(Vector3.Distance(vOffset, Vector3.new(0, 0.05, 0)) < 1e-6 and SameRotation(qOffset, Quaternion.new(Vector3.new(0, 90, 0)), 1e-4), "instance " .. i .. " reads the offsets")

				local tFoot = oRigIK:GetChainSettings("Foot")
				oCheck:Expect(tFoot.tip == "foot.l" and tFoot.mid == "calf.l" and tFoot.root == "thigh.l", "instance " .. i .. " reads a chain's bones")
				oCheck:Expect(math.abs(tFoot.weight - 0.5) < 1e-6 and math.abs(tFoot.softness - 0.1) < 1e-6 and math.abs(tFoot.fadeTime - 0.3) < 1e-6 and not tFoot.enabled, "instance " .. i .. " reads a chain's settings")
				oCheck:Expect(Vector3.Distance(oRigIK:GetChainTargetPosition("Foot"), Vector3.new(0.1, 0, 0.3)) < 1e-6, "instance " .. i .. " reads a target point")
				oCheck:Expect(SameRotation(oRigIK:GetChainTargetRotation("Foot"), Quaternion.new(Vector3.new(10, 0, 0)), 1e-4), "and its rotation")
				local oOutside = oRigIK:GetChainHint("Foot")
				oCheck:Expect(oOutside ~= nil and oOutside:GetGUID() == string.format("%016X", 9999), "instance " .. i .. " keeps a hint outside the prefab as written")
			end
		end
		oCheck:Expect(tGrips[1] ~= nil and tGrips[2] ~= nil and tGrips[1] ~= tGrips[2], "each instance has a grip of its own")
		nPhase = 18
	elseif nPhase == 18 then
		HingeKnee()
	elseif nPhase == 19 or nPhase == 20 then
		-- What is read was solved the frame before
		if nWaited >= 0.5 then
			MeasureKnee()
		end

		AimLeg()

		if t.nMeasured >= 60 then
			local sLeg = nPhase == 19 and "a leg nearly straight" or "a leg that leans aside at the knee"
			oCheck:Expect(t.bReached and t.nWorst < REACH, "over 60 frames of walking, the foot of " .. sLeg .. " stays on its point: " .. string.format("%.2f", t.nWorst * 1000) .. " mm off at worst")
			oCheck:Expect(t.nLeastHinge > 0.999, sLeg .. ": the knee turns about its hinge alone: " .. string.format("%.4f", t.nLeastHinge))
			oCheck:Expect(t.nLeastAside > 0.99, sLeg .. ": the thigh does not twist, the hinge square to the hint: " .. string.format("%.4f", t.nLeastAside))

			if nPhase == 19 then
				RestKnee()
			else
				nPhase = 16
			end
		end
	elseif nPhase == 16 then
		-- The scene's last constraints removed: the bones they turned are the animation's again
		t.oActor:RemoveLookAt()
		t.oActor:RemoveTwoBoneIK()
		t.oNoMesh:RemoveTwoBoneIK()
		for _, oActor in ipairs(Scenes.GetCurrentScene():FindActorsByName("Rig")) do
			oActor:RemoveTwoBoneIK()
		end
		oCheck:Equal(t.oActor:GetTwoBoneIK(), nil, "the component is removed")
		nPhase = 17
	elseif nPhase == 17 then
		local bSame, sBone = ArmsAreTheAnimation()
		oCheck:Expect(bSame, "with the last constraint removed, the arms are the animation's again" .. (sBone and (": not " .. sBone) or ""))
		oCheck:Expect(SameRotation(t.oRenderer:GetBoneGlobalRotation(Bone("spine_02")), t.oTwin:GetBoneGlobalRotation(Bone("spine_02"))), "and the spine")
		bDone = true
		oCheck:Finish()
	end
end

function TwoBoneIKCheck:OnUpdate(nDt)
	nFrame = nFrame + 1
	if bDone or nFrame < 3 then
		return
	end

	Step(nDt)
end

-- The pose the constraints start from: a script's, over the clip's
function TwoBoneIKCheck:OnLateUpdate()
	if nPhase == 19 or nPhase == 20 then
		t.oRenderer:SetBoneLocalRotation(Bone("calf.l"), t.qKnee)
	end
end

return TwoBoneIKCheck
