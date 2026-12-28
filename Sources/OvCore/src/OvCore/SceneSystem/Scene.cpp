/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <tinyxml2.h>
#include <tracy/Tracy.hpp>

#include <OvDebug/Assertion.h>
#include <OvDebug/Logger.h>
#include <OvCore/ECS/Components/CAmbientSphereLight.h>
#include <OvCore/ECS/Components/CDirectionalLight.h>
#include <OvCore/ECS/Components/CMaterialRenderer.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Helpers/Serializer.h>
#include <OvCore/ResourceManagement/MaterialManager.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvCore/SceneSystem/PrefabOperations.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvTools/Utils/PathParser.h>

OvCore::SceneSystem::Scene::Scene(
	const std::filesystem::path& p_projectAssetsPath,
	const std::filesystem::path& p_engineAssetsPath
) :
	m_projectAssetsPath(p_projectAssetsPath),
	m_engineAssetsPath(p_engineAssetsPath),
	m_navigation(std::make_unique<Navigation::NavMesh>())
{

}

OvCore::SceneSystem::Scene::~Scene()
{
	DestroyAllActors();

	m_actorsByGUID.clear();
	m_shadowedActorsByGUID.clear();
}

void OvCore::SceneSystem::Scene::AddDefaultCamera()
{
	auto& camera = CreateActor("Main Camera");
	camera.AddComponent<ECS::Components::CCamera>();
	camera.transform.SetLocalPosition({ 0.0f, 3.0f, 8.0f });
	camera.transform.SetLocalRotation(OvMaths::FQuaternion({ 20.0f, 180.0f, 0.0f }));
}

void OvCore::SceneSystem::Scene::AddDefaultLights()
{
	auto& directionalLight = CreateActor("Directional Light");
	directionalLight.AddComponent<ECS::Components::CDirectionalLight>().SetIntensity(1.0f);
	directionalLight.transform.SetLocalPosition({ 0.0f, 10.0f, 0.0f });
	directionalLight.transform.SetLocalRotation(OvMaths::FQuaternion({ 120.0f, -40.0f, 0.0f }));
}

void OvCore::SceneSystem::Scene::AddDefaultReflections()
{
	auto& reflectionProbe = CreateActor("Reflection Probe");
	reflectionProbe.AddComponent<ECS::Components::CReflectionProbe>();
	reflectionProbe.transform.SetLocalPosition({ 0.0f, 3.0f, 0.0f });
}

void OvCore::SceneSystem::Scene::AddDefaultPostProcessStack()
{
	auto& postProcessStack = CreateActor("Post Process Stack");
	postProcessStack.AddComponent<ECS::Components::CPostProcessStack>();
}

void OvCore::SceneSystem::Scene::AddDefaultSkysphere()
{
	auto& skysphere = CreateActor("Skysphere");
	auto& materialRenderer = skysphere.AddComponent<ECS::Components::CMaterialRenderer>();
	auto& modelRenderer = skysphere.AddComponent<ECS::Components::CModelRenderer>();
	modelRenderer.SetFrustumBehaviour(ECS::Components::CModelRenderer::EFrustumBehaviour::DISABLED);

	auto skysphereMaterial = Global::ServiceLocator::Get<ResourceManagement::MaterialManager>().GetResource(":Materials\\Skysphere.lomat");
	auto sphereModel = Global::ServiceLocator::Get<ResourceManagement::ModelManager>().GetResource(":Models\\Sphere.fbx");
	
	if (skysphereMaterial)
	{
		materialRenderer.SetMaterialAtIndex(0, *skysphereMaterial);
	}

	if (sphereModel)
	{
		modelRenderer.SetModel(sphereModel);
	}
}

