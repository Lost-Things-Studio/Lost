/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>

#include <optional>
#include <string>
#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CModelRenderer.h>
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Helpers/GUIDrawer.h>
#include <OvCore/Helpers/Serializer.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvDebug/Logger.h>
#include <OvMaths/FMatrix3.h>
#include <OvMaths/FTransform.h>
#include <OvMaths/FVector4.h>
#include <OvPhysics/Core/PhysicsEngine.h>
#include <OvPhysics/Entities/Ragdoll.h>
#include <OvUI/Plugins/DataDispatcher.h>
#include <OvUI/Styling/Style.h>
#include <OvUI/Widgets/Buttons/Button.h>
#include <OvUI/Widgets/Layout/Columns.h>
#include <OvUI/Widgets/Layout/Group.h>
#include <OvUI/Widgets/Layout/TreeNode.h>
#include <OvUI/Widgets/Selection/ComboBox.h>
#include <OvUI/Widgets/Texts/TextColored.h>

namespace
{
	constexpr float kMinimumLayerWeight = 0.0001f;

	// The sine of the angle under which an axis asked for across a ragdoll part's capsule is taken to go along it
	constexpr float kLeastAxisAcross = 0.01f;

	/**
	* Whether an axis goes somewhere across a capsule, and not along it
	* @param p_axis
	* @param p_capsule
	*/
	bool IsAcross(const OvMaths::FVector3& p_axis, const OvMaths::FVector3& p_capsule)
	{
		return OvMaths::FVector3::Length(OvMaths::FVector3::Cross(OvMaths::FVector3::Normalize(p_axis), OvMaths::FVector3::Normalize(p_capsule))) > kLeastAxisAcross;
	}

	// The inspector reports a layer as a status/details pair, so both cells resolve this once
	enum class ELayerDiagnostic
	{
		STALE,
		INCOMPATIBLE_SOURCE,
		SOURCE_WITHOUT_CLIPS,
		MODEL_WITHOUT_CLIPS,
		READY
	};

	// std::clamp propagates NaN, so non-finite weights are rejected before clamping
	float ClampLayerWeight(float p_value)
	{
		return std::isfinite(p_value) ? std::clamp(p_value, 0.0f, 1.0f) : 0.0f;
	}

	float WrapTime(float p_value, float p_duration)
	{
		if (p_duration <= 0.0f)
		{
			return 0.0f;
		}

		const auto wrapped = std::fmod(p_value, p_duration);
		return wrapped < 0.0f ? wrapped + p_duration : wrapped;
	}

	template<typename T, typename TLerp>
	T SampleKeys(
		const std::vector<OvRendering::Animation::Keyframe<T>>& p_keys,
		float p_time,
		float p_duration,
		const T& p_defaultValue,
		bool p_looping,
		TLerp p_lerp
	)
	{
		if (p_keys.empty())
		{
			return p_defaultValue;
		}

		if (p_keys.size() == 1)
		{
			return p_keys.front().value;
		}

		if (!p_looping)
		{
			if (p_time <= p_keys.front().time) return p_keys.front().value;
			if (p_time >= p_keys.back().time)  return p_keys.back().value;
		}

		const auto nextIt = std::upper_bound(
			p_keys.begin(),
			p_keys.end(),
			p_time,
			[](float p_lhs, const auto& p_rhs) { return p_lhs < p_rhs.time; }
		);

		const auto interpolate = [&](const auto& p_prev, const auto& p_next, float p_segmentDuration)
		{
			if (p_segmentDuration <= std::numeric_limits<float>::epsilon())
			{
				return p_prev.value;
			}

			const float alpha = std::clamp((p_time - p_prev.time) / p_segmentDuration, 0.0f, 1.0f);
			return p_lerp(p_prev.value, p_next.value, alpha);
		};

		if (nextIt == p_keys.end())
		{
			if (!p_looping)
			{
				return p_keys.back().value;
			}

			const auto& prev = p_keys.back();
			const auto& next = p_keys.front();
			return interpolate(prev, next, (p_duration - prev.time) + next.time);
		}

		if (nextIt == p_keys.begin())
		{
			if (!p_looping || p_keys.size() < 2)
			{
				return nextIt->value;
			}

			// Before the first key of a loop, the clip is still on its way from the last key, a loop earlier
			auto prev = p_keys.back();
			prev.time -= p_duration;
			return interpolate(prev, p_keys.front(), p_keys.front().time - prev.time);
		}

		const auto& prev = *std::prev(nextIt);
		const auto& next = *nextIt;
		return interpolate(prev, next, next.time - prev.time);
	}

	void DecomposeTransform(
		const OvMaths::FMatrix4& p_matrix,
		OvMaths::FVector3& p_position,
		OvMaths::FQuaternion& p_rotation,
		OvMaths::FVector3& p_scale
	)
	{
		p_position.x = p_matrix.data[3];
		p_position.y = p_matrix.data[7];
		p_position.z = p_matrix.data[11];

		OvMaths::FVector3 columns[3] =
		{
			{ p_matrix.data[0], p_matrix.data[4], p_matrix.data[8] },
			{ p_matrix.data[1], p_matrix.data[5], p_matrix.data[9] },
			{ p_matrix.data[2], p_matrix.data[6], p_matrix.data[10] }
		};

		p_scale.x = OvMaths::FVector3::Length(columns[0]);
		p_scale.y = OvMaths::FVector3::Length(columns[1]);
		p_scale.z = OvMaths::FVector3::Length(columns[2]);

		if (p_scale.x > 0.0f)
		{
			columns[0] /= p_scale.x;
		}

		if (p_scale.y > 0.0f)
		{
			columns[1] /= p_scale.y;
		}

		if (p_scale.z > 0.0f)
		{
			columns[2] /= p_scale.z;
		}

		const OvMaths::FMatrix3 rotationMatrix(
			columns[0].x, columns[1].x, columns[2].x,
			columns[0].y, columns[1].y, columns[2].y,
			columns[0].z, columns[1].z, columns[2].z
		);

		p_rotation = OvMaths::FQuaternion(rotationMatrix);
	}

	OvMaths::FVector3 GetTranslation(const OvMaths::FMatrix4& p_matrix)
	{
		return { p_matrix.data[3], p_matrix.data[7], p_matrix.data[11] };
	}

	OvMaths::FVector3 TransformPoint(const OvMaths::FMatrix4& p_matrix, const OvMaths::FVector3& p_point)
	{
		const OvMaths::FVector4 result = OvMaths::FMatrix4::Multiply(p_matrix, OvMaths::FVector4(p_point, 1.0f));
		return { result.x, result.y, result.z };
	}

	OvMaths::FVector3 TransformDirection(const OvMaths::FMatrix4& p_matrix, const OvMaths::FVector3& p_direction)
	{
		const OvMaths::FVector4 result = OvMaths::FMatrix4::Multiply(p_matrix, OvMaths::FVector4(p_direction, 0.0f));
		return { result.x, result.y, result.z };
	}
}

OvCore::ECS::Components::CSkinnedMeshRenderer::CSkinnedMeshRenderer(ECS::Actor& p_owner) :
	AComponent(p_owner)
{
	m_layers.emplace_back();

	NotifyModelChanged();
}

OvCore::ECS::Components::CSkinnedMeshRenderer::~CSkinnedMeshRenderer() = default;

std::string OvCore::ECS::Components::CSkinnedMeshRenderer::GetName()
{
	return "Skinned Mesh Renderer";
}

