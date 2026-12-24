-- Boxes in the air pushed from Lua: at a corner, by a torque, and held to a place by a force and a torque that a script
-- works out at each fixed update. A twin that only falls tells what the pushes did
local Check = require("Scripts/Checks/Check")

local PhysicalPushesCheck = {}
local oCheck = Check.New("PhysicalPushes")
local STEP = 1 / 60
local UP = Vector3.new(0, 1, 0)
local GRAVITY = -9.81

-- A box, by its half extents and its mass
local HALF = Vector3.new(0.4, 0.1, 0.05)
local MASS = 4
local CORNER = Vector3.new(0.4, 0, 0)

-- The held box: how fast it goes to its place, in radians a second, and the most it is pushed and turned with
local PULL = 14
local MOST_FORCE = 160
local MOST_TORQUE = 12
local PLACE = Vector3.new(0, 1.5, 0)
local TURN = Quaternion.new(Vector3.new(20, 120, -35))
local THROWN_STEP = 40
local LAST_STEP = 110

local t = {}
local nStep = 0

local function NewBox(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)

	local oBox = oActor:AddPhysicalBox()
	oBox:SetSize(HALF)
	oBox:SetMass(MASS)

	-- What is drawn is the size of what collides, on an actor of its own for the scale not to count twice
	local oDrawn = Scenes.GetCurrentScene():CreateActor(sName .. " drawn", "")
	oDrawn:SetParent(oActor)
	oDrawn:GetTransform():SetLocalPosition(Vector3.new(0, 0, 0))
	oDrawn:GetTransform():SetLocalScale(HALF * 2)
	oDrawn:AddModelRenderer():SetModel(Resources.GetModel(":Models/Cube.fbx"))
	oDrawn:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	return oBox
end

local function GetPlace(oBox)
	return oBox:GetOwner():GetTransform():GetWorldPosition()
end

-- A vector no longer than a length
local function Bound(vVector, nMost)
	return vVector:Length() > nMost and vVector:Normalize() * nMost or vVector
end

-- The turn that is left to a rotation, as an axis times an angle in radians
local function GetTurnLeft(oBox)
	local qLeft = TURN * Quaternion.Inverse(oBox:GetOwner():GetTransform():GetWorldRotation())
	local nSide = qLeft.w < 0 and -1 or 1
	local vAxis = Vector3.new(qLeft.x, qLeft.y, qLeft.z) * nSide
	local nSine = vAxis:Length()
	return nSine > 1e-6 and vAxis * (2 * math.atan(nSine, qLeft.w * nSide) / nSine) or Vector3.new(0, 0, 0)
end

local function Hold(oBox)
	local vPush = (PLACE - GetPlace(oBox)) * PULL ^ 2 - oBox:GetLinearVelocity() * (2 * PULL) - UP * GRAVITY
	local vTurn = GetTurnLeft(oBox) * PULL ^ 2 - oBox:GetAngularVelocity() * (2 * PULL)
	oBox:AddForce(Bound(vPush * oBox:GetMass(), MOST_FORCE))
	oBox:AddTorque(Bound(oBox:GetTorqueFor(vTurn), MOST_TORQUE))
end

local function IsHeld(sWhen)
	oCheck:Near((GetPlace(t.oHeld) - PLACE):Length(), 0, "how far the held box is from its place " .. sWhen, 0.01)
	oCheck:Near(math.deg(GetTurnLeft(t.oHeld):Length()), 0, "how far it is from its turn " .. sWhen, 1)
end

-- What a push leaves of a box's velocities, the fall taken out, and nothing on the twin
local function Expect(oBox, sName, vVelocity, vSpin)
	oCheck:Near((oBox:GetLinearVelocity() - t.oFalling:GetLinearVelocity() - vVelocity):Length(), 0, sName .. ": its velocity", 0.005)
	oCheck:Near((oBox:GetAngularVelocity() - vSpin):Length(), 0, sName .. ": its spin", 0.05)
end

function PhysicalPushesCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.8, 6))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	t.oFalling	= NewBox("Falling", Vector3.new(-2, 3, 0))
	t.oStruck	= NewBox("Struck", Vector3.new(-1, 3, 0))
	t.oPushed	= NewBox("Pushed", Vector3.new(1, 3, 0))
	t.oTurned	= NewBox("Turned", Vector3.new(2, 3, 0))
	t.oHeld		= NewBox("Held", Vector3.new(0.5, 1, 0.3))
end

function PhysicalPushesCheck:OnFixedUpdate()
	nStep = nStep + 1

	-- The same push up at a corner, at once and over a step: the lever is along X, so that it turns the box about Z
	local vPush = UP * 2
	local nInertia = MASS * (HALF.x ^ 2 + HALF.y ^ 2) / 3
	local vSpin = Vector3.new(0, 0, CORNER.x * vPush.y / nInertia)

	if nStep == 1 then
		t.oStruck:AddImpulseAtPoint(vPush, GetPlace(t.oStruck) + CORNER)
		t.oPushed:AddForceAtPoint(vPush / STEP, GetPlace(t.oPushed) + CORNER)
		t.oTurned:AddTorque(t.oTurned:GetTorqueFor(UP * 3) / STEP)
		t.oTurned:AddAngularImpulse(t.oTurned:GetTorqueFor(UP * -1))
		oCheck:Expect(not pcall(function() t.oFalling:AddTorque(3) end), "a torque that is not a vector is refused")
	elseif nStep == 2 then
		Expect(t.oStruck, "struck at a corner", vPush / MASS, vSpin)
		Expect(t.oPushed, "pushed at a corner", vPush / MASS, vSpin)
		Expect(t.oTurned, "turned", Vector3.new(0, 0, 0), UP * 2)
		Expect(t.oFalling, "left alone", Vector3.new(0, 0, 0), Vector3.new(0, 0, 0))
	elseif nStep == THROWN_STEP then
		IsHeld("before it is struck")
		t.oHeld:AddImpulseAtPoint(Vector3.new(0, 0, 12), PLACE + CORNER)
	elseif nStep == THROWN_STEP + 5 then
		oCheck:Expect((GetPlace(t.oHeld) - PLACE):Length() > 0.05, "the blow does not throw the held box off")
	elseif nStep == LAST_STEP then
		IsHeld("once back")
		oCheck:Finish()
	end

	Hold(t.oHeld)
end

return PhysicalPushesCheck
