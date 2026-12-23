/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <format>
#include <memory>

#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/ECS/Components/CTwoBoneIK.h>
#include <OvCore/Helpers/GUIDrawer.h>
#include <OvCore/Helpers/Serializer.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvRendering/Animation/SkeletalData.h>
#include <OvUI/Plugins/DataDispatcher.h>
#include <OvUI/Styling/Style.h>
#include <OvUI/Widgets/Buttons/Button.h>
#include <OvUI/Widgets/Layout/Columns.h>
#include <OvUI/Widgets/Layout/Group.h>
#include <OvUI/Widgets/Layout/TreeNode.h>
#include <OvUI/Widgets/Texts/TextColored.h>

namespace
{
	using OvMaths::FQuaternion;
	using OvMaths::FVector3;
	using OvCore::Animation::ETwoBoneIKState;

	FVector3 ToModelSpace(const OvCore::ECS::Components::CTransform& p_transform, const FVector3& p_world)
	{
		const FVector3 scale = p_transform.GetWorldScale();
		const FVector3 local = FQuaternion::Conjugate(p_transform.GetWorldRotation()) * (p_world - p_transform.GetWorldPosition());

		return {
			std::abs(scale.x) > 0.000001f ? local.x / scale.x : 0.0f,
			std::abs(scale.y) > 0.000001f ? local.y / scale.y : 0.0f,
			std::abs(scale.z) > 0.000001f ? local.z / scale.z : 0.0f
		};
	}

	// How long a metre of the model's space is in the world, taken evenly over the three axes
	float WorldScale(const OvCore::ECS::Components::CTransform& p_transform)
	{
		const FVector3 scale = p_transform.GetWorldScale();
		return (std::abs(scale.x) + std::abs(scale.y) + std::abs(scale.z)) / 3.0f;
	}

	uint64_t ParseGUID(const tinyxml2::XMLElement* p_element)
	{
		const char* text = p_element ? p_element->GetText() : nullptr;
		if (!text)
		{
			return 0;
		}

		std::string_view value{ text };
		const size_t first = value.find_first_not_of(" \t\r\n");
		if (first == std::string_view::npos)
		{
			return 0;
		}
		value = value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);

		uint64_t guid = 0;
		return std::from_chars(value.data(), value.data() + value.size(), guid).ec == std::errc{} ? guid : 0;
	}

	void SerializeActor(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLElement* p_node, const char* p_name, uint64_t p_guid)
	{
		// Saved as an actor reference, so that an instance of a prefab points at its own
		tinyxml2::XMLElement* element = p_doc.NewElement(p_name);
		element->SetAttribute("type", "actor");
		element->SetText(std::to_string(p_guid).c_str());
		p_node->InsertEndChild(element);
	}

	std::optional<uint32_t> FindBone(const OvRendering::Animation::Skeleton& p_skeleton, const std::string& p_name)
	{
		const auto bone = p_skeleton.FindBoneIndex(p_name);
		return bone && *bone < p_skeleton.bones.size() && p_skeleton.bones[*bone].nodeIndex < p_skeleton.nodes.size() ? bone : std::nullopt;
	}

	// The nearest bone above a bone: nodes that are not bones are passed over
	std::optional<uint32_t> ParentBone(const OvRendering::Animation::Skeleton& p_skeleton, uint32_t p_bone)
	{
		size_t steps = 0;
		for (int32_t node = p_skeleton.nodes[p_skeleton.bones[p_bone].nodeIndex].parentIndex; node >= 0 && steps <= p_skeleton.nodes.size(); node = p_skeleton.nodes[static_cast<size_t>(node)].parentIndex, ++steps)
		{
			if (const auto bone = FindBone(p_skeleton, p_skeleton.nodes[static_cast<size_t>(node)].name))
			{
				return bone;
			}
		}

		return std::nullopt;
	}

	bool HangsUnder(const OvRendering::Animation::Skeleton& p_skeleton, uint32_t p_bone, uint32_t p_ancestor)
	{
		const uint32_t ancestorNode = p_skeleton.bones[p_ancestor].nodeIndex;
		size_t steps = 0;
		for (int32_t node = p_skeleton.nodes[p_skeleton.bones[p_bone].nodeIndex].parentIndex; node >= 0 && steps <= p_skeleton.nodes.size(); node = p_skeleton.nodes[static_cast<size_t>(node)].parentIndex, ++steps)
		{
			if (static_cast<uint32_t>(node) == ancestorNode)
			{
				return true;
			}
		}

		return false;
	}

	// The global rotation of the node a bone hangs from (none at the top of the skeleton)
	FQuaternion ParentRotation(const OvCore::ECS::Components::CSkinnedMeshRenderer& p_renderer, const OvRendering::Animation::Skeleton& p_skeleton, uint32_t p_bone)
	{
		const int32_t parent = p_skeleton.nodes[p_skeleton.bones[p_bone].nodeIndex].parentIndex;

		FVector3 position;
		FQuaternion rotation = FQuaternion::Identity;
		FVector3 scale;

		if (parent < 0 || !p_renderer.GetNodeGlobalTransform(static_cast<uint32_t>(parent), position, rotation, scale))
		{
			return FQuaternion::Identity;
		}

		return rotation;
	}
}

