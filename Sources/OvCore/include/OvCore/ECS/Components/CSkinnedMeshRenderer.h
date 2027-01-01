/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <OvCore/Animation/PosedSkin.h>
#include <OvCore/Animation/Retarget.h>
#include <OvCore/ECS/Components/AComponent.h>
#include <OvMaths/FMatrix4.h>
#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>
#include <OvPhysics/Settings/RagdollLoad.h>

namespace OvCore::ECS { class Actor; }
namespace OvPhysics::Entities { class Ragdoll; }
namespace OvRendering::Animation { struct SkeletalAnimation; struct Skeleton; }
namespace OvRendering::Resources { class Model; }

namespace OvCore::ECS::Components
{
	/**
	* Component responsible for skeletal animation playback and skinning data generation.
	* Any number of animations can play simultaneously, each layer owning its own animation source
	* model, animation, playback time, speed, loop mode and weight.
	* Bones are blended per node, and only layers holding a track for a given node contribute to it,
	* their weights being normalized against each other. Nodes no layer animates keep their bind pose.
	* The pose is worked out when something needs it, at most once per change: a setting marks it, and a read, the
	* scene once its scripts have run, or the drawing works it out.
	*/
	class CSkinnedMeshRenderer : public AComponent
	{
	public:
		/**
		* One part of a ragdoll, named after the bone it moves: a capsule from that bone to the bone named `to`, or, when
		* `to` is empty, running `length` metres on from the bone's parent (the head carries on from the neck)
		*/
		/**
		* When the pose is worked out during play
		*/
		enum class EUpdateMode : uint8_t
		{
			ALWAYS,			// Every frame, seen or not
			WHEN_VISIBLE	// Only while a render pass (a view, a shadow, a reflection) drew it the frame before
		};

		struct RagdollPart
		{
			std::string bone;
			std::string to;
			float length = 0.0f;

			// Which way its capsule goes from the bone when it goes to none, in the bone's space: on from the bone's parent
			// if none
			std::optional<OvMaths::FVector3> direction;

			float radius = 0.05f;

			// How wide the part is along an axis in its bone's space, across its capsule: wider than the capsule, it is a slab
			// as long and as thick
			float width = 0.0f;
			std::optional<OvMaths::FVector3> widthAxis;

			float mass = 1.0f;
			float swing = 30.0f; // Degrees the part may swing away from its parent
			float twist = 15.0f; // Degrees it may twist about its own axis, either way

			// The rotation of its bone over the part it hangs from in the middle of its range, the one it starts in if none
			std::optional<OvMaths::FQuaternion> rest;

			// The axis it swings about, in its bone's space, across its capsule, and the degrees it swings about the one
			// across that one: without an axis, it swings as far all around
			std::optional<OvMaths::FVector3> swingAxis;
			float swingAcross = 0.0f;
		};

		/**
		* Whether a ragdoll is driven towards the pose the animation asks, and how hard
		*/
		struct RagdollDrive
		{
			bool driven = false;
			float strength = 1.0f;		// Every joint's, from 0 (limp) to 1 (stiff)
			float rootStrength = 1.0f;	// The root's pull towards where the animation has it, from 0 (free) to 1 (held)
			float jointLoad = 1.0f;		// The most a joint is made for what it carries, over its own part's inertia
			bool keepMasses = false;	// Whether each part weighs what it was given, driven or not, or is evened out
		};

		/**
		* Constructor
		* @param p_owner
		*/
		CSkinnedMeshRenderer(ECS::Actor& p_owner);

		/**
		* Destructor
		*/
		~CSkinnedMeshRenderer() override;

		/**
		* Returns the name of the component
		*/
		std::string GetName() override;

		/**
		* Returns the type name of the component
		*/
		virtual std::string GetTypeName() override;

		/**
		* Called by the model renderer when its model changes
		*/
		void NotifyModelChanged();

		/**
		* Returns true if the component has a valid skinning palette ready for rendering
		*/
		bool HasSkinningData() const;

