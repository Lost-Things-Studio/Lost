---@meta

--- Where a ray went through the skin of a model, in or out: see SkinnedMeshRenderer:CastRay
---@class SkinHit
---@field Point Vector3 The point met, in world space (a copy)
---@field Normal Vector3 The skin's normal at that point, pointing out of the model (a copy)
---@field Distance number How far the ray went from its origin before that point
---@field Bone integer|nil The index of the bone that carries the skin the most there, nil for a mesh that no bone carries
---@field Material integer The index of the material of the mesh met
---@field Entering boolean Whether the ray goes in there, or comes out
SkinHit = {}
