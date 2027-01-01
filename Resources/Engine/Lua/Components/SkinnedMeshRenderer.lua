---@meta

--- A component responsible for skeletal animation playback and skinning runtime control
--- Any number of animations can play at once, each layer owning its own animation source model,
--- animation, time, speed, loop mode and weight.
--- Layer arguments default to 0 (the base layer), which always exists
---@class SkinnedMeshRenderer : Component
SkinnedMeshRenderer = {}

--- Returns the actor that owns this component
---@return Actor
function SkinnedMeshRenderer:GetOwner() end

--- Returns the number of active animation layers (always at least 1)
---@return integer
function SkinnedMeshRenderer:GetLayerCount() end

--- Appends a new animation layer and returns its index
---@return integer
function SkinnedMeshRenderer:AddLayer() end

--- Removes an animation layer, shifting the following layers down by one.
--- Fails when the index is invalid or when only one layer remains
---@param layer integer
---@return boolean
function SkinnedMeshRenderer:RemoveLayer(layer) end

--- Starts/resumes animation playback on a layer
---@param layer? integer
function SkinnedMeshRenderer:Play(layer) end

--- Pauses animation playback on a layer
---@param layer? integer
function SkinnedMeshRenderer:Pause(layer) end

--- Stops playback on a layer and resets its time to start
---@param layer? integer
function SkinnedMeshRenderer:Stop(layer) end

--- Returns whether playback is active on a layer
---@param layer? integer
---@return boolean
function SkinnedMeshRenderer:IsPlaying(layer) end

--- Sets looping mode on a layer
---@param loop boolean
---@param layer? integer
function SkinnedMeshRenderer:SetLooping(loop, layer) end

--- Returns whether looping is enabled on a layer
---@param layer? integer
---@return boolean
function SkinnedMeshRenderer:IsLooping(layer) end

--- Sets animation playback speed on a layer
---@param speed number
---@param layer? integer
function SkinnedMeshRenderer:SetPlaybackSpeed(speed, layer) end

--- Returns the playback speed of a layer
---@param layer? integer
---@return number
function SkinnedMeshRenderer:GetPlaybackSpeed(layer) end

--- Sets the blend weight of a layer, clamped to the [0,1] range
--- Weights are normalized per bone against the other layers animating that bone, so a layer
--- animating a bone alone contributes fully until its weight reaches 0, where the bone falls
--- back to its bind pose
---@param weight number
---@param layer? integer
function SkinnedMeshRenderer:SetLayerWeight(weight, layer) end

--- Returns the blend weight of a layer
---@param layer? integer
---@return number
function SkinnedMeshRenderer:GetLayerWeight(layer) end

--- Limits a layer to the subtree under a node: the other nodes ignore the layer and keep following
--- the layers below it. An empty name lifts the limit; an unknown one is reported and ignored.
--- On the nodes it keeps, the layer still blends with the others by weight, so the layers below it
--- should stay above zero to keep driving the rest
---@param nodeName string
---@param layer? integer
function SkinnedMeshRenderer:SetLayerMask(nodeName, layer) end

--- Returns the name of the node a layer is limited to, empty when it is not limited
---@param layer? integer
---@return string
function SkinnedMeshRenderer:GetLayerMask(layer) end

--- Sets the bounds scale used during frustum culling for skinned meshes
--- Values below 1.0 are clamped to 1.0
---@param scale number
function SkinnedMeshRenderer:SetMeshBoundsScale(scale) end

--- Returns the bounds scale used during frustum culling for skinned meshes
--- Returned value is always >= 1.0
---@return number
function SkinnedMeshRenderer:GetMeshBoundsScale() end

--- Sets which of the layer's clip bones drives each named bone of the model, for clips made on a rig whose bones have
--- other names: { ModelBone = "ClipBone", ... }. A bone the map does not name is driven by the clip's bone of its own
--- name; an empty table matches every bone by its name. The rests may also differ in rotation: the clip's motion is
--- carried into the model's
---@param map table<string, string>
---@param layer? integer
function SkinnedMeshRenderer:SetAnimationBoneMap(map, layer) end

--- Returns the layer's bone map (model bone names to clip bone names)
---@param layer? integer
---@return table<string, string>
function SkinnedMeshRenderer:GetAnimationBoneMap(layer) end

--- Returns why the layer's clips cannot play on the model, naming the bone, or nil when they can
---@param layer? integer
---@return string?
function SkinnedMeshRenderer:GetAnimationSourceError(layer) end

