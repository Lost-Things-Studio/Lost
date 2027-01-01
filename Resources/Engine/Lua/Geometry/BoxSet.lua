---@meta

--- Boxes that nothing else than a script knows of: the bags that a character wears, the crates of a cart. They are in
--- groups, each of which goes as a whole with something that moves, such as a bone. It tells how deep a limb is in them,
--- and how far a ball has to go to be out of them, for what a script moves to go around them: no physical object is made
--- for any of them, and no step of the physics is waited for
---@class BoxSet
BoxSet = {}

--- Returns a new set, without any box
---@return BoxSet
function BoxSet.new() end

--- Adds a box to a group. A group that is new is at the origin, and is not turned
---@param center Vector3 in the axes of the group
---@param halfExtents Vector3
---@param rotation Quaternion|nil in the axes of the group; not turned when nil
---@param group integer|nil from 1 to 1024 (1)
function BoxSet:Add(center, halfExtents, rotation, group) end

--- Places a group: all of its boxes go there with it, those that are added later included
---@param group integer from 1 to 1024
---@param position Vector3
---@param rotation Quaternion
function BoxSet:Place(group, position, rotation) end

--- Returns how deep a capsule goes into the box that it is the deepest in, or 0 when it is in none of them
---@param from Vector3 where the middle of its first end is
---@param to Vector3 where that of its other end is
---@param radius number
---@return number
function BoxSet:GetDepth(from, to, radius) end

--- Returns how far a ball goes along a way to be out of all the boxes, 0 for one that is in none where it is. One that
--- comes out of a box into another one goes on until it is out of that one too
---@param center Vector3
---@param radius number
---@param direction Vector3 need not be normalized
---@return number
function BoxSet:GetWayOut(center, radius, direction) end
