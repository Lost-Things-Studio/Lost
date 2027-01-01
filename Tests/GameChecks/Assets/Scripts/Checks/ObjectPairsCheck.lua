-- Two objects told from Lua to go through each other: a character and the crate that is its own, while another character pushes
-- one like it, then a ball and the first of the two shelves under it
local Check = require("Scripts/Checks/Check")

local ObjectPairsCheck = {}
local oCheck = Check.New("ObjectPairs")

local CRATE = Vector3.new(0.5, 0.5, 0.5)
local STANDS = 0.9
local GOES = Vector3.new(2, 0, 0)

-- After how many steps of the physics each thing is looked at
local WALKED = 60
local MET_AGAIN = 120

local t = { nStep = 0 }

local function NewActor(sName, vPosition)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(vPosition)
	return oActor
end

local function NewBox(sName, vPosition, vHalf, bStatic)
	local oBox = NewActor(sName, vPosition):AddPhysicalBox()
	oBox:SetSize(vHalf)
	oBox:SetStatic(bStatic)
	return oBox
end

local function NewCharacter(sName, vPosition)
	local oCharacter = NewActor(sName, vPosition):AddCharacterController()
	oCharacter:SetRadius(0.4)
	oCharacter:SetHeight(1)
	return oCharacter
end

local function GetPlace(oObject)
	return oObject:GetOwner():GetTransform():GetWorldPosition()
end

function ObjectPairsCheck:OnStart()
	NewBox("Floor", Vector3.new(0, -0.5, 0), Vector3.new(20, 0.5, 20), true)
	t.oCarrier = NewCharacter("Carrier", Vector3.new(0, STANDS, 0))
	t.oOther = NewCharacter("Other", Vector3.new(0, STANDS, 5))
	t.oCrate = NewBox("Crate", Vector3.new(1.5, 0.5, 0), CRATE, false)
	t.oOtherCrate = NewBox("Other crate", Vector3.new(1.5, 0.5, 5), CRATE, false)

	t.oHigh = NewBox("High shelf", Vector3.new(0, 4, -5), Vector3.new(1, 0.1, 1), true)
	t.oLow = NewBox("Low shelf", Vector3.new(0, 2, -5), Vector3.new(1, 0.1, 1), true)
	t.oBall = NewActor("Ball", Vector3.new(0, 4.5, -5)):AddPhysicalSphere()
	t.oBall:SetRadius(0.2)
	t.oBall:SetStatic(false)

	oCheck:Equal(Physics.DoObjectsCollide(t.oCarrier, t.oCrate), true, "whether two objects collide that were told nothing")
	Physics.SetObjectsCollide(t.oCarrier, t.oCrate, false)
	Physics.SetObjectsCollide(t.oBall, t.oHigh, false)
	oCheck:Equal(Physics.DoObjectsCollide(t.oCarrier, t.oCrate), false, "whether the carrier and its crate do")
	oCheck:Equal(Physics.DoObjectsCollide(t.oCrate, t.oCarrier), false, "whether its crate and the carrier do")
	oCheck:Equal(Physics.DoObjectsCollide(t.oOther, t.oCrate), true, "whether the other one and that crate do")
	oCheck:Equal(Physics.DoObjectsCollide(t.oBall, t.oBall), false, "whether an object collides with itself")

	-- What is no object is refused
	local oActor = t.oCarrier:GetOwner()
	for sWhat, xOther in pairs({ ["an actor"] = oActor, ["a transform"] = oActor:GetTransform(), ["a number"] = 3 }) do
		oCheck:Expect(not pcall(Physics.SetObjectsCollide, t.oCarrier, xOther, false), sWhat .. " is taken for an object")
		oCheck:Expect(not pcall(Physics.DoObjectsCollide, xOther, t.oCarrier), sWhat .. " is asked about as an object")
	end
	oCheck:Expect(not pcall(Physics.DoObjectsCollide, t.oCarrier), "nothing is taken for an object")
end

function ObjectPairsCheck:OnFixedUpdate(nDeltaTime)
	if nDeltaTime <= 0 then
		return
	end

	t.nStep = t.nStep + 1

	if t.nStep < WALKED then
		t.oCarrier:SetLinearVelocity(GOES)
		t.oOther:SetLinearVelocity(GOES)
	elseif t.nStep == WALKED then
		oCheck:Near(GetPlace(t.oCrate).x, 1.5, "where the crate is that its carrier went through", 0.02)
		oCheck:Expect(math.abs(GetPlace(t.oCarrier).x - 1.5) < 0.6, "the carrier is not in its crate")
		oCheck:Expect(GetPlace(t.oOtherCrate).x - GetPlace(t.oOther).x > 0.8, "the other one went into its crate")
		t.oCarrier:SetLinearVelocity(Vector3.new(0, 0, 0))
		t.oOther:SetLinearVelocity(Vector3.new(0, 0, 0))
		Physics.SetObjectsCollide(t.oCarrier, t.oCrate, true)
		oCheck:Equal(Physics.DoObjectsCollide(t.oCarrier, t.oCrate), true, "whether they collide again")
	elseif t.nStep == MET_AGAIN then
		oCheck:Expect(math.abs(GetPlace(t.oCrate).x - GetPlace(t.oCarrier).x) > 0.8, "the carrier is still in its crate")
		oCheck:Near(GetPlace(t.oBall).y, 2.3, "how high the ball is, on the second shelf", 0.03)
		oCheck:Finish()
	end
end

return ObjectPairsCheck