--- Sets when the pose is worked out during play: ALWAYS (the default), or WHEN_VISIBLE, only while a render pass (a
--- view, a shadow, a reflection) drew the model the frame before. Hidden, the clips' time still runs, the bones read
--- from a script are still right, and bone attachments keep the pose last worked out
---@param mode AnimationUpdateMode
function SkinnedMeshRenderer:SetUpdateMode(mode) end

--- Returns when the pose is worked out during play
---@return AnimationUpdateMode
function SkinnedMeshRenderer:GetUpdateMode() end

--- Returns true when a render pass drew the model the frame before (true until the scene first updates it)
---@return boolean
function SkinnedMeshRenderer:WasVisible() end

--- Returns how many times the clips were sampled into a pose since the component was made: a diagnostic, to see that
--- a pose is not worked out more often than it changes
---@return integer
function SkinnedMeshRenderer:GetPoseEvaluationCount() end

--- Returns how many times the skeleton (its global transforms and skinning matrices) was worked out from a pose since
--- the component was made: a diagnostic, as GetPoseEvaluationCount
---@return integer
function SkinnedMeshRenderer:GetSkeletonUpdateCount() end

--- Returns every place where a ray goes through the skin as it is drawn, in or out, from the nearest to the furthest. The
--- physics have no part in it: the skin is met where the pose puts it, a ragdoll's included, to its last triangle.
--- The first ray after a pose has to put the skin in it, the next ones do not
---@param origin Vector3
---@param direction Vector3 Of any length
---@param distance number How far the ray goes
---@return SkinHit[]
function SkinnedMeshRenderer:CastRay(origin, direction, distance) end

--- Sets the playback time of a layer in seconds
---@param timeSeconds number
---@param layer? integer
function SkinnedMeshRenderer:SetTime(timeSeconds, layer) end

--- Returns the playback time of a layer in seconds
---@param layer? integer
---@return number
function SkinnedMeshRenderer:GetTime(layer) end

--- Sets the external model used as animation source by a layer, or nil to use the rendered model.
--- Accepts either a Model returned by GetAnimationSourceModel, or an asset reference whose path is
--- resolved (and loaded on first use) through the model manager
---@overload fun(self: SkinnedMeshRenderer, model: Model|nil, layer?: integer)
---@overload fun(self: SkinnedMeshRenderer, asset: AssetRef, layer?: integer)
function SkinnedMeshRenderer:SetAnimationSourceModel(...) end

--- Returns the external animation source model of a layer, or nil when the rendered model is used
---@param layer? integer
---@return Model|nil
function SkinnedMeshRenderer:GetAnimationSourceModel(layer) end

--- Returns whether the animation source of a layer is compatible with the rendered model skeleton
---@param layer? integer
---@return boolean
function SkinnedMeshRenderer:IsAnimationSourceCompatible(layer) end

--- Returns the number of animation clips available to a layer
---@param layer? integer
---@return integer
function SkinnedMeshRenderer:GetAnimationCount(layer) end

--- Returns the clip name at index for a layer, or nil
---@param index integer
---@param layer? integer
---@return string|nil
function SkinnedMeshRenderer:GetAnimationName(index, layer) end

--- Sets the active animation clip of a layer by index or name, returns true on success
---@overload fun(self: SkinnedMeshRenderer, name: string, layer?: integer): boolean
---@overload fun(self: SkinnedMeshRenderer, index: integer|nil, layer?: integer): boolean
---@return boolean
function SkinnedMeshRenderer:SetAnimation(...) end

--- Returns the current clip index of a layer, or nil
---@param layer? integer
---@return integer|nil
function SkinnedMeshRenderer:GetActiveAnimationIndex(layer) end

--- Returns the current clip name of a layer, or nil
---@param layer? integer
---@return string|nil
function SkinnedMeshRenderer:GetActiveAnimationName(layer) end

--- Returns the number of available bones
---@return integer
function SkinnedMeshRenderer:GetBoneCount() end

--- Returns bone name at index or nil
---@param index integer
---@return string|nil
function SkinnedMeshRenderer:GetBoneName(index) end

--- Returns bone index by name or nil
---@param name string
---@return integer|nil
function SkinnedMeshRenderer:GetBoneIndex(name) end

--- Returns local bone position or nil
---@param boneIndex integer
---@return Vector3|nil
function SkinnedMeshRenderer:GetBoneLocalPosition(boneIndex) end