const char* OvCore::ECS::Components::ToString(Animation::ETwoBoneIKState p_state)
{
	switch (p_state)
	{
	case ETwoBoneIKState::REACHED: return "REACHED";
	case ETwoBoneIKState::OUT_OF_REACH: return "OUT_OF_REACH";
	case ETwoBoneIKState::DEGENERATE: return "DEGENERATE";
	default: return "IDLE";
	}
}

OvCore::ECS::Components::CTwoBoneIK::CTwoBoneIK(ECS::Actor& p_owner) : AComponent(p_owner)
{
}

std::string OvCore::ECS::Components::CTwoBoneIK::GetName()
{
	return "Two Bone IK";
}

std::string OvCore::ECS::Components::CTwoBoneIK::GetTypeName()
{
	return std::string{ ComponentTraits<CTwoBoneIK>::Name };
}

OvCore::ECS::Components::CTwoBoneIK::Chain OvCore::ECS::Components::CTwoBoneIK::Sanitize(Chain p_chain)
{
	const auto unit = [](float p_value, float p_max) { return std::isfinite(p_value) ? std::clamp(p_value, 0.0f, p_max) : 0.0f; };

	p_chain.settings.weight = unit(p_chain.settings.weight, 1.0f);
	p_chain.settings.positionWeight = unit(p_chain.settings.positionWeight, 1.0f);
	p_chain.settings.rotationWeight = unit(p_chain.settings.rotationWeight, 1.0f);
	p_chain.settings.hintWeight = unit(p_chain.settings.hintWeight, 1.0f);
	p_chain.settings.softness = unit(p_chain.settings.softness, 0.5f);
	p_chain.fadeTime = std::isfinite(p_chain.fadeTime) ? std::max(p_chain.fadeTime, 0.0f) : 0.0f;

	if (p_chain.hingeAxis)
	{
		const float length = FVector3::Length(*p_chain.hingeAxis);
		p_chain.hingeAxis = std::isfinite(length) && length > 0.000001f ? std::optional{ *p_chain.hingeAxis / length } : std::nullopt;
	}

	if (p_chain.hingeRest)
	{
		const float length = FQuaternion::Length(*p_chain.hingeRest);

		if (!std::isfinite(length) || length <= 0.000001f)
		{
			p_chain.hingeRest.reset();
		}
		// One that is a rounding away from unit length is left: a file is written again as it was read
		else if (std::abs(length - 1.0f) > 0.00001f)
		{
			p_chain.hingeRest = *p_chain.hingeRest / length;
		}
	}

	if (FQuaternion::Length(p_chain.rotationOffset) < 0.000001f)
	{
		p_chain.rotationOffset = FQuaternion::Identity;
	}
	p_chain.rotationOffset = FQuaternion::Normalize(p_chain.rotationOffset);

	if (p_chain.targetRotation && FQuaternion::Length(*p_chain.targetRotation) > 0.000001f)
	{
		p_chain.targetRotation = FQuaternion::Normalize(*p_chain.targetRotation);
	}
	else
	{
		p_chain.targetRotation.reset();
	}

	return p_chain;
}

void OvCore::ECS::Components::CTwoBoneIK::SetChain(const Chain& p_chain)
{
	Chain chain = Sanitize(p_chain);

	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		if (m_chains[i].name == chain.name)
		{
			// Other bones bend in another plane: the last one is no guide
			if (m_chains[i].tip != chain.tip || m_chains[i].mid != chain.mid || m_chains[i].root != chain.root)
			{
				m_runtimes[i].bendAxis.reset();
			}

			m_chains[i] = std::move(chain);
			return;
		}
	}

	m_chains.push_back(std::move(chain));
	m_runtimes.emplace_back();
}