void OvCore::SceneSystem::Scene::AddDefaultAtmosphere()
{
	auto& atmosphere = CreateActor("Atmosphere");
	auto& materialRenderer = atmosphere.AddComponent<ECS::Components::CMaterialRenderer>();
	auto& modelRenderer = atmosphere.AddComponent<ECS::Components::CModelRenderer>();
	modelRenderer.SetFrustumBehaviour(ECS::Components::CModelRenderer::EFrustumBehaviour::DISABLED);

	auto atmosphereMaterial = Global::ServiceLocator::Get<ResourceManagement::MaterialManager>().GetResource(":Materials\\Atmosphere.lomat");
	auto sphereModel = Global::ServiceLocator::Get<ResourceManagement::ModelManager>().GetResource(":Models\\Sphere.fbx");

	if (atmosphereMaterial)
	{
		materialRenderer.SetMaterialAtIndex(0, *atmosphereMaterial);
	}

	if (sphereModel)
	{
		modelRenderer.SetModel(sphereModel);
	}
}

void OvCore::SceneSystem::Scene::Play()
{
	m_isPlaying = true;

	/* Wake up actors to allow them to react to OnEnable, OnDisable and OnDestroy, */
	std::for_each(m_actors.begin(), m_actors.end(), [](ECS::Actor * p_element) { p_element->SetSleeping(false); });

	/* Iterate over a copy to prevent iterator invalidation if CreateActor is called during callbacks */
	auto actors = m_actors;
	std::for_each(actors.begin(), actors.end(), [](ECS::Actor * p_element) { if (p_element->IsActive()) p_element->OnAwake(); });
	std::for_each(actors.begin(), actors.end(), [](ECS::Actor * p_element) { if (p_element->IsActive()) p_element->OnEnable(); });
	std::for_each(actors.begin(), actors.end(), [](ECS::Actor * p_element) { if (p_element->IsActive()) p_element->OnStart(); });
}

bool OvCore::SceneSystem::Scene::IsPlaying() const
{
	return m_isPlaying;
}

OvTools::Eventing::Event<float> OvCore::SceneSystem::Scene::UpdateEvent;
OvTools::Eventing::Event<float> OvCore::SceneSystem::Scene::LateUpdateEvent;

void OvCore::SceneSystem::Scene::Update(float p_deltaTime)
{
	ZoneScoped;
	UpdateEvent.Invoke(p_deltaTime);

	auto actors = m_actors;
	std::for_each(actors.begin(), actors.end(), std::bind(std::mem_fn(&ECS::Actor::OnUpdate), std::placeholders::_1, p_deltaTime));
}

void OvCore::SceneSystem::Scene::FixedUpdate(float p_deltaTime)
{
	ZoneScoped;
	auto actors = m_actors;
	std::for_each(actors.begin(), actors.end(), std::bind(std::mem_fn(&ECS::Actor::OnFixedUpdate), std::placeholders::_1, p_deltaTime));
}

void OvCore::SceneSystem::Scene::LateUpdate(float p_deltaTime)
{
	ZoneScoped;
	UpdateAnimators(p_deltaTime);

	auto actors = m_actors;
	std::for_each(actors.begin(), actors.end(), std::bind(std::mem_fn(&ECS::Actor::OnLateUpdate), std::placeholders::_1, p_deltaTime));

	LateUpdateEvent.Invoke(p_deltaTime);

	UpdateAnimationConstraints(p_deltaTime);
	UpdateSkinnedMeshes();
	UpdateBoneAttachments();
	UpdateParticleSystems(p_deltaTime);
}

void OvCore::SceneSystem::Scene::UpdateAnimators(float p_deltaTime)
{
	ZoneScoped;

	// Moving a graph on adds or removes no component: the list can be walked as it is
	for (auto animator : m_fastAccessComponents.animators)
	{
		if (animator->owner.IsActive())
		{
			animator->Apply(*this, p_deltaTime);
		}
	}
}

