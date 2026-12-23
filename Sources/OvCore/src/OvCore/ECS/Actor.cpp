/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <unordered_set>

#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CAmbientBoxLight.h>
#include <OvCore/ECS/Components/CAmbientSphereLight.h>
#include <OvCore/ECS/Components/CAudioListener.h>
#include <OvCore/ECS/Components/CAudioSource.h>
#include <OvCore/ECS/Components/CBoneAttachment.h>
#include <OvCore/ECS/Components/CCamera.h>
#include <OvCore/ECS/Components/CDirectionalLight.h>
#include <OvCore/ECS/Components/CMaterialRenderer.h>
#include <OvCore/ECS/Components/CModelRenderer.h>
#include <OvCore/ECS/Components/CCharacterController.h>
#include <OvCore/ECS/Components/CPhysicalBox.h>
#include <OvCore/ECS/Components/CPhysicalCapsule.h>
#include <OvCore/ECS/Components/CPhysicalHeightField.h>
#include <OvCore/ECS/Components/CPhysicalMesh.h>
#include <OvCore/ECS/Components/CPhysicalSphere.h>
#include <OvCore/ECS/Components/CPointLight.h>
#include <OvCore/ECS/Components/CPostProcessStack.h>
#include <OvCore/ECS/Components/CAnimator.h>
#include <OvCore/ECS/Components/CLookAt.h>
#include <OvCore/ECS/Components/CTwoBoneIK.h>
#include <OvCore/ECS/Components/CParticleSystem.h>
#include <OvCore/ECS/Components/CTerrain.h>
#include <OvCore/ECS/Components/CVegetation.h>
#include <OvCore/ECS/Components/CSpringBones.h>
#include <OvCore/ECS/Components/CReflectionProbe.h>
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/ECS/Components/CSpotLight.h>
#include <OvCore/ECS/Components/UI/CCanvas.h>
#include <OvCore/ECS/Components/UI/CHorizontalLayout.h>
#include <OvCore/ECS/Components/UI/CDrawing.h>
#include <OvCore/ECS/Components/UI/CImage.h>
#include <OvCore/ECS/Components/UI/CLayoutGroup.h>
#include <OvCore/ECS/Components/UI/CText.h>
#include <OvCore/ECS/Components/UI/CVerticalLayout.h>

#include <iostream>

namespace
{
	template<typename T>
	bool IsType(const std::string_view p_typeName)
	{
		return p_typeName == OvCore::ECS::Components::ComponentTraits<T>::Name;
	}
}

OvTools::Eventing::Event<OvCore::ECS::Actor&> OvCore::ECS::Actor::DestroyedEvent;
OvTools::Eventing::Event<OvCore::ECS::Actor&> OvCore::ECS::Actor::CreatedEvent;
OvTools::Eventing::Event<OvCore::ECS::Actor&, OvCore::ECS::Actor&> OvCore::ECS::Actor::AttachEvent;
OvTools::Eventing::Event<OvCore::ECS::Actor&> OvCore::ECS::Actor::DettachEvent;

OvCore::ECS::Actor::Actor(int64_t p_actorID, const std::string & p_name, const std::string & p_tag, bool& p_playing) :
	m_actorID(p_actorID),
	m_guid(OvTools::Utils::GenerateGUID()),
	m_name(p_name),
	m_tag(p_tag),
	m_playing(p_playing),
	transform(AddComponent<Components::CTransform>())
{
	CreatedEvent.Invoke(*this);
}

OvCore::ECS::Actor::~Actor()
{
	if (!m_sleeping)
	{
		if (IsActive())
			OnDisable();

		if (m_awaked && m_started)
			OnDestroy();
	}

	DestroyedEvent.Invoke(*this);

	std::vector<Actor*> toDetach = m_children;

	for (auto child : toDetach)
		child->DetachFromParent();

	toDetach.clear();

	DetachFromParent();

	std::for_each(m_components.begin(), m_components.end(), [&](std::shared_ptr<Components::AComponent> p_component) { ComponentRemovedEvent.Invoke(*p_component); });
	std::for_each(m_behaviours.begin(), m_behaviours.end(), [&](auto& p_behaviour) { BehaviourRemovedEvent.Invoke(std::ref(p_behaviour.second)); });
	std::for_each(m_children.begin(), m_children.end(),		[](Actor* p_element) { delete p_element; });
}