bool OvCore::ECS::Components::CTwoBoneIK::RemoveChain(const std::string& p_name)
{
	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		if (m_chains[i].name == p_name)
		{
			m_chains.erase(m_chains.begin() + static_cast<std::ptrdiff_t>(i));
			m_runtimes.erase(m_runtimes.begin() + static_cast<std::ptrdiff_t>(i));
			return true;
		}
	}

	return false;
}

const std::vector<OvCore::ECS::Components::CTwoBoneIK::Chain>& OvCore::ECS::Components::CTwoBoneIK::GetChains() const
{
	return m_chains;
}

const OvCore::ECS::Components::CTwoBoneIK::Chain* OvCore::ECS::Components::CTwoBoneIK::FindChain(const std::string& p_name) const
{
	const auto found = std::find_if(m_chains.begin(), m_chains.end(), [&](const Chain& p_chain) { return p_chain.name == p_name; });
	return found != m_chains.end() ? &*found : nullptr;
}

OvCore::ECS::Components::CTwoBoneIK::Chain* OvCore::ECS::Components::CTwoBoneIK::EditChain(const std::string& p_name)
{
	const auto found = std::find_if(m_chains.begin(), m_chains.end(), [&](const Chain& p_chain) { return p_chain.name == p_name; });
	return found != m_chains.end() ? &*found : nullptr;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainTarget(const std::string& p_name, ECS::Actor* p_target)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	chain->targetGUID = p_target ? p_target->GetGUID() : 0;
	chain->targetPosition.reset();
	chain->targetRotation.reset();
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainTargetPosition(const std::string& p_name, const FVector3& p_position, const std::optional<FQuaternion>& p_rotation)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	Chain changed = *chain;
	changed.targetGUID = 0;
	changed.targetPosition = p_position;
	changed.targetRotation = p_rotation;
	*chain = Sanitize(changed);
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainTargetOffset(const std::string& p_name, const FVector3& p_position, const FQuaternion& p_rotation)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	Chain changed = *chain;
	changed.positionOffset = p_position;
	changed.rotationOffset = p_rotation;
	*chain = Sanitize(changed);
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::ClearChainTarget(const std::string& p_name)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	chain->targetGUID = 0;
	chain->targetPosition.reset();
	chain->targetRotation.reset();
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainHint(const std::string& p_name, ECS::Actor* p_hint)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	chain->hintGUID = p_hint ? p_hint->GetGUID() : 0;
	chain->hintPosition.reset();
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainHintPosition(const std::string& p_name, const FVector3& p_position)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	chain->hintGUID = 0;
	chain->hintPosition = p_position;
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::ClearChainHint(const std::string& p_name)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	chain->hintGUID = 0;
	chain->hintPosition.reset();
	return true;
}

bool OvCore::ECS::Components::CTwoBoneIK::SetChainWeight(const std::string& p_name, float p_weight)
{
	auto* chain = EditChain(p_name);
	if (!chain)
	{
		return false;
	}

	Chain changed = *chain;
	changed.settings.weight = p_weight;
	*chain = Sanitize(changed);
	return true;
}

std::optional<OvCore::ECS::Components::CTwoBoneIK::ChainStatus> OvCore::ECS::Components::CTwoBoneIK::GetChainStatus(const std::string& p_name) const
{
	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		if (m_chains[i].name == p_name)
		{
			return m_runtimes[i].status;
		}
	}

	return std::nullopt;
}

const std::optional<std::string>& OvCore::ECS::Components::CTwoBoneIK::GetError() const
{
	return m_error;
}

void OvCore::ECS::Components::CTwoBoneIK::Reset()
{
	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		const Chain& chain = m_chains[i];
		const bool hasTarget = chain.targetGUID != 0 || chain.targetPosition.has_value();
		m_runtimes[i] = Runtime{};
		m_runtimes[i].status.currentWeight = chain.enabled && hasTarget ? chain.settings.weight : 0.0f;
	}
}

