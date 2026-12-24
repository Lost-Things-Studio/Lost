-- Masses fixed to the parts of a running ragdoll. Two driven mannequins walk side by side, one of them with a heavy chest:
-- where its centre of mass goes, what is left of a shove, and that it keeps to its animation as the other does
local Check = require("Scripts/Checks/Check")

local RagdollLoadsCheck = {}
local oCheck = Check.New("RagdollLoads")
local nWaited = 0
local bStarted = false
local bDone = false

local t = {}

local CHEST = 14
local PARTS = {
	{ Bone = "pelvis", To = "spine_02", Radius = 0.12, Mass = 12, Swing = 60, Twist = 45 },
	{ Bone = "spine_02", To = "neck_01", Radius = 0.13, Mass = CHEST, Swing = 60, Twist = 45 },
	{ Bone = "upperarm.l", To = "lowerarm.l", Radius = 0.05, Mass = 2.5, Swing = 120, Twist = 60 }
}
local BODY = 28.5

-- A vest: a plate on the chest, the other on the back, and a radio on the side
local VEST = {
	{ Mass = 12, Position = Vector3.new(0, 0.1, 0.15) },
	{ Mass = 12, Position = Vector3.new(0, 0.1, -0.2) },
	{ Mass = 6, Position = Vector3.new(0.2, 0, 0) }
}
local WORN = 30
local SHOVE = 56

local function Mannequin(sName, nAside)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(Vector3.new(nAside, 0, 0))
	oActor:AddModelRenderer():SetModel(Resources.GetModel(":Models/Mannequin.fbx"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation("root|walk")
	return oRenderer
end

local function Fails(...)
	local tArguments = table.pack(...)
	return not pcall(function() t.oLoaded:SetRagdollLoads(table.unpack(tArguments, 1, tArguments.n)) end)
end

local function IsAt(vPlace, vExpected, sWhat)
	oCheck:Near(Vector3.Distance(vPlace, vExpected), 0, sWhat .. ", metres away", 0.001)
end

function RagdollLoadsCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.2, 4))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()
	t.oLoaded, t.oBare = Mannequin("Loaded", -0.7), Mannequin("Bare", 0.7)
end

local function Refuse()
	oCheck:Expect(Fails(2, VEST), "a bone that is no name is refused")
	oCheck:Expect(Fails("spine_02"), "as are no loads at all")
	oCheck:Expect(Fails("spine_02", { 12 }), "a load that is no table")
	oCheck:Expect(Fails("spine_02", { { Mass = "12", Position = Vector3.new(0, 0, 0) } }), "a mass that is no number, even written in digits")
	oCheck:Expect(Fails("spine_02", { { Mass = 0, Position = Vector3.new(0, 0, 0) } }), "a mass of nothing")
	oCheck:Expect(Fails("spine_02", { { Mass = 0 / 0, Position = Vector3.new(0, 0, 0) } }), "one that is not a number")
	oCheck:Expect(Fails("spine_02", { { Mass = 12 } }), "a load that is nowhere")
	oCheck:Expect(Fails("spine_02", { { Mass = 12, Position = Vector3.new(math.huge, 0, 0) } }), "and one that is nowhere near")
	oCheck:Expect(not t.oLoaded:SetRagdollLoads("tail", VEST), "an unknown bone carries nothing")
	oCheck:Expect(not t.oLoaded:SetRagdollLoads("head", VEST), "nor does one that has no part of its own")
end

-- Where the vest takes the centre of mass, and that it comes back without it
local function Weigh()
	local nBone = t.oLoaded:GetBoneIndex("spine_02")
	-- The bone is given in the space of the model, which stands at its place without a turn
	local vChest = t.oLoaded:GetOwner():GetTransform():GetWorldPosition() + t.oLoaded:GetBoneGlobalPosition(nBone)
	local qChest = t.oLoaded:GetBoneGlobalRotation(nBone)
	local vBare = t.oLoaded:GetRagdollCenterOfMass()
	local vMoment = vBare * BODY

	for _, tLoad in ipairs(VEST) do
		vMoment = vMoment + (vChest + Quaternion.RotatePoint(tLoad.Position, qChest)) * tLoad.Mass
	end

	oCheck:Expect(t.oLoaded:SetRagdollLoads("spine_02", VEST), "the chest takes the vest")
	IsAt(t.oLoaded:GetRagdollCenterOfMass(), vMoment / (BODY + WORN), "the centre of mass with the vest on")
	oCheck:Expect(t.oLoaded:SetRagdollLoads("spine_02", {}), "the chest is rid of it")
	IsAt(t.oLoaded:GetRagdollCenterOfMass(), vBare, "the centre of mass without it")
	t.oLoaded:SetRagdollLoads("spine_02", VEST)
end

local function Begin()
	oCheck:Expect(not t.oLoaded:SetRagdollLoads("spine_02", VEST), "without a ragdoll, nothing carries it")

	for _, oRenderer in ipairs({ t.oLoaded, t.oBare }) do
		oCheck:Expect(oRenderer:StartRagdoll(PARTS, nil, { Driven = true, KeepMasses = true }), "a ragdoll starts")
	end

	Refuse()
	Weigh()
	bStarted = true
end

-- The same shove on both: the one with the vest goes as much slower as its chest is heavier
local function Shove()
	local tGiven = {}

	for nIndex, oRenderer in ipairs({ t.oLoaded, t.oBare }) do
		local vBefore = oRenderer:GetRagdollPartVelocity("spine_02")
		oRenderer:AddRagdollImpulse("spine_02", Vector3.new(0, 0, SHOVE))
		tGiven[nIndex] = (oRenderer:GetRagdollPartVelocity("spine_02") - vBefore).z
	end

	Debug.Log(string.format("RagdollLoads: a shove gives the chest %.2f m/s with the vest, %.2f without", tGiven[1], tGiven[2]))
	oCheck:Near(tGiven[2], SHOVE / CHEST, "what the shove gives a bare chest", 0.02)
	oCheck:Near(tGiven[1], SHOVE / (CHEST + WORN), "and one with the vest", 0.02)
end

function RagdollLoadsCheck:OnUpdate(nDt)
	if bDone then
		return
	elseif not bStarted then
		if t.oBare:GetPoseEvaluationCount() > 0 and t.oLoaded:GetPoseEvaluationCount() > 0 then
			Begin()
		end
		return
	end

	nWaited = nWaited + nDt

	if nWaited < 1 then
		return
	elseif nWaited < 3 then
		t.nOff = math.max(t.nOff or 0, t.oLoaded:GetRagdollRootOffset():Length())
		return
	end

	Debug.Log(string.format("RagdollLoads: with the vest on, the pelvis at most %.1f cm from the animation", t.nOff * 100))
	oCheck:Expect(t.nOff < 0.03, string.format("with the vest on, the body keeps to its animation: %.1f cm off", t.nOff * 100))
	Shove()
	bDone = true
	oCheck:Finish()
end

return RagdollLoadsCheck