const std::string & OvCore::ECS::Actor::GetName() const
{
	return m_name;
}

const std::string & OvCore::ECS::Actor::GetTag() const
{
	return m_tag;
}

void OvCore::ECS::Actor::SetName(const std::string & p_name)
{
	m_name = p_name;
}

void OvCore::ECS::Actor::SetTag(const std::string & p_tag)
{
	m_tag = p_tag;
}

void OvCore::ECS::Actor::SetActive(bool p_active)
{
	if (p_active != m_active)
	{
		RecursiveWasActiveUpdate();
		m_active = p_active;
		RecursiveActiveUpdate();
	}
}

bool OvCore::ECS::Actor::IsSelfActive() const
{
	return m_active;
}

bool OvCore::ECS::Actor::IsActive() const
{
	return m_active && (m_parent ? m_parent->IsActive() : true);
}

void OvCore::ECS::Actor::SetID(int64_t p_id)
{
	m_actorID = p_id;
}

void OvCore::ECS::Actor::SetGUID(uint64_t p_guid)
{
	const uint64_t previousGUID = m_guid;
	m_guid = p_guid;

	if (m_guid != previousGUID)
	{
		GUIDChangedEvent.Invoke(*this, previousGUID);
	}

#if defined(LUA_SCRIPTING)
	// Lua scripts reference their owner by GUID, so an actor instantiated from a prefab updates them
	for (auto& [name, behaviour] : m_behaviours)
	{
		if (auto script = behaviour.GetScript(); script.has_value() && script->IsValid())
		{
			script->SetOwner(*this);
		}
	}
#endif
}

int64_t OvCore::ECS::Actor::GetID() const
{
	return m_actorID;
}

uint64_t OvCore::ECS::Actor::GetGUID() const
{
	return m_guid;
}

void OvCore::ECS::Actor::SetPrefabSource(const std::string& p_prefabSource)
{
	if (p_prefabSource == "?")
	{
		m_prefabSource.clear();
	}
	else
	{
		m_prefabSource = p_prefabSource;
	}
}

const std::string& OvCore::ECS::Actor::GetPrefabSource() const
{
	return m_prefabSource;
}

bool OvCore::ECS::Actor::HasPrefabSource() const
{
	return !m_prefabSource.empty();
}

void OvCore::ECS::Actor::SetPrefabNodeGUID(uint64_t p_prefabNodeGUID)
{
	m_prefabNodeGUID = p_prefabNodeGUID;
}

uint64_t OvCore::ECS::Actor::GetPrefabNodeGUID() const
{
	return m_prefabNodeGUID;
}

bool OvCore::ECS::Actor::HasPrefabNodeGUID() const
{
	return m_prefabNodeGUID != 0;
}

void OvCore::ECS::Actor::SetParent(Actor& p_parent)
{
	DetachFromParent();

	/* Define the given parent as the new parent */
	m_parent = &p_parent;
	m_parentID = p_parent.m_actorID;
	transform.SetParent(p_parent.transform);

	/* Store the actor in the parent children list */
	p_parent.m_children.push_back(this);

	AttachEvent.Invoke(*this, p_parent);
}

void OvCore::ECS::Actor::DetachFromParent()
{
	DettachEvent.Invoke(*this);

	/* Remove the actor from the parent children list */
	if (m_parent)
	{
		m_parent->m_children.erase(std::remove_if(m_parent->m_children.begin(), m_parent->m_children.end(), [this](Actor* p_element)
		{
			return p_element == this;
		}));
	}

	m_parent = nullptr;
	m_parentID = 0;

	transform.RemoveParent();
}

bool OvCore::ECS::Actor::IsDescendantOf(const Actor* p_actor) const
{
	const Actor* currentParentActor = m_parent;

	while (currentParentActor != nullptr)
	{
		if (currentParentActor == p_actor)
		{
			return true;
		}
		currentParentActor = currentParentActor->GetParent();
	}

	return false;
}

bool OvCore::ECS::Actor::HasParent() const
{
	return m_parent;
}