		/**
		* Returns the number of active animation layers (always at least 1)
		*/
		uint32_t GetLayerCount() const;

		/**
		* Appends a new animation layer, returning its index
		*/
		uint32_t AddLayer();

		/**
		* Removes an animation layer, shifting the following layers down by one.
		* Fails when the index is invalid or when only one layer remains.
		* @param p_layer
		*/
		bool RemoveLayer(uint32_t p_layer);

		/**
		* Start animation playback on a layer
		* @param p_layer
		*/
		void Play(uint32_t p_layer = 0);

		/**
		* Pause animation playback on a layer
		* @param p_layer
		*/
		void Pause(uint32_t p_layer = 0);

		/**
		* Stop animation playback on a layer and reset its time to 0
		* @param p_layer
		*/
		void Stop(uint32_t p_layer = 0);

		/**
		* Returns true if playback is active on a layer
		* @param p_layer
		*/
		bool IsPlaying(uint32_t p_layer = 0) const;

		/**
		* Sets loop mode on a layer
		* @param p_value
		* @param p_layer
		*/
		void SetLooping(bool p_value, uint32_t p_layer = 0);

		/**
		* Returns true if loop mode is enabled on a layer
		* @param p_layer
		*/
		bool IsLooping(uint32_t p_layer = 0) const;

		/**
		* Set playback speed on a layer
		* @param p_value
		* @param p_layer
		*/
		void SetPlaybackSpeed(float p_value, uint32_t p_layer = 0);

		/**
		* Get playback speed of a layer
		* @param p_layer
		*/
		float GetPlaybackSpeed(uint32_t p_layer = 0) const;

		/**
		* Sets the blend weight of a layer, clamped to the [0,1] range
		* Weights are normalized per node against the other layers animating that node, so a layer
		* animating a node alone contributes fully until its weight reaches 0, where the node falls
		* back to its bind pose
		* @param p_value
		* @param p_layer
		*/
		void SetLayerWeight(float p_value, uint32_t p_layer = 0);

		/**
		* Returns the blend weight of a layer
		* @param p_layer
		*/
		float GetLayerWeight(uint32_t p_layer = 0) const;

		/**
		* Limits a layer to the subtree under a node: the other nodes ignore the layer, as if it held no
		* track for them, and keep following the layers below it. An empty name lifts the limit; an unknown
		* one is reported and leaves the layer unlimited. On the nodes it keeps, a masked layer still blends
		* with the others by weight, so the layers below it should stay above zero to keep driving the rest
		* @param p_nodeName
		* @param p_layer
		*/
		void SetLayerMask(const std::string& p_nodeName, uint32_t p_layer = 0);

		/**
		* Returns the name of the node a layer is limited to, empty when it is not limited
		* @param p_layer
		*/
		std::string GetLayerMask(uint32_t p_layer = 0) const;

		/**
		* Returns the scale applied to mesh bounds during frustum culling
		* Returned value is always >= 1.0f
		*/
		float GetMeshBoundsScale() const;

		/**
		* Sets the scale applied to mesh bounds during frustum culling
		* Any value below 1.0f will be clamped to 1.0f
		* @param p_scale
		*/
		void SetMeshBoundsScale(float p_scale);

		/**
		* Sets the current playback time of a layer in seconds
		* @param p_timeSeconds
		* @param p_layer
		*/
		void SetTime(float p_timeSeconds, uint32_t p_layer = 0);

		/**
		* Returns the current playback time of a layer in seconds
		* @param p_layer
		*/
		float GetTime(uint32_t p_layer = 0) const;

		/**
		* Sets the external model used as animation source by a layer.
		* Pass nullptr to use the rendered model animations.
		* @param p_model
		* @param p_layer
		*/
		void SetAnimationSourceModel(OvRendering::Resources::Model* p_model, uint32_t p_layer = 0);