void OvCore::SceneSystem::Scene::UpdateAnimationConstraints(float p_deltaTime)
{
	ZoneScoped;

	const bool constrained =
		!m_fastAccessComponents.lookAts.empty() ||
		!m_fastAccessComponents.twoBoneIKs.empty() ||
		!m_fastAccessComponents.springBones.empty();

	// Once the last constraint is gone, the bones it turned are let go one last time
	if (!constrained && !m_constraintsApplied)
	{
		return;
	}

	m_constraintsApplied = constrained;

	// Each frame starts again from the pose the clips and the scripts left
	for (auto skinnedMeshRenderer : m_fastAccessComponents.skinnedMeshRenderers)
	{
		skinnedMeshRenderer->ClearConstraintRotations();
	}

	for (auto lookAt : m_fastAccessComponents.lookAts)
	{
		if (lookAt->owner.IsActive())
		{
			lookAt->Apply(*this, p_deltaTime);
		}
	}

	// A two-bone chain may place a bone attachment its target rides, which adds or removes no component
	for (auto twoBoneIK : m_fastAccessComponents.twoBoneIKs)
	{
		if (twoBoneIK->owner.IsActive())
		{
			twoBoneIK->Apply(*this, p_deltaTime);
		}
	}

	for (auto springBones : m_fastAccessComponents.springBones)
	{
		if (springBones->owner.IsActive())
		{
			springBones->Apply(*this, p_deltaTime);
		}
	}
}

void OvCore::SceneSystem::Scene::UpdateSkinnedMeshes()
{
	ZoneScoped;

	// Working a pose out adds or removes no component: the list can be walked as it is
	for (auto skinnedMeshRenderer : m_fastAccessComponents.skinnedMeshRenderers)
	{
		if (skinnedMeshRenderer->owner.IsActive())
		{
			skinnedMeshRenderer->UpdatePose();
		}
	}
}

void OvCore::SceneSystem::Scene::UpdateParticleSystems(float p_deltaTime)
{
	ZoneScoped;

	// Simulating adds or removes no component: the list can be walked as it is
	for (auto particleSystem : m_fastAccessComponents.particleSystems)
	{
		if (particleSystem->owner.IsActive())
		{
			particleSystem->Simulate(p_deltaTime);
		}
	}
}

void OvCore::SceneSystem::Scene::UpdateBoneAttachments()
{
	ZoneScoped;

	auto& attachments = m_fastAccessComponents.boneAttachments;

	if (attachments.empty())
	{
		return;
	}

	// Parents first: an attachment riding on another's actor, or under it, is placed once that one is
	const auto depth = [](const ECS::Actor& p_actor) {
		uint32_t result = 0;
		for (auto parent = p_actor.GetParent(); parent; parent = parent->GetParent()) ++result;
		return result;
	};

	std::stable_sort(attachments.begin(), attachments.end(), [&](const auto* p_left, const auto* p_right) {
		return depth(p_left->owner) < depth(p_right->owner);
	});

	for (auto attachment : attachments)
	{
		if (attachment->owner.IsActive())
		{
			attachment->Apply(*this);
		}
	}
}

void OvCore::SceneSystem::Scene::PlaceBoneAttachments(const ECS::Actor& p_actor)
{
	// The attachments of the actor and of its ancestors, the actor's first: deeper than that, none is placed
	std::array<ECS::Components::CBoneAttachment*, 16> chain{};
	size_t count = 0;

	for (auto actor = &p_actor; actor && count < chain.size(); actor = actor->GetParent())
	{
		if (const auto attachment = actor->GetBoneAttachment(); attachment && actor->IsActive())
		{
			chain[count++] = attachment;
		}
	}

	// From the top down: an attachment under another is placed once the one above it is
	while (count > 0)
	{
		chain[--count]->Apply(*this);
	}
}

std::optional<size_t> OvCore::SceneSystem::Scene::GetRootIndex(const ECS::Actor& p_actor) const
{
	if (p_actor.HasParent())
	{
		return std::nullopt;
	}

	size_t index = 0;
	for (const auto* actor : m_actors)
	{
		if (actor == &p_actor)
		{
			return index;
		}

		index += actor->HasParent() ? 0 : 1;
	}

	return std::nullopt;
}

bool OvCore::SceneSystem::Scene::SetRootIndex(ECS::Actor& p_actor, size_t p_index)
{
	const auto found = std::find(m_actors.begin(), m_actors.end(), &p_actor);
	if (p_actor.HasParent() || found == m_actors.end())
	{
		return false;
	}

	m_actors.erase(found);

	// Before the root that is to follow it, else after the last root
	size_t roots = 0;
	auto position = m_actors.end();

	for (auto it = m_actors.begin(); it != m_actors.end(); ++it)
	{
		if ((*it)->HasParent())
		{
			continue;
		}

		if (roots == p_index)
		{
			position = it;
			break;
		}

		++roots;
	}

	m_actors.insert(position, &p_actor);
	return true;
}

