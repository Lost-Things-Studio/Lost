-- A ragdoll's part wider than its capsule. Limp mannequins of one part, a bar across the hips, are laid across a slope:
-- the bar of the first is a capsule and rolls down it, and that of the second a slab, which stays where it is laid. A width
-- without an axis across the capsule makes no ragdoll
local Check = require("Scripts/Checks/Check")

local RagdollWidthCheck = {}
local oCheck = Check.New("RagdollWidth")
local nWaited = 0
local bStarted = false
local bDone = false

local t = {}

-- The bar's length, how thick it is over two and how wide its slab, in metres
local LENGTH = 0.4
local RADIUS = 0.06
local WIDTH = 0.3

-- The floor's slope, in degrees, half its thickness, and how far over it the bars start
local SLOPE = 15
local HALF = 0.5
local GAP = 0.02

local ACROSS = Vector3.new(1, 0, 0)
local AHEAD = Vector3.new(0, 0, 1)

local function Mannequin(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	return oRenderer
end

local function GetHips(oRenderer)
	return oRenderer:GetBoneGlobalPosition(oRenderer:GetBoneIndex("pelvis"))
end

-- Starts a ragdoll of the hips alone, its bar across them. A way of the world is told in the bone's space
local function Start(oRenderer, vWidthAxis, nWidth)
	local qHips = oRenderer:GetBoneGlobalRotation(oRenderer:GetBoneIndex("pelvis")):Normalize():Inverse()

	return oRenderer:StartRagdoll({
		{
			Bone = "pelvis",
			Length = LENGTH,
			Direction = Quaternion.RotatePoint(ACROSS, qHips),
			Radius = RADIUS,
			Width = nWidth,
			WidthAxis = vWidthAxis and Quaternion.RotatePoint(vWidthAxis, qHips),
			Mass = 12
		}
	})
end

local function Refuses(sField, vValue)
	local bOk, sError = pcall(function() t.oSlab:StartRagdoll({ { Bone = "pelvis", Length = LENGTH, [sField] = vValue } }) end)
	return not bOk and tostring(sError):find("'" .. sField .. "'", 1, true) ~= nil
end

function RagdollWidthCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.6, 5))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	t.oCapsule, t.oSlab = Mannequin("Capsule", Vector3.new(-1, 0, 0)), Mannequin("Slab", Vector3.new(1, 0, 0))
end

-- The floor comes under the hips where the animation has them
local function LayFloor()
	local nThick = (HALF + RADIUS) / math.cos(math.rad(SLOPE))
	local vHips = GetHips(t.oSlab)
	local oFloor = Scenes.GetCurrentScene():CreateActor("Floor", "")
	oFloor:GetTransform():SetLocalPosition(Vector3.new(0, vHips.y - nThick - GAP, vHips.z))
	oFloor:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(SLOPE, 0, 0)))
	local oBox = oFloor:AddPhysicalBox()
	oBox:SetSize(Vector3.new(10, HALF, 10))
	oBox:SetKinematic(true)
end

local function Begin()
	oCheck:Expect(Refuses("Width", "0.3"), "a Width that is no number is refused by its name, even written in digits")
	oCheck:Expect(Refuses("WidthAxis", { 0, 0, 1 }), "as is a WidthAxis that is no vector")
	oCheck:Expect(not Start(t.oSlab, nil, WIDTH), "a width without an axis makes no ragdoll")
	oCheck:Expect(not Start(t.oSlab, ACROSS, WIDTH), "nor does one along the capsule")
	oCheck:Expect(not Start(t.oSlab, AHEAD, math.huge), "nor one without an end")
	oCheck:Expect(not Start(t.oSlab, AHEAD, -WIDTH), "nor one below nothing")
	oCheck:Expect(not t.oSlab:IsRagdoll(), "none of them does")

	LayFloor()
	oCheck:Expect(Start(t.oCapsule), "a ragdoll of a capsule starts")
	oCheck:Expect(Start(t.oSlab, AHEAD, WIDTH), "and one of a slab")
	t.vCapsule, t.vSlab = GetHips(t.oCapsule), GetHips(t.oSlab)
	bStarted = true
end

function RagdollWidthCheck:OnUpdate(nDt)
	if bDone then
		return
	elseif not bStarted then
		if t.oSlab:GetPoseEvaluationCount() > 0 then
			Begin()
		end
		return
	end

	nWaited = nWaited + nDt

	if nWaited > 1.5 then
		local nCapsule, nSlab = Vector3.Distance(GetHips(t.oCapsule), t.vCapsule), Vector3.Distance(GetHips(t.oSlab), t.vSlab)
		Debug.Log(string.format("RagdollWidth: the capsule went %.2f m, the slab %.3f m", nCapsule, nSlab))
		oCheck:Expect(nCapsule > 1, string.format("the capsule rolls down the slope: %.2f m", nCapsule))
		oCheck:Expect(nSlab < 0.1, string.format("the slab stays where it is laid: %.3f m", nSlab))
		bDone = true
		oCheck:Finish()
	end
end

return RagdollWidthCheck