OvCore::ECS::Actor * OvCore::ECS::Actor::GetParent() const
{
	return m_parent;
}

int64_t OvCore::ECS::Actor::GetParentID() const
{
	return m_parentID;
}

std::optional<size_t> OvCore::ECS::Actor::GetSiblingIndex() const
{
	if (!m_parent)
	{
		return std::nullopt;
	}

	const auto& siblings = m_parent->m_children;
	const auto found = std::find(siblings.begin(), siblings.end(), this);
	return found != siblings.end() ? std::optional<size_t>{ static_cast<size_t>(found - siblings.begin()) } : std::nullopt;
}

bool OvCore::ECS::Actor::SetSiblingIndex(size_t p_index)
{
	if (!m_parent)
	{
		return false;
	}

	auto& siblings = m_parent->m_children;
	const auto found = std::find(siblings.begin(), siblings.end(), this);
	if (found == siblings.end())
	{
		return false;
	}

	siblings.erase(found);
	siblings.insert(siblings.begin() + static_cast<std::ptrdiff_t>(std::min(p_index, siblings.size())), this);
	return true;
}

OvCore::ECS::Components::CBoneAttachment* OvCore::ECS::Actor::GetBoneAttachment() const
{
	return m_boneAttachment;
}

void OvCore::ECS::Actor::SetBoneAttachment(Components::CBoneAttachment* p_attachment)
{
	m_boneAttachment = p_attachment;
}

std::vector<OvCore::ECS::Actor*>& OvCore::ECS::Actor::GetChildren()
{
	return m_children;
}

OvCore::ECS::Actor* OvCore::ECS::Actor::FindChild(const std::string& p_name, bool p_recursive) const
{
	for (auto child : m_children)
	{
		if (child->GetName() == p_name)
		{
			return child;
		}
	}

	if (p_recursive)
	{
		for (auto child : m_children)
		{
			if (auto found = child->FindChild(p_name, true); found)
			{
				return found;
			}
		}
	}

	return nullptr;
}

void OvCore::ECS::Actor::MarkAsDestroy()
{
	m_destroyed = true;

	for (auto child : m_children)
		child->MarkAsDestroy();
}

bool OvCore::ECS::Actor::IsAlive() const
{
	return !m_destroyed;
}

void OvCore::ECS::Actor::PrepareForDeletion()
{
	if (!m_sleeping)
	{
		if (IsActive())
			OnDisable();

		if (m_awaked && m_started)
			OnDestroy();

		m_sleeping = true;
	}
}

void OvCore::ECS::Actor::SetSleeping(bool p_sleeping)
{
	m_sleeping = p_sleeping;
}

void OvCore::ECS::Actor::OnAwake()
{
	m_awaked = true;
	std::for_each(m_components.begin(), m_components.end(), [](auto element) { element->OnAwake(); });
	ForEachBehaviour([](auto& p_behaviour) { p_behaviour.OnAwake(); });
}

void OvCore::ECS::Actor::OnStart()
{
	m_started = true;
	std::for_each(m_components.begin(), m_components.end(), [](auto element) { element->OnStart(); });
	ForEachBehaviour([](auto& p_behaviour) { p_behaviour.OnStart(); });
}

void OvCore::ECS::Actor::OnEnable()
{
	std::for_each(m_components.begin(), m_components.end(), [](auto element) { element->OnEnable(); });
	ForEachBehaviour([](auto& p_behaviour) { p_behaviour.OnEnable(); });
}

void OvCore::ECS::Actor::OnDisable()
{
	std::for_each(m_components.begin(), m_components.end(), [](auto element) { element->OnDisable(); });
	ForEachBehaviour([](auto& p_behaviour) { p_behaviour.OnDisable(); });
}

void OvCore::ECS::Actor::OnDestroy()
{
	std::for_each(m_components.begin(), m_components.end(), [](auto element) { element->OnDestroy(); });
	ForEachBehaviour([](auto& p_behaviour) { p_behaviour.OnDestroy(); });
}

void OvCore::ECS::Actor::OnUpdate(float p_deltaTime)
{
	if (IsActive() && IsAlive())
	{
		std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnUpdate(p_deltaTime); });
		ForEachBehaviour([&](auto& p_behaviour) { if (p_behaviour.IsUpdating()) p_behaviour.OnUpdate(p_deltaTime); });
	}
}