void OvCore::ECS::Components::CTwoBoneIK::Apply(SceneSystem::Scene& p_scene, float p_deltaTime)
{
	m_error.reset();

	auto* renderer = owner.GetComponent<CSkinnedMeshRenderer>();
	const auto* skeleton = renderer ? renderer->GetSkeleton() : nullptr;

	if (!skeleton || !skeleton->IsValid())
	{
		m_error = "no skinned mesh on the actor";
		for (auto& runtime : m_runtimes)
		{
			runtime.status.state = ETwoBoneIKState::IDLE;
		}
		return;
	}

	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		SolveChain(p_scene, *renderer, *skeleton, m_chains[i], m_runtimes[i], p_deltaTime);
	}
}

void OvCore::ECS::Components::CTwoBoneIK::SolveChain(
	SceneSystem::Scene& p_scene,
	CSkinnedMeshRenderer& p_renderer,
	const OvRendering::Animation::Skeleton& p_skeleton,
	const Chain& p_chain,
	Runtime& p_runtime,
	float p_deltaTime)
{
	ChainStatus& status = p_runtime.status;
	status.error.reset();
	status.state = ETwoBoneIKState::IDLE;
	status.reachError = 0.0f;

	// The bones: the tip, then the bones above it
	if (p_chain.tip.empty())
	{
		status.error = "no tip bone";
		return;
	}

	const auto tip = FindBone(p_skeleton, p_chain.tip);
	if (!tip)
	{
		status.error = std::format("no bone '{}'", p_chain.tip);
		return;
	}

	const auto pick = [&](const std::string& p_name, uint32_t p_below, const char* p_role) -> std::optional<uint32_t>
	{
		const char* below = p_skeleton.bones[p_below].name.c_str();

		if (p_name.empty())
		{
			const auto parent = ParentBone(p_skeleton, p_below);
			if (!parent)
			{
				status.error = std::format("'{}' has no bone above it to be the {}", below, p_role);
			}
			return parent;
		}

		const auto bone = FindBone(p_skeleton, p_name);
		if (!bone)
		{
			status.error = std::format("no bone '{}'", p_name);
			return std::nullopt;
		}

		if (!HangsUnder(p_skeleton, p_below, *bone))
		{
			status.error = std::format("'{}' does not hang under '{}': the bones must make a chain", below, p_name);
			return std::nullopt;
		}

		return bone;
	};

	const auto mid = pick(p_chain.mid, *tip, "mid");
	if (!mid)
	{
		return;
	}

	const auto root = pick(p_chain.root, *mid, "root");
	if (!root)
	{
		return;
	}

	const auto& transform = owner.transform;
	const FQuaternion ownerRotation = transform.GetWorldRotation();

	// The goal, where the target is now: an actor riding a bone is placed on it first
	bool hasTarget = false;
	if (p_chain.targetGUID != 0)
	{
		if (auto* target = p_scene.FindActorByGUID(p_chain.targetGUID))
		{
			p_scene.PlaceBoneAttachments(*target);
			const FQuaternion rotation = target->transform.GetWorldRotation();
			p_runtime.lastGoal = ToModelSpace(transform, target->transform.GetWorldPosition() + rotation * p_chain.positionOffset);
			p_runtime.lastGoalRotation = FQuaternion::Normalize(FQuaternion::Conjugate(ownerRotation) * (rotation * p_chain.rotationOffset));
			hasTarget = true;
		}
		else
		{
			status.error = "the target actor is gone";
		}
	}
	else if (p_chain.targetPosition)
	{
		const FQuaternion rotation = p_chain.targetRotation.value_or(FQuaternion::Identity);
		p_runtime.lastGoal = ToModelSpace(transform, *p_chain.targetPosition + rotation * p_chain.positionOffset);
		p_runtime.lastGoalRotation.reset();
		if (p_chain.targetRotation)
		{
			p_runtime.lastGoalRotation = FQuaternion::Normalize(FQuaternion::Conjugate(ownerRotation) * (*p_chain.targetRotation * p_chain.rotationOffset));
		}
		hasTarget = true;
	}

	// The hint, where it is now
	p_runtime.lastHint.reset();
	if (p_chain.hintGUID != 0)
	{
		if (auto* hint = p_scene.FindActorByGUID(p_chain.hintGUID))
		{
			p_scene.PlaceBoneAttachments(*hint);
			p_runtime.lastHint = ToModelSpace(transform, hint->transform.GetWorldPosition());
		}
		else if (!status.error)
		{
			status.error = "the hint actor is gone";
		}
	}
	else if (p_chain.hintPosition)
	{
		p_runtime.lastHint = ToModelSpace(transform, *p_chain.hintPosition);
	}

	// The weight fades towards the chain's while it has a target, towards 0 without
	const float wanted = p_chain.enabled && hasTarget ? p_chain.settings.weight : 0.0f;
	if (p_deltaTime > 0.0f)
	{
		const float step = p_chain.fadeTime > 0.0f ? p_deltaTime / p_chain.fadeTime : 1.0f;
		status.currentWeight = status.currentWeight < wanted ?
			std::min(status.currentWeight + step, wanted) :
			std::max(status.currentWeight - step, wanted);
	}

	if (status.currentWeight <= 0.0f || !p_runtime.lastGoal)
	{
		return;
	}

	// The pose as the clips, the scripts and the constraints before this one left it
	const auto rootPosition = p_renderer.GetBoneGlobalPosition(*root);
	const auto midPosition = p_renderer.GetBoneGlobalPosition(*mid);
	const auto tipPosition = p_renderer.GetBoneGlobalPosition(*tip);
	const auto rootRotation = p_renderer.GetBoneGlobalRotation(*root);
	const auto midRotation = p_renderer.GetBoneGlobalRotation(*mid);
	const auto tipRotation = p_renderer.GetBoneGlobalRotation(*tip);

	if (!rootPosition || !midPosition || !tipPosition || !rootRotation || !midRotation || !tipRotation)
	{
		return;
	}

	// Read before any bone is turned: turning one works the skeleton out again
	const FQuaternion rootParent = ParentRotation(p_renderer, p_skeleton, *root);
	const FQuaternion midParent = ParentRotation(p_renderer, p_skeleton, *mid);
	const FQuaternion tipParent = ParentRotation(p_renderer, p_skeleton, *tip);

	Animation::TwoBoneIKInput input;
	input.rootPosition = *rootPosition;
	input.midPosition = *midPosition;
	input.tipPosition = *tipPosition;
	input.rootRotation = *rootRotation;
	input.midRotation = *midRotation;
	input.tipRotation = *tipRotation;
	input.targetPosition = *p_runtime.lastGoal;
	input.targetRotation = p_runtime.lastGoalRotation;
	input.hintPosition = p_runtime.lastHint;
	input.fallbackAxis = p_runtime.bendAxis;
	input.hingeAxis = p_chain.hingeAxis;
	input.hingeRest = p_chain.hingeRest;

	Animation::TwoBoneIKSettings settings = p_chain.settings;
	settings.weight = status.currentWeight;

	const auto result = Animation::TwoBoneIKSolver::Solve(input, settings);
	status.state = result.state;
	status.reachError = result.reachError * WorldScale(transform);

	if (result.state != ETwoBoneIKState::REACHED && result.state != ETwoBoneIKState::OUT_OF_REACH)
	{
		return;
	}

	p_runtime.bendAxis = result.bendAxis;

	// Each bone's new rotation over its parent as the bones above it turned: what hangs between the root and the
	// mid (or the mid and the tip) turns with the bone above it
	const FQuaternion rootTurn = result.rootRotation * FQuaternion::Inverse(*rootRotation);
	const FQuaternion midTurn = result.midRotation * FQuaternion::Inverse(*midRotation);

	p_renderer.SetConstraintRotation(*root, FQuaternion::Inverse(rootParent) * result.rootRotation);
	p_renderer.SetConstraintRotation(*mid, FQuaternion::Inverse(rootTurn * midParent) * result.midRotation);

	// The tip keeps its own turn unless it is sent to the target's
	if (p_runtime.lastGoalRotation && p_chain.settings.rotationWeight > 0.0f)
	{
		p_renderer.SetConstraintRotation(*tip, FQuaternion::Inverse(midTurn * tipParent) * result.tipRotation);
	}
}

