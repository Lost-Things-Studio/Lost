---@meta

--- Some global physics functions
---@class Physics
Physics = {}

--- Casts a ray against all Physical Object in the Scene and returns information on what was hit (in no particular
--- order, triggers included, without distances). The direction is not normalized: the ray reaches its length times
--- distance. Physics.CastRay tells more
---@param origin Vector3
---@param direction Vector3
---@param distance number
---@return RaycastHit
function Physics.Raycast(origin, direction, distance) end

--- Casts a ray and returns the objects it meets, nearest first, each once: an empty table when it meets none. A ray
--- that starts inside a box, a sphere or a capsule meets it at distance 0; a mesh or a height field is met only from
--- the side its faces look to
---@param origin Vector3
---@param direction Vector3 need not be normalized
---@param distance number math.huge reaches 100 km
---@param layerMask? integer the layers seen (Physics.GetLayerMask), every layer when nil
---@param includeTriggers? boolean false when nil
---@return PhysicsHit[]
function Physics.CastRay(origin, direction, distance, layerMask, includeTriggers) end

--- Casts a row of parallel rays from points evenly apart, in one call: to read the ground along a way, or a wall across it,
--- for much less than a CastRay for each. Returns two lists with a value for each ray, in their order: how far the first
--- object it meets is, and its normal there. Both are false for a ray that meets none. Each ray meets what CastRay would
---@param origin Vector3 where the first ray starts
---@param step Vector3 from where a ray starts to where the next one does
---@param count integer
---@param direction Vector3 need not be normalized
---@param distance number math.huge reaches 100 km
---@param layerMask? integer the layers seen (Physics.GetLayerMask), every layer when nil
---@param includeTriggers? boolean false when nil
---@return (number|false)[]
---@return (Vector3|false)[]
function Physics.CastRow(origin, step, count, direction, distance, layerMask, includeTriggers) end

--- Solves the velocity of a body that a script moves itself, held by what it touches: a lamp on its chain, a bag on its strap.
--- Each row asks the body to go along a way, and to turn about an axis, at a speed at the least: it pushes no more than that
--- takes, and never pulls. They are gone through one after the other, several times, until they agree. Everything is a list of
--- plain numbers, to be kept from a call to the next: solving makes no value.
---
--- A row is 11 numbers, and the rows follow each other in one list: the way (x, y, z), a unit vector; how a push along it
--- turns the body (x, y, z), the arm of the point from the middle of the mass, across the way; the speed it has in this step;
--- the one it keeps after it; how much slower it may go for each newton second, 0 for something hard; for a friction, the
--- number of the row that presses it, from 1 and before it, else 0; and the share of its push that it holds, either way.
---
--- The body is 7 numbers: how much faster a push of one newton second has it go, then turn about the axes of the world, the
--- xx, xy, xz, yy, yz and zz of a matrix. A velocity is 6: how it goes, in metres a second, and turns, in radians a second.
---@param rows number[]
---@param count integer how many rows of the list are read
---@param body number[]
---@param velocity number[] the one it would have, which becomes the one it has in this step
---@param rounds integer how many times the rows are gone through
---@param kept? number[] is filled with the velocity that it keeps after the step
---@param keptRounds? integer how many more times they are for that one; needed with kept
function Physics.SolveRows(rows, count, body, velocity, rounds, kept, keptRounds) end

--- Sweeps a sphere and returns the objects it meets, nearest first, each once. A box, a sphere or a capsule the sphere
--- overlaps at its origin is met at distance 0; a mesh or a height field is met only from the side its faces look to
---@param origin Vector3
---@param radius number
---@param direction Vector3 need not be normalized
---@param distance number math.huge reaches 100 km
---@param layerMask? integer the layers seen (Physics.GetLayerMask), every layer when nil
---@param includeTriggers? boolean false when nil
---@return PhysicsHit[]
function Physics.CastSphere(origin, radius, direction, distance, layerMask, includeTriggers) end

--- Returns the physical objects that overlap a sphere, each once, in no particular order
---@param center Vector3
---@param radius number
---@param layerMask? integer the layers seen (Physics.GetLayerMask), every layer when nil
---@param includeTriggers? boolean false when nil
---@return PhysicalObject[]
function Physics.OverlapSphere(center, radius, layerMask, includeTriggers) end

--- Returns the physical objects that overlap a box, each once, in no particular order
---@param center Vector3
---@param halfExtents Vector3
---@param rotation? Quaternion none when nil
---@param layerMask? integer the layers seen (Physics.GetLayerMask), every layer when nil
---@param includeTriggers? boolean false when nil
---@return PhysicalObject[]
function Physics.OverlapBox(center, halfExtents, rotation, layerMask, includeTriggers) end

--- Returns the mask of the given layers, each a name or an index: Physics.GetLayerMask("Default", "Enemy")
---@param ... string|integer
---@return integer
function Physics.GetLayerMask(...) end

--- Returns the index of the collision layer of that name (from the project's `physics_layer_names`), or nil
---@param name string
---@return integer|nil
function Physics.GetLayerIndex(name) end

--- Returns the name of a collision layer (0 to 15), empty when it has none
---@param layer integer
---@return string
function Physics.GetLayerName(layer) end

--- Returns true if the bodies of the two collision layers collide
---@param layer1 integer
---@param layer2 integer
---@return boolean
function Physics.DoLayersCollide(layer1, layer2) end

--- Makes the bodies of the two collision layers collide or go through each other, from the next physics step. In the
--- editor, stopping play puts back the project's settings
---@param layer1 integer
---@param layer2 integer
---@param collide boolean
function Physics.SetLayersCollide(layer1, layer2, collide) end

--- Returns true if the two objects collide where they meet: their layers do, and they were not told to go through each
--- other. A trigger and debris have rules of their own, which are not counted
---@param object1 PhysicalObject
---@param object2 PhysicalObject
---@return boolean
function Physics.DoObjectsCollide(object1, object2) end

--- Makes two objects go through each other, or collide again as their layers have them do, from the next physics step: a
--- thing and the one that carries it, an arrow and the archer. No event tells that they meet meanwhile, and the queries see
--- both still. It lasts until one of them is destroyed, and is not saved with the scene
---@param object1 PhysicalObject
---@param object2 PhysicalObject
---@param collide boolean
function Physics.SetObjectsCollide(object1, object2, collide) end

--- Returns how long the physics took in this frame, in seconds of a real clock, whatever the time scale: the steps of the
--- frame, the character controllers, and what the scripts did as bodies touched. A frame without a step takes next to
--- nothing. The queries of the scripts are not in it. To measure a game with, not to make one
---@return number
function Physics.GetUpdateTime() end