void OvCore::ECS::Actor::OnFixedUpdate(float p_deltaTime)
{
	if (IsActive() && IsAlive())
	{
		std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnFixedUpdate(p_deltaTime); });
		ForEachBehaviour([&](auto& p_behaviour) { if (p_behaviour.IsUpdating()) p_behaviour.OnFixedUpdate(p_deltaTime); });
	}
}

void OvCore::ECS::Actor::OnLateUpdate(float p_deltaTime)
{
	if (IsActive() && IsAlive())
	{
		std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnLateUpdate(p_deltaTime); });
		ForEachBehaviour([&](auto& p_behaviour) { if (p_behaviour.IsUpdating()) p_behaviour.OnLateUpdate(p_deltaTime); });
	}
}

void OvCore::ECS::Actor::OnCollisionEnter(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnCollisionEnter(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnCollisionEnter(p_otherObject); });
}

void OvCore::ECS::Actor::OnCollisionStay(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnCollisionStay(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnCollisionStay(p_otherObject); });
}

void OvCore::ECS::Actor::OnCollisionExit(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnCollisionExit(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnCollisionExit(p_otherObject); });
}

void OvCore::ECS::Actor::OnTriggerEnter(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnTriggerEnter(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnTriggerEnter(p_otherObject); });
}

void OvCore::ECS::Actor::OnTriggerStay(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnTriggerStay(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnTriggerStay(p_otherObject); });
}

void OvCore::ECS::Actor::OnTriggerExit(Components::CPhysicalObject& p_otherObject)
{
	if (!IsAlive())
		return;

	std::for_each(m_components.begin(), m_components.end(), [&](auto element) { element->OnTriggerExit(p_otherObject); });
	ForEachBehaviour([&](auto& p_behaviour) { p_behaviour.OnTriggerExit(p_otherObject); });
}

bool OvCore::ECS::Actor::RemoveComponent(OvCore::ECS::Components::AComponent& p_component)
{
	for (auto it = m_components.begin(); it != m_components.end(); ++it)
	{
		if (it->get() == &p_component)
		{
			ComponentRemovedEvent.Invoke(p_component);
			m_components.erase(it);
			return true;
		}
	}

	return false;
}

std::vector<std::shared_ptr<OvCore::ECS::Components::AComponent>>& OvCore::ECS::Actor::GetComponents()
{
	return m_components;
}

std::shared_ptr<OvCore::ECS::Components::AComponent> OvCore::ECS::Actor::GetComponentShared(const Components::AComponent& p_component) const
{
	for (const auto& component : m_components)
	{
		if (component.get() == &p_component)
		{
			return component;
		}
	}

	return nullptr;
}

OvCore::ECS::Components::Behaviour & OvCore::ECS::Actor::AddBehaviour(const std::string & p_name)
{
	m_behaviours.try_emplace(p_name, *this, p_name);

	// Added again (or again after a removal during a loop): it keeps its place, once
	if (std::find(m_behavioursOrder.begin(), m_behavioursOrder.end(), p_name) == m_behavioursOrder.end())
		m_behavioursOrder.push_back(p_name);

	Components::Behaviour& newInstance = m_behaviours.at(p_name);
	BehaviourAddedEvent.Invoke(newInstance);
	if (m_playing && !m_sleeping && IsActive())
	{
		newInstance.OnAwake();
		newInstance.OnEnable();
		newInstance.OnStart();
	}
	return newInstance;
}

bool OvCore::ECS::Actor::RemoveBehaviour(Components::Behaviour& p_behaviour)
{
	bool found = false;

	for (auto& [name, behaviour] : m_behaviours)
	{
		if (&behaviour == &p_behaviour)
		{
			found = true;
			break;
		}
	}

	if (found)
		return RemoveBehaviour(p_behaviour.name);
	else
		return false;
}