void OvCore::ECS::Components::CTwoBoneIK::OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
	using OvCore::Helpers::Serializer;

	tinyxml2::XMLNode* chainsNode = p_doc.NewElement("chains");
	p_node->InsertEndChild(chainsNode);

	for (const auto& chain : m_chains)
	{
		tinyxml2::XMLElement* chainNode = p_doc.NewElement("chain");
		chainNode->SetAttribute("name", chain.name.c_str());
		chainNode->SetAttribute("tip", chain.tip.c_str());
		chainNode->SetAttribute("mid", chain.mid.c_str());
		chainNode->SetAttribute("root", chain.root.c_str());
		chainNode->SetAttribute("enabled", chain.enabled);
		chainNode->SetAttribute("weight", chain.settings.weight);
		chainNode->SetAttribute("position_weight", chain.settings.positionWeight);
		chainNode->SetAttribute("rotation_weight", chain.settings.rotationWeight);
		chainNode->SetAttribute("hint_weight", chain.settings.hintWeight);
		chainNode->SetAttribute("softness", chain.settings.softness);
		chainNode->SetAttribute("fade_time", chain.fadeTime);
		chainsNode->InsertEndChild(chainNode);

		if (chain.targetGUID != 0)
		{
			SerializeActor(p_doc, chainNode, "target", chain.targetGUID);
		}
		else if (chain.targetPosition)
		{
			Serializer::SerializeVec3(p_doc, chainNode, "target_position", *chain.targetPosition);
			if (chain.targetRotation)
			{
				Serializer::SerializeQuat(p_doc, chainNode, "target_rotation", *chain.targetRotation);
			}
		}

		Serializer::SerializeVec3(p_doc, chainNode, "position_offset", chain.positionOffset);
		Serializer::SerializeQuat(p_doc, chainNode, "rotation_offset", chain.rotationOffset);

		if (chain.hintGUID != 0)
		{
			SerializeActor(p_doc, chainNode, "hint", chain.hintGUID);
		}
		else if (chain.hintPosition)
		{
			Serializer::SerializeVec3(p_doc, chainNode, "hint_position", *chain.hintPosition);
		}

		if (chain.hingeAxis)
		{
			Serializer::SerializeVec3(p_doc, chainNode, "hinge_axis", *chain.hingeAxis);
		}

		if (chain.hingeRest)
		{
			Serializer::SerializeQuat(p_doc, chainNode, "hinge_rest", *chain.hingeRest);
		}
	}
}