std::string OvCore::ECS::Components::CSkinnedMeshRenderer::GetTypeName()
{
	return std::string{ ComponentTraits<CSkinnedMeshRenderer>::Name };
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::NotifyModelChanged()
{
	m_model = nullptr;
	SyncWithModel();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::HasSkinningData() const
{
	const bool hasAnimatedLayer = std::any_of(m_layers.begin(), m_layers.end(), [this](const AnimationLayer& p_layer)
	{
		return p_layer.animationIndex.has_value() && IsLayerCompatible(p_layer);
	});

	return HasCompatibleModel() &&
		!m_boneMatrices.empty() &&
		(hasAnimatedLayer || (m_driven && !m_drivenSamples.empty()) || m_manualPoseOverride || m_ragdoll != nullptr || !m_constrainedList.empty());
}

uint32_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetLayerCount() const
{
	return static_cast<uint32_t>(m_layers.size());
}

uint32_t OvCore::ECS::Components::CSkinnedMeshRenderer::AddLayer()
{
	m_layers.emplace_back();
	RebuildRuntimeData();
	return static_cast<uint32_t>(m_layers.size() - 1);
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::RemoveLayer(uint32_t p_layer)
{
	if (p_layer >= m_layers.size() || m_layers.size() <= 1)
	{
		return false;
	}

	m_layers.erase(m_layers.begin() + p_layer);
	RebuildRuntimeData();
	return true;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::Play(uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return;
	}

	layer->playing = true;
	m_poseEvaluationAccumulator = 0.0f;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::Pause(uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return;
	}

	layer->playing = false;
	m_poseEvaluationAccumulator = 0.0f;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::Stop(uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return;
	}

	layer->playing = false;
	layer->timeTicks = 0.0f;
	m_poseEvaluationAccumulator = 0.0f;
	m_manualPoseOverride = false;
	MarkPoseDirty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsPlaying(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer && layer->playing;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetLooping(bool p_value, uint32_t p_layer)
{
	if (const auto layer = FindLayer(p_layer))
	{
		layer->looping = p_value;
	}
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsLooping(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer && layer->looping;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetPlaybackSpeed(float p_value, uint32_t p_layer)
{
	if (const auto layer = FindLayer(p_layer))
	{
		layer->speed = p_value;
	}
}

float OvCore::ECS::Components::CSkinnedMeshRenderer::GetPlaybackSpeed(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->speed : 0.0f;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetLayerWeight(float p_value, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return;
	}

	layer->weight = ClampLayerWeight(p_value);
	m_poseEvaluationAccumulator = 0.0f;
	MarkPoseDirty();
}

float OvCore::ECS::Components::CSkinnedMeshRenderer::GetLayerWeight(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->weight : 0.0f;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetLayerMask(const std::string& p_nodeName, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer || layer->maskRootName == p_nodeName)
	{
		return;
	}

	layer->maskRootName = p_nodeName;

	if (!HasCompatibleModel())
	{
		return;
	}

	layer->animationNames.clear();
	layer->retarget.clear();
	layer->retargetError.reset();
	RebuildLayerRuntimeData(*layer);

	m_poseEvaluationAccumulator = 0.0f;
	MarkPoseDirty();
}

std::string OvCore::ECS::Components::CSkinnedMeshRenderer::GetLayerMask(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->maskRootName : std::string{};
}

float OvCore::ECS::Components::CSkinnedMeshRenderer::GetMeshBoundsScale() const
{
	return m_meshBoundsScale;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetMeshBoundsScale(float p_scale)
{
	m_meshBoundsScale = std::max(1.0f, p_scale);
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetTime(float p_timeSeconds, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer || !IsLayerCompatible(*layer) || !layer->animationIndex.has_value())
	{
		return;
	}

	const auto& animation = GetLayerAnimationModel(*layer)->GetAnimations().at(*layer->animationIndex);
	const float ticksPerSecond = animation.GetEffectiveTicksPerSecond();

	layer->timeTicks = p_timeSeconds * ticksPerSecond;
	if (layer->looping)
	{
		layer->timeTicks = WrapTime(layer->timeTicks, animation.duration);
	}
	else
	{
		layer->timeTicks = std::clamp(layer->timeTicks, 0.0f, animation.duration);
	}

	m_poseEvaluationAccumulator = 0.0f;
	MarkPoseDirty();
}

float OvCore::ECS::Components::CSkinnedMeshRenderer::GetTime(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	if (!layer || !IsLayerCompatible(*layer) || !layer->animationIndex.has_value())
	{
		return 0.0f;
	}

	const auto& animation = GetLayerAnimationModel(*layer)->GetAnimations().at(*layer->animationIndex);
	const float ticksPerSecond = animation.GetEffectiveTicksPerSecond();
	return layer->timeTicks / ticksPerSecond;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetAnimationSourceModel(OvRendering::Resources::Model* p_model, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer || layer->animationSourceModel == p_model)
	{
		return;
	}

	layer->animationSourceModel = p_model;
	RebuildRuntimeData();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetAnimationSourceModel(const std::string& p_path, uint32_t p_layer)
{
	if (p_path.empty())
	{
		SetAnimationSourceModel(static_cast<OvRendering::Resources::Model*>(nullptr), p_layer);
		return;
	}

	auto* model = OVSERVICE(OvCore::ResourceManagement::ModelManager).GetResource(p_path);

	if (!model)
	{
		OVLOG_WARNING("SkinnedMeshRenderer: Animation source model '" + p_path + "' could not be loaded.");
		return;
	}

	SetAnimationSourceModel(model, p_layer);
}

OvRendering::Resources::Model* OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationSourceModel(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->animationSourceModel : nullptr;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsAnimationSourceCompatible(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer && IsLayerCompatible(*layer);
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetAnimationBoneMap(const Animation::BoneMap& p_boneMap, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer || layer->boneMap == p_boneMap)
	{
		return;
	}

	layer->boneMap = p_boneMap;
	RebuildRuntimeData();
}

OvCore::Animation::BoneMap OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationBoneMap(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->boneMap : Animation::BoneMap{};
}

std::optional<std::string> OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationSourceError(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);

	if (!layer)
	{
		return std::string{ "no such layer" };
	}

	if (!HasCompatibleModel())
	{
		return std::string{ "no skinned model" };
	}

	return layer->retargetError;
}

uint32_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationCount(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? static_cast<uint32_t>(layer->animationNames.size()) : 0;
}

std::optional<std::string> OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationName(uint32_t p_index, uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	if (!layer || p_index >= layer->animationNames.size())
	{
		return std::nullopt;
	}

	return layer->animationNames[p_index];
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetAnimation(std::optional<uint32_t> p_index, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return false;
	}

	if (p_index.has_value() && *p_index >= layer->animationNames.size())
	{
		return false;
	}

	layer->animationIndex = p_index;
	layer->timeTicks = 0.0f;
	m_poseEvaluationAccumulator = 0.0f;
	m_manualPoseOverride = false;
	MarkPoseDirty();
	return true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetAnimation(const std::string& p_name, uint32_t p_layer)
{
	const auto layer = FindLayer(p_layer);
	if (!layer)
	{
		return false;
	}

	const auto& animationNames = layer->animationNames;
	const auto found = std::find(animationNames.begin(), animationNames.end(), p_name);

	if (found == animationNames.end())
	{
		return false;
	}

	return SetAnimation(static_cast<uint32_t>(std::distance(animationNames.begin(), found)), p_layer);
}

std::optional<uint32_t> OvCore::ECS::Components::CSkinnedMeshRenderer::GetActiveAnimationIndex(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	return layer ? layer->animationIndex : std::nullopt;
}

std::optional<std::string> OvCore::ECS::Components::CSkinnedMeshRenderer::GetActiveAnimationName(uint32_t p_layer) const
{
	const auto animationIndex = GetActiveAnimationIndex(p_layer);
	if (!animationIndex.has_value())
	{
		return std::nullopt;
	}

	return GetAnimationName(*animationIndex, p_layer);
}

uint32_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneCount() const
{
	if (!HasCompatibleModel())
	{
		return 0;
	}

	return static_cast<uint32_t>(m_model->GetSkeleton().value().bones.size());
}

std::optional<std::string> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneName(uint32_t p_index) const
{
	if (!HasCompatibleModel())
	{
		return std::nullopt;
	}

	const auto& bones = m_model->GetSkeleton().value().bones;
	if (p_index >= bones.size())
	{
		return std::nullopt;
	}

	return bones[p_index].name;
}

std::optional<uint32_t> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneIndex(const std::string& p_name) const
{
	if (!HasCompatibleModel())
	{
		return std::nullopt;
	}

	return m_model->GetSkeleton().value().FindBoneIndex(p_name);
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneLocalPosition(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return std::nullopt;
	}

	ResolveLocalPose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_localPose[*nodeIndex], position, rotation, scale);
	return position;
}

std::optional<OvMaths::FQuaternion> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneLocalRotation(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return std::nullopt;
	}

	ResolveLocalPose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_localPose[*nodeIndex], position, rotation, scale);
	return rotation;
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneLocalScale(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return std::nullopt;
	}

	ResolveLocalPose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_localPose[*nodeIndex], position, rotation, scale);
	return scale;
}

std::optional<uint32_t> OvCore::ECS::Components::CSkinnedMeshRenderer::FindNodeIndex(const std::string& p_name) const
{
	if (!HasCompatibleModel())
	{
		return std::nullopt;
	}

	return m_model->GetSkeleton().value().FindNodeIndex(p_name);
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::GetNodeGlobalTransform(uint32_t p_nodeIndex, OvMaths::FVector3& p_position, OvMaths::FQuaternion& p_rotation, OvMaths::FVector3& p_scale) const
{
	if (p_nodeIndex >= m_globalPose.size())
	{
		return false;
	}

	// As drawn: a model WHEN_VISIBLE that was not drawn keeps the pose its attachments last had
	ResolvePoseForDrawing();

	DecomposeTransform(m_globalPose[p_nodeIndex], p_position, p_rotation, p_scale);
	return true;
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneGlobalPosition(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value() || *nodeIndex >= m_globalPose.size())
	{
		return std::nullopt;
	}

	ResolvePose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_globalPose[*nodeIndex], position, rotation, scale);
	return position;
}

std::optional<OvMaths::FQuaternion> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneGlobalRotation(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value() || *nodeIndex >= m_globalPose.size())
	{
		return std::nullopt;
	}

	ResolvePose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_globalPose[*nodeIndex], position, rotation, scale);
	return rotation;
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneGlobalScale(uint32_t p_boneIndex) const
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value() || *nodeIndex >= m_globalPose.size())
	{
		return std::nullopt;
	}

	ResolvePose();

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_globalPose[*nodeIndex], position, rotation, scale);
	return scale;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetBoneLocalPosition(uint32_t p_boneIndex, const OvMaths::FVector3& p_position)
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return false;
	}

	// A setting changed before this write applies first, so that the write is not undone by it
	ResolveLocalPose();

	OvMaths::FVector3 currentPosition;
	OvMaths::FQuaternion currentRotation;
	OvMaths::FVector3 currentScale;
	DecomposeTransform(m_localPose[*nodeIndex], currentPosition, currentRotation, currentScale);

	const OvMaths::FTransform transform(p_position, currentRotation, currentScale);
	m_localPose[*nodeIndex] = transform.GetLocalMatrix();
	m_manualPoseOverride = true;
	m_skeletonDirty = true;
	return true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetBoneLocalRotation(uint32_t p_boneIndex, const OvMaths::FQuaternion& p_rotation)
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return false;
	}

	// A setting changed before this write applies first, so that the write is not undone by it
	ResolveLocalPose();

	OvMaths::FVector3 currentPosition;
	OvMaths::FQuaternion currentRotation;
	OvMaths::FVector3 currentScale;
	DecomposeTransform(m_localPose[*nodeIndex], currentPosition, currentRotation, currentScale);

	const OvMaths::FTransform transform(currentPosition, p_rotation, currentScale);
	m_localPose[*nodeIndex] = transform.GetLocalMatrix();
	m_manualPoseOverride = true;
	m_skeletonDirty = true;
	return true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetBoneLocalScale(uint32_t p_boneIndex, const OvMaths::FVector3& p_scale)
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return false;
	}

	// A setting changed before this write applies first, so that the write is not undone by it
	ResolveLocalPose();

	OvMaths::FVector3 currentPosition;
	OvMaths::FQuaternion currentRotation;
	OvMaths::FVector3 currentScale;
	DecomposeTransform(m_localPose[*nodeIndex], currentPosition, currentRotation, currentScale);

	const OvMaths::FTransform transform(currentPosition, currentRotation, p_scale);
	m_localPose[*nodeIndex] = transform.GetLocalMatrix();
	m_manualPoseOverride = true;
	m_skeletonDirty = true;
	return true;
}

const std::vector<OvMaths::FMatrix4>& OvCore::ECS::Components::CSkinnedMeshRenderer::GetBoneMatricesTransposed() const
{
	ResolvePoseForDrawing();
	return m_boneMatricesTransposed;
}

