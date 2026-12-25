-- Boxes whose mass is in parts, given from Lua: a hammer thrown as it spins, whose center of mass goes as a box that only
-- falls does while its handle goes around, and two planks over an edge, that stay or fall by where they are heavy
local Check = require("Scripts/Checks/Check")

local PhysicalMassCheck = {}
local oCheck = Check.New("PhysicalMass")
local STEP = 1 / 60

-- A hammer, by the half extents of the box it collides as, its head and its handle
local HAMMER = Vector3.new(0.4, 0.12, 0.05)
local PARTS =
{
	{ Mass = 3, Position = Vector3.new(0.35, 0, 0), HalfExtents = Vector3.new(0.05, 0.12, 0.05) },
	{ Mass = 1, Position = Vector3.new(-0.05, 0, 0), HalfExtents = Vector3.new(0.35, 0.02, 0.02) }
}
local CENTER = Vector3.new(0.25, 0, 0)

-- A plank, and the end of it that is heavy
local PLANK = Vector3.new(0.5, 0.05, 0.1)
local HEAVY = Vector3.new(0.4, 0, 0)

local THROWN_AT = Vector3.new(-1.5, 1.5, 0)
local THROWN = Vector3.new(1, 4, 0)
local SPUN = Vector3.new(0, 0, 9)
local LAST_STEP = 50

local t = { nStep = 0, nFar = 0, nTurned = 0 }

local function NewBox(sName, vPosition, vHalf, bStatic)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)

	local oBox = oActor:AddPhysicalBox()
	oBox:SetSize(vHalf)
	oBox:SetStatic(bStatic == true)

	-- What is drawn is the size of what collides, on an actor of its own for the scale not to count twice
	local oDrawn = Scenes.GetCurrentScene():CreateActor(sName .. " drawn", "")
	oDrawn:SetParent(oActor)
	oDrawn:GetTransform():SetLocalPosition(Vector3.new(0, 0, 0))
	oDrawn:GetTransform():SetLocalScale(vHalf * 2)
	oDrawn:AddModelRenderer():SetModel(Resources.GetModel(":Models/Cube.fbx"))
	oDrawn:AddMaterialRenderer():SetMaterial(0, Resources.GetMaterial(":Materials/Default.lomat"))
	return oBox
end

local function GetPlace(oBox)
	return oBox:GetOwner():GetTransform():GetWorldPosition()
end

local function IsRefused(tParts)
	return not pcall(function() t.oHammer:SetMassParts(tParts) end)
end

-- Where the center of the hammer is by its parts
local function FindCenter()
	return GetPlace(t.oHammer) + Quaternion.RotatePoint(CENTER, t.oHammer:GetOwner():GetTransform():GetWorldRotation())
end

local function ExpectRefusals()
	local vAt = Vector3.new(0, 0, 0)

	oCheck:Expect(IsRefused(3), "parts that are no list are refused")
	oCheck:Expect(IsRefused({ 3 }), "a part that is no table is refused")
	oCheck:Expect(IsRefused({ { Position = vAt } }), "a part without a mass is refused")
	oCheck:Expect(IsRefused({ { Mass = 0, Position = vAt } }), "a part that weighs nothing is refused")
	oCheck:Expect(IsRefused({ { Mass = "2", Position = vAt } }), "a mass that is a text is refused")
	oCheck:Expect(IsRefused({ { Mass = math.huge, Position = vAt } }), "a mass without an end is refused")
	oCheck:Expect(IsRefused({ { Mass = 2 } }), "a part without a place is refused")
	oCheck:Expect(IsRefused({ { Mass = 2, Position = Vector3.new(0 / 0, 0, 0) } }), "a place that is no number is refused")
	oCheck:Expect(IsRefused({ { Mass = 2, Position = vAt, HalfExtents = 1 } }), "a size that is no vector is refused")
end

function PhysicalMassCheck:OnStart()
	local oCamera = Scenes.GetCurrentScene():CreateActor("Camera", "")
	oCamera:GetTransform():SetLocalPosition(Vector3.new(0, 1.5, 6))
	oCamera:GetTransform():SetLocalRotation(Quaternion.new(Vector3.new(5, 180, 0)))
	oCamera:AddCamera()

	t.oHammer = NewBox("Hammer", THROWN_AT, HAMMER)
	t.oHammer:SetMassParts(PARTS)
	t.oTwin = NewBox("Twin", THROWN_AT + CENTER - Vector3.new(0, 0, 1), Vector3.new(0.05, 0.05, 0.05))

	NewBox("Ledge", Vector3.new(1, 0, 0), Vector3.new(0.5, 0.25, 0.5), true)
	t.oStays = NewBox("Stays", Vector3.new(0.6, 0.3, -0.25), PLANK)
	t.oFalls = NewBox("Falls", Vector3.new(0.6, 0.3, 0.25), PLANK)
	t.oStays:SetMassParts({ { Mass = 5, Position = HEAVY } })
	t.oFalls:SetMassParts({ { Mass = 5, Position = HEAVY * -1 } })

	ExpectRefusals()
	oCheck:Near(t.oHammer:GetMass(), 4, "what the hammer weighs")
	oCheck:Near((t.oHammer:GetCenterOfMass() - FindCenter()):Length(), 0, "its center of mass, before it is thrown", 0.0001)

	t.oHammer:SetLinearVelocity(THROWN)
	t.oHammer:SetAngularVelocity(SPUN)
	t.oTwin:SetLinearVelocity(THROWN)
end

function PhysicalMassCheck:OnFixedUpdate()
	t.nStep = t.nStep + 1

	local vCenter = t.oHammer:GetCenterOfMass()

	oCheck:Near((vCenter - FindCenter()):Length(), 0, "its center of mass as it flies", 0.0001)
	t.nFar = math.max(t.nFar, (vCenter - GetPlace(t.oTwin) - Vector3.new(0, 0, 1)):Length())
	t.nTurned = t.nTurned + t.oHammer:GetAngularVelocity().z * STEP

	-- Told again as it flies, as for a part that changes, its parts leave it as it goes
	t.oHammer:SetMassParts(PARTS)

	if t.nStep == LAST_STEP then
		Debug.Log(string.format("PhysicalMass: in %.1f turns, the center went %.2f mm at most from where a box falls",
			t.nTurned / (2 * math.pi), t.nFar * 1000))
		oCheck:Expect(t.nTurned > 2 * math.pi, "the hammer does not spin")
		oCheck:Near(t.nFar, 0, "how far its center of mass went from where a box falls", 0.005)
		oCheck:Near(GetPlace(t.oStays).y, 0.3, "the plank that is heavy over the ledge", 0.01)
		oCheck:Expect(GetPlace(t.oFalls).y < 0.2, "the plank that is heavy over the void does not fall")
		oCheck:Finish()
	end
end

return PhysicalMassCheck