void OvCore::ECS::Components::CTwoBoneIK::OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
	using OvCore::Helpers::Serializer;

	const auto text = [](const tinyxml2::XMLElement* p_element, const char* p_name)
	{
		const char* value = p_element->Attribute(p_name);
		return value ? std::string{ value } : std::string{};
	};

	m_chains.clear();
	m_runtimes.clear();

	tinyxml2::XMLElement* chainsNode = p_node->FirstChildElement("chains");
	for (auto chainNode = chainsNode ? chainsNode->FirstChildElement("chain") : nullptr; chainNode; chainNode = chainNode->NextSiblingElement("chain"))
	{
		Chain chain;
		chain.name = text(chainNode, "name");
		chain.tip = text(chainNode, "tip");
		chain.mid = text(chainNode, "mid");
		chain.root = text(chainNode, "root");
		chain.enabled = chainNode->BoolAttribute("enabled", true);
		chain.settings.weight = chainNode->FloatAttribute("weight", 1.0f);
		chain.settings.positionWeight = chainNode->FloatAttribute("position_weight", 1.0f);
		chain.settings.rotationWeight = chainNode->FloatAttribute("rotation_weight", 1.0f);
		chain.settings.hintWeight = chainNode->FloatAttribute("hint_weight", 1.0f);
		chain.settings.softness = chainNode->FloatAttribute("softness", 0.0f);
		chain.fadeTime = chainNode->FloatAttribute("fade_time", 0.2f);

		chain.targetGUID = ParseGUID(chainNode->FirstChildElement("target"));
		if (chain.targetGUID == 0 && chainNode->FirstChildElement("target_position"))
		{
			FVector3 position;
			Serializer::DeserializeVec3(p_doc, chainNode, "target_position", position);
			chain.targetPosition = position;

			if (chainNode->FirstChildElement("target_rotation"))
			{
				FQuaternion rotation;
				Serializer::DeserializeQuat(p_doc, chainNode, "target_rotation", rotation);
				chain.targetRotation = rotation;
			}
		}

		Serializer::DeserializeVec3(p_doc, chainNode, "position_offset", chain.positionOffset);
		Serializer::DeserializeQuat(p_doc, chainNode, "rotation_offset", chain.rotationOffset);

		chain.hintGUID = ParseGUID(chainNode->FirstChildElement("hint"));
		if (chain.hintGUID == 0 && chainNode->FirstChildElement("hint_position"))
		{
			FVector3 position;
			Serializer::DeserializeVec3(p_doc, chainNode, "hint_position", position);
			chain.hintPosition = position;
		}

		if (chainNode->FirstChildElement("hinge_axis"))
		{
			FVector3 axis;
			Serializer::DeserializeVec3(p_doc, chainNode, "hinge_axis", axis);
			chain.hingeAxis = axis;
		}

		if (chainNode->FirstChildElement("hinge_rest"))
		{
			FQuaternion rest;
			Serializer::DeserializeQuat(p_doc, chainNode, "hinge_rest", rest);
			chain.hingeRest = rest;
		}

		// A name read twice keeps the first chain
		if (!chain.name.empty() && !FindChain(chain.name))
		{
			m_chains.push_back(Sanitize(chain));
			m_runtimes.emplace_back();
		}
	}

	// A chain read from a file starts at its weight rather than fading in
	Reset();
}

