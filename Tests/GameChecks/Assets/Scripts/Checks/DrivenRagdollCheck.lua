-- A driven ragdoll on the engine's mannequin walking (root|walk), against a twin that plays the same walk without one:
-- the parts follow the animation, the root where the animation has it, and the walk goes on. A push on the chest
-- throws it off, and the motors bring it back; with no strength the body sags, one arm alone when the strength is set
-- on its bone; with the root let go the body falls, and is pulled back once held again. The rotations a script sets
-- are targets too, and a two-bone IK on the arm applies on top of the physics, its hand on its target whatever the
-- ragdoll does. While driven, the pose is worked out at every frame. A passive ragdoll reads as one; the getters and
-- setters say when there is no ragdoll, an unknown bone, or a value of the wrong type; once stopped, the walk has kept
-- its time and the skeleton is the animation's again
local Check = require("Scripts/Checks/Check")

local DrivenRagdollCheck = {}
local oCheck = Check.New("DrivenRagdoll")
local nFrame = 0
local nPhase = 0
local nWaited = 0
local bDone = false
local bFresh = false

local t = {}

-- How far the parts may stray from the animation while walking: the motors trail it by a few degrees
local TRACK_ANGLE = 12
local TRACK_ROOT = 0.03
local REACH = 0.002

-- A hard shove on the chest, in newton seconds: the strong motors give way to it by a few tens of degrees, half as far
-- again as the walk ever strays
local PUSH = 300
local THROWN = 1.5 * TRACK_ANGLE

-- The limits stand around the pose the ragdoll starts in: the chest's are wide, for the walk to twist it both ways
-- over the pelvis from there
local PARTS = {
	{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 40, Twist = 30 },
	{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = 14, Swing = 70, Twist = 70 },
	{ Bone = "head", Length = 0.2, Radius = 0.1, Mass = 5, Swing = 40, Twist = 40 },
	{ Bone = "upperarm.l", To = "lowerarm.l", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 },
	{ Bone = "lowerarm.l", To = "hand.l", Radius = 0.04, Mass = 1.5, Swing = 120, Twist = 60 },
	{ Bone = "upperarm.r", To = "lowerarm.r", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 },
	{ Bone = "lowerarm.r", To = "hand.r", Radius = 0.04, Mass = 1.5, Swing = 120, Twist = 60 },
	{ Bone = "thigh.l", To = "calf.l", Radius = 0.07, Mass = 8, Swing = 90, Twist = 30 },
	{ Bone = "calf.l", To = "foot.l", Radius = 0.05, Mass = 4, Swing = 120, Twist = 30 },
	{ Bone = "thigh.r", To = "calf.r", Radius = 0.07, Mass = 8, Swing = 90, Twist = 30 },
	{ Bone = "calf.r", To = "foot.r", Radius = 0.05, Mass = 4, Swing = 120, Twist = 30 }
}

-- Measured against the twin: the parts with a joint, and the root
local TRACKED = { "spine_02", "head", "upperarm.l", "lowerarm.l", "upperarm.r", "lowerarm.r", "thigh.l", "calf.l", "thigh.r", "calf.r" }

-- Joints of the body, each a part and the part above it, and how far from its length the bone between them may be drawn
local JOINTS = {
	{ "thigh.l", "calf.l" }, { "thigh.r", "calf.r" },
	{ "upperarm.l", "lowerarm.l" }, { "upperarm.r", "lowerarm.r" },
	{ "spine_02", "upperarm.l" }, { "spine_02", "upperarm.r" }
}
local HELD = 0.0005

local function Fails(fCall)
	local bOk = pcall(fCall)
	return not bOk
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

-- The angle between two rotations, in degrees: from the turn between them, which stays exact near none
local function Angle(qA, qB)
	local qTurn = qA:Normalize():Inverse() * qB:Normalize()
	local nSine = math.sqrt(qTurn.x * qTurn.x + qTurn.y * qTurn.y + qTurn.z * qTurn.z)
	return math.deg(2 * math.atan(nSine, math.abs(qTurn.w)))
end

local function Bone(oRenderer, sName)
	return oRenderer:GetBoneIndex(sName)
end

