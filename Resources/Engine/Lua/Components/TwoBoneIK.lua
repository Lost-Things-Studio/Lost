---@meta

--- Puts the tips of chains of two bones of its actor's skinned mesh on targets over the animation: a hand on a weapon's
--- grip, a foot on the ground, an arm reaching for a door. Each chain is named and has its own bones, target, hint and
--- weights; the chains are solved one after the other, in the order they were added, each from the pose the ones before
--- left. A target or a hint is an actor (followed as it moves, placed on its bone first when it rides one) or a point in
--- the world. Applied once a frame, after every script and every LookAt, before the SpringBones and the bone
--- attachments. The bones keep the animation's pose underneath: the solve is put over it each frame and never drifts.
---
--- Settings: tip (the bone put on the target, a hand), mid (the bone that bends, an elbow; the tip's parent bone when
--- empty), root (the bone that turns the chain, an upper arm; the mid's parent bone when empty), hingeAxis (a Vector3:
--- the axis the mid turns about, in its own axes, a positive turn bending the chain; without one, or with one of no
--- length, the chain bends in the plane the animation gives it), hingeRest (a Quaternion: with a hinge, the mid's
--- rotation in the root's axes from which it turns about it, the animation's leans and twists left out; without one, or
--- with one of no length, it turns from where the animation has it), weight (the whole solve over the animation, 0 to 1,
--- 1), positionWeight (how far the goal is from the animated tip towards the target, 1), rotationWeight (how far the
--- tip turns to the target's rotation, 1), hintWeight (how far the chain turns to bend towards its hint, 1), softness
--- (the share of the chain's length over which it slows down before it is straight, 0 to 0.5, 0), fadeTime (seconds
--- for the weight to go from 0 to 1 or back, 0.2), enabled (true)
---
--- Every function that names a chain raises an error for a name the component does not have, but HasChain and
--- RemoveChain
---@class TwoBoneIK : Component
TwoBoneIK = {}

--- Returns the actor that owns this component
---@return Actor
function TwoBoneIK:GetOwner() end

--- Adds a chain at the end, or changes the chain of that name where it stands: the keys given change, the others keep
--- their values (or the defaults). A new chain needs its tip. A chain added from a script fades in from 0 once it has a
--- target; one read from a scene starts at its weight
---@param name string
---@param settings? table
function TwoBoneIK:SetChain(name, settings) end

--- Returns a chain's settings
---@param name string
---@return table
function TwoBoneIK:GetChainSettings(name) end

--- Removes a chain, returning false when there is none of that name
---@param name string
---@return boolean
function TwoBoneIK:RemoveChain(name) end

--- Returns true when there is a chain of that name
---@param name string
---@return boolean
function TwoBoneIK:HasChain(name) end

--- Returns the names of the chains, in the order they are solved
---@return string[]
function TwoBoneIK:GetChainNames() end

--- Makes a chain follow an actor, its tip turned as the actor is (nil for none)
---@param name string
---@param target Actor|nil
function TwoBoneIK:SetChainTarget(name, target) end

--- Returns the actor a chain follows, or nil
---@param name string
---@return Actor|nil
function TwoBoneIK:GetChainTarget(name) end

--- Sends a chain to a point in the world, and its tip to a rotation if one is given (without one, the tip keeps its
--- own turn)
---@param name string
---@param position Vector3
---@param rotation? Quaternion
function TwoBoneIK:SetChainTargetPosition(name, position, rotation) end

--- Returns the point a chain is sent to, or nil
---@param name string
---@return Vector3|nil
function TwoBoneIK:GetChainTargetPosition(name) end

--- Returns the rotation a chain's point gives its tip, or nil
---@param name string
---@return Quaternion|nil
function TwoBoneIK:GetChainTargetRotation(name) end

--- Sets what is added to a chain's target: a position in the target's axes (metres, not scaled) and a rotation after
--- the target's own
---@param name string
---@param position Vector3
---@param rotation? Quaternion
function TwoBoneIK:SetChainTargetOffset(name, position, rotation) end

--- Returns a chain's target offset: its position, then its rotation
---@param name string
---@return Vector3, Quaternion
function TwoBoneIK:GetChainTargetOffset(name) end

--- Takes a chain's target away: the chain fades back to the animation
---@param name string
function TwoBoneIK:ClearChainTarget(name) end

--- Returns true when a chain has a target, an actor or a point
---@param name string
---@return boolean
function TwoBoneIK:HasChainTarget(name) end

--- Makes a chain's mid bend towards an actor (nil for none)
---@param name string
---@param hint Actor|nil
function TwoBoneIK:SetChainHint(name, hint) end

--- Returns the actor a chain's mid bends towards, or nil
---@param name string
---@return Actor|nil
function TwoBoneIK:GetChainHint(name) end

--- Makes a chain's mid bend towards a point in the world
---@param name string
---@param position Vector3
function TwoBoneIK:SetChainHintPosition(name, position) end

--- Returns the point a chain's mid bends towards, or nil
---@param name string
---@return Vector3|nil
function TwoBoneIK:GetChainHintPosition(name) end

--- Takes a chain's hint away: it bends as the animation does
---@param name string
function TwoBoneIK:ClearChainHint(name) end

--- Returns true when a chain has a hint, an actor or a point
---@param name string
---@return boolean
function TwoBoneIK:HasChainHint(name) end

--- Sets the weight a chain fades to, 0 to 1
---@param name string
---@param weight number
function TwoBoneIK:SetChainWeight(name, weight) end

--- Returns the weight a chain fades to
---@param name string
---@return number
function TwoBoneIK:GetChainWeight(name) end

--- Returns a chain's weight as it fades
---@param name string
---@return number
function TwoBoneIK:GetChainCurrentWeight(name) end

--- Returns how far a chain's solved tip stayed from its goal on the last frame, metres in the world: 0 once it gets
--- there, the shortfall for a target out of reach
---@param name string
---@return number
function TwoBoneIK:GetChainReachError(name) end

--- Returns how a chain ended its last frame: "IDLE" (no target or no weight), "REACHED", "OUT_OF_REACH" (the tip stopped
--- short) or "DEGENERATE" (a bone of no length, or a goal on the root: the pose is left alone)
---@param name string
---@return string
function TwoBoneIK:GetChainState(name) end

--- Returns why a chain could not be solved (an unknown bone, bones that do not make a chain, a target that is gone), or
--- nil
---@param name string
---@return string|nil
function TwoBoneIK:GetChainError(name) end

--- Puts each chain's weight straight to what it fades to, and forgets the last goals and bend axes
function TwoBoneIK:Reset() end

--- Returns why the component cannot work (no skinned mesh on the actor), or nil
---@return string|nil
function TwoBoneIK:GetError() end