OvCore::ECS::Actor& OvCore::SceneSystem::Scene::CreateActor()
{
	return CreateActor("New Actor");
}

OvCore::ECS::Actor& OvCore::SceneSystem::Scene::CreateActor(const std::string& p_name, const std::string& p_tag)
{
	m_actors.push_back(new OvCore::ECS::Actor(m_availableID++, p_name, p_tag, m_isPlaying));
	ECS::Actor& instance = *m_actors.back();
	instance.ComponentAddedEvent	+= std::bind(&Scene::OnComponentAdded, this, std::placeholders::_1);
	instance.ComponentRemovedEvent	+= std::bind(&Scene::OnComponentRemoved, this, std::placeholders::_1);
	instance.GUIDChangedEvent		+= [this](ECS::Actor& p_actor, uint64_t p_previousGUID)
	{
		UnindexActorGUID(&p_actor, p_previousGUID);
		IndexActorGUID(p_actor, p_actor.GetGUID());
	};
	IndexActorGUID(instance, instance.GetGUID());
	if (m_batchActorCreation)
	{
		m_batchCreatedActors.push_back(std::ref(instance));
	}
	else if (m_isPlaying)
	{
		instance.SetSleeping(false);
		if (instance.IsActive())
		{
			instance.OnAwake();
			instance.OnEnable();
			instance.OnStart();
		}
	}
	return instance;
}

std::filesystem::path OvCore::SceneSystem::Scene::GetRealAssetPath(const std::string& p_path) const
{
	return OvTools::Utils::PathParser::FindFileToRead(OvTools::Utils::PathParser::GetRealPath(
		std::filesystem::path{ p_path },
		m_engineAssetsPath,
		m_projectAssetsPath
	));
}

void OvCore::SceneSystem::Scene::BeginBatchActorCreation()
{
	OVASSERT(!m_batchActorCreation, "Cannot begin an actor creation batch while another one is still active.");
	m_batchActorCreation = true;
	m_batchCreatedActors.clear();
}

