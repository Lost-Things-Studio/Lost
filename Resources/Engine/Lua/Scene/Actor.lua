---@meta

--- The Actor is the main class of the ECS, it corresponds to the entity and is composed of components and behaviours (scripts)
---@class Actor
---@overload fun(): Actor
Actor = {}

--- Returns the name of the actor
---@return string
function Actor:GetName() end

--- Defines a name for the actor
---@param name string
function Actor:SetName(name) end

--- Returns the tag of the actor
---@return string
function Actor:GetTag() end

--- Defines a tag for the actor
---@param tag string
function Actor:SetTag(tag) end

--- Returns the ID of this actor
---@return integer
function Actor:GetID() end

--- Returns the GUID of this actor as a hexadecimal string
---@return string
function Actor:GetGUID() end

--- Returns children of this actor
---@return Actor[]
function Actor:GetChildren() end

--- Finds a child actor by name
---@param name string
---@param recursive boolean
---@return Actor|nil
function Actor:FindChild(name, recursive) end

--- Returns the parent (or nil) of this actor
---@return Actor|nil
function Actor:GetParent() end

--- Defines a new parent to this actor
---@param parent Actor
function Actor:SetParent(parent) end

--- Detaches the actor from its parent
function Actor:DetachFromParent() end

--- Returns the actor's place among its parent's children, or among the scene's actors without a parent, from 0: the
--- order they are drawn and saved in (a later sibling is drawn over an earlier one). Nil for an actor of no scene
---@return integer|nil
function Actor:GetSiblingIndex() end

--- Moves the actor to a place among its siblings, from 0, clamped to their range: the others keep their order, and no
--- attach or detach event is raised
---@param index integer
function Actor:SetSiblingIndex(index) end

--- Removes the actor from the scene
function Actor:Destroy() end

--- Returns false once the actor is destroyed or its scene unloaded. Calling any other method on such an actor, except GetGUID, raises an error.
---@return boolean
function Actor:IsAlive() end

--- Returns true if the actor is active, ignoring his parent (if any) active state
---@return boolean
function Actor:IsSelfActive() end

--- Returns true if the actor is active
---@return boolean
function Actor:IsActive() end

--- Defines if the actor is active
---@param active boolean
function Actor:SetActive(active) end

--- Returns true if the otherActor is the topmost parent of the instance in the hierarchy
---@param potentialAncestor Actor
---@return boolean
function Actor:IsDescendantOf(potentialAncestor) end

--- Returns the Transform attached to this actor
---@return Transform|nil
function Actor:GetTransform() end

--- Returns the PhysicalObject attached to this actor (If any)
---@return PhysicalObject|nil
function Actor:GetPhysicalObject() end

--- Returns the PhysicalBox attached to this actor (If any)
---@return PhysicalBox|nil
function Actor:GetPhysicalBox() end

--- Returns the PhysicalSphere attached to this actor (If any)
---@return PhysicalSphere|nil
function Actor:GetPhysicalSphere() end

--- Returns the PhysicalCapsule attached to this actor (If any)
---@return PhysicalCapsule|nil
function Actor:GetPhysicalCapsule() end

--- Returns the PhysicalHeightField attached to this actor (If any)
---@return PhysicalHeightField|nil
function Actor:GetPhysicalHeightField() end

--- Returns the CharacterController attached to this actor (If any)
---@return CharacterController|nil
function Actor:GetCharacterController() end

--- Returns the PhysicalMesh attached to this actor (If any)
---@return PhysicalMesh|nil
function Actor:GetPhysicalMesh() end

--- Returns the Camera attached to this actor (If any)
---@return Camera|nil
function Actor:GetCamera() end

--- Returns the Light attached to this actor (If any)
---@return Light|nil
function Actor:GetLight() end

--- Returns the PointLight attached to this actor (If any)
---@return PointLight|nil
function Actor:GetPointLight() end

--- Returns the SpotLight attached to this actor (If any)
---@return SpotLight|nil
function Actor:GetSpotLight() end

