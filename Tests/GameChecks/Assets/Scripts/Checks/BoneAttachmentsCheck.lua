-- Bone attachments read during the frame, and rigid parts under a moving node that is not a bone:
-- - Chain plays Bend and walks along X, moved in OnUpdate. An actor riding its bone `tip`, a child above that actor, and
--   a prop riding `mid` from outside the rig (its target set) are read in OnUpdate, just after the move, and in
--   OnLateUpdate, once the clip has moved on: each time they stand on their bones as the bones stand then, not where
--   the last frame left them;
-- - Pivot's node `pivot`, which its clip turns, is a bone, so the blade under it turns with it; `holder`, whose track
--   only holds its rest, is none. Stick, Pivot without `pivot`, still lends Pivot its clip.
local Check = require("Scripts/Checks/Check")

local BoneAttachmentsCheck = {}
local oCheck = Check.New("BoneAttachments")
local nFrame = 0
local LAST_FRAME = 40
local STEP = 0.05
local TOLERANCE = 1e-4
local t = { nUpdateMisses = 0, nLateMisses = 0, nReads = 0, nTipTravel = 0, sMiss = nil }

local function Rig(sName, vPosition, sClip)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	oActor:AddModelRenderer():SetModel(Resources.GetModel("Models/Rigs/" .. sName .. ".gltf"))
	oActor:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))

	local oRenderer = oActor:AddSkinnedMeshRenderer()
	oRenderer:SetAnimation(sClip)
	oRenderer:SetLooping(true)

	return oActor, oRenderer
end

-- Where a bone of the chain stands in the world: the rig is neither turned nor scaled
local function BoneInWorld(nBone)
	return t.oChain:GetTransform():GetWorldPosition() + t.oRenderer:GetBoneGlobalPosition(nBone)
end

-- Every reader on its bone, as the bones stand now; the first miss is kept for the log
local function Read(sWhen)
	t.nReads = t.nReads + 1

	local vTip = t.oTip:GetTransform():GetWorldPosition()
	local vAbove = t.oAbove:GetTransform():GetWorldPosition()
	local vProp = t.oProp:GetTransform():GetWorldPosition()
	local vTipBone, vMidBone = BoneInWorld(t.nTip), BoneInWorld(t.nMid)
	local vAboveExpected = vTip + t.oTip:GetTransform():GetWorldUp() * 0.5

	local nMiss = math.max(Vector3.Distance(vTip, vTipBone), Vector3.Distance(vAbove, vAboveExpected), Vector3.Distance(vProp, vMidBone))
	if nMiss > TOLERANCE then
		t.sMiss = t.sMiss or string.format("%s, frame %d: %.4f m off its bone", sWhen, nFrame, nMiss)
		return false
	end

	return true
end

function BoneAttachmentsCheck:OnStart()
	local oScene = Scenes.GetCurrentScene()

	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(1, 1.5, -6))
	oCamera:AddCamera()
	oScene:CreateActor("Sun", ""):AddDirectionalLight()
	oScene:CreateActor("Ambient", ""):AddAmbientSphereLight():SetRadius(100)

	t.oChain, t.oRenderer = Rig("Chain", Vector3.new(0, 0, 0), "Bend")
	t.nTip = t.oRenderer:GetBoneIndex("tip")
	t.nMid = t.oRenderer:GetBoneIndex("mid")

	-- Under the rig: riding `tip`, with a child half a metre above it
	t.oTip = oScene:CreateActor("Tip", "")
	t.oTip:SetParent(t.oChain)
	t.oTip:AddBoneAttachment():SetBone("tip")
	t.oAbove = oScene:CreateActor("Above", "")
	t.oAbove:SetParent(t.oTip)
	t.oAbove:GetTransform():SetLocalPosition(Vector3.new(0, 0.5, 0))

	-- Outside the rig, riding `mid` through its target
	t.oProp = oScene:CreateActor("Prop", "")
	local oAttachment = t.oProp:AddBoneAttachment()
	oAttachment:SetTarget(t.oChain)
	oAttachment:SetBone("mid")

	t.oPivot, t.oPivotRenderer = Rig("Pivot", Vector3.new(2.5, 0, 0), "Swing")
end

function BoneAttachmentsCheck:OnUpdate()
	nFrame = nFrame + 1

	if nFrame == 2 then
		oCheck:Expect(t.nTip ~= nil and t.nMid ~= nil, "Chain's bones are found")

		-- The pivot is a bone, the holder is none
		t.nPivot = t.oPivotRenderer:GetBoneIndex("pivot")
		oCheck:Expect(t.nPivot ~= nil, "the moving node over a rigid part is a bone")
		oCheck:Expect(t.oPivotRenderer:GetBoneIndex("holder") == nil, "a node whose track only holds its rest is no bone")
		oCheck:Equal(t.oPivotRenderer:GetBoneCount(), 2, "Pivot's bones: root and pivot")
		t.qPivotRest = t.nPivot and t.oPivotRenderer:GetBoneGlobalRotation(t.nPivot)

		-- A rig without the pivot lends its clip all the same
		t.oStick, t.oStickRenderer = Rig("Pivot", Vector3.new(4, 0, 0), "Swing")
		t.oStickRenderer:SetAnimationSourceModel(Resources.GetModel("Models/Rigs/Stick.gltf"))
		oCheck:Expect(t.oStickRenderer:IsAnimationSourceCompatible(), "Stick's clip plays on Pivot: " .. tostring(t.oStickRenderer:GetAnimationSourceError()))
		oCheck:Expect(t.oStickRenderer:SetAnimation("Sway"), "Pivot plays Stick's Sway")
	elseif nFrame > 2 and nFrame <= LAST_FRAME then
		-- The rig walks on, then its riders are read at once
		t.oChain:GetTransform():SetWorldPosition(Vector3.new((nFrame - 2) * STEP, 0, 0))

		if not Read("in OnUpdate") then
			t.nUpdateMisses = t.nUpdateMisses + 1
		end
	elseif nFrame == LAST_FRAME + 1 then
		oCheck:Equal(t.nUpdateMisses, 0, "riders read in OnUpdate, just after the rig moved, missing their bones")
		oCheck:Equal(t.nLateMisses, 0, "riders read in OnLateUpdate, after the clip moved on, missing their bones")
		oCheck:Expect(t.sMiss == nil, "the first miss: " .. tostring(t.sMiss))
		oCheck:Expect(t.nReads >= 2 * (LAST_FRAME - 2), "every frame was read twice")
		oCheck:Expect(t.nTipTravel > 1e-3, "the clip moved the tip between frames")

		-- The clip turned the pivot: its bone is no longer at rest
		local qPivot = t.nPivot and t.oPivotRenderer:GetBoneGlobalRotation(t.nPivot)
		oCheck:Expect(qPivot ~= nil and t.qPivotRest ~= nil and math.abs(Quaternion.Dot(qPivot, t.qPivotRest)) < 0.9999, "the pivot's bone turns with the clip")

		oCheck:Finish()
	end
end

function BoneAttachmentsCheck:OnLateUpdate()
	if nFrame > 2 and nFrame <= LAST_FRAME then
		-- The tip's bone in the model, as the clip has just left it, against the frame before
		local vBone = t.oRenderer:GetBoneGlobalPosition(t.nTip)
		if t.vLastBone ~= nil then
			t.nTipTravel = math.max(t.nTipTravel, Vector3.Distance(vBone, t.vLastBone))
		end
		t.vLastBone = vBone

		if not Read("in OnLateUpdate") then
			t.nLateMisses = t.nLateMisses + 1
		end
	end
end

return BoneAttachmentsCheck
