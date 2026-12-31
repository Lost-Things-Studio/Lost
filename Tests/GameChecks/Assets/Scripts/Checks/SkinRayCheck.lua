-- Rays through the skin of a mannequin as it is drawn: they go in and out by turns, tell the bone that carries the skin, and
-- meet it at the same place of that bone wherever the pose, the actor or a ragdoll puts it. What they cost is measured
local Check = require("Scripts/Checks/Check")

local SkinRayCheck = {}
local oCheck = Check.New("SkinRay")
local nFrames = 0
local t = {}

local MODEL = ":Models/Mannequin.fbx"

-- How near what a ray meets is to where it met it before, in metres
local NEAR = 0.001

-- How far from a bone a ray starts, and how far it goes, in metres
local FROM = 1
local FAR = 2

-- The rays of the grid over the mannequin, across and up, how far apart, and how high it starts, in metres
local COLUMNS, ROWS = 21, 46
local STEP = 0.04
local LOW = 0.02

-- How many frames the mannequin falls for
local FALLS = 90

-- The middle of the head, from its bone, in metres: the neck moves no skin around it
local HEAD = Vector3.new(0, 0.12, 0.03)

-- The mannequin has sheets in its neck, which a ray goes in and not out of: how high they start, in metres
local NECK = 1.4

local NONE = Vector3.new(0, 0, 0)

local function Mannequin(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel(MODEL))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	oRenderer:Pause()
	return oRenderer
end

-- Where a bone stands in the world: its place, its turn, and how big its actor is
local function GetBone(oRenderer, sBone)
	local oTransform = oRenderer:GetOwner():GetTransform()
	local nIndex = oRenderer:GetBoneIndex(sBone)
	local qActor, nScale = oTransform:GetWorldRotation(), oTransform:GetWorldScale().x
	local vPlace = Quaternion.RotatePoint(oRenderer:GetBoneGlobalPosition(nIndex) * nScale, qActor)

	return oTransform:GetWorldPosition() + vPlace, (qActor * oRenderer:GetBoneGlobalRotation(nIndex)):Normalize(), nScale
end

-- Where a ray through the middle of the head meets it, along a way: all of it is told in the space of the head's bone
local function CastHead(oRenderer, vWay)
	local vBone, qBone, nScale = GetBone(oRenderer, "head")
	local vGoes = Quaternion.RotatePoint(vWay, qBone)
	local vFrom = vBone + Quaternion.RotatePoint(HEAD - vWay * FROM, qBone) * nScale
	local tFound = {}

	for _, tHit in ipairs(oRenderer:CastRay(vFrom, vGoes, FAR * nScale)) do
		table.insert(tFound,
		{
			vPoint = Quaternion.RotatePoint(tHit.Point - vBone, qBone:Inverse()) / nScale,
			vNormal = Quaternion.RotatePoint(tHit.Normal, qBone:Inverse()),
			sBone = oRenderer:GetBoneName(tHit.Bone),
			bEntering = tHit.Entering
		})
	end

	return tFound
end

-- How far a ray from ahead goes until the face, beside its middle, in metres
local function CastFace(oRenderer)
	return oRenderer:CastRay(Vector3.new(0.05, 1.6, FROM), Vector3.new(0, 0, -1), FAR)[1].Distance
end

local function ExpectSame(tFound, sWhat)
	if not oCheck:Equal(#tFound, #t.tHead, sWhat .. ": how many times the head is met") then
		return
	end

	for nIndex, tHead in ipairs(t.tHead) do
		oCheck:Near(Vector3.Distance(tFound[nIndex].vPoint, tHead.vPoint), 0, sWhat .. ": how far from the same place of the head", NEAR)
		oCheck:Near(Vector3.Distance(tFound[nIndex].vNormal, tHead.vNormal), 0, sWhat .. ": and its normal", 0.01)
		oCheck:Equal(tFound[nIndex].bEntering, tHead.bEntering, sWhat .. ": and whether the ray goes in")
		oCheck:Equal(tFound[nIndex].sBone, "head", sWhat .. ": and the bone that carries it")
	end
end

-- Goes over the whole mannequin from ahead: whatever goes in comes out, and each bone is met near where it is
local function CastGrid(oRenderer)
	local vMiddle = oRenderer:GetOwner():GetTransform():GetWorldPosition()
	local tBones, nMet, nAway = {}, 0, 0
	local nStart = Time.GetPreciseTime()

	for nColumn = 1, COLUMNS do
		for nRow = 1, ROWS do
			local vFrom = vMiddle + Vector3.new((nColumn - (COLUMNS + 1) / 2) * STEP, LOW + (nRow - 1) * STEP, FROM)
			local nInside, nLast = 0, 0

			for _, tHit in ipairs(oRenderer:CastRay(vFrom, Vector3.new(0, 0, -1), FAR)) do
				nInside = nInside + (tHit.Entering and 1 or -1)
				nMet = nMet + 1
				tBones[oRenderer:GetBoneName(tHit.Bone)] = true
				nAway = nAway + ((tHit.Distance < nLast or (tHit.Normal.z > 0) ~= tHit.Entering
					or Vector3.Distance(tHit.Point, vFrom - Vector3.new(0, 0, tHit.Distance)) > NEAR) and 1 or 0)
				nLast = tHit.Distance
			end

			nAway = nAway + (nInside ~= 0 and vFrom.y < NECK and 1 or 0)
		end
	end

	Debug.Log(string.format("SkinRay: %d rays met the skin %d times, %.3f ms for each", COLUMNS * ROWS, nMet,
		(Time.GetPreciseTime() - nStart) * 1000 / (COLUMNS * ROWS)))
	oCheck:Expect(nMet > 200, "the rays meet the mannequin: " .. nMet)
	oCheck:Equal(nAway, 0, "how many are out of order, on the wrong side, off the ray, or go in without coming out")

	for _, sBone in ipairs({ "head", "pelvis", "thigh.l", "calf.r", "foot.l", "upperarm.r" }) do
		oCheck:Expect(tBones[sBone], "a ray meets " .. sBone)
	end
end

-- What the first ray after a pose costs
local function MeasureFirst(oRenderer)
	local nHead = oRenderer:GetBoneIndex("head")
	local qHead = oRenderer:GetBoneLocalRotation(nHead)
	local nTook, nTimes = 0, 50

	for _ = 1, nTimes do
		oRenderer:SetBoneLocalRotation(nHead, qHead)
		oRenderer:GetBoneGlobalPosition(nHead)
		local nStart = Time.GetPreciseTime()
		oRenderer:CastRay(Vector3.new(0, 1.6, FROM), Vector3.new(0, 0, -1), FAR)
		nTook = nTook + Time.GetPreciseTime() - nStart
	end

	Debug.Log(string.format("SkinRay: %.3f ms for the first after a pose", nTook * 1000 / nTimes))
end

function SkinRayCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.2, 4))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()
	t.oStands, t.oFalls = Mannequin("Stands", NONE), Mannequin("Falls", Vector3.new(3, 0, 0))