		/**
		* Sets the external model used as animation source by a layer, resolved from its asset path.
		* The model is loaded on first use and kept by the model manager, so repeated calls with the
		* same path are cheap. Pass an empty path to use the rendered model animations.
		* @param p_path
		* @param p_layer
		*/
		void SetAnimationSourceModel(const std::string& p_path, uint32_t p_layer = 0);

		/**
		* Returns the external animation source model of a layer, or nullptr when the rendered model is used
		* @param p_layer
		*/
		OvRendering::Resources::Model* GetAnimationSourceModel(uint32_t p_layer = 0) const;

		/**
		* Returns true if the animation source of a layer can be applied to the rendered model skeleton
		* @param p_layer
		*/
		bool IsAnimationSourceCompatible(uint32_t p_layer = 0) const;

		/**
		* Sets which of the layer's clip bones drives each named bone of the model, for a clip made on a rig whose bones
		* have other names. A bone the map does not name is driven by the clip's bone of its own name; an empty map
		* matches every bone by its name
		* @param p_boneMap (model bone name to clip bone name)
		* @param p_layer
		*/
		void SetAnimationBoneMap(const Animation::BoneMap& p_boneMap, uint32_t p_layer = 0);

		/**
		* Returns the layer's bone map (model bone name to clip bone name)
		* @param p_layer
		*/
		Animation::BoneMap GetAnimationBoneMap(uint32_t p_layer = 0) const;

		/**
		* Returns why the layer's clips cannot play on the model, naming the bone, or nothing when they can
		* @param p_layer
		*/
		std::optional<std::string> GetAnimationSourceError(uint32_t p_layer = 0) const;

		/**
		* Returns the number of animations available to a layer
		* @param p_layer
		*/
		uint32_t GetAnimationCount(uint32_t p_layer = 0) const;

		/**
		* Returns the animation name at index for a layer (std::nullopt if index is invalid)
		* @param p_index
		* @param p_layer
		*/
		std::optional<std::string> GetAnimationName(uint32_t p_index, uint32_t p_layer = 0) const;

		/**
		* Sets the active animation of a layer by index. Pass std::nullopt to clear the layer.
		* @param p_index
		* @param p_layer
		*/
		bool SetAnimation(std::optional<uint32_t> p_index, uint32_t p_layer = 0);

		/**
		* Sets the active animation of a layer by name
		* @param p_name
		* @param p_layer
		*/
		bool SetAnimation(const std::string& p_name, uint32_t p_layer = 0);

		/**
		* Returns the active animation index of a layer, or std::nullopt if none is set
		* @param p_layer
		*/
		std::optional<uint32_t> GetActiveAnimationIndex(uint32_t p_layer = 0) const;

		/**
		* Returns the active animation name of a layer (std::nullopt if none)
		* @param p_layer
		*/
		std::optional<std::string> GetActiveAnimationName(uint32_t p_layer = 0) const;

		/**
		* Returns the number of available bones
		*/
		uint32_t GetBoneCount() const;

		/**
		* Returns the bone name at index (std::nullopt if index is invalid)
		* @param p_index
		*/
		std::optional<std::string> GetBoneName(uint32_t p_index) const;

		/**
		* Returns the bone index by name (std::nullopt if not found)
		* @param p_name
		*/
		std::optional<uint32_t> GetBoneIndex(const std::string& p_name) const;

		/**
		* Returns the local bone position (std::nullopt if index is invalid)
		* @param p_boneIndex
		*/
		std::optional<OvMaths::FVector3> GetBoneLocalPosition(uint32_t p_boneIndex) const;

		/**
		* Returns the local bone rotation (std::nullopt if index is invalid)
		* @param p_boneIndex
		*/
		std::optional<OvMaths::FQuaternion> GetBoneLocalRotation(uint32_t p_boneIndex) const;

		/**
		* Returns the local bone scale (std::nullopt if index is invalid)
		* @param p_boneIndex
		*/
		std::optional<OvMaths::FVector3> GetBoneLocalScale(uint32_t p_boneIndex) const;