bool OvCore::ECS::Actor::RemoveBehaviour(const std::string & p_name)
{
	Components::Behaviour* found = GetBehaviour(p_name);
	if (found)
	{
		BehaviourRemovedEvent.Invoke(*found);
		m_behaviours.erase(p_name);

		// A loop over the behaviours walks the order by index: it is compacted once the loop is over
		if (m_behaviourLoops == 0)
			CompactBehavioursOrder();

		return true;
	}
	else
	{
		return false;
	}
}

template<typename TCallback>
void OvCore::ECS::Actor::ForEachBehaviour(TCallback&& p_callback)
{
	++m_behaviourLoops;

	for (size_t i = 0; i < m_behavioursOrder.size(); ++i)
	{
		if (auto it = m_behaviours.find(m_behavioursOrder[i]); it != m_behaviours.end())
		{
			p_callback(it->second);
		}
	}

	if (--m_behaviourLoops == 0)
		CompactBehavioursOrder();
}

void OvCore::ECS::Actor::CompactBehavioursOrder()
{
	std::unordered_set<std::string> seen;

	std::erase_if(m_behavioursOrder, [&](const std::string& p_name) {
		return !m_behaviours.contains(p_name) || !seen.insert(p_name).second;
	});
}

bool OvCore::ECS::Actor::RenameBehaviour(const std::string& p_previousName, const std::string& p_newName)
{
	auto orderIt = std::find(m_behavioursOrder.begin(), m_behavioursOrder.end(), p_previousName);
	if (orderIt == m_behavioursOrder.end())
		return false;

	Components::Behaviour* found = GetBehaviour(p_previousName);
	if (!found)
		return false;

	BehaviourRemovedEvent.Invoke(*found);
	m_behaviours.erase(p_previousName);

	*orderIt = p_newName;

	m_behaviours.try_emplace(p_newName, *this, p_newName);
	Components::Behaviour& newInstance = m_behaviours.at(p_newName);
	BehaviourAddedEvent.Invoke(newInstance);
	if (m_playing && !m_sleeping && IsActive())
	{
		newInstance.OnAwake();
		newInstance.OnEnable();
		newInstance.OnStart();
	}
	return true;
}

OvCore::ECS::Components::Behaviour* OvCore::ECS::Actor::GetBehaviour(const std::string& p_name)
{
	if (auto result = m_behaviours.find(p_name); result != m_behaviours.end())
		return &result->second;
	else
		return nullptr;
}

std::unordered_map<std::string, OvCore::ECS::Components::Behaviour>& OvCore::ECS::Actor::GetBehaviours()
{
	return m_behaviours;
}

std::vector<std::string>& OvCore::ECS::Actor::GetBehavioursOrder()
{
	return m_behavioursOrder;
}

void OvCore::ECS::Actor::OnSerialize(tinyxml2::XMLDocument & p_doc, tinyxml2::XMLNode * p_actorsRoot)
{
	tinyxml2::XMLNode* actorNode = p_doc.NewElement("actor");
	p_actorsRoot->InsertEndChild(actorNode);

	OvCore::Helpers::Serializer::SerializeString(p_doc, actorNode, "name", m_name);
	OvCore::Helpers::Serializer::SerializeString(p_doc, actorNode, "tag", m_tag);
	OvCore::Helpers::Serializer::SerializeBoolean(p_doc, actorNode, "active", m_active);
	OvCore::Helpers::Serializer::SerializeInt64(p_doc, actorNode, "id", m_actorID);
	OvCore::Helpers::Serializer::SerializeUInt64(p_doc, actorNode, "guid", m_guid);
	OvCore::Helpers::Serializer::SerializeString(p_doc, actorNode, "prefab_source", m_prefabSource);
	OvCore::Helpers::Serializer::SerializeUInt64(p_doc, actorNode, "prefab_node_guid", m_prefabNodeGUID);
	OvCore::Helpers::Serializer::SerializeInt64(p_doc, actorNode, "parent", m_parentID);

	tinyxml2::XMLNode* componentsNode = p_doc.NewElement("components");
	actorNode->InsertEndChild(componentsNode);

	for (auto& component : m_components)
	{
		/* Current component root */
		tinyxml2::XMLNode* componentNode = p_doc.NewElement("component");
		componentsNode->InsertEndChild(componentNode);

		/* Component type */
		OvCore::Helpers::Serializer::SerializeString(p_doc, componentNode, "type", component->GetTypeName());

		/* Data node (Will be passed to the component) */
		tinyxml2::XMLElement* data = p_doc.NewElement("data");
		componentNode->InsertEndChild(data);

		/* Data serialization of the component */
		component->OnSerialize(p_doc, data);
	}

	tinyxml2::XMLNode* behavioursNode = p_doc.NewElement("behaviours");
	actorNode->InsertEndChild(behavioursNode);

	for (auto& name : m_behavioursOrder)
	{
		auto it = m_behaviours.find(name);
		if (it == m_behaviours.end()) continue;
		auto& behaviour = it->second;

		/* Current behaviour root */
		tinyxml2::XMLNode* behaviourNode = p_doc.NewElement("behaviour");
		behavioursNode->InsertEndChild(behaviourNode);

		/* Behaviour type */
		OvCore::Helpers::Serializer::SerializeString(p_doc, behaviourNode, "type", name);

		/* Data node (Will be passed to the behaviour) */
		tinyxml2::XMLElement* data = p_doc.NewElement("data");
		behaviourNode->InsertEndChild(data);

		/* Data serialization of the behaviour */
		behaviour.OnSerialize(p_doc, data);
	}
}