--- Returns local bone rotation or nil
---@param boneIndex integer
---@return Quaternion|nil
function SkinnedMeshRenderer:GetBoneLocalRotation(boneIndex) end

--- Returns local bone scale or nil
---@param boneIndex integer
---@return Vector3|nil
function SkinnedMeshRenderer:GetBoneLocalScale(boneIndex) end

--- Returns the current bone global position in skeleton/model space, excluding the owning actor's world transform, or nil
---@param boneIndex integer
---@return Vector3|nil
function SkinnedMeshRenderer:GetBoneGlobalPosition(boneIndex) end

--- Returns the current bone global rotation in skeleton/model space, excluding the owning actor's world transform, or nil
---@param boneIndex integer
---@return Quaternion|nil
function SkinnedMeshRenderer:GetBoneGlobalRotation(boneIndex) end

--- Returns the current bone global scale in skeleton/model space, excluding the owning actor's world transform, or nil
---@param boneIndex integer
---@return Vector3|nil
function SkinnedMeshRenderer:GetBoneGlobalScale(boneIndex) end

--- Sets local bone position
---@param boneIndex integer
---@param position Vector3
---@return boolean
function SkinnedMeshRenderer:SetBoneLocalPosition(boneIndex, position) end

--- Sets local bone rotation
---@param boneIndex integer
---@param rotation Quaternion
---@return boolean
function SkinnedMeshRenderer:SetBoneLocalRotation(boneIndex, rotation) end

--- Sets local bone scale
---@param boneIndex integer
---@param scale Vector3
---@return boolean
function SkinnedMeshRenderer:SetBoneLocalScale(boneIndex, scale) end

--- One part of a ragdoll: the bone it moves, and a capsule from it to the bone To, or, without To, running Length
--- metres along a Direction in the bone's space, by default on from the bone's parent. Swing and Twist are the degrees it may turn away from the middle of its range, Rest:
--- the rotation of its bone over that of the part it hangs from, by default the one it starts in. With a SwingAxis, in
--- the bone's space and across the capsule, Swing is about that axis alone, and SwingAcross, 0 by default, about the one
--- across it: a knee bends about one axis. With a Width in metres, wider than its capsule, the part is a slab, as long
--- and as thick as the capsule and as wide as that along its WidthAxis, in the bone's space and across the capsule: a hand,
--- a foot, a chest
---@class RagdollPart
---@field Bone string
---@field To string|nil
---@field Length number|nil
---@field Direction Vector3|nil
---@field Radius number|nil
---@field Width number|nil
---@field WidthAxis Vector3|nil
---@field Mass number|nil
---@field Swing number|nil
---@field Twist number|nil
---@field Rest Quaternion|nil
---@field SwingAxis Vector3|nil
---@field SwingAcross number|nil

--- How a ragdoll is driven towards the pose the animation asks: Driven (false by default), Strength, every joint's from
--- 0 (limp) to 1 (stiff), and RootStrength, the root's pull towards where the animation has it, from 0 (free) to 1
--- (held), both 1 by default. JointLoad is how many times its own part's inertia a joint's motor is made for at most,
--- to hold the parts below it too: 1 by default, for the part alone. KeepMasses, for a ragdoll that is not driven too, has
--- each part weigh its Mass: by default they are evened out along the limbs, a hand made nearly as heavy as its forearm
---@class RagdollDrive
---@field Driven boolean|nil
---@field Strength number|nil
---@field RootStrength number|nil
---@field JointLoad number|nil
---@field KeepMasses boolean|nil

--- Hands the skeleton over to physics from the current pose: every part becomes a capsule joined to the nearest part
--- above it, and the animation stops driving the skeleton until StopRagdoll. The ragdoll falls on everything but the
--- dynamic bodies, which it goes through, and raycasts never see it. Returns false when a bone is unknown.
--- A driven ragdoll (drive.Driven) leaves the skeleton to the animation instead: its parts are driven towards the pose
--- the clips, the scripts and the constraints ask, and the pose is drawn from where they stand, the constraints
--- applying on top of them
---@param parts RagdollPart[]
---@param linearVelocity Vector3|nil Of every part at the start, and of the first target of a driven one's root, world space
---@param drive RagdollDrive|nil
---@return boolean
function SkinnedMeshRenderer:StartRagdoll(parts, linearVelocity, drive) end