		/**
		* Returns the index of a node of the skeleton by name, a bone or any other node (std::nullopt if not found)
		* @param p_name
		*/
		std::optional<uint32_t> FindNodeIndex(const std::string& p_name) const;

		/**
		* Returns the current global transform of a node in skeleton/model space, excluding the owning actor's world
		* transform, as its position, rotation and scale (false if the node index is invalid or no pose was computed yet)
		* @param p_nodeIndex
		* @param p_position
		* @param p_rotation
		* @param p_scale
		*/
		bool GetNodeGlobalTransform(uint32_t p_nodeIndex, OvMaths::FVector3& p_position, OvMaths::FQuaternion& p_rotation, OvMaths::FVector3& p_scale) const;

		/**
		* Returns the current bone global position in skeleton/model space, excluding the owning actor's world transform
		* @param p_boneIndex
		* @return The bone global position, or std::nullopt if the bone index is invalid
		*/
		std::optional<OvMaths::FVector3> GetBoneGlobalPosition(uint32_t p_boneIndex) const;

		/**
		* Returns the current bone global rotation in skeleton/model space, excluding the owning actor's world transform
		* @param p_boneIndex
		* @return The bone global rotation, or std::nullopt if the bone index is invalid
		*/
		std::optional<OvMaths::FQuaternion> GetBoneGlobalRotation(uint32_t p_boneIndex) const;

		/**
		* Returns the current bone global scale in skeleton/model space, excluding the owning actor's world transform
		* @param p_boneIndex
		* @return The bone global scale, or std::nullopt if the bone index is invalid
		*/
		std::optional<OvMaths::FVector3> GetBoneGlobalScale(uint32_t p_boneIndex) const;

		/**
		* Sets the local bone position
		* @param p_boneIndex
		* @param p_position
		*/
		bool SetBoneLocalPosition(uint32_t p_boneIndex, const OvMaths::FVector3& p_position);

		/**
		* Sets the local bone rotation
		* @param p_boneIndex
		* @param p_rotation
		*/
		bool SetBoneLocalRotation(uint32_t p_boneIndex, const OvMaths::FQuaternion& p_rotation);

		/**
		* Sets the local bone scale
		* @param p_boneIndex
		* @param p_scale
		*/
		bool SetBoneLocalScale(uint32_t p_boneIndex, const OvMaths::FVector3& p_scale);

		/**
		* Returns the transposed skinning matrix palette ready for GPU upload
		*/
		const std::vector<OvMaths::FMatrix4>& GetBoneMatricesTransposed() const;

		/**
		* Returns an incrementing pose version, updated whenever bone matrices change
		*/
		uint64_t GetPoseVersion() const;

		/**
		* Sets when the pose is worked out during play
		* @param p_mode
		*/
		void SetUpdateMode(EUpdateMode p_mode);

		/**
		* Returns when the pose is worked out during play
		*/
		EUpdateMode GetUpdateMode() const;

		/**
		* Returns true when a render pass drew the model the frame before (true until the scene first updates it)
		*/
		bool WasVisible() const;

		/**
		* Notes that a render pass draws the model in this frame: called by the frame builder
		*/
		void NotifyDrawn() const;

		/**
		* Works out what is marked, once the frame's scripts have run: called by the scene. Also notes whether the
		* model was drawn since the last call; in WHEN_VISIBLE, a model that was not keeps its pose for drawing
		*/
		void UpdatePose();

		/**
		* Returns the skeleton of the model, or nothing without a skinned model
		*/
		const OvRendering::Animation::Skeleton* GetSkeleton() const;

		/**
		* Lets go of every rotation the animation constraints set: called by the scene before they run, each frame
		*/
		void ClearConstraintRotations();

		/**
		* Turns a bone by an animation constraint (a look at, a spring), over the pose and until the next clear: the pose
		* stays as the clips and the scripts left it, and GetBoneLocal* still read it, while the skeleton, the drawing
		* and the attachments take the constraint's rotation. Returns false when the bone is unknown
		* @param p_boneIndex
		* @param p_localRotation
		*/
		bool SetConstraintRotation(uint32_t p_boneIndex, const OvMaths::FQuaternion& p_localRotation);