--- Returns the DirectionalLight attached to this actor (If any)
---@return DirectionalLight|nil
function Actor:GetDirectionalLight() end

--- Returns the AmbientBoxLight attached to this actor (If any)
---@return AmbientBoxLight|nil
function Actor:GetAmbientBoxLight() end

--- Returns the AmbientSphereLight attached to this actor (If any)
---@return AmbientSphereLight|nil
function Actor:GetAmbientSphereLight() end

--- Returns the ModelRenderer attached to this actor (If any)
---@return ModelRenderer|nil
function Actor:GetModelRenderer() end

--- Returns the MaterialRenderer attached to this actor (If any)
---@return MaterialRenderer|nil
function Actor:GetMaterialRenderer() end

--- Returns the SkinnedMeshRenderer attached to this actor (If any)
---@return SkinnedMeshRenderer|nil
function Actor:GetSkinnedMeshRenderer() end

--- Returns the BoneAttachment attached to this actor (If any)
---@return BoneAttachment|nil
function Actor:GetBoneAttachment() end

--- Returns the AudioSource attached to this actor (If any)
---@return AudioSource|nil
function Actor:GetAudioSource() end

--- Returns the AudioListener attached to this actor (If any)
---@return AudioListener|nil
function Actor:GetAudioListener() end

--- Returns the PostProcessStack attached to this actor (If any)
---@return PostProcessStack|nil
function Actor:GetPostProcessStack() end

--- Returns the ReflectionProbe attached to this actor (If any)
---@return ReflectionProbe|nil
function Actor:GetReflectionProbe() end

--- Returns the ParticleSystem attached to this actor (If any)
---@return ParticleSystem|nil
function Actor:GetParticleSystem() end

--- Returns the Terrain attached to this actor (If any)
---@return Terrain|nil
function Actor:GetTerrain() end

--- Returns the Vegetation attached to this actor (If any)
---@return Vegetation|nil
function Actor:GetVegetation() end

--- Returns the Animator attached to this actor (If any)
---@return Animator|nil
function Actor:GetAnimator() end

--- Returns the LookAt attached to this actor (If any)
---@return LookAt|nil
function Actor:GetLookAt() end

--- Returns the TwoBoneIK attached to this actor (If any)
---@return TwoBoneIK|nil
function Actor:GetTwoBoneIK() end

--- Returns the SpringBones attached to this actor (If any)
---@return SpringBones|nil
function Actor:GetSpringBones() end

--- Returns the Canvas attached to this actor (If any)
---@return Canvas|nil
function Actor:GetCanvas() end

--- Returns the Drawing attached to this actor (If any)
---@return Drawing|nil
function Actor:GetDrawing() end

--- Returns the Image attached to this actor (If any)
---@return Image|nil
function Actor:GetImage() end

--- Returns the LayoutGroup attached to this actor (If any)
---@return LayoutGroup|nil
function Actor:GetLayoutGroup() end

--- Returns the HorizontalLayout attached to this actor (If any)
---@return HorizontalLayout|nil
function Actor:GetHorizontalLayout() end

--- Returns the VerticalLayout attached to this actor (If any)
---@return VerticalLayout|nil
function Actor:GetVerticalLayout() end

--- Returns the Text attached to this actor (If any)
---@return Text|nil
function Actor:GetText() end

--- Returns the Behaviour of the given type attached to this actor (If any)
---@param name string
---@return table|nil
function Actor:GetBehaviour(name) end

--- Stops or resumes the per frame callbacks (OnUpdate, OnFixedUpdate, OnLateUpdate) of one of its Behaviours, given
--- by its table (self) or by its name as GetBehaviour takes it. A Behaviour with nothing to do every frame stops them
--- and costs nothing until it resumes them; its other callbacks and the events it listens to still reach it. Returns
--- false when the actor has no such Behaviour.
---@param behaviour table|string
---@param updating boolean
---@return boolean
function Actor:SetBehaviourUpdating(behaviour, updating) end

