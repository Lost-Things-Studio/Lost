---@meta

--- Base class for any entity that is physical
---@class PhysicalObject : Component
PhysicalObject = {}

--- Returns the actor that owns this component
---@return Actor
function PhysicalObject:GetOwner() end

--- Returns the mass of the physical object
---@return number
function PhysicalObject:GetMass() end

--- Defines a new mass for the physical object, spread evenly over its shape
---@param mass number
function PhysicalObject:SetMass(mass) end

--- A part of what a physical object weighs: how much, in kilograms, above 0, where its middle is, in the actor's space, and
--- half of the box it fills there, along the actor's own axes. Without HalfExtents, it is as spread as over the object's shape:
--- a single part without them is the whole mass, somewhere else
---@class MassPart
---@field Mass number
---@field Position Vector3
---@field HalfExtents Vector3|nil

--- Spreads the mass of the object over parts, in place of over its shape: it weighs what they weigh together, its center of
--- mass is theirs, and it is as hard to turn as they are far from it: a hammer is heavy at its head. What collides stays its
--- shape. Its forces, its contacts and its motion go on. An empty list spreads the mass it has over its shape again, and so
--- does SetMass. It does nothing to a character controller, and a static object has them once it moves
---@param parts MassPart[]
function PhysicalObject:SetMassParts(parts) end

--- Returns where the center of mass of the object is, in world space: the middle of its shape, unless its mass is in parts
---@return Vector3
function PhysicalObject:GetCenterOfMass() end

--- Returns the friction of the physical object
---@return number
function PhysicalObject:GetFriction() end

--- Defines a new friction for the physical object
---@param friction number
function PhysicalObject:SetFriction(friction) end

--- Returns the bounciness of the physical object
---@return number
function PhysicalObject:GetBounciness() end

--- Defines a new bounciness for the physical object
---@param bounciness number
function PhysicalObject:SetBounciness(bounciness) end

--- Defines a new linear velocity for the physical object
---@param velocity Vector3
function PhysicalObject:SetLinearVelocity(velocity) end

--- Defines a new angular velocity for the physical object
---@param velocity Vector3
function PhysicalObject:SetAngularVelocity(velocity) end

--- Returns the linear velocity of the physical object: that of its center of mass
---@return Vector3
function PhysicalObject:GetLinearVelocity() end

--- Returns the angular velocity of the physical object
---@return Vector3
function PhysicalObject:GetAngularVelocity() end

--- Defines a new linear factor for the physical object
---@param factor Vector3
function PhysicalObject:SetLinearFactor(factor) end

--- Defines a new angular factor for the physical object
---@param factor Vector3
function PhysicalObject:SetAngularFactor(factor) end

--- Returns the linear factor of the physical object
---@return Vector3
function PhysicalObject:GetLinearFactor() end

--- Returns the angular factor of the physical object
---@return Vector3
function PhysicalObject:GetAngularFactor() end

--- Returns true if the physical object is a trigger
---@return boolean
function PhysicalObject:IsTrigger() end

--- Defines if the physical object should be a trigger or not
---@param trigger boolean
function PhysicalObject:SetTrigger(trigger) end

--- Add a force to the physical object
---@param force Vector3
function PhysicalObject:AddForce(force) end

--- Add an impulse to the physical object
---@param impulse Vector3
function PhysicalObject:AddImpulse(impulse) end

--- Adds a force at a point of the world, applied over the next physics step: out of line with the center of mass, it turns
--- the object as well. A character controller takes it as AddForce does, and never turns
---@param force Vector3
---@param point Vector3
function PhysicalObject:AddForceAtPoint(force, point) end

--- Adds an impulse at a point of the world: out of line with the center of mass, it turns the object as well. A character
--- controller takes it as AddImpulse does, and never turns
---@param impulse Vector3
---@param point Vector3
function PhysicalObject:AddImpulseAtPoint(impulse, point) end

--- Adds a torque, in world space, along the axis it turns about, applied over the next physics step
---@param torque Vector3
function PhysicalObject:AddTorque(torque) end

--- Adds an angular impulse, in world space: the angular velocity changes at once
---@param impulse Vector3
function PhysicalObject:AddAngularImpulse(impulse) end

--- Returns the torque that gives the object an angular acceleration, in radians a second squared, as its mass is spread and
--- it is turned now. The axes its angular factor locks take none, and neither does a static or kinematic object, nor a
--- character controller
---@param angularAcceleration Vector3
---@return Vector3
function PhysicalObject:GetTorqueFor(angularAcceleration) end

--- Clear forces
function PhysicalObject:ClearForces() end

--- Defines a new collision detection mode for the physical object
---@param mode CollisionDetectionMode
function PhysicalObject:SetCollisionDetectionMode(mode) end

--- Returns the collision detection mode of the physical object
---@return CollisionDetectionMode
function PhysicalObject:GetCollisionMode() end

--- Defines if the physical object should be kinematic or not
---@param kinematic boolean
function PhysicalObject:SetKinematic(kinematic) end

--- Returns true if the physical object is static: it never moves by itself, and its body only follows its transform
--- when the transform changes
---@return boolean
function PhysicalObject:IsStatic() end

--- Defines if the physical object should be static or not (a static object ignores the kinematic setting)
---@param static boolean
function PhysicalObject:SetStatic(static) end

--- Returns true if the physical object is debris: it rests on the world but goes through the dynamic bodies, the
--- characters, the ragdolls and other debris, raises no collision nor trigger event, and no query ever meets it
---@return boolean
function PhysicalObject:IsDebris() end

--- Defines if the physical object is debris (see IsDebris). Its body is created again: set it once
---@param debris boolean
function PhysicalObject:SetDebris(debris) end

--- Returns true if the body sleeps: a dynamic or kinematic body left at rest long enough is no longer simulated until
--- something wakes it (a force, an impulse, a velocity, a move, a body moved, added or removed around it, a change of
--- layer or gravity). Two bodies asleep that touch keep their collision and trigger events
---@return boolean
function PhysicalObject:IsSleeping() end

--- Wakes the body up if it sleeps
function PhysicalObject:WakeUp() end

--- Returns true if the actor's transform is interpolated between the last two physics steps
---@return boolean
function PhysicalObject:IsInterpolated() end

--- Defines if the actor's transform is interpolated between the last two physics steps, so that it moves smoothly at
--- any frame rate (off by default). Only a body the physics moves, a dynamic body or a character controller, is
--- interpolated. During OnFixedUpdate the transform holds the pose of the physics; during OnUpdate, OnLateUpdate and on
--- screen, a pose up to one step behind it, between the last two steps. Moving the transform teleports the body
---@param interpolated boolean
function PhysicalObject:SetInterpolated(interpolated) end

--- Returns the collision layer of the physical object (0 to 15)
---@return integer
function PhysicalObject:GetCollisionLayer() end

--- Puts the physical object on a collision layer (0 to 15, clamped with a warning): which layers collide is set by the project
--- (`physics_ignored_layer_pairs`) and by `Physics.SetLayersCollide`
---@param layer integer
function PhysicalObject:SetCollisionLayer(layer) end