		/**
		* A layer an animator plays on the model (see CAnimator): where its clips come from (nothing: the rendered
		* model), the bone it plays under (empty: every bone), and how the clips' bones match the model's
		*/
		struct DrivenLayer
		{
			OvRendering::Resources::Model* source = nullptr;
			std::string mask;
			Animation::BoneMap boneMap;
		};

		/**
		* A clip an animator has sampled: its driven layer, its index among the source's clips, its time (seconds), and
		* its weight within the layer
		*/
		struct DrivenSample
		{
			uint32_t layer = 0;
			uint32_t clip = 0;
			float time = 0.0f;
			float weight = 1.0f;
			bool looping = true;
		};

		/**
		* Plays an animator's layers instead of the component's own, which are left as they are until
		* ClearDrivenLayers. Each driven layer covers the layers before it, on the bones under its mask, by its weight
		* (SetDrivenPose); within a layer, the clips blend by their weights
		* @param p_layers
		*/
		void SetDrivenLayers(const std::vector<DrivenLayer>& p_layers);

		/**
		* Gives the pose back to the component's own layers
		*/
		void ClearDrivenLayers();

		/**
		* Returns true while an animator plays its layers on the model
		*/
		bool IsDriven() const;

		/**
		* Returns why a driven layer's source cannot play on the model, or nothing
		* @param p_layer
		*/
		std::optional<std::string> GetDrivenLayerError(uint32_t p_layer) const;

		/**
		* Sets the clips the driven layers sample and each layer's weight over the layers before it. The pose is worked
		* out from them at most at the pose evaluation rate, as for the component's own layers (at every frame while it
		* drives a ragdoll), or at once when forced (a state changed, a script set a parameter)
		* @param p_samples
		* @param p_layerWeights
		* @param p_deltaTime
		* @param p_force
		*/
		void SetDrivenPose(const std::vector<DrivenSample>& p_samples, const std::vector<float>& p_layerWeights, float p_deltaTime, bool p_force = false);

		/**
		* Returns how many times the clips were sampled into a pose, since the component was made
		*/
		uint64_t GetPoseEvaluationCount() const;

		/**
		* Returns how many times the skeleton (its global transforms and skinning matrices) was worked out from a pose,
		* since the component was made
		*/
		uint64_t GetSkeletonUpdateCount() const;

		/**
		* Every place where a ray goes through the skin as it is drawn, in or out, from the nearest to the furthest, in world
		* space. The physics have no part in it: the skin is met where the pose puts it, a ragdoll's included
		* @param p_origin
		* @param p_direction Of any length
		* @param p_distance How far the ray goes
		*/
		std::vector<Animation::SkinHit> CastRay(const OvMaths::FVector3& p_origin, const OvMaths::FVector3& p_direction, float p_distance);

		/**
		* Hands the skeleton over to physics from the current pose: every part becomes a capsule joined to the nearest
		* part above it, and its bone follows the capsule while the others keep their pose relative to their parent.
		* The animation stops driving the skeleton until StopRagdoll. Returns false when a bone is unknown or the
		* ragdoll cannot be made
		* A driven ragdoll leaves the skeleton to the animation instead: its parts are driven towards the pose the
		* clips, the scripts and the constraints ask, and the pose is drawn from where they stand, the constraints
		* applying on top of them
		* @param p_parts
		* @param p_linearVelocity (of every part at the start, world space)
		* @param p_drive
		*/
		bool StartRagdoll(const std::vector<RagdollPart>& p_parts, const OvMaths::FVector3& p_linearVelocity, const RagdollDrive& p_drive);