--- Removes the ragdoll from the simulation and gives the skeleton back to the animation
function SkinnedMeshRenderer:StopRagdoll() end

--- Returns true while a ragdoll drives the skeleton
---@return boolean
function SkinnedMeshRenderer:IsRagdoll() end

--- Pushes the ragdoll's part that moves the given bone, or the nearest part above it
---@param boneName string
---@param impulse Vector3 World space
---@return boolean
function SkinnedMeshRenderer:AddRagdollImpulse(boneName, impulse) end

--- Returns true while a driven ragdoll moves the skeleton
---@return boolean
function SkinnedMeshRenderer:IsRagdollDriven() end

--- Has the targets of a driven ragdoll go on as they were going, for this frame, rather than be taken from the pose: for a
--- pose that a script sets less often than the frames are drawn, in those where it has not set it. Sent again as it was, it
--- would stop the parts, which would have twice the way to go in the next one. Returns false without a driven ragdoll
---@return boolean
function SkinnedMeshRenderer:KeepRagdollTargets() end

--- Sets how hard a driven ragdoll's joints turn its parts towards the pose, from 0 (limp) to 1 (stiff): every part's,
--- or, given a bone, the part that moves it (or the nearest part above it) and every part below that one. Returns false
--- without a ragdoll, or when no part moves the bone
---@param strength number
---@param boneName string|nil
---@return boolean
function SkinnedMeshRenderer:SetRagdollStrength(strength, boneName) end

--- Sets how hard a driven ragdoll's root is pulled towards where the animation has it, from 0 (free: the body falls) to
--- 1 (held). Returns false without a ragdoll
---@param strength number
---@return boolean
function SkinnedMeshRenderer:SetRagdollRootStrength(strength) end

--- Leaves the ragdoll's joints a share of their range, from 0 to 1 (clamped), around the same middle: every joint, or,
--- given a bone, the one of the part that moves it (or the nearest part above it) and those of every part below that one.
--- A ragdoll starts with the whole of it. Returns false without a ragdoll, or when no part moves the bone
---@param share number
---@param boneName string|nil
---@return boolean
function SkinnedMeshRenderer:SetRagdollRange(share, boneName) end

--- A mass fixed to a part of a ragdoll: how much, in kilograms, above 0, and where, in the space of the part's bone, in
--- metres whatever the bone's scale
---@class RagdollLoad
---@field Mass number
---@field Position Vector3

--- Has the ragdoll's part of a bone carry masses fixed to it, in place of those it carried: it weighs them too, its centre
--- of mass goes towards them, and it is as much harder to turn as they are far from it. An empty list takes them all away,
--- and a ragdoll starts without any. Returns false without a ragdoll, or when no part has that very bone
---@param boneName string
---@param loads RagdollLoad[]
---@return boolean
function SkinnedMeshRenderer:SetRagdollLoads(boneName, loads) end

--- Sets how many times the solver goes over the ragdoll's joints at each step, over the velocities, then to bring the
--- joints back together and within their ranges: up to 255, or 0 for the default, 30 and 8 when driven, else the world's.
--- With more of them, the joints give less under a heavy blow, for a higher cost. Returns false without a ragdoll
---@param velocity integer
---@param position integer
---@return boolean
function SkinnedMeshRenderer:SetRagdollIterations(velocity, position) end

--- Puts the ragdoll on a collision layer (0 to 15, clamped with a warning; Physics.GetLayerIndex gives a name's): every
--- part, or, given a bone, the part that moves it (or the nearest part above it) and every part below that one. A ragdoll
--- starts on the project's ragdoll layer. Returns false without a ragdoll, or when no part moves the bone
---@param layer integer
---@param boneName string|nil
---@return boolean
function SkinnedMeshRenderer:SetRagdollCollisionLayer(layer, boneName) end

--- Returns the centre of mass of the ragdoll's parts (world space), or nil without a ragdoll
---@return Vector3|nil
function SkinnedMeshRenderer:GetRagdollCenterOfMass() end

--- Returns how fast the ragdoll's part that moves the given bone (or the nearest part above it) moves (world space), or
--- nil without one
---@param boneName string
---@return Vector3|nil
function SkinnedMeshRenderer:GetRagdollPartVelocity(boneName) end

--- Returns how far a driven ragdoll's root stands from where the animation has it (world space), or nil without a
--- driven ragdoll
---@return Vector3|nil
function SkinnedMeshRenderer:GetRagdollRootOffset() end