uint64_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetPoseVersion() const
{
	return m_poseVersion;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetUpdateMode(EUpdateMode p_mode)
{
	m_updateMode = p_mode;
}

OvCore::ECS::Components::CSkinnedMeshRenderer::EUpdateMode OvCore::ECS::Components::CSkinnedMeshRenderer::GetUpdateMode() const
{
	return m_updateMode;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::WasVisible() const
{
	return m_visibleLastFrame;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::NotifyDrawn() const
{
	m_drawnSinceUpdate = true;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::UpdatePose()
{
	m_visibleLastFrame = m_drawnSinceUpdate;
	m_drawnSinceUpdate = false;

	ResolvePoseForDrawing();

	// Once a frame, the clips, the scripts and the constraints done: the parts are sent where they now ask
	if (m_ragdoll && m_ragdoll->IsDriven() && !m_ragdollTargetsKept)
	{
		DriveRagdoll();
	}

	m_ragdollTargetsKept = false;
}

const OvRendering::Animation::Skeleton* OvCore::ECS::Components::CSkinnedMeshRenderer::GetSkeleton() const
{
	return HasCompatibleModel() ? &m_model->GetSkeleton().value() : nullptr;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ClearConstraintRotations()
{
	if (m_constrainedList.empty())
	{
		return;
	}

	for (const uint32_t node : m_constrainedList)
	{
		if (node < m_constrainedNodes.size())
		{
			m_constrainedNodes[node] = 0;
		}
	}

	m_constrainedList.clear();
	m_skeletonDirty = true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetConstraintRotation(uint32_t p_boneIndex, const OvMaths::FQuaternion& p_localRotation)
{
	const auto nodeIndex = GetNodeIndexFromBoneIndex(p_boneIndex);
	if (!nodeIndex.has_value())
	{
		return false;
	}

	// The bone keeps the position and scale the pose gives it
	ResolveLocalPose();

	m_constraintPose.resize(m_localPose.size(), OvMaths::FMatrix4::Identity);
	m_constrainedNodes.resize(m_localPose.size(), 0);

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;
	DecomposeTransform(m_localPose[*nodeIndex], position, rotation, scale);
	m_constraintPose[*nodeIndex] = OvMaths::FTransform(position, OvMaths::FQuaternion::Normalize(p_localRotation), scale).GetLocalMatrix();

	if (!m_constrainedNodes[*nodeIndex])
	{
		m_constrainedNodes[*nodeIndex] = 1;
		m_constrainedList.push_back(*nodeIndex);
	}

	m_skeletonDirty = true;
	return true;
}

uint64_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetPoseEvaluationCount() const
{
	return m_poseEvaluationCount;
}

uint64_t OvCore::ECS::Components::CSkinnedMeshRenderer::GetSkeletonUpdateCount() const
{
	return m_skeletonUpdateCount;
}

std::vector<OvCore::Animation::SkinHit> OvCore::ECS::Components::CSkinnedMeshRenderer::CastRay(
	const OvMaths::FVector3& p_origin,
	const OvMaths::FVector3& p_direction,
	float p_distance
)
{
	SyncWithModel();

	if (!HasCompatibleModel())
	{
		return {};
	}

	ResolvePose();

	const auto& skin = m_model->GetSkin();
	const bool atRest = !HasSkinningData();

	if (m_posedSkeleton != m_skeletonUpdateCount || m_posedAtRest != atRest || !m_posedSkin.IsOf(skin))
	{
		m_posedSkin.Pose(skin, atRest ? std::span<const OvMaths::FMatrix4>{} : std::span<const OvMaths::FMatrix4>{ m_boneMatrices });
		m_posedSkeleton = m_skeletonUpdateCount;
		m_posedAtRest = atRest;
	}

	return m_posedSkin.CastRay(owner.transform.GetWorldMatrix(), p_origin, p_direction, p_distance);
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::MarkPoseDirty()
{
	m_poseDirty = true;
}

// The pose is a cache of the layers and the bones written: working it out on a read changes nothing a caller can
// tell apart, and a component is never a const object, so the casts below are sound
void OvCore::ECS::Components::CSkinnedMeshRenderer::ResolveLocalPose() const
{
	if (m_poseDirty)
	{
		const_cast<CSkinnedMeshRenderer*>(this)->EvaluatePose();
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ResolvePose() const
{
	ResolveLocalPose();

	if (m_skeletonDirty)
	{
		const_cast<CSkinnedMeshRenderer*>(this)->RecomputeBoneMatricesFromLocalPose();
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ResolvePoseForDrawing() const
{
	// A skeleton never worked out yet is, so that a model hidden from the start does not show its bind pose
	if (m_updateMode == EUpdateMode::ALWAYS || m_visibleLastFrame || m_skeletonUpdateCount == 0)
	{
		ResolvePose();
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnUpdate(float p_deltaTime)
{
	if (!owner.IsActive())
	{
		return;
	}

	SyncWithModel();

	if (!HasCompatibleModel())
	{
		return;
	}

	// The ragdoll moves on every simulation step, and the animation waits for it to stop, unless it drives the ragdoll
	if (m_ragdoll)
	{
		m_skeletonDirty = true;

		if (!m_ragdoll->IsDriven())
		{
			return;
		}
	}

	// An animator plays its own layers (SetDrivenPose), and the component's wait
	if (m_driven)
	{
		return;
	}

	bool timeChanged = false;
	bool playbackStateChanged = false;

	for (auto& layer : m_layers)
	{
		if (!layer.playing)
		{
			continue;
		}

		const float previousTimeTicks = layer.timeTicks;

		UpdatePlayback(layer, p_deltaTime);

		timeChanged = timeChanged || std::abs(layer.timeTicks - previousTimeTicks) > std::numeric_limits<float>::epsilon();
		playbackStateChanged = playbackStateChanged || !layer.playing;
	}

	if ((timeChanged || playbackStateChanged) && ConsumePoseEvaluationTime(p_deltaTime, playbackStateChanged))
	{
		MarkPoseDirty();
	}
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::ConsumePoseEvaluationTime(float p_deltaTime, bool p_force)
{
	const float clampedPoseEvaluationRate = std::max(0.0f, m_poseEvaluationRate);
	const bool hasRateLimit = clampedPoseEvaluationRate > std::numeric_limits<float>::epsilon();

	// A driven ragdoll's motors are sent the pose of each frame, dated at it: a frame left out would send the last one
	// again, as if the animation had stopped, so the pose is worked out at every frame while one follows it
	if (!hasRateLimit || (m_ragdoll && m_ragdoll->IsDriven()))
	{
		m_poseEvaluationAccumulator = 0.0f;
		return true;
	}

	m_poseEvaluationAccumulator += p_deltaTime;
	const float updatePeriod = 1.0f / clampedPoseEvaluationRate;
	if (m_poseEvaluationAccumulator < updatePeriod && !p_force)
	{
		return false;
	}

	m_poseEvaluationAccumulator = std::fmod(m_poseEvaluationAccumulator, updatePeriod);
	return true;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetDrivenLayers(const std::vector<DrivenLayer>& p_layers)
{
	m_driven = true;
	m_drivenLayers.clear();
	m_drivenSamples.clear();
	m_drivenWeights.clear();

	for (const auto& driven : p_layers)
	{
		AnimationLayer layer;
		layer.animationSourceModel = driven.source;
		layer.maskRootName = driven.mask;
		layer.boneMap = driven.boneMap;
		m_drivenLayers.push_back(std::move(layer));
	}

	if (HasCompatibleModel())
	{
		for (auto& layer : m_drivenLayers)
		{
			RebuildLayerRuntimeData(layer);
		}
	}

	MarkPoseDirty();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ClearDrivenLayers()
{
	if (!m_driven)
	{
		return;
	}

	m_driven = false;
	m_drivenLayers.clear();
	m_drivenSamples.clear();
	m_drivenWeights.clear();
	MarkPoseDirty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsDriven() const
{
	return m_driven;
}

std::optional<std::string> OvCore::ECS::Components::CSkinnedMeshRenderer::GetDrivenLayerError(uint32_t p_layer) const
{
	if (!HasCompatibleModel())
	{
		return std::string{ "no skinned model" };
	}

	return p_layer < m_drivenLayers.size() ? m_drivenLayers[p_layer].retargetError : std::nullopt;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SetDrivenPose(const std::vector<DrivenSample>& p_samples, const std::vector<float>& p_layerWeights, float p_deltaTime, bool p_force)
{
	if (!m_driven)
	{
		return;
	}

	m_drivenSamples = p_samples;
	m_drivenWeights = p_layerWeights;

	// The first pose, and a pose the graph changed, are worked out at once; the next ones at most at the evaluation rate
	if (ConsumePoseEvaluationTime(p_deltaTime, p_force || m_poseEvaluationCount == 0))
	{
		MarkPoseDirty();
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnDisable()
{
	StopRagdoll();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnDestroy()
{
	m_ragdoll.reset();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::StartRagdoll(const std::vector<RagdollPart>& p_parts, const OvMaths::FVector3& p_linearVelocity)
{
	return StartRagdoll(p_parts, p_linearVelocity, RagdollDrive{});
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::StartRagdoll(const std::vector<RagdollPart>& p_parts, const OvMaths::FVector3& p_linearVelocity, const RagdollDrive& p_drive)
{
	StopRagdoll();

	if (!HasCompatibleModel() || p_parts.empty())
	{
		return false;
	}

	// The ragdoll starts from the pose as it stands now
	ResolvePose();

	const auto& skeleton = m_model->GetSkeleton().value();

	if (m_globalPose.size() != skeleton.nodes.size())
	{
		return false;
	}

	// The capsules are measured on the rest pose, so the pose the body is in never bends them
	std::vector<OvMaths::FMatrix4> restPose(skeleton.nodes.size());

	for (size_t nodeIndex = 0; nodeIndex < skeleton.nodes.size(); ++nodeIndex)
	{
		const auto parentIndex = skeleton.nodes[nodeIndex].parentIndex;
		restPose[nodeIndex] = parentIndex >= 0 ?
			restPose[static_cast<size_t>(parentIndex)] * skeleton.nodes[nodeIndex].localBindTransform :
			skeleton.nodes[nodeIndex].localBindTransform;
	}

	// The parts in the skeleton's order, which puts every parent before its children
	std::vector<std::pair<uint32_t, const RagdollPart*>> parts;

	for (const auto& part : p_parts)
	{
		const auto nodeIndex = skeleton.FindNodeIndex(part.bone);
		if (!nodeIndex.has_value())
		{
			OVLOG_WARNING("Ragdoll: no bone named \"" + part.bone + "\"");
			return false;
		}

		parts.emplace_back(*nodeIndex, &part);
	}

	std::sort(parts.begin(), parts.end(), [](const auto& p_left, const auto& p_right) { return p_left.first < p_right.first; });

	std::vector<int32_t> partByNode(skeleton.nodes.size(), -1);

	for (size_t partIndex = 0; partIndex < parts.size(); ++partIndex)
	{
		auto& part = partByNode[parts[partIndex].first];
		if (part >= 0)
		{
			OVLOG_WARNING("Ragdoll: the bone \"" + parts[partIndex].second->bone + "\" is given twice");
			return false;
		}

		part = static_cast<int32_t>(partIndex);
	}

	const OvMaths::FMatrix4& modelToWorld = owner.transform.GetWorldMatrix();

	std::vector<OvPhysics::Settings::RagdollPartSettings> settings;
	std::vector<OvMaths::FVector3> scales;
	std::vector<uint32_t> nodeByPart;
	std::vector<int32_t> parentPart;
	settings.reserve(parts.size());
	scales.reserve(parts.size());
	nodeByPart.reserve(parts.size());
	parentPart.reserve(parts.size());

	for (const auto& [nodeIndex, part] : parts)
	{
		const auto& node = skeleton.nodes[nodeIndex];

		OvPhysics::Settings::RagdollPartSettings partSettings;

		// It hangs from the nearest part above it
		for (int32_t ancestor = node.parentIndex; ancestor >= 0; ancestor = skeleton.nodes[static_cast<size_t>(ancestor)].parentIndex)
		{
			if (partByNode[static_cast<size_t>(ancestor)] >= 0)
			{
				partSettings.parent = partByNode[static_cast<size_t>(ancestor)];
				break;
			}
		}

		const OvMaths::FMatrix4 joint = modelToWorld * m_globalPose[nodeIndex];

		OvMaths::FVector3 scale;
		DecomposeTransform(joint, partSettings.position, partSettings.rotation, scale);

		// The capsule's far end, carried from the rest pose through the joint as it stands now
		const OvMaths::FMatrix4 restToJoint = joint * OvMaths::FMatrix4::Inverse(restPose[nodeIndex]);
		OvMaths::FVector3 end = partSettings.position;

		if (!part->to.empty())
		{
			const auto endIndex = skeleton.FindNodeIndex(part->to);
			if (!endIndex.has_value())
			{
				OVLOG_WARNING("Ragdoll: no bone named \"" + part->to + "\"");
				return false;
			}

			end = TransformPoint(restToJoint, GetTranslation(restPose[*endIndex]));
		}
		else if (part->direction)
		{
			if (!(OvMaths::FVector3::Length(*part->direction) > 0.0f))
			{
				OVLOG_WARNING("Ragdoll: the direction of the bone \"" + part->bone + "\" goes nowhere");
				return false;
			}

			end = partSettings.position + partSettings.rotation * OvMaths::FVector3::Normalize(*part->direction) * part->length;
		}
		else if (node.parentIndex >= 0)
		{
			const OvMaths::FVector3 restDirection = GetTranslation(restPose[nodeIndex]) - GetTranslation(restPose[static_cast<size_t>(node.parentIndex)]);
			const OvMaths::FVector3 direction = TransformDirection(restToJoint, restDirection);
			const float length = OvMaths::FVector3::Length(direction);

			if (length > 0.0f)
			{
				end = partSettings.position + direction / length * part->length;
			}
		}

		partSettings.capsuleEnd = OvMaths::FQuaternion::Inverse(partSettings.rotation) * (end - partSettings.position);
		partSettings.radius = part->radius;
		partSettings.width = part->width;
		partSettings.widthAxis = part->widthAxis;
		partSettings.mass = part->mass;
		partSettings.swingLimit = part->swing * std::numbers::pi_v<float> / 180.0f;
		partSettings.twistLimit = part->twist * std::numbers::pi_v<float> / 180.0f;
		partSettings.restRotation = part->rest;
		partSettings.swingAxis = part->swingAxis;
		partSettings.swingAcrossLimit = part->swingAcross * std::numbers::pi_v<float> / 180.0f;

		if (part->rest && !(OvMaths::FQuaternion::Length(*part->rest) > 0.0f))
		{
			OVLOG_WARNING("Ragdoll: the rest of the bone \"" + part->bone + "\" is no rotation");
			return false;
		}

		if (!(std::isfinite(part->width) && part->width >= 0.0f) || (part->width > 0.0f && !(part->widthAxis && IsAcross(*part->widthAxis, partSettings.capsuleEnd))))
		{
			OVLOG_WARNING("Ragdoll: the bone \"" + part->bone + "\" has a width that is no length, or no axis for it across its capsule");
			return false;
		}

		if (part->swingAxis && !IsAcross(*part->swingAxis, partSettings.capsuleEnd))
		{
			OVLOG_WARNING("Ragdoll: the swing axis of the bone \"" + part->bone + "\" is not across its capsule");
			return false;
		}

		settings.push_back(partSettings);
		scales.push_back(scale);
		nodeByPart.push_back(nodeIndex);
		parentPart.push_back(partSettings.parent);
	}

	if (p_drive.driven)
	{
		// It is drawn ahead of its last step, by the time gathered toward the next: it starts as far behind the pose
		const OvMaths::FVector3 ahead = p_linearVelocity * OVSERVICE(OvPhysics::Core::PhysicsEngine).GetTimeSinceStep();

		for (auto& partSettings : settings)
		{
			partSettings.position -= ahead;
		}
	}

	auto ragdoll = OVSERVICE(OvPhysics::Core::PhysicsEngine).CreateRagdoll(settings, p_linearVelocity, p_drive.keepMasses);
	if (!ragdoll)
	{
		return false;
	}

	m_ragdoll = std::move(ragdoll);
	m_ragdollPartByNode = std::move(partByNode);
	m_ragdollPartScales = std::move(scales);
	m_ragdollNodeByPart = std::move(nodeByPart);
	m_ragdollParentPart = std::move(parentPart);

	if (p_drive.driven)
	{
		for (size_t part = 0; part < m_ragdoll->GetPartCount(); ++part)
		{
			m_ragdoll->SetPartStrength(part, p_drive.strength);
		}

		m_ragdoll->SetRootStrength(p_drive.rootStrength);
		m_ragdoll->SetJointLoad(p_drive.jointLoad);
		m_ragdoll->SetDriven(true, p_linearVelocity);

		// The parts hold the pose they start in from the first step on
		m_skeletonDirty = true;
		ResolvePose();
		DriveRagdoll();
	}

	m_skeletonDirty = true;
	return true;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::StopRagdoll()
{
	if (!m_ragdoll)
	{
		return;
	}

	m_ragdoll.reset();
	m_ragdollPartByNode.clear();
	m_ragdollPartScales.clear();
	m_ragdollNodeByPart.clear();
	m_ragdollParentPart.clear();
	m_ragdollPhysicsPose.clear();
	m_ragdollTargetPose.clear();

	MarkPoseDirty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsRagdoll() const
{
	return m_ragdoll != nullptr;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::AddRagdollImpulse(const std::string& p_boneName, const OvMaths::FVector3& p_impulse)
{
	if (!m_ragdoll || !HasCompatibleModel())
	{
		return false;
	}

	const auto nodeIndex = m_model->GetSkeleton()->FindNodeIndex(p_boneName);
	const int32_t part = nodeIndex.has_value() ? FindRagdollPart(*nodeIndex) : -1;

	if (part < 0)
	{
		return false;
	}

	m_ragdoll->AddImpulse(static_cast<size_t>(part), p_impulse);
	return true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::KeepRagdollTargets()
{
	m_ragdollTargetsKept = IsRagdollDriven();
	return m_ragdollTargetsKept;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsRagdollDriven() const
{
	return m_ragdoll && m_ragdoll->IsDriven();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollStrength(float p_strength, const std::string& p_boneName)
{
	const std::vector<size_t> parts = FindRagdollParts(p_boneName);

	for (const size_t part : parts)
	{
		m_ragdoll->SetPartStrength(part, p_strength);
	}

	return !parts.empty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollCollisionLayer(uint16_t p_layer, const std::string& p_boneName)
{
	const std::vector<size_t> parts = FindRagdollParts(p_boneName);

	for (const size_t part : parts)
	{
		m_ragdoll->SetPartLayer(part, p_layer);
	}

	return !parts.empty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollRange(float p_share, const std::string& p_boneName)
{
	const std::vector<size_t> parts = FindRagdollParts(p_boneName);

	for (const size_t part : parts)
	{
		m_ragdoll->SetPartRange(part, p_share);
	}

	return !parts.empty();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollLoads(const std::string& p_boneName, const std::vector<OvPhysics::Settings::RagdollLoad>& p_loads)
{
	if (!m_ragdoll || !HasCompatibleModel())
	{
		return false;
	}

	const auto nodeIndex = m_model->GetSkeleton()->FindNodeIndex(p_boneName);
	const int32_t part = nodeIndex.has_value() ? m_ragdollPartByNode[*nodeIndex] : -1;

	if (part < 0)
	{
		return false;
	}

	m_ragdoll->SetPartLoads(static_cast<size_t>(part), p_loads);
	return true;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollIterations(uint32_t p_velocity, uint32_t p_position)
{
	if (m_ragdoll)
	{
		m_ragdoll->SetIterations(p_velocity, p_position);
	}

	return m_ragdoll != nullptr;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SetRagdollRootStrength(float p_strength)
{
	if (!m_ragdoll)
	{
		return false;
	}

	m_ragdoll->SetRootStrength(p_strength);
	return true;
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetRagdollCenterOfMass() const
{
	if (!m_ragdoll)
	{
		return std::nullopt;
	}

	return m_ragdoll->GetCenterOfMass();
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetRagdollPartVelocity(const std::string& p_boneName) const
{
	if (!m_ragdoll || !HasCompatibleModel())
	{
		return std::nullopt;
	}

	const auto nodeIndex = m_model->GetSkeleton()->FindNodeIndex(p_boneName);
	const int32_t part = nodeIndex.has_value() ? FindRagdollPart(*nodeIndex) : -1;

	if (part < 0)
	{
		return std::nullopt;
	}

	return m_ragdoll->GetPartLinearVelocity(static_cast<size_t>(part));
}

std::optional<OvMaths::FVector3> OvCore::ECS::Components::CSkinnedMeshRenderer::GetRagdollRootOffset() const
{
	if (!m_ragdoll || !m_ragdoll->IsDriven())
	{
		return std::nullopt;
	}

	return m_ragdoll->GetRootOffset();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::DriveRagdoll()
{
	if (!m_ragdoll || !HasCompatibleModel())
	{
		return;
	}

	ResolvePose();

	if (m_ragdollTargetPose.size() != m_model->GetSkeleton()->nodes.size())
	{
		return;
	}

	OvMaths::FVector3 position;
	OvMaths::FQuaternion rotation;
	OvMaths::FVector3 scale;

	// The pose is the frame's, ahead of the simulation by the time gathered toward its next step
	const float ahead = OVSERVICE(OvPhysics::Core::PhysicsEngine).GetTimeSinceStep();

	for (size_t part = 0; part < m_ragdollNodeByPart.size() && part < m_ragdoll->GetPartCount(); ++part)
	{
		DecomposeTransform(m_ragdollTargetPose[m_ragdollNodeByPart[part]], position, rotation, scale);

		const int32_t parent = m_ragdollParentPart[part];

		if (parent < 0)
		{
			// The root is pulled to where the animation has it in the world
			OvMaths::FVector3 worldPosition;
			OvMaths::FQuaternion worldRotation;
			DecomposeTransform(owner.transform.GetWorldMatrix() * m_ragdollTargetPose[m_ragdollNodeByPart[part]], worldPosition, worldRotation, scale);
			m_ragdoll->SetRootTarget(worldPosition, worldRotation, ahead);
			continue;
		}

		// Each other part is turned to its rotation over its parent part's, as the animation has them
		OvMaths::FVector3 parentPosition;
		OvMaths::FQuaternion parentRotation;
		DecomposeTransform(m_ragdollTargetPose[m_ragdollNodeByPart[static_cast<size_t>(parent)]], parentPosition, parentRotation, scale);
		m_ragdoll->SetPartTarget(part, OvMaths::FQuaternion::Normalize(OvMaths::FQuaternion::Inverse(parentRotation) * rotation), ahead);
	}
}

std::vector<size_t> OvCore::ECS::Components::CSkinnedMeshRenderer::FindRagdollParts(const std::string& p_boneName) const
{
	std::vector<size_t> parts;

	if (!m_ragdoll || !HasCompatibleModel())
	{
		return parts;
	}

	int32_t first = 0;

	if (!p_boneName.empty())
	{
		const auto nodeIndex = m_model->GetSkeleton()->FindNodeIndex(p_boneName);
		first = nodeIndex.has_value() ? FindRagdollPart(*nodeIndex) : -1;
	}

	if (first < 0)
	{
		return parts;
	}

	// A part comes after the part it hangs from: one pass finds every part below the first
	std::vector<uint8_t> below(m_ragdollParentPart.size(), 0);

	for (size_t part = static_cast<size_t>(first); part < m_ragdollParentPart.size(); ++part)
	{
		const int32_t parent = m_ragdollParentPart[part];

		if (part == static_cast<size_t>(first) || p_boneName.empty() || (parent >= 0 && below[static_cast<size_t>(parent)]))
		{
			below[part] = 1;
			parts.push_back(part);
		}
	}

	return parts;
}

int32_t OvCore::ECS::Components::CSkinnedMeshRenderer::FindRagdollPart(uint32_t p_nodeIndex) const
{
	const auto& skeleton = m_model->GetSkeleton().value();

	for (int32_t node = static_cast<int32_t>(p_nodeIndex); node >= 0; node = skeleton.nodes[static_cast<size_t>(node)].parentIndex)
	{
		if (static_cast<size_t>(node) < m_ragdollPartByNode.size() && m_ragdollPartByNode[static_cast<size_t>(node)] >= 0)
		{
			return m_ragdollPartByNode[static_cast<size_t>(node)];
		}
	}

	return -1;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
	OvCore::Helpers::Serializer::SerializeFloat(p_doc, p_node, "mesh_bounds_scale", m_meshBoundsScale);
	OvCore::Helpers::Serializer::SerializeFloat(p_doc, p_node, "pose_eval_rate", m_poseEvaluationRate);
	OvCore::Helpers::Serializer::SerializeInt(p_doc, p_node, "update_mode", static_cast<int>(m_updateMode));

	tinyxml2::XMLNode* layersNode = p_doc.NewElement("layers");
	p_node->InsertEndChild(layersNode);

	for (uint32_t layerIndex = 0; layerIndex < m_layers.size(); ++layerIndex)
	{
		tinyxml2::XMLNode* layerNode = p_doc.NewElement("layer");
		layersNode->InsertEndChild(layerNode);

		const auto& layer = m_layers[layerIndex];
		OvCore::Helpers::Serializer::SerializeModel(p_doc, layerNode, "animation_source", layer.animationSourceModel);
		OvCore::Helpers::Serializer::SerializeString(p_doc, layerNode, "animation", GetActiveAnimationName(layerIndex).value_or(std::string{}));
		OvCore::Helpers::Serializer::SerializeFloat(p_doc, layerNode, "weight", layer.weight);
		OvCore::Helpers::Serializer::SerializeBoolean(p_doc, layerNode, "playing", layer.playing);
		OvCore::Helpers::Serializer::SerializeBoolean(p_doc, layerNode, "looping", layer.looping);
		OvCore::Helpers::Serializer::SerializeFloat(p_doc, layerNode, "playback_speed", layer.speed);
		OvCore::Helpers::Serializer::SerializeFloat(p_doc, layerNode, "time_ticks", layer.timeTicks);
		OvCore::Helpers::Serializer::SerializeString(p_doc, layerNode, "mask_root", layer.maskRootName);

		if (!layer.boneMap.empty())
		{
			std::vector<std::pair<std::string, std::string>> entries(layer.boneMap.begin(), layer.boneMap.end());
			std::sort(entries.begin(), entries.end());

			tinyxml2::XMLNode* boneMapNode = p_doc.NewElement("bone_map");
			layerNode->InsertEndChild(boneMapNode);

			for (const auto& [modelBone, clipBone] : entries)
			{
				tinyxml2::XMLElement* entryNode = p_doc.NewElement("bone");
				entryNode->SetAttribute("model", modelBone.c_str());
				entryNode->SetAttribute("clip", clipBone.c_str());
				boneMapNode->InsertEndChild(entryNode);
			}
		}
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
	OvCore::Helpers::Serializer::DeserializeFloat(p_doc, p_node, "mesh_bounds_scale", m_meshBoundsScale);
	OvCore::Helpers::Serializer::DeserializeFloat(p_doc, p_node, "pose_eval_rate", m_poseEvaluationRate);

	// A file written before the setting has none, and keeps the former behaviour; an unknown value too
	int updateMode = static_cast<int>(EUpdateMode::ALWAYS);
	OvCore::Helpers::Serializer::DeserializeInt(p_doc, p_node, "update_mode", updateMode);
	m_updateMode = updateMode == static_cast<int>(EUpdateMode::WHEN_VISIBLE) ? EUpdateMode::WHEN_VISIBLE : EUpdateMode::ALWAYS;

	if (tinyxml2::XMLNode* layersRoot = p_node->FirstChildElement("layers"))
	{
		m_layers.clear();

		for (
			tinyxml2::XMLElement* currentLayer = layersRoot->FirstChildElement("layer");
			currentLayer;
			currentLayer = currentLayer->NextSiblingElement("layer")
		)
		{
			auto& layer = m_layers.emplace_back();
			OvCore::Helpers::Serializer::DeserializeModel(p_doc, currentLayer, "animation_source", layer.animationSourceModel);
			OvCore::Helpers::Serializer::DeserializeString(p_doc, currentLayer, "animation", layer.deserializedAnimationName);
			OvCore::Helpers::Serializer::DeserializeFloat(p_doc, currentLayer, "weight", layer.weight);
			OvCore::Helpers::Serializer::DeserializeBoolean(p_doc, currentLayer, "playing", layer.playing);
			OvCore::Helpers::Serializer::DeserializeBoolean(p_doc, currentLayer, "looping", layer.looping);
			OvCore::Helpers::Serializer::DeserializeFloat(p_doc, currentLayer, "playback_speed", layer.speed);
			OvCore::Helpers::Serializer::DeserializeFloat(p_doc, currentLayer, "time_ticks", layer.timeTicks);
			OvCore::Helpers::Serializer::DeserializeString(p_doc, currentLayer, "mask_root", layer.maskRootName);

			if (tinyxml2::XMLElement* boneMapNode = currentLayer->FirstChildElement("bone_map"))
			{
				for (auto entry = boneMapNode->FirstChildElement("bone"); entry; entry = entry->NextSiblingElement("bone"))
				{
					const char* modelBone = entry->Attribute("model");
					const char* clipBone = entry->Attribute("clip");

					if (modelBone && clipBone && *modelBone && *clipBone)
					{
						layer.boneMap[modelBone] = clipBone;
					}
				}
			}

			layer.weight = ClampLayerWeight(layer.weight);
		}

		// The base layer always exists, even when the scene holds an empty <layers> element
		if (m_layers.empty())
		{
			m_layers.emplace_back();
		}
	}
	else if (p_node->FirstChildElement("animation") || p_node->FirstChildElement("playing"))
	{
		// A file saved before the layers keeps its one animation at the root: it becomes the base layer
		m_layers.clear();
		auto& layer = m_layers.emplace_back();
		OvCore::Helpers::Serializer::DeserializeModel(p_doc, p_node, "animation_source", layer.animationSourceModel);
		OvCore::Helpers::Serializer::DeserializeString(p_doc, p_node, "animation", layer.deserializedAnimationName);
		OvCore::Helpers::Serializer::DeserializeBoolean(p_doc, p_node, "playing", layer.playing);
		OvCore::Helpers::Serializer::DeserializeBoolean(p_doc, p_node, "looping", layer.looping);
		OvCore::Helpers::Serializer::DeserializeFloat(p_doc, p_node, "playback_speed", layer.speed);
		OvCore::Helpers::Serializer::DeserializeFloat(p_doc, p_node, "time_ticks", layer.timeTicks);
	}

	SetMeshBoundsScale(m_meshBoundsScale);
	m_poseEvaluationRate = std::max(0.0f, m_poseEvaluationRate);
	m_poseEvaluationAccumulator = 0.0f;

	NotifyModelChanged();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::OnInspector(OvUI::Internal::WidgetContainer& p_root)
{
	SyncWithModel();

	using namespace OvCore::Helpers;

	GUIDrawer::DrawScalar<float>(p_root, "Mesh Bounds Scale", m_meshBoundsScale, 0.05f, 1.0f, 10.0f);
	GUIDrawer::DrawScalar<float>(p_root, "Pose Eval Rate", m_poseEvaluationRate, 1.0f, 0.0f, 240.0f);
	m_poseEvaluationRate = std::max(0.0f, m_poseEvaluationRate);

	GUIDrawer::CreateTitle(p_root, "Update Mode");
	auto& updateMode = p_root.CreateWidget<OvUI::Widgets::Selection::ComboBox>(static_cast<int>(m_updateMode));
	updateMode.choices.emplace(static_cast<int>(EUpdateMode::ALWAYS), "Always");
	updateMode.choices.emplace(static_cast<int>(EUpdateMode::WHEN_VISIBLE), "When Visible");
	auto& updateModeDispatcher = updateMode.AddPlugin<OvUI::Plugins::DataDispatcher<int>>();
	updateModeDispatcher.RegisterGatherer([this] { return static_cast<int>(m_updateMode); });
	updateModeDispatcher.RegisterProvider([this](int p_value) { SetUpdateMode(static_cast<EUpdateMode>(p_value)); });

	// The inspector lays components out in two columns, so the status lands next to its details,
	// the way scripts report theirs
	auto& modelStatus = p_root.CreateWidget<OvUI::Widgets::Texts::TextColored>();
	modelStatus.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([this, &modelStatus]
	{
		const bool ready = HasCompatibleModel();
		modelStatus.color = ready ? OVUI_STYLE(Success) : OVUI_STYLE(Danger);
		return ready ? std::string{ "Ready" } : std::string{ "Error" };
	});

	auto& modelDiagnostic = p_root.CreateWidget<OvUI::Widgets::Texts::TextColored>("", OVUI_STYLE(TextDisabled));
	modelDiagnostic.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([this]
	{
		return HasCompatibleModel() ? std::string{ "Compatible skinned model found" } : std::string{ "No skinned model assigned" };
	});

	// Layers live in their own full-width container so they can be rebuilt in place when one is
	// added or removed, without disturbing the settings above
	auto& layersRoot = p_root.CreateWidget<OvUI::Widgets::Layout::Group>();
	layersRoot.fullWidth = true;
	BuildLayerWidgets(layersRoot);
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::BuildLayerWidgets(OvUI::Internal::WidgetContainer& p_container)
{
	using namespace OvCore::Helpers;

	// Widgets are destroyed rather than removed, so this stays safe when called from the click
	// handler of one of the widgets being replaced
	for (auto& widget : p_container.GetWidgets())
	{
		widget.first->Destroy();
	}

	for (uint32_t layerIndex = 0; layerIndex < m_layers.size(); ++layerIndex)
	{
		// Layers are array elements, so they use a tree node rather than the collapsable group
		// reserved for components. The identifier keeps the node folded state across rebuilds
		auto& layerNode = p_container.CreateWidget<OvUI::Widgets::Layout::TreeNode>("Layer " + std::to_string(layerIndex));
		layerNode.SetID("skinned_layer_node_" + std::to_string(layerIndex));

		auto& columns = layerNode.CreateWidget<OvUI::Widgets::Layout::Columns<2>>();
		columns.SetID("skinned_layer_" + std::to_string(layerIndex));
		columns.widths[0] = 200 * OVUI_SCALE;

		// The animation source is bound through the setter, so the widget holds no reference into
		// the layer storage, which moves whenever a layer is added or removed
		GUIDrawer::DrawAsset(
			columns,
			"Animation Source Override",
			[this, layerIndex]
			{
				const auto model = GetAnimationSourceModel(layerIndex);
				return model ? model->path : std::string{};
			},
			[this, layerIndex](std::string p_path)
			{
				SetAnimationSourceModel(
					p_path.empty() ? nullptr : OVSERVICE(OvCore::ResourceManagement::ModelManager).GetResource(p_path),
					layerIndex
				);
			},
			OvTools::Utils::PathParser::EFileType::MODEL
		);

		GUIDrawer::CreateTitle(columns, "Animation");
		const auto activeAnimationIndex = GetActiveAnimationIndex(layerIndex);
		auto& animationChoice = columns.CreateWidget<OvUI::Widgets::Selection::ComboBox>(
			activeAnimationIndex.has_value() ? static_cast<int>(*activeAnimationIndex) : -1
		);

		auto& animDispatcher = animationChoice.AddPlugin<OvUI::Plugins::DataDispatcher<int>>();
		animDispatcher.RegisterGatherer([this, &animationChoice, layerIndex]
		{
			animationChoice.choices.clear();
			animationChoice.choices.emplace(-1, "<None>");

			for (uint32_t i = 0; i < GetAnimationCount(layerIndex); ++i)
			{
				animationChoice.choices.emplace(static_cast<int>(i), GetAnimationName(i, layerIndex).value_or(std::string{}));
			}

			const auto gatheredIndex = GetActiveAnimationIndex(layerIndex);
			return gatheredIndex.has_value() ? static_cast<int>(*gatheredIndex) : -1;
		});
		animDispatcher.RegisterProvider([this, layerIndex](int p_choice)
		{
			SetAnimation(p_choice >= 0 ? std::make_optional(static_cast<uint32_t>(p_choice)) : std::nullopt, layerIndex);
		});

		GUIDrawer::DrawScalar<float>(
			columns,
			"Weight",
			[this, layerIndex]() { return GetLayerWeight(layerIndex); },
			[this, layerIndex](float p_value) { SetLayerWeight(p_value, layerIndex); },
			0.01f,
			0.0f,
			1.0f
		);

		GUIDrawer::DrawString(
			columns,
			"Mask Root",
			[this, layerIndex]() { return GetLayerMask(layerIndex); },
			[this, layerIndex](std::string p_value) { SetLayerMask(p_value, layerIndex); }
		);

		GUIDrawer::DrawBoolean(
			columns,
			"Playing",
			[this, layerIndex]() { return IsPlaying(layerIndex); },
			[this, layerIndex](bool p_value)
			{
				if (p_value)
				{
					Play(layerIndex);
				}
				else
				{
					Pause(layerIndex);
				}
			}
		);

		GUIDrawer::DrawBoolean(
			columns,
			"Looping",
			[this, layerIndex]() { return IsLooping(layerIndex); },
			[this, layerIndex](bool p_value) { SetLooping(p_value, layerIndex); }
		);

		GUIDrawer::DrawScalar<float>(
			columns,
			"Playback Speed",
			[this, layerIndex]() { return GetPlaybackSpeed(layerIndex); },
			[this, layerIndex](float p_value) { SetPlaybackSpeed(p_value, layerIndex); },
			0.01f,
			-10.0f,
			10.0f
		);

		GUIDrawer::DrawScalar<float>(
			columns,
			"Time (Seconds)",
			[this, layerIndex]() { return GetTime(layerIndex); },
			[this, layerIndex](float p_value) { SetTime(p_value, layerIndex); },
			0.01f,
			0.0f,
			std::max(GetAnimationDurationSeconds(layerIndex), 3600.0f)
		);

		// Gathered every frame, so assigning an incompatible source reports it without a panel refresh
		const auto resolveDiagnostic = [this, layerIndex]
		{
			const auto layer = FindLayer(layerIndex);
			if (!layer)
			{
				return ELayerDiagnostic::STALE;
			}

			if (layer->animationSourceModel && !IsLayerCompatible(*layer))
			{
				return ELayerDiagnostic::INCOMPATIBLE_SOURCE;
			}

			if (layer->animationNames.empty())
			{
				return layer->animationSourceModel ? ELayerDiagnostic::SOURCE_WITHOUT_CLIPS : ELayerDiagnostic::MODEL_WITHOUT_CLIPS;
			}

			return ELayerDiagnostic::READY;
		};

		auto& layerStatus = columns.CreateWidget<OvUI::Widgets::Texts::TextColored>();
		layerStatus.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([&layerStatus, resolveDiagnostic]
		{
			switch (resolveDiagnostic())
			{
			case ELayerDiagnostic::INCOMPATIBLE_SOURCE:
				layerStatus.color = OVUI_STYLE(Danger);
				return std::string{ "Error" };

			case ELayerDiagnostic::SOURCE_WITHOUT_CLIPS:
			case ELayerDiagnostic::MODEL_WITHOUT_CLIPS:
				layerStatus.color = OVUI_STYLE(Warning);
				return std::string{ "Warning" };

			case ELayerDiagnostic::READY:
				layerStatus.color = OVUI_STYLE(Success);
				return std::string{ "Ready" };

			default:
				return std::string{};
			}
		});

		auto& layerDiagnostic = columns.CreateWidget<OvUI::Widgets::Texts::TextColored>("", OVUI_STYLE(TextDisabled));
		layerDiagnostic.AddPlugin<OvUI::Plugins::DataDispatcher<std::string>>().RegisterGatherer([this, layerIndex, resolveDiagnostic]
		{
			const auto layer = FindLayer(layerIndex);
			const size_t mappedBones = layer ? layer->boneMap.size() : 0;

			switch (resolveDiagnostic())
			{
			case ELayerDiagnostic::INCOMPATIBLE_SOURCE:
				return "Incompatible: " + layer->retargetError.value_or(std::string{ "unknown reason" });
			case ELayerDiagnostic::SOURCE_WITHOUT_CLIPS: return std::string{ "Animation source has no animation clips" };
			case ELayerDiagnostic::MODEL_WITHOUT_CLIPS: return std::string{ "Model has no animation clips" };
			case ELayerDiagnostic::READY:
				return mappedBones > 0 ?
					std::format("Compatible animation source found ({} bones mapped by name)", mappedBones) :
					std::string{ "Compatible animation source found" };
			default: return std::string{};
			}
		});

		if (m_layers.size() > 1)
		{
			auto& removeLayerButton = layerNode.CreateWidget<OvUI::Widgets::Buttons::Button>("Remove Layer");
			removeLayerButton.ClickedEvent += [this, &p_container, layerIndex]
			{
				RemoveLayer(layerIndex);
				BuildLayerWidgets(p_container);
			};
		}
	}

	auto& addLayerButton = p_container.CreateWidget<OvUI::Widgets::Buttons::Button>("Add Layer");
	addLayerButton.ClickedEvent += [this, &p_container]
	{
		AddLayer();
		BuildLayerWidgets(p_container);
	};
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::HasCompatibleModel() const
{
	return m_model && m_model->IsSkinned() && m_model->GetSkeleton().has_value();
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::IsLayerCompatible(const AnimationLayer& p_layer) const
{
	return HasCompatibleModel() && !p_layer.retarget.empty();
}

const OvRendering::Resources::Model* OvCore::ECS::Components::CSkinnedMeshRenderer::GetLayerAnimationModel(const AnimationLayer& p_layer) const
{
	return p_layer.animationSourceModel ? p_layer.animationSourceModel : m_model;
}

OvCore::ECS::Components::CSkinnedMeshRenderer::AnimationLayer* OvCore::ECS::Components::CSkinnedMeshRenderer::FindLayer(uint32_t p_layer)
{
	return p_layer < m_layers.size() ? &m_layers[p_layer] : nullptr;
}

const OvCore::ECS::Components::CSkinnedMeshRenderer::AnimationLayer* OvCore::ECS::Components::CSkinnedMeshRenderer::FindLayer(uint32_t p_layer) const
{
	return p_layer < m_layers.size() ? &m_layers[p_layer] : nullptr;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::SyncWithModel()
{
	const auto modelRenderer = owner.GetComponent<CModelRenderer>();
	const auto model = modelRenderer ? modelRenderer->GetModel() : nullptr;

	if (m_model == model)
	{
		return;
	}

	m_model = model;
	RebuildRuntimeData(true);
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::RebuildRuntimeData(bool p_modelChanged)
{
	// A ragdoll is made of the model's nodes: it ends with the model, not when a layer or its clips change
	if (p_modelChanged)
	{
		m_ragdoll.reset();
		m_ragdollPartByNode.clear();
		m_ragdollPartScales.clear();
		m_ragdollNodeByPart.clear();
		m_ragdollParentPart.clear();
		m_ragdollPhysicsPose.clear();
		m_ragdollTargetPose.clear();
	}

	m_posedSkeleton.reset();
	m_localPose.clear();
	m_globalPose.clear();
	m_boneMatrices.clear();
	m_boneMatricesTransposed.clear();
	m_constraintPose.clear();
	m_constrainedNodes.clear();
	m_constrainedList.clear();
	m_poseEvaluationAccumulator = 0.0f;
	m_manualPoseOverride = false;

	for (auto* layers : { &m_layers, &m_drivenLayers })
	{
		for (auto& layer : *layers)
		{
			layer.animationNames.clear();
			layer.retarget.clear();
			layer.retargetError.reset();
		}
	}

	if (!HasCompatibleModel())
	{
		// Pending deserialized names are kept, so they can still be resolved once a model shows up
		for (auto& layer : m_layers)
		{
			layer.animationIndex = std::nullopt;
		}

		return;
	}

	const auto& skeleton = m_model->GetSkeleton().value();

	m_localPose.resize(skeleton.nodes.size(), OvMaths::FMatrix4::Identity);
	m_globalPose.resize(skeleton.nodes.size(), OvMaths::FMatrix4::Identity);
	m_boneMatrices.resize(skeleton.bones.size(), OvMaths::FMatrix4::Identity);
	m_boneMatricesTransposed.resize(skeleton.bones.size(), OvMaths::FMatrix4::Identity);

	for (auto& layer : m_layers)
	{
		RebuildLayerRuntimeData(layer);
		ResolveLayerAnimation(layer);
	}

	for (auto& layer : m_drivenLayers)
	{
		RebuildLayerRuntimeData(layer);
	}

	MarkPoseDirty();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::RebuildLayerRuntimeData(AnimationLayer& p_layer)
{
	const auto& skeleton = m_model->GetSkeleton().value();
	const auto animationModel = GetLayerAnimationModel(p_layer);

	if (!animationModel || !animationModel->GetSkeleton().has_value())
	{
		p_layer.retargetError = "the animation source model has no skeleton";
	}
	else
	{
		p_layer.retargetError = Animation::Retarget::Build(skeleton, animationModel->GetSkeleton().value(), p_layer.boneMap, p_layer.retarget);
	}

	if (p_layer.retargetError)
	{
		p_layer.retarget.clear();

		if (p_layer.animationSourceModel)
		{
			OVLOG_WARNING("SkinnedMeshRenderer: Animation source model '" + p_layer.animationSourceModel->path + "' is not compatible with target model '" + m_model->path + "': " + *p_layer.retargetError + ".");
		}

		return;
	}

	ApplyLayerMask(p_layer);

	const auto& animations = animationModel->GetAnimations();

	p_layer.animationNames.reserve(animations.size());
	for (const auto& animation : animations)
	{
		p_layer.animationNames.push_back(animation.name);
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ApplyLayerMask(AnimationLayer& p_layer) const
{
	if (p_layer.maskRootName.empty())
	{
		return;
	}

	const auto& skeleton = m_model->GetSkeleton().value();
	const auto maskRoot = skeleton.FindNodeIndex(p_layer.maskRootName);

	if (!maskRoot.has_value())
	{
		OVLOG_WARNING("SkinnedMeshRenderer: Layer mask node '" + p_layer.maskRootName + "' does not exist in model '" + m_model->path + "'.");
		return;
	}

	// Walking up the parents rather than relying on the node order, which no format guarantees
	for (size_t targetNodeIndex = 0; targetNodeIndex < p_layer.retarget.size(); ++targetNodeIndex)
	{
		int32_t currentNodeIndex = static_cast<int32_t>(targetNodeIndex);

		for (size_t depth = 0; currentNodeIndex >= 0 && depth <= skeleton.nodes.size(); ++depth)
		{
			if (static_cast<uint32_t>(currentNodeIndex) == *maskRoot)
			{
				break;
			}

			currentNodeIndex = skeleton.nodes[currentNodeIndex].parentIndex;
		}

		if (currentNodeIndex < 0 || static_cast<uint32_t>(currentNodeIndex) != *maskRoot)
		{
			p_layer.retarget[targetNodeIndex].source = -1;
		}
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::ResolveLayerAnimation(AnimationLayer& p_layer)
{
	const std::optional<uint32_t> preservedAnimationIndex = p_layer.animationIndex;
	const float preservedTimeTicks = p_layer.timeTicks;
	const std::string requestedAnimationName = p_layer.deserializedAnimationName;

	p_layer.animationIndex = std::nullopt;
	p_layer.deserializedAnimationName.clear();

	const auto& animationNames = p_layer.animationNames;

	if (!animationNames.empty())
	{
		if (!requestedAnimationName.empty())
		{
			const auto found = std::find(animationNames.begin(), animationNames.end(), requestedAnimationName);
			p_layer.animationIndex = found != animationNames.end() ?
				std::optional<uint32_t>{ static_cast<uint32_t>(std::distance(animationNames.begin(), found)) } :
				std::optional<uint32_t>{ 0 };
		}
		else if (preservedAnimationIndex.has_value() && *preservedAnimationIndex < animationNames.size())
		{
			p_layer.animationIndex = *preservedAnimationIndex;
		}
	}

	const auto& animations = GetLayerAnimationModel(p_layer)->GetAnimations();

	if (IsLayerCompatible(p_layer) && p_layer.animationIndex.has_value() && *p_layer.animationIndex < animations.size())
	{
		const auto& animation = animations.at(*p_layer.animationIndex);
		p_layer.timeTicks = p_layer.looping ?
			WrapTime(preservedTimeTicks, animation.duration) :
			std::clamp(preservedTimeTicks, 0.0f, animation.duration);
	}
	else
	{
		p_layer.timeTicks = 0.0f;
	}
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::EvaluatePose()
{
	// A model that shows up later marks the pose again
	m_poseDirty = false;

	if (!HasCompatibleModel())
	{
		return;
	}

	m_skeletonDirty = true;

	// The nodes the ragdoll does not move keep the pose they had when it started, unless the animation drives it
	if (m_ragdoll && !m_ragdoll->IsDriven())
	{
		return;
	}

	++m_poseEvaluationCount;

	if (m_driven)
	{
		EvaluateDrivenPose();
		return;
	}

	const auto& skeleton = m_model->GetSkeleton().value();

	m_activeLayerSamples.clear();

	for (const auto& layer : m_layers)
	{
		if (layer.retarget.size() != skeleton.nodes.size())
		{
			continue;
		}

		if (!layer.animationIndex.has_value() || !(layer.weight > kMinimumLayerWeight))
		{
			continue;
		}

		const auto& animations = GetLayerAnimationModel(layer)->GetAnimations();
		if (*layer.animationIndex >= animations.size())
		{
			continue;
		}

		const auto& animation = animations.at(*layer.animationIndex);
		const float duration = std::max(animation.duration, 0.0f);
		const float sampleTime =
			duration > 0.0f ?
			(layer.looping ? WrapTime(layer.timeTicks, duration) : std::clamp(layer.timeTicks, 0.0f, duration)) :
			0.0f;

		m_activeLayerSamples.push_back({ &animation, sampleTime, duration, layer.weight, layer.looping, &layer.retarget });
	}

	for (size_t targetNodeIndex = 0; targetNodeIndex < skeleton.nodes.size(); ++targetNodeIndex)
	{
		const auto& node = skeleton.nodes[targetNodeIndex];

		OvMaths::FVector3 blendedPosition;
		OvMaths::FQuaternion blendedRotation;
		OvMaths::FVector3 blendedScale;
		float accumulatedWeight = 0.0f;

		for (const auto& activeLayer : m_activeLayerSamples)
		{
			OvMaths::FVector3 sampledPosition;
			OvMaths::FQuaternion sampledRotation;
			OvMaths::FVector3 sampledScale;
			if (!SampleNode(activeLayer, targetNodeIndex, sampledPosition, sampledRotation, sampledScale))
			{
				continue;
			}

			if (accumulatedWeight <= 0.0f)
			{
				blendedPosition = sampledPosition;
				blendedRotation = sampledRotation;
				blendedScale = sampledScale;
			}
			else
			{
				const float alpha = activeLayer.weight / (accumulatedWeight + activeLayer.weight);
				blendedPosition = OvMaths::FVector3::Lerp(blendedPosition, sampledPosition, alpha);
				blendedRotation = OvMaths::FQuaternion::Slerp(blendedRotation, sampledRotation, alpha);
				blendedScale = OvMaths::FVector3::Lerp(blendedScale, sampledScale, alpha);
			}

			accumulatedWeight += activeLayer.weight;
		}

		if (accumulatedWeight > 0.0f)
		{
			const OvMaths::FTransform blended(blendedPosition, blendedRotation, blendedScale);
			m_localPose[targetNodeIndex] = blended.GetLocalMatrix();
		}
		else
		{
			m_localPose[targetNodeIndex] = node.localBindTransform;
		}
	}

	m_manualPoseOverride = false;
}

bool OvCore::ECS::Components::CSkinnedMeshRenderer::SampleNode(const ActiveLayerSample& p_sample, size_t p_nodeIndex, OvMaths::FVector3& p_position, OvMaths::FQuaternion& p_rotation, OvMaths::FVector3& p_scale) const
{
	const auto& node = m_model->GetSkeleton()->nodes[p_nodeIndex];
	const auto& retarget = (*p_sample.retarget)[p_nodeIndex];
	if (retarget.source < 0)
	{
	return false;
	}

	const auto track = p_sample.animation->FindTrack(static_cast<uint32_t>(retarget.source));
	if (!track)
	{
	return false;
	}

	// The clip moves the bone from its own rig's rest; the same motion, turned into this model's rest and
	// scaled to this bone's rest length, starts from this model's rest (nothing changes for the same rig)
	const OvMaths::FVector3 clipPosition = SampleKeys(
		track->positionKeys,
		p_sample.sampleTime,
		p_sample.duration,
		Animation::Retarget::ClipRest(retarget, node.bindPosition),
		p_sample.looping,
		[](const auto& p_a, const auto& p_b, float p_alpha) { return OvMaths::FVector3::Lerp(p_a, p_b, p_alpha); }
	);
	p_position = Animation::Retarget::Position(retarget, node.bindPosition, clipPosition);

	// A track without rotation keys leaves the bone at this model's rest
	p_rotation = track->rotationKeys.empty() ? node.bindRotation : Animation::Retarget::Rotation(retarget, SampleKeys(
		track->rotationKeys,
		p_sample.sampleTime,
		p_sample.duration,
		node.bindRotation,
		p_sample.looping,
		[](const auto& p_a, const auto& p_b, float p_alpha) { return OvMaths::FQuaternion::Slerp(p_a, p_b, p_alpha); }
	));

	p_scale = SampleKeys(
		track->scaleKeys,
		p_sample.sampleTime,
		p_sample.duration,
		node.bindScale,
		p_sample.looping,
		[](const auto& p_a, const auto& p_b, float p_alpha) { return OvMaths::FVector3::Lerp(p_a, p_b, p_alpha); }
	);

	return true;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::EvaluateDrivenPose()
{
	const auto& skeleton = m_model->GetSkeleton().value();
	const size_t nodeCount = skeleton.nodes.size();

	// Every node starts at its rest; each layer covers what the layers before it left, by its weight, on the nodes its
	// clips drive (the nodes under its mask)
	m_drivenPositions.resize(nodeCount);
	m_drivenRotations.resize(nodeCount);
	m_drivenScales.resize(nodeCount);
	m_drivenTouched.assign(nodeCount, 0);

	for (size_t nodeIndex = 0; nodeIndex < nodeCount; ++nodeIndex)
	{
		m_drivenPositions[nodeIndex] = skeleton.nodes[nodeIndex].bindPosition;
		m_drivenRotations[nodeIndex] = skeleton.nodes[nodeIndex].bindRotation;
		m_drivenScales[nodeIndex] = skeleton.nodes[nodeIndex].bindScale;
	}

	for (uint32_t layerIndex = 0; layerIndex < m_drivenLayers.size(); ++layerIndex)
	{
		const auto& layer = m_drivenLayers[layerIndex];
		const float layerWeight = layerIndex < m_drivenWeights.size() ? std::clamp(m_drivenWeights[layerIndex], 0.0f, 1.0f) : 1.0f;

		if (layer.retarget.size() != nodeCount || !(layerWeight > kMinimumLayerWeight))
		{
			continue;
		}

		const auto& animations = GetLayerAnimationModel(layer)->GetAnimations();

		m_activeLayerSamples.clear();
		for (const auto& sample : m_drivenSamples)
		{
			if (sample.layer != layerIndex || sample.clip >= animations.size() || !(sample.weight > kMinimumLayerWeight))
			{
				continue;
			}

			const auto& animation = animations[sample.clip];
			const float duration = std::max(animation.duration, 0.0f);
			const float ticks = sample.time * animation.GetEffectiveTicksPerSecond();
			const float sampleTime =
				duration > 0.0f ?
				(sample.looping ? WrapTime(ticks, duration) : std::clamp(ticks, 0.0f, duration)) :
				0.0f;

			m_activeLayerSamples.push_back({ &animation, sampleTime, duration, sample.weight, sample.looping, &layer.retarget });
		}

		if (m_activeLayerSamples.empty())
		{
			continue;
		}

		for (size_t nodeIndex = 0; nodeIndex < nodeCount; ++nodeIndex)
		{
			OvMaths::FVector3 blendedPosition;
			OvMaths::FQuaternion blendedRotation;
			OvMaths::FVector3 blendedScale;
			float accumulatedWeight = 0.0f;

			for (const auto& activeLayer : m_activeLayerSamples)
			{
				OvMaths::FVector3 sampledPosition;
				OvMaths::FQuaternion sampledRotation;
				OvMaths::FVector3 sampledScale;
				if (!SampleNode(activeLayer, nodeIndex, sampledPosition, sampledRotation, sampledScale))
				{
					continue;
				}

				if (accumulatedWeight <= 0.0f)
				{
					blendedPosition = sampledPosition;
					blendedRotation = sampledRotation;
					blendedScale = sampledScale;
				}
				else
				{
					const float alpha = activeLayer.weight / (accumulatedWeight + activeLayer.weight);
					blendedPosition = OvMaths::FVector3::Lerp(blendedPosition, sampledPosition, alpha);
					blendedRotation = OvMaths::FQuaternion::Slerp(blendedRotation, sampledRotation, alpha);
					blendedScale = OvMaths::FVector3::Lerp(blendedScale, sampledScale, alpha);
				}

				accumulatedWeight += activeLayer.weight;
			}

			if (accumulatedWeight <= 0.0f)
			{
				continue;
			}

			// A layer at its full weight replaces what is below; a lighter one blends with it (the rest, for the first).
			// Its clips cover the node as much as they weigh: a layer fading to an empty state lets what is below
			// show through
			const float alpha = layerWeight * std::min(accumulatedWeight, 1.0f);
			if (alpha >= 1.0f)
			{
				m_drivenPositions[nodeIndex] = blendedPosition;
				m_drivenRotations[nodeIndex] = blendedRotation;
				m_drivenScales[nodeIndex] = blendedScale;
			}
			else
			{
				m_drivenPositions[nodeIndex] = OvMaths::FVector3::Lerp(m_drivenPositions[nodeIndex], blendedPosition, alpha);
				m_drivenRotations[nodeIndex] = OvMaths::FQuaternion::Slerp(m_drivenRotations[nodeIndex], blendedRotation, alpha);
				m_drivenScales[nodeIndex] = OvMaths::FVector3::Lerp(m_drivenScales[nodeIndex], blendedScale, alpha);
			}

			m_drivenTouched[nodeIndex] = 1;
		}
	}

	for (size_t nodeIndex = 0; nodeIndex < nodeCount; ++nodeIndex)
	{
		m_localPose[nodeIndex] = m_drivenTouched[nodeIndex] ?
			OvMaths::FTransform(m_drivenPositions[nodeIndex], m_drivenRotations[nodeIndex], m_drivenScales[nodeIndex]).GetLocalMatrix() :
			skeleton.nodes[nodeIndex].localBindTransform;
	}

	m_manualPoseOverride = false;
}

std::optional<uint32_t> OvCore::ECS::Components::CSkinnedMeshRenderer::GetNodeIndexFromBoneIndex(uint32_t p_boneIndex) const
{
	if (!HasCompatibleModel())
	{
		return std::nullopt;
	}

	const auto& skeleton = m_model->GetSkeleton().value();
	if (p_boneIndex >= skeleton.bones.size())
	{
		return std::nullopt;
	}

	const uint32_t nodeIndex = skeleton.bones[p_boneIndex].nodeIndex;
	if (nodeIndex >= m_localPose.size())
	{
		return std::nullopt;
	}

	return nodeIndex;
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::RecomputeBoneMatricesFromLocalPose()
{
	m_skeletonDirty = false;

	if (!HasCompatibleModel())
	{
		return;
	}

	const auto& skeleton = m_model->GetSkeleton().value();
	if (
		m_localPose.size() != skeleton.nodes.size() ||
		m_globalPose.size() != skeleton.nodes.size() ||
		m_boneMatrices.size() != skeleton.bones.size() ||
		m_boneMatricesTransposed.size() != skeleton.bones.size()
	)
	{
		return;
	}

	const bool hasRagdoll = m_ragdoll && m_ragdollPartByNode.size() == skeleton.nodes.size();
	const bool drivenRagdoll = hasRagdoll && m_ragdoll->IsDriven();

	// The ragdoll's bodies stand in the world: they are brought back into the model's space
	const OvMaths::FMatrix4 worldToModel = hasRagdoll ?
		OvMaths::FMatrix4::Inverse(owner.transform.GetWorldMatrix()) :
		OvMaths::FMatrix4::Identity;

	// A driven ragdoll is drawn at the frame's time, as its animation is: its bodies moved on from the last step. Let go, it
	// is drawn between the last two
	const float drawnTime = drivenRagdoll ? m_ragdoll->GetDrawnTime(OVSERVICE(OvPhysics::Core::PhysicsEngine).GetTimeSinceStep()) : 0.0f;

	if (drivenRagdoll)
	{
		m_ragdollPhysicsPose.resize(skeleton.nodes.size());
		m_ragdollTargetPose.resize(skeleton.nodes.size());
	}

	for (size_t nodeIndex = 0; nodeIndex < skeleton.nodes.size(); ++nodeIndex)
	{
		const bool constrained = nodeIndex < m_constrainedNodes.size() && m_constrainedNodes[nodeIndex];
		const auto parentIndex = skeleton.nodes[nodeIndex].parentIndex;
		const auto parent = static_cast<size_t>(std::max(parentIndex, 0));

		// A constraint's rotation stands in for the pose's
		const auto& local = constrained ? m_constraintPose[nodeIndex] : m_localPose[nodeIndex];

		if (hasRagdoll && m_ragdollPartByNode[nodeIndex] >= 0)
		{
			const auto part = static_cast<size_t>(m_ragdollPartByNode[nodeIndex]);

			const OvMaths::FMatrix4 body = worldToModel *
				OvMaths::FMatrix4::Translation(m_ragdoll->GetPartPosition(part, drawnTime)) *
				OvMaths::FQuaternion::ToMatrix4(OvMaths::FQuaternion::Normalize(m_ragdoll->GetPartRotation(part, drawnTime))) *
				OvMaths::FMatrix4::Scaling(m_ragdollPartScales[part]);

			if (!drivenRagdoll)
			{
				m_globalPose[nodeIndex] = body;
				continue;
			}

			// A driven part is turned over its parent as the physics has them both, under its parent as it is drawn: what
			// a constraint turned above it turns it too, and a constraint on it turns it in place of the physics
			m_ragdollTargetPose[nodeIndex] = parentIndex >= 0 ? m_ragdollTargetPose[parent] * local : local;
			m_ragdollPhysicsPose[nodeIndex] = body;

			OvMaths::FMatrix4 physicsLocal = parentIndex >= 0 ? OvMaths::FMatrix4::Inverse(m_ragdollPhysicsPose[parent]) * body : body;

			if (constrained)
			{
				OvMaths::FVector3 position;
				OvMaths::FQuaternion rotation;
				OvMaths::FVector3 scale;
				OvMaths::FVector3 constraintPosition;
				OvMaths::FQuaternion constraintRotation;
				OvMaths::FVector3 constraintScale;
				DecomposeTransform(physicsLocal, position, rotation, scale);
				DecomposeTransform(m_constraintPose[nodeIndex], constraintPosition, constraintRotation, constraintScale);
				physicsLocal = OvMaths::FTransform(position, constraintRotation, scale).GetLocalMatrix();
			}

			// Its joint holds in the drawing: the physics leave it apart by what they have not solved, and by what
			// moving two turning bodies on to the frame's time adds. The bone would be drawn stretched
			if (m_ragdollParentPart[part] >= 0)
			{
				physicsLocal.data[3] = local.data[3];
				physicsLocal.data[7] = local.data[7];
				physicsLocal.data[11] = local.data[11];
			}

			m_globalPose[nodeIndex] = parentIndex >= 0 ? m_globalPose[parent] * physicsLocal : physicsLocal;
			continue;
		}

		if (drivenRagdoll)
		{
			m_ragdollTargetPose[nodeIndex] = parentIndex >= 0 ? m_ragdollTargetPose[parent] * local : local;
			m_ragdollPhysicsPose[nodeIndex] = parentIndex >= 0 ? m_ragdollPhysicsPose[parent] * m_localPose[nodeIndex] : m_localPose[nodeIndex];
		}

		m_globalPose[nodeIndex] =
			parentIndex >= 0 ?
			m_globalPose[parent] * local :
			local;
	}

	for (size_t boneIndex = 0; boneIndex < skeleton.bones.size(); ++boneIndex)
	{
		const auto& bone = skeleton.bones[boneIndex];
		m_boneMatrices[boneIndex] =
			bone.nodeIndex < m_globalPose.size() ?
			m_globalPose[bone.nodeIndex] * bone.offsetMatrix :
			OvMaths::FMatrix4::Identity;

		m_boneMatricesTransposed[boneIndex] = OvMaths::FMatrix4::Transpose(m_boneMatrices[boneIndex]);
	}

	++m_poseVersion;
	++m_skeletonUpdateCount;
}

float OvCore::ECS::Components::CSkinnedMeshRenderer::GetAnimationDurationSeconds(uint32_t p_layer) const
{
	const auto layer = FindLayer(p_layer);
	if (!layer || !IsLayerCompatible(*layer) || !layer->animationIndex.has_value())
	{
		return 0.0f;
	}

	const auto& animation = GetLayerAnimationModel(*layer)->GetAnimations().at(*layer->animationIndex);
	return animation.GetDurationSeconds();
}

void OvCore::ECS::Components::CSkinnedMeshRenderer::UpdatePlayback(AnimationLayer& p_layer, float p_deltaTime)
{
	if (!IsLayerCompatible(p_layer) || !p_layer.animationIndex.has_value())
	{
		return;
	}

	const auto& animations = GetLayerAnimationModel(p_layer)->GetAnimations();
	if (*p_layer.animationIndex >= animations.size())
	{
		return;
	}

	const auto& animation = animations.at(*p_layer.animationIndex);
	if (animation.duration <= 0.0f)
	{
		return;
	}

	if (std::abs(p_layer.speed) <= std::numeric_limits<float>::epsilon())
	{
		return;
	}

	const float ticksPerSecond = animation.GetEffectiveTicksPerSecond();
	p_layer.timeTicks += p_deltaTime * ticksPerSecond * p_layer.speed;

	if (p_layer.looping)
	{
		p_layer.timeTicks = WrapTime(p_layer.timeTicks, animation.duration);
	}
	else
	{
		const float clamped = std::clamp(p_layer.timeTicks, 0.0f, animation.duration);
		const bool reachedStart = clamped <= 0.0f && p_layer.speed < 0.0f;
		const bool reachedEnd = clamped >= animation.duration && p_layer.speed > 0.0f;
		p_layer.timeTicks = clamped;
		if (reachedStart || reachedEnd)
		{
			p_layer.playing = false;
		}
	}
}