		/**
		* Hands the skeleton over to a ragdoll that is not driven (see the overload above)
		* @param p_parts
		* @param p_linearVelocity (of every part at the start, world space)
		*/
		bool StartRagdoll(const std::vector<RagdollPart>& p_parts, const OvMaths::FVector3& p_linearVelocity);

		/**
		* Removes the ragdoll from the simulation and gives the skeleton back to the animation
		*/
		void StopRagdoll();

		/**
		* Returns true while a ragdoll drives the skeleton
		*/
		bool IsRagdoll() const;

		/**
		* Pushes the ragdoll's part that moves the given bone, or the nearest part above it
		* @param p_boneName
		* @param p_impulse (world space)
		*/
		bool AddRagdollImpulse(const std::string& p_boneName, const OvMaths::FVector3& p_impulse);

		/**
		* Returns true while a driven ragdoll moves the skeleton
		*/
		bool IsRagdollDriven() const;

		/**
		* Has the targets of a driven ragdoll go on as they were going, for this frame, rather than be taken from the pose: for
		* a pose that a script sets less often than the frames are drawn, in those where it has not set it. Sent again as it
		* was, it would stop the parts, which would have twice the way to go in the next one
		* @return false without a driven ragdoll
		*/
		bool KeepRagdollTargets();

		/**
		* Sets how hard a driven ragdoll's joints turn its parts towards the pose, from 0 (limp) to 1 (stiff): every
		* part's, or, given a bone, the part that moves it (or the nearest part above it) and every part below that one.
		* Returns false without a ragdoll, or when no part moves the bone
		* @param p_strength
		* @param p_boneName
		*/
		bool SetRagdollStrength(float p_strength, const std::string& p_boneName = {});

		/**
		* Sets how hard a driven ragdoll's root is pulled towards where the animation has it, from 0 (free: the body
		* falls) to 1 (held). Returns false without a ragdoll
		* @param p_strength
		*/
		bool SetRagdollRootStrength(float p_strength);

		/**
		* Puts the ragdoll's parts on a collision layer: every part, or, given a bone, the part that moves it (or the
		* nearest part above it) and every part below that one. A ragdoll starts on the project's ragdoll layer. Returns
		* false without a ragdoll, or when no part moves the bone
		* @param p_layer (0 to 15, clamped)
		* @param p_boneName
		*/
		bool SetRagdollCollisionLayer(uint16_t p_layer, const std::string& p_boneName = {});

		/**
		* Leaves the joints of the ragdoll a share of their range, around the same middle: every part's, or, given a bone, the
		* one's of the part that moves it (or the nearest part above it) and of every part below that one. A ragdoll starts
		* with the whole of it. Returns false without a ragdoll, or when no part moves the bone
		* @param p_share (0 to 1, clamped)
		* @param p_boneName
		*/
		bool SetRagdollRange(float p_share, const std::string& p_boneName = {});

		/**
		* Has the ragdoll's part of a bone carry masses fixed to it, in place of those it carried: it weighs them too, its
		* centre of mass goes towards them, and it is as much harder to turn as they are far from it. None takes them all
		* away, and a ragdoll starts without any. Returns false without a ragdoll, or when no part has that very bone
		* @param p_boneName
		* @param p_loads (in the bone's space, in metres whatever the scale of the bone)
		*/
		bool SetRagdollLoads(const std::string& p_boneName, const std::vector<OvPhysics::Settings::RagdollLoad>& p_loads);

		/**
		* Sets how many times the solver goes over the ragdoll's joints at each step: over the velocities, then to bring the
		* joints back together and within their ranges. Returns false without a ragdoll
		* @param p_velocity (up to 255, 0 for the default: 30 when driven, else the world's)
		* @param p_position (up to 255, 0 for the default: 8 when driven, else the world's)
		*/
		bool SetRagdollIterations(uint32_t p_velocity, uint32_t p_position);

		/**
		* Returns the centre of mass of the ragdoll's parts (world space), or nothing without a ragdoll
		*/
		std::optional<OvMaths::FVector3> GetRagdollCenterOfMass() const;

