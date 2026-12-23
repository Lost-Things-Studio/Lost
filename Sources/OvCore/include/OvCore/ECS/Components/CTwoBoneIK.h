/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <OvCore/Animation/TwoBoneIKSolver.h>

#include "AComponent.h"

namespace OvCore::SceneSystem { class Scene; }
namespace OvRendering::Animation { struct Skeleton; }

namespace OvCore::ECS::Components
{
	/**
	* Puts the tips of chains of two bones of its actor's skinned mesh on targets over the animation: a hand on a
	* weapon's grip, a foot on the ground, an arm reaching for a door (see Animation::TwoBoneIKSolver). Each chain is
	* named and has its own bones, target, hint and weights; the chains are solved one after the other, in the order
	* they were added, each from the pose the ones before left. A target or a hint is an actor (followed as it moves,
	* placed on its bone first when it rides one) or a point in the world. Applied by the scene once a frame, after
	* every script and every look at, before the spring bones and the bone attachments. The bones keep the animation's
	* pose underneath: the solve is put over it each frame and never drifts.
	*/
	class CTwoBoneIK : public AComponent
	{
	public:
		/**
		* A chain: its bones, what its tip goes to, what its mid bends towards, and how hard it follows
		*/
		struct Chain
		{
			std::string name;
			std::string tip;					// The bone put on the target (a hand)
			std::string mid;					// The bone that bends (an elbow); the tip's parent bone when empty
			std::string root;					// The bone that turns the chain (an upper arm); the mid's parent bone when empty

			uint64_t targetGUID = 0;			// The actor followed, or 0
			std::optional<OvMaths::FVector3> targetPosition;		// Else a point in the world
			std::optional<OvMaths::FQuaternion> targetRotation;		// The point's rotation, to turn the tip to
			OvMaths::FVector3 positionOffset;	// Added to the target, in its axes (metres, not scaled)
			OvMaths::FQuaternion rotationOffset = OvMaths::FQuaternion::Identity;	// After the target's rotation

			uint64_t hintGUID = 0;				// The actor the mid bends towards, or 0
			std::optional<OvMaths::FVector3> hintPosition;		// Else a point in the world; with neither, the animation's bend

			std::optional<OvMaths::FVector3> hingeAxis;			// The axis the mid turns about, in its own axes; without it, the animation's bend
			std::optional<OvMaths::FQuaternion> hingeRest;		// The mid's rotation in the root's axes its hinge turns it from; without it, the pose's

			Animation::TwoBoneIKSettings settings;
			float fadeTime = 0.2f;				// Seconds for the weight to go from 0 to 1, or back
			bool enabled = true;
		};

		/**
		* How a chain did on the last frame it was applied
		*/
		struct ChainStatus
		{
			float currentWeight = 0.0f;			// The weight as it fades towards the chain's
			float reachError = 0.0f;			// Metres in the world from the solved tip to its goal
			Animation::ETwoBoneIKState state = Animation::ETwoBoneIKState::IDLE;
			std::optional<std::string> error;	// Why the chain could not be solved
		};

		/**
		* Constructor
		* @param p_owner
		*/
		CTwoBoneIK(ECS::Actor& p_owner);

		/**
		* Returns the name of the component
		*/
		std::string GetName() override;

		/**
		* Returns the type name of the component
		*/
		virtual std::string GetTypeName() override;

		/**
		* Adds a chain at the end, or replaces the chain of that name where it stands (it keeps its current weight).
		* Weights are kept within 0 and 1, the softness within 0 and 0.5, the fade time above 0; a hinge axis of no length
		* is none, and so is a hinge's rest
		* @param p_chain
		*/
		void SetChain(const Chain& p_chain);

		/**
		* Removes a chain, returning false when there is none of that name
		* @param p_name
		*/
		bool RemoveChain(const std::string& p_name);

		/**
		* Returns the chains, in the order they are solved
		*/
		const std::vector<Chain>& GetChains() const;

		/**
		* Returns a chain by name
		* @param p_name
		*/
		const Chain* FindChain(const std::string& p_name) const;

		/**
		* Makes a chain follow an actor (nullptr for none). Returns false when there is no chain of that name
		* @param p_name
		* @param p_target
		*/
		bool SetChainTarget(const std::string& p_name, ECS::Actor* p_target);