void OvCore::ECS::Actor::OnDeserialize(tinyxml2::XMLDocument & p_doc, tinyxml2::XMLNode * p_actorsRoot)
{
	OvCore::Helpers::Serializer::DeserializeString(p_doc, p_actorsRoot, "name", m_name);
	OvCore::Helpers::Serializer::DeserializeString(p_doc, p_actorsRoot, "tag", m_tag);
	OvCore::Helpers::Serializer::DeserializeBoolean(p_doc, p_actorsRoot, "active", m_active);
	OvCore::Helpers::Serializer::DeserializeInt64(p_doc, p_actorsRoot, "id", m_actorID);
	const uint64_t previousGUID = m_guid;
	OvCore::Helpers::Serializer::DeserializeUInt64(p_doc, p_actorsRoot, "guid", m_guid);

	if (m_guid != previousGUID)
	{
		GUIDChangedEvent.Invoke(*this, previousGUID);
	}

	std::string prefabSource;
	OvCore::Helpers::Serializer::DeserializeString(p_doc, p_actorsRoot, "prefab_source", prefabSource);
	SetPrefabSource(prefabSource);
	uint64_t prefabNodeGUID = 0;
	OvCore::Helpers::Serializer::DeserializeUInt64(p_doc, p_actorsRoot, "prefab_node_guid", prefabNodeGUID);
	SetPrefabNodeGUID(prefabNodeGUID);
	OvCore::Helpers::Serializer::DeserializeInt64(p_doc, p_actorsRoot, "parent", m_parentID);

	{
		tinyxml2::XMLNode* componentsRoot = p_actorsRoot->FirstChildElement("components");
		if (componentsRoot)
		{
			tinyxml2::XMLElement* currentComponent = componentsRoot->FirstChildElement("component");

			while (currentComponent)
			{
				const std::string componentType = currentComponent->FirstChildElement("type")->GetText();
				OvCore::ECS::Components::AComponent* component = nullptr;

				using namespace OvCore::ECS::Components;

				if (IsType<CTransform>(componentType)) component = &transform;
				else if (IsType<CPhysicalBox>(componentType)) component = &AddComponent<CPhysicalBox>();
				else if (IsType<CPhysicalSphere>(componentType)) component = &AddComponent<CPhysicalSphere>();
				else if (IsType<CPhysicalCapsule>(componentType)) component = &AddComponent<CPhysicalCapsule>();
				else if (IsType<CPhysicalHeightField>(componentType)) component = &AddComponent<CPhysicalHeightField>();
				else if (IsType<CCharacterController>(componentType)) component = &AddComponent<CCharacterController>();
				else if (IsType<CPhysicalMesh>(componentType)) component = &AddComponent<CPhysicalMesh>();
				else if (IsType<CModelRenderer>(componentType)) component = &AddComponent<CModelRenderer>();
				else if (IsType<CCamera>(componentType)) component = &AddComponent<CCamera>();
				else if (IsType<CMaterialRenderer>(componentType)) component = &AddComponent<CMaterialRenderer>();
				else if (IsType<CAudioSource>(componentType)) component = &AddComponent<CAudioSource>();
				else if (IsType<CAudioListener>(componentType)) component = &AddComponent<CAudioListener>();
				else if (IsType<CPointLight>(componentType)) component = &AddComponent<CPointLight>();
				else if (IsType<CDirectionalLight>(componentType)) component = &AddComponent<CDirectionalLight>();
				else if (IsType<CSpotLight>(componentType)) component = &AddComponent<CSpotLight>();
				else if (IsType<CAmbientBoxLight>(componentType)) component = &AddComponent<CAmbientBoxLight>();
				else if (IsType<CAmbientSphereLight>(componentType)) component = &AddComponent<CAmbientSphereLight>();
				else if (IsType<CPostProcessStack>(componentType)) component = &AddComponent<CPostProcessStack>();
				else if (IsType<CReflectionProbe>(componentType)) component = &AddComponent<CReflectionProbe>();
				else if (IsType<CParticleSystem>(componentType)) component = &AddComponent<CParticleSystem>();
				else if (IsType<CTerrain>(componentType)) component = &AddComponent<CTerrain>();
				else if (IsType<CVegetation>(componentType)) component = &AddComponent<CVegetation>();
				else if (IsType<CAnimator>(componentType)) component = &AddComponent<CAnimator>();
				else if (IsType<CLookAt>(componentType)) component = &AddComponent<CLookAt>();
				else if (IsType<CTwoBoneIK>(componentType)) component = &AddComponent<CTwoBoneIK>();
				else if (IsType<CSpringBones>(componentType)) component = &AddComponent<CSpringBones>();
				else if (IsType<CSkinnedMeshRenderer>(componentType)) component = &AddComponent<CSkinnedMeshRenderer>();
				else if (IsType<CBoneAttachment>(componentType)) component = &AddComponent<CBoneAttachment>();
				else if (IsType<UI::CCanvas>(componentType)) component = &AddComponent<UI::CCanvas>();
				else if (IsType<UI::CHorizontalLayout>(componentType)) component = &AddComponent<UI::CHorizontalLayout>();
				else if (IsType<UI::CDrawing>(componentType)) component = &AddComponent<UI::CDrawing>();
				else if (IsType<UI::CImage>(componentType)) component = &AddComponent<UI::CImage>();
				else if (IsType<UI::CLayoutGroup>(componentType)) component = &AddComponent<UI::CLayoutGroup>();
				else if (IsType<UI::CText>(componentType)) component = &AddComponent<UI::CText>();
				else if (IsType<UI::CVerticalLayout>(componentType)) component = &AddComponent<UI::CVerticalLayout>();

				if (component)
				{
					component->OnDeserialize(p_doc, currentComponent->FirstChildElement("data"));
				}

				currentComponent = currentComponent->NextSiblingElement("component");
			}
		}
	}

	{
		tinyxml2::XMLNode* behavioursRoot = p_actorsRoot->FirstChildElement("behaviours");

		if (behavioursRoot)
		{
			tinyxml2::XMLElement* currentBehaviour = behavioursRoot->FirstChildElement("behaviour");

			while (currentBehaviour)
			{
				std::string behaviourType = currentBehaviour->FirstChildElement("type")->GetText();

				auto& behaviour = AddBehaviour(behaviourType);
				behaviour.OnDeserialize(p_doc, currentBehaviour->FirstChildElement("data"));

				currentBehaviour = currentBehaviour->NextSiblingElement("behaviour");
			}
		}
	}
}

void OvCore::ECS::Actor::RecursiveActiveUpdate()
{
	bool isActive = IsActive();

	if (!m_sleeping)
	{
		if (!m_wasActive && isActive)
		{
			if (!m_awaked)
				OnAwake();

			OnEnable();

			if (!m_started)
				OnStart();
		}

		if (m_wasActive && !isActive)
			OnDisable();
	}

	for (auto child : m_children)
		child->RecursiveActiveUpdate();
}

void OvCore::ECS::Actor::RecursiveWasActiveUpdate()
{
	m_wasActive = IsActive();
	for (auto child : m_children)
		child->RecursiveWasActiveUpdate();
}