		/**
		* Returns how fast the ragdoll's part that moves the given bone (or the nearest part above it) moves (world
		* space), or nothing without one
		* @param p_boneName
		*/
		std::optional<OvMaths::FVector3> GetRagdollPartVelocity(const std::string& p_boneName) const;

		/**
		* Returns how far a driven ragdoll's root stands from where the animation has it (world space), or nothing
		* without a driven ragdoll
		*/
		std::optional<OvMaths::FVector3> GetRagdollRootOffset() const;

		/**
		* Called each frame by the actor
		* @param p_deltaTime
		*/
		void OnUpdate(float p_deltaTime) override;

		/**
		* Called when the component or its actor is disabled: the ragdoll leaves the simulation
		*/
		void OnDisable() override;

		/**
		* Called when the component is destroyed
		*/
		void OnDestroy() override;

		/**
		* Serialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Deserialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Draw component inspector widgets
		* @param p_root
		*/
		virtual void OnInspector(OvUI::Internal::WidgetContainer& p_root) override;

	private:
		struct AnimationLayer
		{
			OvRendering::Resources::Model* animationSourceModel = nullptr;
			std::optional<uint32_t> animationIndex = std::nullopt;
			std::string deserializedAnimationName;
			float timeTicks = 0.0f;
			float speed = 1.0f;
			float weight = 1.0f;
			bool playing = true;
			bool looping = true;
			std::string maskRootName;
			Animation::BoneMap boneMap;

			// Runtime data, rebuilt whenever the model, the layer's animation source or its bone map changes.
			// retarget says, for each node of the rendered skeleton, which source node drives it (-1 when none, or
			// out of the mask) and how its keys are carried over (see Animation::Retarget); it is empty when the
			// source cannot play on the model, and retargetError says why.
			std::vector<std::string> animationNames;
			std::vector<Animation::RetargetNode> retarget;
			std::optional<std::string> retargetError;
		};

		// Per-layer data sampled once per pose evaluation, before blending the skeleton node by node
		struct ActiveLayerSample
		{
			const OvRendering::Animation::SkeletalAnimation* animation = nullptr;
			float sampleTime = 0.0f;
			float duration = 0.0f;
			float weight = 1.0f;
			bool looping = true;
			const std::vector<Animation::RetargetNode>* retarget = nullptr;
		};

		bool HasCompatibleModel() const;
		bool IsLayerCompatible(const AnimationLayer& p_layer) const;
		const OvRendering::Resources::Model* GetLayerAnimationModel(const AnimationLayer& p_layer) const;
		AnimationLayer* FindLayer(uint32_t p_layer);
		const AnimationLayer* FindLayer(uint32_t p_layer) const;
		void SyncWithModel();
		void RebuildRuntimeData(bool p_modelChanged = false);
		void RebuildLayerRuntimeData(AnimationLayer& p_layer);
		void ApplyLayerMask(AnimationLayer& p_layer) const;
		void ResolveLayerAnimation(AnimationLayer& p_layer);
		void MarkPoseDirty();
		void ResolveLocalPose() const;
		void ResolvePose() const;
		void ResolvePoseForDrawing() const;
		void EvaluatePose();
		void EvaluateDrivenPose();
		bool SampleNode(const ActiveLayerSample& p_sample, size_t p_nodeIndex, OvMaths::FVector3& p_position, OvMaths::FQuaternion& p_rotation, OvMaths::FVector3& p_scale) const;
		bool ConsumePoseEvaluationTime(float p_deltaTime, bool p_force);
		std::optional<uint32_t> GetNodeIndexFromBoneIndex(uint32_t p_boneIndex) const;
		int32_t FindRagdollPart(uint32_t p_nodeIndex) const;