		/**
		* Sends a chain to a point in the world, and its tip to a rotation if one is given. Returns false when there is
		* no chain of that name
		* @param p_name
		* @param p_position
		* @param p_rotation
		*/
		bool SetChainTargetPosition(const std::string& p_name, const OvMaths::FVector3& p_position, const std::optional<OvMaths::FQuaternion>& p_rotation = std::nullopt);

		/**
		* Sets what is added to a chain's target: a position in its axes and a rotation after its own.
		* Returns false when there is no chain of that name
		* @param p_name
		* @param p_position
		* @param p_rotation
		*/
		bool SetChainTargetOffset(const std::string& p_name, const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation = OvMaths::FQuaternion::Identity);

		/**
		* Takes a chain's target away: it fades back to the animation.
		* Returns false when there is no chain of that name
		* @param p_name
		*/
		bool ClearChainTarget(const std::string& p_name);

		/**
		* Makes a chain's mid bend towards an actor (nullptr for none).
		* Returns false when there is no chain of that name
		* @param p_name
		* @param p_hint
		*/
		bool SetChainHint(const std::string& p_name, ECS::Actor* p_hint);

		/**
		* Makes a chain's mid bend towards a point in the world. Returns false when there is no chain of that name
		* @param p_name
		* @param p_position
		*/
		bool SetChainHintPosition(const std::string& p_name, const OvMaths::FVector3& p_position);

		/**
		* Takes a chain's hint away: it bends as the animation does. Returns false when there is no chain of that name
		* @param p_name
		*/
		bool ClearChainHint(const std::string& p_name);

		/**
		* Sets the weight a chain fades to (0 to 1). Returns false when there is no chain of that name
		* @param p_name
		* @param p_weight
		*/
		bool SetChainWeight(const std::string& p_name, float p_weight);

		/**
		* Returns how a chain did on the last frame (nothing for an unknown chain)
		* @param p_name
		*/
		std::optional<ChainStatus> GetChainStatus(const std::string& p_name) const;

		/**
		* Returns why the component could not work (no skinned mesh), or nothing; each chain has its own error
		*/
		const std::optional<std::string>& GetError() const;

		/**
		* Puts each chain's weight straight to what it fades to, and forgets the last goals and bend axes
		*/
		void Reset();

		/**
		* Solves the chains and turns their bones: called by the scene once a frame
		* @param p_scene
		* @param p_deltaTime
		*/
		void Apply(SceneSystem::Scene& p_scene, float p_deltaTime);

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
		* Defines how the component should be drawn in the inspector
		* @param p_root
		*/
		virtual void OnInspector(OvUI::Internal::WidgetContainer& p_root) override;

	private:
		// What a chain carries from frame to frame, beside its settings
		struct Runtime
		{
			ChainStatus status;
			std::optional<OvMaths::FVector3> lastGoal;			// In the model's space: a chain that loses its target fades out from there
			std::optional<OvMaths::FQuaternion> lastGoalRotation;
			std::optional<OvMaths::FVector3> lastHint;
			std::optional<OvMaths::FVector3> bendAxis;			// The last solve's, in the model's space
		};

		Chain* EditChain(const std::string& p_name);
		static Chain Sanitize(Chain p_chain);
		void SolveChain(SceneSystem::Scene& p_scene, class CSkinnedMeshRenderer& p_renderer, const OvRendering::Animation::Skeleton& p_skeleton, const Chain& p_chain, Runtime& p_runtime, float p_deltaTime);
		void BuildWidgets(OvUI::Internal::WidgetContainer& p_container);

	private:
		std::vector<Chain> m_chains;
		std::vector<Runtime> m_runtimes;		// One for each chain, in the same order
		std::optional<std::string> m_error;
	};

	template<>
	struct ComponentTraits<OvCore::ECS::Components::CTwoBoneIK>
	{
		static constexpr std::string_view Name = "class OvCore::ECS::Components::CTwoBoneIK";
	};

	/**
	* Returns the name a chain's state is written as (IDLE, REACHED, OUT_OF_REACH, DEGENERATE)
	* @param p_state
	*/
	const char* ToString(Animation::ETwoBoneIKState p_state);
}