void OvCore::SceneSystem::Scene::EndBatchActorCreation(bool p_startCreatedActors)
{
	OVASSERT(m_batchActorCreation, "No active actor creation batch to end.");

	std::vector<std::reference_wrapper<ECS::Actor>> actors;
	actors.swap(m_batchCreatedActors);
	m_batchActorCreation = false;

	if (p_startCreatedActors && m_isPlaying)
	{
		for (auto actor : actors)
		{
			actor.get().SetSleeping(false);
		}

		for (auto actor : actors)
		{
			if (actor.get().IsActive())
			{
				actor.get().OnAwake();
			}
		}

		for (auto actor : actors)
		{
			if (actor.get().IsActive())
			{
				actor.get().OnEnable();
			}
		}

		for (auto actor : actors)
		{
			if (actor.get().IsActive())
			{
				actor.get().OnStart();
			}
		}
	}
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::InstantiatePrefab(const std::string& p_prefabPath)
{
	return InstantiatePrefabInternal(p_prefabPath, std::nullopt);
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::InstantiatePrefab(const std::string& p_prefabPath, ECS::Actor& p_parent)
{
	return InstantiatePrefabInternal(p_prefabPath, p_parent);
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::InstantiatePrefabInternal(
	const std::string& p_prefabPath,
	OvTools::Utils::OptRef<ECS::Actor> p_parent)
{
	using EFileType = OvTools::Utils::PathParser::EFileType;

	if (p_prefabPath.empty())
	{
		OVLOG_ERROR("Failed to instantiate prefab: no prefab selected.");
		return nullptr;
	}

	if (OvTools::Utils::PathParser::GetFileType(p_prefabPath) != EFileType::PREFAB)
	{
		OVLOG_ERROR("Failed to instantiate prefab: \"" + p_prefabPath + "\" is not a prefab.");
		return nullptr;
	}

	const std::filesystem::path realPath = GetRealAssetPath(p_prefabPath);
	BeginBatchActorCreation();

	auto* instantiatedRoot = PrefabOperations::InstantiateFromFile(
		realPath,
		[this]() -> ECS::Actor&
		{
			return CreateActor();
		}
	);

	if (!instantiatedRoot)
	{
		EndBatchActorCreation(false);
		OVLOG_ERROR("Failed to instantiate prefab from: " + realPath.string());
		return nullptr;
	}

	PrefabOperations::SetRootPrefabSourceAndNormalizeChildren(
		*instantiatedRoot,
		OvTools::Utils::PathParser::MakeNonWindowsStyle(std::filesystem::path{ p_prefabPath }.generic_string())
	);

	const std::string prefabName = realPath.stem().string();
	if (!prefabName.empty())
	{
		instantiatedRoot->SetName(prefabName);
	}

	if (p_parent)
	{
		instantiatedRoot->SetParent(p_parent.value());
	}

	EndBatchActorCreation(true);

	return instantiatedRoot;
}

bool OvCore::SceneSystem::Scene::DestroyActor(ECS::Actor& p_target)
{
	auto found = std::find_if(m_actors.begin(), m_actors.end(), [&p_target](OvCore::ECS::Actor* element)
	{
		return element == &p_target;
	});

	if (found != m_actors.end())
	{
		const uint64_t guid = p_target.GetGUID();
		delete *found;
		UnindexActorGUID(&p_target, guid);
		m_actors.erase(found);
		return true;
	}
	else
	{
		return false;
	}
}

void OvCore::SceneSystem::Scene::MoveActorToBack(ECS::Actor& p_actor)
{
	auto found = std::find(m_actors.begin(), m_actors.end(), &p_actor);

	if (found != m_actors.end())
	{
		std::rotate(found, found + 1, m_actors.end());
	}
}

void OvCore::SceneSystem::Scene::CollectGarbages()
{
	m_actors.erase(std::remove_if(m_actors.begin(), m_actors.end(), [this](ECS::Actor* element)
	{ 
		bool isGarbage = !element->IsAlive();
		if (isGarbage)
		{
			const uint64_t guid = element->GetGUID();
			delete element;
			UnindexActorGUID(element, guid);
		}
		return isGarbage;
	}), m_actors.end());
}

void OvCore::SceneSystem::Scene::DestroyAllActors()
{
	// By index: a callback may create actors, which are prepared and deleted too
	for (size_t index = 0; index < m_actors.size(); ++index)
	{
		m_actors[index]->PrepareForDeletion();
	}

	while (!m_actors.empty())
	{
		ECS::Actor* actor = m_actors.back();
		m_actors.pop_back();

		const uint64_t guid = actor->GetGUID();
		delete actor;
		UnindexActorGUID(actor, guid);
	}
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::FindActorByName(const std::string& p_name) const
{
	auto result = std::find_if(m_actors.begin(), m_actors.end(), [p_name](OvCore::ECS::Actor* element)
	{ 
		return element->GetName() == p_name;
	});

	if (result != m_actors.end())
		return *result;
	else
		return nullptr;
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::FindActorByTag(const std::string & p_tag) const
{
	auto result = std::find_if(m_actors.begin(), m_actors.end(), [p_tag](OvCore::ECS::Actor* element)
	{
		return element->GetTag() == p_tag;
	});

	if (result != m_actors.end())
		return *result;
	else
		return nullptr;
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::FindActorByID(int64_t p_id) const
{
	auto result = std::find_if(m_actors.begin(), m_actors.end(), [p_id](OvCore::ECS::Actor* element)
	{
		return element->GetID() == p_id;
	});

	if (result != m_actors.end())
		return *result;
	else
		return nullptr;
}

OvCore::ECS::Actor* OvCore::SceneSystem::Scene::FindActorByGUID(uint64_t p_guid) const
{
	const auto found = m_actorsByGUID.find(p_guid);
	return found != m_actorsByGUID.end() ? found->second : nullptr;
}

void OvCore::SceneSystem::Scene::IndexActorGUID(ECS::Actor& p_actor, uint64_t p_guid)
{
	if (!m_actorsByGUID.try_emplace(p_guid, &p_actor).second)
	{
		m_shadowedActorsByGUID.emplace(p_guid, &p_actor);
	}
}

void OvCore::SceneSystem::Scene::UnindexActorGUID(const ECS::Actor* p_actor, uint64_t p_guid)
{
	// The actor is only compared here, it may already be deleted
	if (auto found = m_actorsByGUID.find(p_guid); found != m_actorsByGUID.end() && found->second == p_actor)
	{
		if (auto shadowed = m_shadowedActorsByGUID.find(p_guid); shadowed != m_shadowedActorsByGUID.end())
		{
			found->second = shadowed->second;
			m_shadowedActorsByGUID.erase(shadowed);
		}
		else
		{
			m_actorsByGUID.erase(found);
		}

		return;
	}

	const auto [first, last] = m_shadowedActorsByGUID.equal_range(p_guid);
	const auto shadowed = std::find_if(first, last, [p_actor](const auto& p_entry) { return p_entry.second == p_actor; });

	if (shadowed != last)
	{
		m_shadowedActorsByGUID.erase(shadowed);
	}
}

std::vector<std::reference_wrapper<OvCore::ECS::Actor>> OvCore::SceneSystem::Scene::FindActorsByName(const std::string & p_name) const
{
	std::vector<std::reference_wrapper<OvCore::ECS::Actor>> actors;

	for (auto actor : m_actors)
	{
		if (actor->GetName() == p_name)
			actors.push_back(std::ref(*actor));
	}

	return actors;
}

std::vector<std::reference_wrapper<OvCore::ECS::Actor>> OvCore::SceneSystem::Scene::FindActorsByTag(const std::string & p_tag) const
{
	std::vector<std::reference_wrapper<OvCore::ECS::Actor>> actors;

	for (auto actor : m_actors)
	{
		if (actor->GetTag() == p_tag)
			actors.push_back(std::ref(*actor));
	}

	return actors;
}

OvCore::ECS::Components::CCamera* OvCore::SceneSystem::Scene::FindMainCamera() const
{
	for (OvCore::ECS::Components::CCamera* camera : m_fastAccessComponents.cameras)
	{
		if (camera->owner.IsActive() && !camera->GetTargetTexture())
		{
			return camera;
		}
	}

	return nullptr;
}

void OvCore::SceneSystem::Scene::OnComponentAdded(ECS::Components::AComponent& p_compononent)
{
	if (auto result = dynamic_cast<ECS::Components::CModelRenderer*>(&p_compononent))
		m_fastAccessComponents.modelRenderers.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CCamera*>(&p_compononent))
		m_fastAccessComponents.cameras.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CLight*>(&p_compononent))
		m_fastAccessComponents.lights.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CPostProcessStack*>(&p_compononent))
		m_fastAccessComponents.postProcessStacks.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CReflectionProbe*>(&p_compononent))
		m_fastAccessComponents.reflectionProbes.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CBoneAttachment*>(&p_compononent))
	{
		m_fastAccessComponents.boneAttachments.push_back(result);
		result->owner.SetBoneAttachment(result);
	}

	if (auto result = dynamic_cast<ECS::Components::CParticleSystem*>(&p_compononent))
		m_fastAccessComponents.particleSystems.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CTerrain*>(&p_compononent))
		m_fastAccessComponents.terrains.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CVegetation*>(&p_compononent))
		m_fastAccessComponents.vegetations.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CSkinnedMeshRenderer*>(&p_compononent))
		m_fastAccessComponents.skinnedMeshRenderers.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CAnimator*>(&p_compononent))
		m_fastAccessComponents.animators.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CLookAt*>(&p_compononent))
		m_fastAccessComponents.lookAts.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CTwoBoneIK*>(&p_compononent))
		m_fastAccessComponents.twoBoneIKs.push_back(result);

	if (auto result = dynamic_cast<ECS::Components::CSpringBones*>(&p_compononent))
		m_fastAccessComponents.springBones.push_back(result);
}