--- Returns true while that Behaviour's per frame callbacks are called (false when the actor has no such Behaviour)
---@param behaviour table|string
---@return boolean
function Actor:IsBehaviourUpdating(behaviour) end

--- Adds a Transform component to the actor and returns it
---@return Transform
function Actor:AddTransform() end

--- Adds a ModelRenderer component to the actor and returns it
---@return ModelRenderer
function Actor:AddModelRenderer() end

--- Adds a PhysicalBox component to the actor and returns it
---@return PhysicalBox
function Actor:AddPhysicalBox() end

--- Adds a PhysicalSphere component to the actor and returns it
---@return PhysicalSphere
function Actor:AddPhysicalSphere() end

--- Adds a PhysicalCapsule component to the actor and returns it
---@return PhysicalCapsule
function Actor:AddPhysicalCapsule() end

--- Adds a PhysicalHeightField component to the actor and returns it
---@return PhysicalHeightField
function Actor:AddPhysicalHeightField() end

--- Adds a CharacterController component to the actor and returns it
---@return CharacterController
function Actor:AddCharacterController() end

--- Adds a PhysicalMesh component to the actor and returns it
---@return PhysicalMesh
function Actor:AddPhysicalMesh() end

--- Adds a Camera component to the actor and returns it
---@return Camera
function Actor:AddCamera() end

--- Adds a PointLight component to the actor and returns it
---@return PointLight
function Actor:AddPointLight() end

--- Adds a SpotLight component to the actor and returns it
---@return SpotLight
function Actor:AddSpotLight() end

--- Adds a DirectionalLight component to the actor and returns it
---@return DirectionalLight
function Actor:AddDirectionalLight() end

--- Adds an AmbientBoxLight component to the actor and returns it
---@return AmbientBoxLight
function Actor:AddAmbientBoxLight() end

--- Adds an AmbientSphereLight component to the actor and returns it
---@return AmbientSphereLight
function Actor:AddAmbientSphereLight() end

--- Adds a MaterialRenderer component to the actor and returns it
---@return MaterialRenderer
function Actor:AddMaterialRenderer() end

--- Adds a SkinnedMeshRenderer component to the actor and returns it
---@return SkinnedMeshRenderer
function Actor:AddSkinnedMeshRenderer() end

--- Adds a BoneAttachment component to the actor and returns it
---@return BoneAttachment
function Actor:AddBoneAttachment() end

--- Adds an AudioSource component to the actor and returns it
---@return AudioSource
function Actor:AddAudioSource() end

--- Adds an AudioListener component to the actor and returns it
---@return AudioListener
function Actor:AddAudioListener() end

--- Adds a PostProcessStack component to the actor and returns it
---@return PostProcessStack
function Actor:AddPostProcessStack() end

--- Adds a ReflectionProbe component to the actor and returns it
---@return ReflectionProbe
function Actor:AddReflectionProbe() end

--- Adds a ParticleSystem component to the actor and returns it. Added while the scene plays, it plays at once unless
--- its settings say otherwise (SetPlayOnStart(false) comes too late for that: call Stop)
---@return ParticleSystem
function Actor:AddParticleSystem() end

--- Adds a Terrain component to the actor and returns it. It draws the actor's PhysicalHeightField
---@return Terrain
function Actor:AddTerrain() end

--- Adds a Vegetation component to the actor and returns it. It covers the actor's PhysicalHeightField with models
---@return Vegetation
function Actor:AddVegetation() end

--- Adds an Animator component to the actor and returns it
---@return Animator
function Actor:AddAnimator() end

--- Adds a LookAt component to the actor and returns it
---@return LookAt
function Actor:AddLookAt() end

--- Adds a TwoBoneIK component to the actor and returns it
---@return TwoBoneIK
function Actor:AddTwoBoneIK() end

--- Adds a SpringBones component to the actor and returns it
---@return SpringBones
function Actor:AddSpringBones() end

--- Adds a Canvas component to the actor and returns it
---@return Canvas
function Actor:AddCanvas() end

--- Adds a Drawing component to the actor and returns it
---@return Drawing
function Actor:AddDrawing() end

