-- Physics queries from Lua, on a column of boxes: an enemy, a trigger, a wall, then a floor on the project's layers
local Check = require("Scripts/Checks/Check")

local QueriesCheck = {}
local oCheck = Check.New("Queries")
local nFrame = 0
local tBoxes = {}

local function Box(sName, nY, vHalfExtents, sLayer, bTrigger)
	local oActor = Scenes.GetCurrentScene():CreateActor(sName, "")
	oActor:GetTransform():SetLocalPosition(Vector3.new(0, nY, 0))
	local oBody = oActor:AddPhysicalBox()
	oBody:SetSize(vHalfExtents)
	oBody:SetStatic(true)
	oBody:SetCollisionLayer(Physics.GetLayerIndex(sLayer))
	oBody:SetTrigger(bTrigger or false)
	tBoxes[sName] = oBody
end

local function Names(tObjects)
	local tNames = {}
	for nIndex, oObject in ipairs(tObjects) do
		tNames[nIndex] = (oObject.Object or oObject):GetOwner():GetName()
	end
	return table.concat(tNames, ",")
end

local function SortedNames(tObjects)
	local tNames = {}
	for nIndex, oObject in ipairs(tObjects) do
		tNames[nIndex] = oObject:GetOwner():GetName()
	end
	table.sort(tNames)
	return table.concat(tNames, ",")
end

-- What a script keeps of results it lets go: in a call of its own, whose frame the collector no longer sees once it
-- returns
local function KeptResults(vFrom, vDown)
	local tFloor = Physics.CastRay(vFrom, vDown, 30, Physics.GetLayerMask("Floor"))
	local oRay = Physics.Raycast(vFrom, vDown, 30)
	return tFloor[1] and tFloor[1].Point, tFloor[1] and tFloor[1].Normal, oRay and oRay.ResultObjects
end

-- Results made and let go, to take the memory of those collected: short rays up into the floor alone, whose hits differ
-- from the kept ones (a point under the floor, a normal down, one object)
local function Churn()
	local vUnder, vUp = Vector3.new(0, -25, 0), Vector3.new(0, 1, 0)
	for _ = 1, 50 do
		Physics.CastRay(vUnder, vUp, 5)
		Physics.CastRay(vUnder, vUp, 30, Physics.GetLayerMask("Floor"))
		Physics.Raycast(vUnder, vUp, 5)
	end
end