-- A bone in the world, the driven mannequin's or the twin's
local function WorldBone(oActor, oRenderer, sName)
	local oTransform = oActor:GetTransform()
	return oTransform:GetWorldPosition() + Quaternion.RotatePoint(oRenderer:GetBoneGlobalPosition(Bone(oRenderer, sName)), oTransform:GetWorldRotation())
end

-- How far a bone is turned from the twin's, in the model's space
local function Stray(sBone)
	return Angle(t.oRenderer:GetBoneGlobalRotation(Bone(t.oRenderer, sBone)), t.oTwin:GetBoneGlobalRotation(Bone(t.oTwin, sBone)))
end

-- How far the driven mannequin's bone stands from the twin's, the twin brought over
local function Apart(sBone)
	return Vector3.Distance(WorldBone(t.oActor, t.oRenderer, sBone), WorldBone(t.oTwinActor, t.oTwin, sBone) + t.vGap)
end

-- How far the driven mannequin's joints are drawn from where the bones above them end, at worst: the bones keep the
-- twin's lengths
local function WorstGap()
	local nWorst, sWorst = 0, nil
	for _, tJoint in ipairs(JOINTS) do
		local function Length(oRenderer)
			return Vector3.Distance(oRenderer:GetBoneGlobalPosition(Bone(oRenderer, tJoint[1])), oRenderer:GetBoneGlobalPosition(Bone(oRenderer, tJoint[2])))
		end
		local nGap = math.abs(Length(t.oRenderer) - Length(t.oTwin))
		if nGap > nWorst then
			nWorst, sWorst = nGap, tJoint[2]
		end
	end
	return nWorst, sWorst
end

local function WorstStray(tBones)
	local nWorst, sWorst = 0, nil
	for _, sBone in ipairs(tBones or TRACKED) do
		local nStray = Stray(sBone)
		if nStray > nWorst then
			nWorst, sWorst = nStray, sBone
		end
	end
	return nWorst, sWorst
end

local function AboutAxis(vAxis, nDegrees)
	local nHalf = math.rad(nDegrees) / 2
	return Quaternion.new(vAxis.x * math.sin(nHalf), vAxis.y * math.sin(nHalf), vAxis.z * math.sin(nHalf), math.cos(nHalf))
end

-- The arms raised sideways, as a script would set them: each upper arm's rotation over its parent, from the twin
local function RaiseArms()
	for _, sSide in ipairs({ "l", "r" }) do
		local sArm = "upperarm." .. sSide
		local nArm = Bone(t.oTwin, sArm)
		local vShoulder = t.oTwin:GetBoneGlobalPosition(nArm)
		local vElbow = t.oTwin:GetBoneGlobalPosition(Bone(t.oTwin, "lowerarm." .. sSide))
		local vOut = Vector3.new(sSide == "l" and 1 or -1, 0, 0)
		local vArm = (vElbow - vShoulder):Normalize()
		local vAxis = vArm:Cross(vOut)
		local nTurn = math.deg(math.acos(math.max(-1, math.min(1, vArm:Dot(vOut)))))
		local qTurn = vAxis:Length() > 1e-4 and AboutAxis(vAxis:Normalize(), nTurn) or Quaternion.new(0, 0, 0, 1)
		local qParent = t.oTwin:GetBoneGlobalRotation(Bone(t.oTwin, "clavicle." .. sSide))
		local qLocal = qParent:Inverse() * qTurn * t.oTwin:GetBoneGlobalRotation(nArm)
		t.oTwin:SetBoneLocalRotation(nArm, qLocal)
		t.oRenderer:SetBoneLocalRotation(Bone(t.oRenderer, sArm), qLocal)
	end
end

-- How many times a renderer's pose has been worked out, once it is worked out for the frame
local function Evaluations(oRenderer)
	oRenderer:GetBoneGlobalRotation(0)
	return oRenderer:GetPoseEvaluationCount()
end

function DrivenRagdollCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(1.5, 1.2, 4.5))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	local oSun = oScene:CreateActor("Sun", "")
	oSun:AddDirectionalLight()
	oSun:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(30, 160, 0)))
	oScene:CreateActor("Ambient", ""):AddAmbientSphereLight():SetRadius(100)

	t.oActor, t.oRenderer = Mannequin("Driven", Vector3.new(0, 0, 0))
	t.oTwinActor, t.oTwin = Mannequin("Twin", Vector3.new(3, 0, 0))
	t.oLooseActor, t.oLoose = Mannequin("Loose", Vector3.new(-3, 0, 0))
	t.vGap = Vector3.new(-3, 0, 0)
end

local function Step(nDt)
	local oRenderer = t.oRenderer
	nWaited = nWaited + nDt

	-- The twin's pose is worked out at the renderer's evaluation rate, and stands a frame behind when one is left out:
	-- the driven mannequin is measured against it on the frames where it is worked out anew
	local nTwin, nDriven = Evaluations(t.oTwin), Evaluations(oRenderer)
	bFresh = t.nTwinEvaluations ~= nil and nTwin ~= t.nTwinEvaluations
	local bDrivenAnew = t.nDrivenEvaluations ~= nil and nDriven ~= t.nDrivenEvaluations
	t.nTwinEvaluations, t.nDrivenEvaluations = nTwin, nDriven
	if nPhase == 0 then
		-- Nothing to drive yet
		oCheck:Expect(not oRenderer:IsRagdollDriven(), "no ragdoll is driven before one starts")
		oCheck:Equal(oRenderer:GetRagdollRootOffset(), nil, "without a ragdoll, no root offset")
		oCheck:Equal(oRenderer:GetRagdollCenterOfMass(), nil, "nor a centre of mass")
		oCheck:Equal(oRenderer:GetRagdollPartVelocity("head"), nil, "nor a part's velocity")
		oCheck:Expect(not oRenderer:SetRagdollStrength(1), "nor a strength to set")
		oCheck:Expect(not oRenderer:SetRagdollRootStrength(1), "nor a root strength")

		-- A part on an unknown bone makes none
		local tWrong = { { Bone = "pelvis", To = "spine_02" }, { Bone = "tail", Length = 0.3 } }
		oCheck:Expect(not oRenderer:StartRagdoll(tWrong, Vector3.new(0, 0, 0), { Driven = true }), "a part on an unknown bone makes no ragdoll")
		oCheck:Expect(not oRenderer:IsRagdoll(), "and leaves the skeleton to the animation")

		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), "driven") end), "a drive that is no table is refused")
		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { Driven = 1 }) end), "a Driven that is no boolean is refused")
		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { Strength = "full" }) end), "a Strength that is no number is refused")
		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { JointLoad = "16" }) end), "as is a JointLoad")
		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { KeepMasses = 1 }) end), "a KeepMasses that is no boolean is refused")
		oCheck:Expect(Fails(function() oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { Stiffness = 1 }) end), "an unknown drive setting is refused")
		oCheck:Expect(not oRenderer:IsRagdoll(), "and none of them makes a ragdoll")
		oCheck:Expect(Fails(function() oRenderer:SetRagdollIterations("30", 8) end), "iterations that are no number are refused")
		oCheck:Expect(Fails(function() oRenderer:SetRagdollIterations(30, 0.5) end), "as is a part of one")
		oCheck:Expect(not oRenderer:SetRagdollIterations(30, 8), "and there are none without a ragdoll")

		-- Its limbs as light as told, a body has its middle elsewhere than evened out
		t.oLoose:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { KeepMasses = true })
		local vKept = t.oLoose:GetRagdollCenterOfMass()
		t.oLoose:StopRagdoll()
		t.oLoose:StartRagdoll(PARTS)
		oCheck:Expect(Vector3.Distance(vKept, t.oLoose:GetRagdollCenterOfMass()) > 0.02, "a ragdoll keeps its masses when asked to")
		t.oLoose:StopRagdoll()

		-- The loose mannequin hangs as before, its parts with no motor
		oCheck:Expect(t.oLoose:StartRagdoll(PARTS), "a ragdoll that is not driven starts")
		oCheck:Expect(t.oLoose:IsRagdoll() and not t.oLoose:IsRagdollDriven(), "and is not driven")
		oCheck:Expect(t.oLoose:SetRagdollIterations(50, 1000), "its joints are solved as finely as asked")
		oCheck:Equal(t.oLoose:GetRagdollRootOffset(), nil, "it has no root offset")
		oCheck:Expect(t.oLoose:GetRagdollCenterOfMass() ~= nil, "but a centre of mass")

		oCheck:Expect(oRenderer:StartRagdoll(PARTS, Vector3.new(0, 0, 0), { Driven = true }), "a driven ragdoll starts")
		oCheck:Expect(oRenderer:IsRagdoll() and oRenderer:IsRagdollDriven(), "and is driven")
		t.vHandStart = oRenderer:GetBoneGlobalPosition(Bone(oRenderer, "hand.r"))
		t.nWorst, t.nWorstRoot, t.nHandTravel, t.nFrames, t.nLeftOut = 0, 0, 0, 0, 0
		nPhase, nWaited = 1, 0
	elseif nPhase == 1 then
		-- While driven, the pose is worked out at every frame, for the motors to be sent each frame's
		if nWaited > 0 then
			t.nFrames = t.nFrames + 1
			t.nLeftOut = t.nLeftOut + (bDrivenAnew and 0 or 1)
		end

		-- Walking: the parts follow the animation, after a short while to settle
		if nWaited > 0.3 and bFresh then
			local nStray, sBone = WorstStray()
			if nStray > t.nWorst then
				t.nWorst, t.sWorst = nStray, sBone
			end
			t.nWorstRoot = math.max(t.nWorstRoot, Apart("pelvis"), oRenderer:GetRagdollRootOffset():Length())
			t.nHandTravel = math.max(t.nHandTravel, Vector3.Distance(oRenderer:GetBoneGlobalPosition(Bone(oRenderer, "hand.r")), t.vHandStart))
		end

		if nWaited >= 1.5 then
			Debug.Log(string.format("DrivenRagdoll: walking, the parts %.1f degrees off at worst (%s), the root %.1f mm", t.nWorst, tostring(t.sWorst), t.nWorstRoot * 1000))
			oCheck:Expect(t.nWorst < TRACK_ANGLE, string.format("walking, the parts follow the animation: %.1f degrees off at worst (%s)", t.nWorst, tostring(t.sWorst)))
			oCheck:Expect(t.nWorstRoot < TRACK_ROOT, string.format("and the root where it has it: %.1f mm", t.nWorstRoot * 1000))
			oCheck:Expect(t.nHandTravel > 0.05, "the walk goes on: the hand swings")
			oCheck:Expect(t.nLeftOut == 0, string.format("while driven, the pose is worked out at every frame: %d of %d left out", t.nLeftOut, t.nFrames))

			local vCenter = oRenderer:GetRagdollCenterOfMass()
			oCheck:Expect(vCenter ~= nil and Vector3.Distance(vCenter, WorldBone(t.oActor, oRenderer, "pelvis")) < 0.5, "the centre of mass stands near the pelvis")
			oCheck:Expect(oRenderer:GetRagdollPartVelocity("hand.r") ~= nil, "a bone without a part reads the part above it")
			oCheck:Equal(oRenderer:GetRagdollPartVelocity("tail"), nil, "an unknown bone reads nothing")
			oCheck:Expect(not oRenderer:SetRagdollStrength(1, "tail"), "nor takes a strength")
			oCheck:Expect(Fails(function() oRenderer:SetRagdollStrength("full") end), "a strength that is no number is refused")
			oCheck:Expect(Fails(function() oRenderer:SetRagdollStrength("1") end), "even one written in digits")
			oCheck:Expect(Fails(function() oRenderer:SetRagdollStrength(1, 3) end), "as is a bone that is no name")
			oCheck:Expect(Fails(function() oRenderer:SetRagdollRootStrength("full") end), "and a root strength that is no number")

			-- A push on the chest
			oRenderer:AddRagdollImpulse("spine_02", Vector3.new(0, 0, -PUSH))
			t.nThrown, t.nGap = 0, 0
			nPhase, nWaited = 2, 0
		end
	elseif nPhase == 2 then
		local nGap, sJoint = WorstGap()
		if nGap > t.nGap then
			t.nGap, t.sGap = nGap, sJoint
		end
		if bFresh then
			t.nThrown = math.max(t.nThrown, Stray("spine_02"))
		end
		if nWaited >= 0.4 then
			Debug.Log(string.format("DrivenRagdoll: pushed, the chest %.1f degrees off", t.nThrown))
			oCheck:Expect(t.nThrown > THROWN, string.format("a push on the chest throws it off: %.1f degrees", t.nThrown))
			oCheck:Expect(t.nGap < HELD, string.format("while its bones are drawn joined: %.2f mm apart at worst (%s)", t.nGap * 1000, tostring(t.sGap)))
			nPhase, nWaited = 3, 0
		end
	elseif nPhase == 3 and nWaited >= 1.5 and bFresh then
		local nStray, sBone = WorstStray()
		oCheck:Expect(nStray < TRACK_ANGLE, string.format("and the motors bring it back: %.1f degrees off (%s)", nStray, tostring(sBone)))

		-- No strength: the upper body sags under its weight
		oCheck:Expect(oRenderer:SetRagdollStrength(0), "the strength is set")
		nPhase, nWaited = 4, 0
	elseif nPhase == 4 and nWaited >= 1.0 and bFresh then
		local nSag = Apart("head")
		Debug.Log(string.format("DrivenRagdoll: limp, the head %.0f mm away", nSag * 1000))
		oCheck:Expect(nSag > 0.15, string.format("limp, the body sags: the head %.0f mm away from the animation's", nSag * 1000))
		oCheck:Expect(Apart("pelvis") < TRACK_ROOT, "while the root stays held")
		oRenderer:SetRagdollStrength(1)
		nPhase, nWaited = 5, 0
	elseif nPhase == 5 and nWaited >= 1.5 and bFresh then
		local nStray, sBone = WorstStray()
		oCheck:Expect(nStray < TRACK_ANGLE, string.format("strong again, it follows again: %.1f degrees off (%s)", nStray, tostring(sBone)))

		-- The arms raised by the script: targets like the clips'
		t.bRaise = true
		nPhase, nWaited = 6, 0
	elseif nPhase == 6 and nWaited >= 1.0 and bFresh then
		local nLeft, nRight = WorstStray({ "upperarm.l", "lowerarm.l" }), WorstStray({ "upperarm.r", "lowerarm.r" })
		oCheck:Expect(nLeft < TRACK_ANGLE and nRight < TRACK_ANGLE, string.format("the arms follow the rotations a script sets: %.1f and %.1f degrees off", nLeft, nRight))

		-- The left arm alone let go
		oCheck:Expect(oRenderer:SetRagdollStrength(0, "upperarm.l"), "a bone's strength is set")
		nPhase, nWaited = 7, 0
	elseif nPhase == 7 and nWaited >= 1.0 and bFresh then
		local nLeft, nRight = WorstStray({ "upperarm.l", "lowerarm.l" }), WorstStray({ "upperarm.r", "lowerarm.r" })
		Debug.Log(string.format("DrivenRagdoll: left arm limp, %.1f degrees off, the right %.1f", nLeft, nRight))
		oCheck:Expect(nLeft > 3 * TRACK_ANGLE, string.format("the arm let go falls, below the bone too: %.1f degrees off", nLeft))
		oCheck:Expect(nRight < TRACK_ANGLE, string.format("the other arm stays up: %.1f degrees off", nRight))
		oCheck:Expect(Stray("spine_02") < TRACK_ANGLE, "and so does the chest above it")
		oRenderer:SetRagdollStrength(1, "upperarm.l")
		t.bRaise = false

		-- The root let go: the body falls
		oCheck:Expect(oRenderer:SetRagdollRootStrength(0), "the root strength is set")
		nPhase, nWaited = 8, 0
	elseif nPhase == 8 and nWaited >= 0.4 then
		local vOffset = oRenderer:GetRagdollRootOffset()
		Debug.Log(string.format("DrivenRagdoll: root let go, %.0f mm below", -vOffset.y * 1000))
		oCheck:Expect(vOffset.y < -0.4, string.format("with the root let go, the body falls: %.0f mm below", -vOffset.y * 1000))
		oRenderer:SetRagdollRootStrength(1)
		nPhase, nWaited = 9, 0
	elseif nPhase == 9 and nWaited >= 2.0 and bFresh then
		local nOffset = oRenderer:GetRagdollRootOffset():Length()
		oCheck:Expect(nOffset < TRACK_ROOT, string.format("held again, it is pulled back: %.1f mm off", nOffset * 1000))
		local nStray, sBone = WorstStray()
		oCheck:Expect(nStray < TRACK_ANGLE, string.format("and follows the walk: %.1f degrees off (%s)", nStray, tostring(sBone)))

		-- A two-bone IK on the right arm, its hand sent ahead of the shoulder
		t.oIK = t.oActor:AddTwoBoneIK()
		t.oIK:SetChain("RightHand", { tip = "hand.r", mid = "lowerarm.r", root = "upperarm.r" })
		local vShoulder = WorldBone(t.oActor, oRenderer, "upperarm.r")
		t.vGoal = vShoulder + Vector3.new(0, -0.15, 0.4)
		t.oIK:SetChainTargetPosition("RightHand", t.vGoal)
		nPhase, nWaited = 10, 0
	elseif nPhase == 10 and nWaited >= 0.5 then
		t.nMiss = Vector3.Distance(WorldBone(t.oActor, oRenderer, "hand.r"), t.vGoal)
		oCheck:Expect(t.nMiss < REACH, string.format("the IK applies on top of the physics: the hand %.2f mm off its target", t.nMiss * 1000))
		-- Towards the hand's target, for the shoulder not to be thrown out of the arm's reach
		oRenderer:AddRagdollImpulse("spine_02", Vector3.new(0, 0, PUSH))
		t.nWorstMiss, t.nThrown = 0, 0
		nPhase, nWaited = 11, 0
	elseif nPhase == 11 then
		t.nWorstMiss = math.max(t.nWorstMiss, Vector3.Distance(WorldBone(t.oActor, oRenderer, "hand.r"), t.vGoal))
		if bFresh then
			t.nThrown = math.max(t.nThrown, Stray("spine_02"))
		end
		if nWaited >= 0.5 then
			oCheck:Expect(t.nThrown > THROWN, string.format("a push throws the chest off: %.1f degrees", t.nThrown))
			oCheck:Expect(t.nWorstMiss < REACH, string.format("while the hand stays on its target: %.2f mm off at worst", t.nWorstMiss * 1000))
			t.oActor:RemoveTwoBoneIK()
			nPhase, nWaited = 12, 0
		end
	elseif nPhase == 12 and nWaited >= 0.3 then
		oRenderer:StopRagdoll()
		t.oLoose:StopRagdoll()
		oCheck:Expect(not oRenderer:IsRagdoll() and not oRenderer:IsRagdollDriven(), "once stopped, no ragdoll is left")
		oCheck:Equal(oRenderer:GetRagdollCenterOfMass(), nil, "nor its centre of mass")

		-- The walk has gone on at the twin's pace; both are set to its time, for their poses to be worked out on the same
		-- frames from there
		local nTime = t.oTwin:GetTime()
		oCheck:Expect(math.abs(oRenderer:GetTime() - nTime) < 1e-4, string.format("the walk has kept its time: %.4f s, the twin %.4f s", oRenderer:GetTime(), nTime))
		t.oTwin:SetTime(nTime)
		oRenderer:SetTime(nTime)
		nPhase, nWaited = 13, 0
	elseif nPhase == 13 and bFresh then
		local nStray, sBone = WorstStray()
		local nApart = Apart("head")
		oCheck:Expect(nStray < 1e-3 and nApart < 1e-4, string.format("and the skeleton is the animation's again: %.4f degrees, %.4f mm (%s)", nStray, nApart * 1000, tostring(sBone)))
		bDone = true
		oCheck:Finish()
	end
end

function DrivenRagdollCheck:OnUpdate(nDt)
	nFrame = nFrame + 1
	if bDone or nFrame < 3 then
		return
	end

	Step(nDt)
end

function DrivenRagdollCheck:OnLateUpdate()
	if t.bRaise then
		RaiseArms()
	end
end

return DrivenRagdollCheck