--- Adds an Image component to the actor and returns it
---@return Image
function Actor:AddImage() end

--- Adds a LayoutGroup component to the actor and returns it
---@return LayoutGroup
function Actor:AddLayoutGroup() end

--- Adds a HorizontalLayout component to the actor and returns it
---@return HorizontalLayout
function Actor:AddHorizontalLayout() end

--- Adds a VerticalLayout component to the actor and returns it
---@return VerticalLayout
function Actor:AddVerticalLayout() end

--- Adds a Text component to the actor and returns it
---@return Text
function Actor:AddText() end

--- Removes the ModelRenderer component from the actor
function Actor:RemoveModelRenderer() end
--- Removes the PhysicalBox component from the actor
function Actor:RemovePhysicalBox() end
--- Removes the PhysicalSphere component from the actor
function Actor:RemovePhysicalSphere() end
--- Removes the PhysicalCapsule component from the actor
function Actor:RemovePhysicalCapsule() end
--- Removes the PhysicalHeightField component from the actor
function Actor:RemovePhysicalHeightField() end
--- Removes the CharacterController component from the actor
function Actor:RemoveCharacterController() end

--- Removes the PhysicalMesh component from the actor
function Actor:RemovePhysicalMesh() end
--- Removes the Camera component from the actor
function Actor:RemoveCamera() end
--- Removes the PointLight component from the actor
function Actor:RemovePointLight() end
--- Removes the SpotLight component from the actor
function Actor:RemoveSpotLight() end
--- Removes the DirectionalLight component from the actor
function Actor:RemoveDirectionalLight() end
--- Removes the AmbientBoxLight component from the actor
function Actor:RemoveAmbientBoxLight() end
--- Removes the AmbientSphereLight component from the actor
function Actor:RemoveAmbientSphereLight() end
--- Removes the MaterialRenderer component from the actor
function Actor:RemoveMaterialRenderer() end
--- Removes the SkinnedMeshRenderer component from the actor
function Actor:RemoveSkinnedMeshRenderer() end
--- Removes the BoneAttachment component from the actor
function Actor:RemoveBoneAttachment() end
--- Removes the AudioSource component from the actor
function Actor:RemoveAudioSource() end
--- Removes the AudioListener component from the actor
function Actor:RemoveAudioListener() end
--- Removes the PostProcessStack component from the actor
function Actor:RemovePostProcessStack() end
--- Removes the ReflectionProbe component from the actor
function Actor:RemoveReflectionProbe() end
--- Removes the ParticleSystem component from the actor
function Actor:RemoveParticleSystem() end

--- Removes the Terrain component from the actor
function Actor:RemoveTerrain() end

--- Removes the Vegetation component from the actor
function Actor:RemoveVegetation() end

--- Removes the Animator component from the actor
function Actor:RemoveAnimator() end

--- Removes the LookAt component from the actor
function Actor:RemoveLookAt() end

--- Removes the TwoBoneIK component from the actor
function Actor:RemoveTwoBoneIK() end

--- Removes the SpringBones component from the actor
function Actor:RemoveSpringBones() end
--- Removes the Canvas component from the actor
function Actor:RemoveCanvas() end
--- Removes the Drawing component from the actor
function Actor:RemoveDrawing() end
--- Removes the Image component from the actor
function Actor:RemoveImage() end
--- Removes the LayoutGroup component from the actor
function Actor:RemoveLayoutGroup() end
--- Removes the HorizontalLayout component from the actor
function Actor:RemoveHorizontalLayout() end
--- Removes the VerticalLayout component from the actor
function Actor:RemoveVerticalLayout() end
--- Removes the Text component from the actor
function Actor:RemoveText() end
--- Adds a behaviour of given type to the actor and returns it
---@param name string
---@param scriptPath string
function Actor:AddBehaviour(name, scriptPath) end

--- Removes the behaviour of given type (Returns true on success)
---@overload fun(self: Actor, name: string): boolean
---@param name string
---@return boolean
function Actor:RemoveBehaviour(name) end