void OvCore::SceneSystem::Scene::OnComponentRemoved(ECS::Components::AComponent& p_compononent)
{
	if (auto result = dynamic_cast<ECS::Components::CModelRenderer*>(&p_compononent))
		m_fastAccessComponents.modelRenderers.erase(std::remove(m_fastAccessComponents.modelRenderers.begin(), m_fastAccessComponents.modelRenderers.end(), result), m_fastAccessComponents.modelRenderers.end());

	if (auto result = dynamic_cast<ECS::Components::CCamera*>(&p_compononent))
		m_fastAccessComponents.cameras.erase(std::remove(m_fastAccessComponents.cameras.begin(), m_fastAccessComponents.cameras.end(), result), m_fastAccessComponents.cameras.end());

	if (auto result = dynamic_cast<ECS::Components::CLight*>(&p_compononent))
		m_fastAccessComponents.lights.erase(std::remove(m_fastAccessComponents.lights.begin(), m_fastAccessComponents.lights.end(), result), m_fastAccessComponents.lights.end());

	if (auto result = dynamic_cast<ECS::Components::CPostProcessStack*>(&p_compononent))
		m_fastAccessComponents.postProcessStacks.erase(std::remove(m_fastAccessComponents.postProcessStacks.begin(), m_fastAccessComponents.postProcessStacks.end(), result), m_fastAccessComponents.postProcessStacks.end());

	if (auto result = dynamic_cast<ECS::Components::CReflectionProbe*>(&p_compononent))
		m_fastAccessComponents.reflectionProbes.erase(std::remove(m_fastAccessComponents.reflectionProbes.begin(), m_fastAccessComponents.reflectionProbes.end(), result), m_fastAccessComponents.reflectionProbes.end());

	if (auto result = dynamic_cast<ECS::Components::CBoneAttachment*>(&p_compononent))
	{
		m_fastAccessComponents.boneAttachments.erase(std::remove(m_fastAccessComponents.boneAttachments.begin(), m_fastAccessComponents.boneAttachments.end(), result), m_fastAccessComponents.boneAttachments.end());

		if (result->owner.GetBoneAttachment() == result)
		{
			result->owner.SetBoneAttachment(nullptr);
		}
	}

	if (auto result = dynamic_cast<ECS::Components::CParticleSystem*>(&p_compononent))
		m_fastAccessComponents.particleSystems.erase(std::remove(m_fastAccessComponents.particleSystems.begin(), m_fastAccessComponents.particleSystems.end(), result), m_fastAccessComponents.particleSystems.end());

	if (auto result = dynamic_cast<ECS::Components::CTerrain*>(&p_compononent))
		m_fastAccessComponents.terrains.erase(std::remove(m_fastAccessComponents.terrains.begin(), m_fastAccessComponents.terrains.end(), result), m_fastAccessComponents.terrains.end());

	if (auto result = dynamic_cast<ECS::Components::CVegetation*>(&p_compononent))
		m_fastAccessComponents.vegetations.erase(std::remove(m_fastAccessComponents.vegetations.begin(), m_fastAccessComponents.vegetations.end(), result), m_fastAccessComponents.vegetations.end());

	if (auto result = dynamic_cast<ECS::Components::CSkinnedMeshRenderer*>(&p_compononent))
		m_fastAccessComponents.skinnedMeshRenderers.erase(std::remove(m_fastAccessComponents.skinnedMeshRenderers.begin(), m_fastAccessComponents.skinnedMeshRenderers.end(), result), m_fastAccessComponents.skinnedMeshRenderers.end());

	if (auto result = dynamic_cast<ECS::Components::CAnimator*>(&p_compononent))
	{
		// The actor and its other components are still there: the renderer gets its own layers back
		result->ReleaseRenderer();
		m_fastAccessComponents.animators.erase(std::remove(m_fastAccessComponents.animators.begin(), m_fastAccessComponents.animators.end(), result), m_fastAccessComponents.animators.end());
	}

	if (auto result = dynamic_cast<ECS::Components::CLookAt*>(&p_compononent))
		m_fastAccessComponents.lookAts.erase(std::remove(m_fastAccessComponents.lookAts.begin(), m_fastAccessComponents.lookAts.end(), result), m_fastAccessComponents.lookAts.end());

	if (auto result = dynamic_cast<ECS::Components::CTwoBoneIK*>(&p_compononent))
		m_fastAccessComponents.twoBoneIKs.erase(std::remove(m_fastAccessComponents.twoBoneIKs.begin(), m_fastAccessComponents.twoBoneIKs.end(), result), m_fastAccessComponents.twoBoneIKs.end());

	if (auto result = dynamic_cast<ECS::Components::CSpringBones*>(&p_compononent))
		m_fastAccessComponents.springBones.erase(std::remove(m_fastAccessComponents.springBones.begin(), m_fastAccessComponents.springBones.end(), result), m_fastAccessComponents.springBones.end());
}