end

local function Begin()
	local oRenderer = t.oStands
	local oTransform = oRenderer:GetOwner():GetTransform()
	t.vWay = Vector3.new(1, 0.2, 0.3):Normalize()
	t.tHead = CastHead(oRenderer, t.vWay)

	oCheck:Expect(#t.tHead >= 2, "a ray through the head goes in and out: " .. #t.tHead)
	CastGrid(oRenderer)
	MeasureFirst(oRenderer)

	-- The way of a ray is of any length, and it goes no further than it is told
	local tHits = oRenderer:CastRay(Vector3.new(0, 1.6, FROM), Vector3.new(0, 0, -7), FAR)
	oCheck:Expect(#tHits > 0, "a ray of any length meets the head")
	oCheck:Equal(#oRenderer:CastRay(Vector3.new(0, 1.6, FROM), Vector3.new(0, 0, -1), tHits[1].Distance - NEAR), 0, "what one too short meets")
	oCheck:Equal(#oRenderer:CastRay(Vector3.new(0, 1.6, FROM), NONE, FAR), 0, "what one without a way meets")
	oCheck:Equal(#oRenderer:CastRay(Vector3.new(0, 1.6, FROM), Vector3.new(0, 0, 1), FAR), 0, "what one that goes away meets")

	-- The head turns, then its body moves, turns and grows: the same place of it is met
	local nHead = oRenderer:GetBoneIndex("head")
	local nBefore = CastFace(oRenderer)
	oRenderer:SetBoneLocalRotation(nHead, oRenderer:GetBoneLocalRotation(nHead) * Quaternion.new(Vector3.new(20, 35, 10)))
	-- Nothing has asked where a bone is since the head turned: the ray has the skin follow by itself
	local nAfter = CastFace(oRenderer)
	oRenderer:GetBoneGlobalPosition(nHead)
	oCheck:Expect(math.abs(nAfter - nBefore) > NEAR, "a ray just after the head turned meets it elsewhere")
	oCheck:Near(nAfter, CastFace(oRenderer), "and where it is met once its bones are read", NEAR)
	ExpectSame(CastHead(oRenderer, t.vWay), "a head that turned")
	oTransform:SetLocalPosition(Vector3.new(-2, 0.5, 1))
	oTransform:SetLocalRotation(Quaternion.new(Vector3.new(0, 70, 25)))
	ExpectSame(CastHead(oRenderer, t.vWay), "a body that moved")
	oTransform:SetLocalScale(Vector3.new(1.5, 1.5, 1.5))
	ExpectSame(CastHead(oRenderer, t.vWay), "one that grew")

	oCheck:Expect(t.oFalls:StartRagdoll({
		{ Bone = "pelvis", To = "spine_01", Radius = 0.12, Mass = 12 },
		{ Bone = "spine_01", To = "neck_01", Radius = 0.12, Mass = 20 },
		{ Bone = "head", Length = 0.18, Radius = 0.09, Mass = 5 }
	}), "a ragdoll starts")
	t.vStood = GetBone(t.oFalls, "head")
end

function SkinRayCheck:OnUpdate()
	if t.oStands:GetPoseEvaluationCount() == 0 or t.oFalls:GetPoseEvaluationCount() == 0 then
		return
	end

	nFrames = nFrames + 1

	if nFrames == 1 then
		Begin()
	elseif nFrames == FALLS then
		oCheck:Expect(Vector3.Distance(GetBone(t.oFalls, "head"), t.vStood) > 0.5, "the ragdoll fell")
		ExpectSame(CastHead(t.oFalls, t.vWay), "the head of a ragdoll that fell")
		oCheck:Finish()
	end
end

return SkinRayCheck