		/**
		* Returns the ragdoll's part that moves a bone, or the nearest part above it, and every part below that one: every
		* part when the bone has no name, and none without a ragdoll or when no part moves the bone
		* @param p_boneName
		*/
		std::vector<size_t> FindRagdollParts(const std::string& p_boneName) const;
		void DriveRagdoll();
		void RecomputeBoneMatricesFromLocalPose();
		float GetAnimationDurationSeconds(uint32_t p_layer) const;
		void UpdatePlayback(AnimationLayer& p_layer, float p_deltaTime);
		void BuildLayerWidgets(OvUI::Internal::WidgetContainer& p_container);

	private:
		const OvRendering::Resources::Model* m_model = nullptr;

		float m_meshBoundsScale = 1.5f;
		float m_poseEvaluationRate = 60.0f;
		float m_poseEvaluationAccumulator = 0.0f;

		std::vector<AnimationLayer> m_layers;

		// An animator's layers, while it plays them in place of m_layers, and its last samples and layer weights
		bool m_driven = false;
		std::vector<AnimationLayer> m_drivenLayers;
		std::vector<DrivenSample> m_drivenSamples;
		std::vector<float> m_drivenWeights;

		// Reused across pose evaluations to keep them free of per-frame allocations
		std::vector<ActiveLayerSample> m_activeLayerSamples;
		std::vector<OvMaths::FVector3> m_drivenPositions;
		std::vector<OvMaths::FQuaternion> m_drivenRotations;
		std::vector<OvMaths::FVector3> m_drivenScales;
		std::vector<uint8_t> m_drivenTouched;

		uint64_t m_poseVersion = 0;
		bool m_manualPoseOverride = false;

		// The local pose is to be sampled again from the layers, and the skeleton to be worked out again from it
		bool m_poseDirty = false;
		bool m_skeletonDirty = false;
		uint64_t m_poseEvaluationCount = 0;
		uint64_t m_skeletonUpdateCount = 0;

		EUpdateMode m_updateMode = EUpdateMode::ALWAYS;

		// The local matrices the animation constraints set, over the pose, and the nodes that have one
		std::vector<OvMaths::FMatrix4> m_constraintPose;
		std::vector<uint8_t> m_constrainedNodes;
		std::vector<uint32_t> m_constrainedList;
		mutable bool m_drawnSinceUpdate = false;
		bool m_visibleLastFrame = true;

		std::vector<OvMaths::FMatrix4> m_localPose;
		std::vector<OvMaths::FMatrix4> m_globalPose;
		std::vector<OvMaths::FMatrix4> m_boneMatrices;
		std::vector<OvMaths::FMatrix4> m_boneMatricesTransposed;

		// The skin as the last ray met it, and the skeleton it is of, by its count: the next ray meets it as it is while the
		// pose stands. A model drawn without a pose has the skin of its own file
		Animation::PosedSkin m_posedSkin;
		std::optional<uint64_t> m_posedSkeleton;
		bool m_posedAtRest = false;

		// While set, the ragdoll's parts drive their nodes (m_ragdollPartByNode, -1 for the others) in place of the
		// animation, each with the world scale its joint had when the ragdoll started
		std::unique_ptr<OvPhysics::Entities::Ragdoll> m_ragdoll;
		std::vector<int32_t> m_ragdollPartByNode;
		std::vector<OvMaths::FVector3> m_ragdollPartScales;

		// A driven ragdoll's parts in order (their node, and the part each hangs from, -1 for the root), the pose as
		// the physics alone has it, and the pose the animation and the constraints ask, which the parts are driven to
		std::vector<uint32_t> m_ragdollNodeByPart;
		std::vector<int32_t> m_ragdollParentPart;
		std::vector<OvMaths::FMatrix4> m_ragdollPhysicsPose;
		std::vector<OvMaths::FMatrix4> m_ragdollTargetPose;

		// Whether the targets are left to go on in this frame
		bool m_ragdollTargetsKept = false;
	};

	template<>
	struct ComponentTraits<OvCore::ECS::Components::CSkinnedMeshRenderer>
	{
		static constexpr std::string_view Name = "class OvCore::ECS::Components::CSkinnedMeshRenderer";
	};
}