OvCore::Navigation::NavMesh& OvCore::SceneSystem::Scene::GetNavigation()
{
	return *m_navigation;
}

std::vector<OvCore::ECS::Actor*>& OvCore::SceneSystem::Scene::GetActors()
{
	return m_actors;
}

const OvCore::SceneSystem::Scene::FastAccessComponents& OvCore::SceneSystem::Scene::GetFastAccessComponents() const
{
	return m_fastAccessComponents;
}

void OvCore::SceneSystem::Scene::OnSerialize(tinyxml2::XMLDocument & p_doc, tinyxml2::XMLNode * p_root)
{
	tinyxml2::XMLNode* sceneNode = p_doc.NewElement("scene");
	p_root->InsertEndChild(sceneNode);

	tinyxml2::XMLNode* actorsNode = p_doc.NewElement("actors");
	sceneNode->InsertEndChild(actorsNode);

	std::unordered_set<ECS::Actor*> serializedActors;
	const std::function<void(ECS::Actor&)> serializeHierarchy = [&](ECS::Actor& p_actor)
	{
		if (!serializedActors.emplace(&p_actor).second)
		{
			return;
		}

		p_actor.OnSerialize(p_doc, actorsNode);
		for (auto* child : p_actor.GetChildren())
		{
			if (child)
			{
				serializeHierarchy(*child);
			}
		}
	};

	for (auto* actor : m_actors)
	{
		if (actor && !actor->HasParent())
		{
			serializeHierarchy(*actor);
		}
	}

	for (auto* actor : m_actors)
	{
		if (actor)
		{
			serializeHierarchy(*actor);
		}
	}
}