void OvCore::ECS::Components::CTwoBoneIK::OnInspector(OvUI::Internal::WidgetContainer& p_root)
{
	auto& status = p_root.CreateWidget<OvUI::Widgets::Texts::TextColored>();
	status.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([this, &status]
	{
		status.color = m_error ? OVUI_STYLE(Danger) : OVUI_STYLE(TextDisabled);
		return m_error ? *m_error : std::format("{} chain{}", m_chains.size(), m_chains.size() == 1 ? "" : "s");
	});

	// The chains live in their own container, rebuilt in place when one is added or removed
	auto& list = p_root.CreateWidget<OvUI::Widgets::Layout::Group>();
	list.fullWidth = true;
	BuildWidgets(list);
}

void OvCore::ECS::Components::CTwoBoneIK::BuildWidgets(OvUI::Internal::WidgetContainer& p_container)
{
	using namespace OvCore::Helpers;

	for (auto& widget : p_container.GetWidgets())
	{
		widget.first->Destroy();
	}

	for (size_t i = 0; i < m_chains.size(); ++i)
	{
		auto& node = p_container.CreateWidget<OvUI::Widgets::Layout::TreeNode>("Chain: " + m_chains[i].name);
		node.SetID("two_bone_ik_node_" + std::to_string(i));
		auto& columns = node.CreateWidget<OvUI::Widgets::Layout::Columns<2>>();
		columns.SetID("two_bone_ik_" + std::to_string(i));
		columns.widths[0] = 200 * OVUI_SCALE;

		// Every edit goes through SetChain, which keeps the values within their bounds
		const auto edit = [this, i](auto p_change)
		{
			if (i < m_chains.size())
			{
				Chain chain = m_chains[i];
				p_change(chain);
				SetChain(chain);
			}
		};

		const auto bone = [this, i, &columns, edit](const std::string& p_label, std::string Chain::* p_field)
		{
			GUIDrawer::DrawString(columns, p_label,
				[this, i, p_field] { return i < m_chains.size() ? m_chains[i].*p_field : std::string{}; },
				[edit, p_field](std::string p_value) { edit([&](Chain& p_chain) { p_chain.*p_field = p_value; }); });
		};

		const auto number = [this, i, &columns, edit](const std::string& p_label, float Animation::TwoBoneIKSettings::* p_field, float p_max)
		{
			GUIDrawer::DrawScalar<float>(columns, p_label,
				[this, i, p_field] { return i < m_chains.size() ? m_chains[i].settings.*p_field : 0.0f; },
				[edit, p_field](float p_value) { edit([&](Chain& p_chain) { p_chain.settings.*p_field = p_value; }); },
				0.01f, 0.0f, p_max);
		};

		bone("Tip", &Chain::tip);
		bone("Mid", &Chain::mid);
		bone("Root", &Chain::root);

		GUIDrawer::DrawActor(columns, "Target",
			[this, i] { return i < m_chains.size() ? m_chains[i].targetGUID : uint64_t{ 0 }; },
			[edit](uint64_t p_guid) { edit([&](Chain& p_chain) { p_chain.targetGUID = p_guid; p_chain.targetPosition.reset(); p_chain.targetRotation.reset(); }); });
		GUIDrawer::DrawVec3(columns, "Position Offset",
			[this, i] { return i < m_chains.size() ? m_chains[i].positionOffset : FVector3{}; },
			[edit](FVector3 p_value) { edit([&](Chain& p_chain) { p_chain.positionOffset = p_value; }); },
			0.005f);
		// In degrees, as the transform's rotation
		GUIDrawer::DrawVec3(columns, "Rotation Offset",
			[this, i] { return FQuaternion::EulerAngles(i < m_chains.size() ? m_chains[i].rotationOffset : FQuaternion::Identity); },
			[edit](FVector3 p_value) { edit([&](Chain& p_chain) { p_chain.rotationOffset = FQuaternion(p_value); }); },
			0.05f);
		GUIDrawer::DrawActor(columns, "Hint",
			[this, i] { return i < m_chains.size() ? m_chains[i].hintGUID : uint64_t{ 0 }; },
			[edit](uint64_t p_guid) { edit([&](Chain& p_chain) { p_chain.hintGUID = p_guid; p_chain.hintPosition.reset(); }); });

		// Zero for none: the chain then bends as the animation does
		GUIDrawer::DrawVec3(columns, "Hinge Axis",
			[this, i] { return i < m_chains.size() ? m_chains[i].hingeAxis.value_or(FVector3{}) : FVector3{}; },
			[edit](FVector3 p_value) { edit([&](Chain& p_chain) { p_chain.hingeAxis = p_value; }); },
			0.05f);

		// Zero for none: the mid then turns about its hinge from where the animation has it
		GUIDrawer::DrawQuat(columns, "Hinge Rest",
			[this, i] { return i < m_chains.size() ? m_chains[i].hingeRest.value_or(FQuaternion{ 0.0f, 0.0f, 0.0f, 0.0f }) : FQuaternion::Identity; },
			[edit](FQuaternion p_value) { edit([&](Chain& p_chain) { p_chain.hingeRest = p_value; }); },
			0.05f);

		number("Weight", &Animation::TwoBoneIKSettings::weight, 1.0f);
		number("Position Weight", &Animation::TwoBoneIKSettings::positionWeight, 1.0f);
		number("Rotation Weight", &Animation::TwoBoneIKSettings::rotationWeight, 1.0f);
		number("Hint Weight", &Animation::TwoBoneIKSettings::hintWeight, 1.0f);
		number("Softness", &Animation::TwoBoneIKSettings::softness, 0.5f);

		GUIDrawer::DrawScalar<float>(columns, "Fade Time",
			[this, i] { return i < m_chains.size() ? m_chains[i].fadeTime : 0.0f; },
			[edit](float p_value) { edit([&](Chain& p_chain) { p_chain.fadeTime = p_value; }); },
			0.01f, 0.0f, 10.0f);
		GUIDrawer::DrawBoolean(columns, "Enabled",
			[this, i] { return i < m_chains.size() && m_chains[i].enabled; },
			[edit](bool p_value) { edit([&](Chain& p_chain) { p_chain.enabled = p_value; }); });

		auto& chainStatus = node.CreateWidget<OvUI::Widgets::Texts::TextColored>();
		chainStatus.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([this, i, &chainStatus]
		{
			if (i >= m_runtimes.size())
			{
				return std::string{};
			}

			const ChainStatus& state = m_runtimes[i].status;
			chainStatus.color = state.error ? OVUI_STYLE(Danger) : OVUI_STYLE(TextDisabled);
			return state.error ? *state.error : std::format("{}, {:.1f} mm off, weight {:.2f}", ToString(state.state), state.reachError * 1000.0f, state.currentWeight);
		});

		auto& rename = node.CreateWidget<OvUI::Widgets::Layout::Columns<2>>();
		rename.SetID("two_bone_ik_name_" + std::to_string(i));
		rename.widths[0] = 200 * OVUI_SCALE;
		GUIDrawer::DrawString(rename, "Name",
			[this, i] { return i < m_chains.size() ? m_chains[i].name : std::string{}; },
			[this, i](std::string p_value)
			{
				// A chain's name stays its own: an empty one, or one another chain has, is not taken
				if (i < m_chains.size() && !p_value.empty() && !FindChain(p_value))
				{
					m_chains[i].name = p_value;
				}
			});

		auto& remove = node.CreateWidget<OvUI::Widgets::Buttons::Button>("Remove Chain");
		remove.ClickedEvent += [this, &p_container, i]
		{
			if (i < m_chains.size())
			{
				RemoveChain(m_chains[i].name);
			}
			BuildWidgets(p_container);
		};
	}

	auto& add = p_container.CreateWidget<OvUI::Widgets::Buttons::Button>("Add Chain");
	add.ClickedEvent += [this, &p_container]
	{
		size_t n = m_chains.size() + 1;
		while (FindChain("Chain " + std::to_string(n)))
		{
			++n;
		}

		Chain chain;
		chain.name = "Chain " + std::to_string(n);
		SetChain(chain);
		BuildWidgets(p_container);
	};
}