function QueriesCheck:OnUpdate(nDelta)
	nFrame = nFrame + 1

	if nFrame == 2 then
		Box("Enemy", -5, Vector3.new(0.5, 0.5, 0.5), "Enemy")
		Box("Trigger", -10, Vector3.new(0.5, 0.5, 0.5), "Default", true)
		Box("Wall", -15, Vector3.new(0.5, 0.5, 0.5), "Default")
		Box("Floor", -20, Vector3.new(2, 0.5, 2), "Floor")
	elseif nFrame == 5 then
		local vFrom, vDown = Vector3.new(0, 0, 0), Vector3.new(0, -1, 0)

		local tHits = Physics.CastRay(vFrom, vDown, 30)
		oCheck:Equal(Names(tHits), "Enemy,Wall,Floor", "ray order")
		if #tHits == 3 then
			oCheck:Near(tHits[1].Distance, 4.5, "enemy distance")
			oCheck:Near(tHits[3].Distance, 19.5, "floor distance")
			oCheck:Near(tHits[3].Point.y, -19.5, "floor point")
			oCheck:Near(tHits[3].Normal.y, 1, "floor normal")
		end

		oCheck:Equal(Names(Physics.CastRay(vFrom, vDown, 30, nil, true)), "Enemy,Trigger,Wall,Floor", "ray with triggers")
		oCheck:Equal(Physics.GetLayerMask("Floor"), 8, "mask of a named layer")
		oCheck:Equal(Physics.GetLayerMask(0, "Enemy"), 5, "mask of a layer index and a name")
		oCheck:Equal(Names(Physics.CastRay(vFrom, vDown, 30, Physics.GetLayerMask("Floor"))), "Floor", "ray on the floor's layer")
		oCheck:Equal(Names(Physics.CastRay(vFrom, vDown, 3)), "", "ray too short")
		oCheck:Equal(Names(Physics.CastRay(vFrom, Vector3.new(0, 0, 0), 30)), "", "ray without direction")

		local tSide = Physics.CastRay(Vector3.new(-10, -15, 0), Vector3.new(1, 0, 0), 20)
		if oCheck:Equal(Names(tSide), "Wall", "sideways ray") then
			oCheck:Near(tSide[1].Normal.x, -1, "side normal")
		end

		-- Over the column, then past the boxes and over the floor, then past it too
		local tFar, tNormals = Physics.CastRow(vFrom, Vector3.new(1, 0, 0), 4, vDown, 30)
		oCheck:Equal(#tFar, 4, "a distance for each ray of a row")
		oCheck:Equal(#tNormals, 4, "a normal for each")
		oCheck:Near(tFar[1] or 0, 4.5, "what the first ray of a row meets")
		oCheck:Near(tFar[2] or 0, 19.5, "what the second does")
		oCheck:Near(tNormals[2] and tNormals[2].y or 0, 1, "the normal there")
		oCheck:Equal(tFar[4], false, "a ray of a row that meets nothing")
		oCheck:Equal(tNormals[4], false, "the normal it has not")
		oCheck:Near(Physics.CastRow(vFrom, vFrom, 1, vDown, 30, Physics.GetLayerMask("Floor"))[1] or 0, 19.5, "a row on the floor's layer")
		oCheck:Near(Physics.CastRow(Vector3.new(0, -6, 0), vFrom, 1, vDown, 30, nil, true)[1] or 0, 3.5, "a row with triggers")
		oCheck:Equal(#Physics.CastRow(vFrom, vFrom, -1, vDown, 30), 0, "a row of no ray")

		-- A thing of 1 kg that falls at 2 m/s on a floor that it is in, and slides on it
		local tVelocity, tKept = { 3, -2, 0, 0, 0, 0 }, {}
		Physics.SolveRows({ 0, 1, 0, 0, 0, 0, 0.5, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0.4 }, 2, { 1, 1, 0, 0, 1, 0, 1 }, tVelocity, 8, tKept, 8)
		oCheck:Near(tVelocity[2], 0.5, "how a floor brings a thing out")
		oCheck:Near(tVelocity[1], 2, "what its friction leaves")
		oCheck:Near(tKept[2], 0, "what the thing keeps of it")

		local tSphere = Physics.CastSphere(vFrom, 0.25, vDown, 30)
		if oCheck:Equal(Names(tSphere), "Enemy,Wall,Floor", "sphere cast") then
			oCheck:Near(tSphere[1].Distance, 4.25, "sphere cast distance")
		end

		local vWall = Vector3.new(0, -15, 0)
		oCheck:Equal(SortedNames(Physics.OverlapSphere(vWall, 0.6)), "Wall", "small sphere overlap")
		oCheck:Equal(SortedNames(Physics.OverlapSphere(vWall, 6)), "Floor,Wall", "big sphere overlap")
		oCheck:Equal(SortedNames(Physics.OverlapSphere(vWall, 6, nil, true)), "Floor,Trigger,Wall", "big sphere overlap with triggers")
		oCheck:Equal(SortedNames(Physics.OverlapBox(Vector3.new(1.2, -15, 0), Vector3.new(0.8, 0.05, 0.05))), "Wall", "box overlap")
		oCheck:Equal(SortedNames(Physics.OverlapBox(Vector3.new(1.2, -15, 0), Vector3.new(0.8, 0.05, 0.05), Quaternion.new(Vector3.new(0, 90, 0)))), "", "turned box overlap")

		-- A hit's vectors are copies: changing one leaves the hit as it was, and one kept outlives the hits
		local tFloor = Physics.CastRay(vFrom, vDown, 30, Physics.GetLayerMask("Floor"))
		if oCheck:Equal(Names(tFloor), "Floor", "ray on the floor") then
			local vPoint, vNormal = tFloor[1].Point, tFloor[1].Normal
			vPoint.y, vNormal.y = 7, 0.5
			oCheck:Near(tFloor[1].Point.y, -19.5, "hit point changed through a copy")
			oCheck:Near(tFloor[1].Normal.y, 1, "hit normal changed through a copy")
		end

		local vKeptPoint, vKeptNormal, tKeptObjects = KeptResults(vFrom, vDown)
		-- Twice: a result with a finalizer is finalized by a first collection and freed by the next
		collectgarbage("collect")
		collectgarbage("collect")
		Churn()
		oCheck:Near(vKeptPoint and vKeptPoint.y, -19.5, "hit point kept after the hits are collected")
		oCheck:Near(vKeptNormal and vKeptNormal.y, 1, "hit normal kept after the hits are collected")
		oCheck:Equal(tKeptObjects and #tKeptObjects, 4, "former Raycast's objects kept after the result is collected")

		local oOld = Physics.Raycast(vFrom, vDown, 30)
		oCheck:Equal(oOld and #oOld.ResultObjects, 4, "former Raycast, triggers included")
		if oOld then
			-- Its objects are a copy too
			oOld.ResultObjects:clear()
			oCheck:Equal(#oOld.ResultObjects, 4, "former Raycast's objects cleared through a copy")
		end

		oCheck:Finish()
	end
end

return QueriesCheck