void OvCore::SceneSystem::Scene::OnDeserialize(tinyxml2::XMLDocument & p_doc, tinyxml2::XMLNode * p_root)
{
	tinyxml2::XMLNode* actorsRoot = p_root->FirstChildElement("actors");

	if (actorsRoot)
	{
		int64_t maxID = 1;

		// First an actor for every node, with the GUID the file gives it, so that a Behaviour's reference to an actor
		// written further down finds that actor when the Behaviour is read, as in an instantiated prefab
		std::vector<std::pair<tinyxml2::XMLElement*, ECS::Actor*>> pendingActors;

		for (auto* currentActor = actorsRoot->FirstChildElement("actor");
			currentActor;
			currentActor = currentActor->NextSiblingElement("actor"))
		{
			auto& actor = CreateActor();
			uint64_t guid = actor.GetGUID();
			OvCore::Helpers::Serializer::DeserializeUInt64(p_doc, currentActor, "guid", guid);
			actor.SetGUID(guid);
			pendingActors.emplace_back(currentActor, &actor);
		}

		for (auto& [node, actor] : pendingActors)
		{
			actor->OnDeserialize(p_doc, node);
			maxID = std::max(actor->GetID() + 1, maxID);
		}

		m_availableID = maxID;

		/* We recreate the hierarchy of the scene by attaching children to their parents */
		for (auto actor : m_actors)
		{
			if (actor->GetParentID() > 0)
			{
				if (auto found = FindActorByID(actor->GetParentID()); found)
					actor->SetParent(*found);
			}
		}
	}
}