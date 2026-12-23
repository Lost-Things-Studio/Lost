-- A running ragdoll put on another collision layer. Three limp mannequins fall on a floor: one on a layer that goes
-- through it, one left on its own layer, and one with its left arm alone on the layer that goes through
local Check = require("Scripts/Checks/Check")

local RagdollLayerCheck = {}
local oCheck = Check.New("RagdollLayer")
local nWaited = 0
local bStarted = false
local bDone = false

local t = {}

-- A layer the project does not name, which the check has go through the floor's
local THROUGH = 9
local FLOOR = 0

local PARTS = {
	{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 40, Twist = 30 },
	{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = 14, Swing = 40, Twist = 30 },
	{ Bone = "upperarm.l", To = "lowerarm.l", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 },
	{ Bone = "lowerarm.l", To = "hand.l", Radius = 0.04, Mass = 1.5, Swing = 120, Twist = 60 }
}

local function Mannequin(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	return oRenderer
end

local function GetHeight(oRenderer, sBone)
	return oRenderer:GetBoneGlobalPosition(oRenderer:GetBoneIndex(sBone)).y
end

local function Fails(...)
	local tArguments = table.pack(...)
	return not pcall(function() t.oThrough:SetRagdollCollisionLayer(table.unpack(tArguments, 1, tArguments.n)) end)
end

function RagdollLayerCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()
	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.2, 6))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	local oFloor = oScene:CreateActor("Floor", "")
	oFloor:GetTransform():SetLocalPosition(Vector3.new(0, -0.5, 0))
	local oBox = oFloor:AddPhysicalBox()
	oBox:SetSize(Vector3.new(10, 0.5, 10))
	oBox:SetKinematic(true)

	Physics.SetLayersCollide(FLOOR, THROUGH, false)
	t.oThrough, t.oKept, t.oArm = Mannequin("Through", Vector3.new(-3, 0, 0)), Mannequin("Kept", Vector3.new(0, 0, 0)), Mannequin("Arm", Vector3.new(3, 0, 0))
end

local function Begin()
	oCheck:Expect(not t.oThrough:SetRagdollCollisionLayer(THROUGH), "without a ragdoll, there is no layer to set")

	for _, oRenderer in ipairs({ t.oThrough, t.oKept, t.oArm }) do
		oCheck:Expect(oRenderer:StartRagdoll(PARTS), "a ragdoll starts")
	end

	oCheck:Expect(t.oThrough:SetRagdollCollisionLayer(THROUGH), "its layer is set")
	oCheck:Expect(t.oArm:SetRagdollCollisionLayer(THROUGH, "upperarm.l"), "and a bone's")
	oCheck:Expect(not t.oArm:SetRagdollCollisionLayer(THROUGH, "tail"), "but not an unknown bone's")
	oCheck:Expect(Fails("9"), "a layer that is no number is refused, even written in digits")
	oCheck:Expect(Fails(1.5), "as is one that is no integer")
	oCheck:Expect(Fails(THROUGH, 3), "and a bone that is no name")
	bStarted = true
end

function RagdollLayerCheck:OnUpdate(nDt)
	if bDone then
		return
	elseif not bStarted then
		if t.oArm:GetPoseEvaluationCount() > 0 then
			Begin()
		end
		return
	end

	nWaited = nWaited + nDt

	if nWaited > 3 then
		local nThrough, nKept, nArm = GetHeight(t.oThrough, "pelvis"), GetHeight(t.oKept, "pelvis"), GetHeight(t.oArm, "pelvis")
		local nHand, nKeptHand = GetHeight(t.oArm, "hand.l"), GetHeight(t.oKept, "hand.l")
		Debug.Log(string.format("RagdollLayer: pelvises at %.2f, %.2f and %.2f m, hands at %.2f and %.2f m", nThrough, nKept, nArm, nKeptHand, nHand))
		oCheck:Expect(nThrough < -5, string.format("on a layer that goes through the floor, the body falls past it: %.2f m", nThrough))
		oCheck:Expect(nKept > 0, string.format("on its own layer, it lies on it: %.2f m", nKept))
		oCheck:Expect(nArm > 0, string.format("as does the one whose arm alone goes through: %.2f m", nArm))
		oCheck:Expect(nKeptHand > 0, string.format("the hand of the first on the floor: %.2f m", nKeptHand))
		oCheck:Expect(nHand < 0, string.format("the other's under it: %.2f m", nHand))
		Physics.SetLayersCollide(FLOOR, THROUGH, true)
		bDone = true
		oCheck:Finish()
	end
end

return RagdollLayerCheck
