/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <filesystem>
#include <format>
#include <optional>

#include <OvCore/Scripting/Lua/LuaComponentRef.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/SceneSystem/SceneManager.h>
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
#include <OvCore/ECS/Components/CParticleSystem.h>
#include <OvCore/ECS/Components/CTerrain.h>
#include <OvCore/ECS/Components/CVegetation.h>
#include <OvCore/ECS/Components/CSpringBones.h>
#include <OvCore/ECS/Components/CTwoBoneIK.h>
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
#include <OvCore/Scripting/Common/ScriptPropertyValue.h>
#include <OvCore/Scripting/Lua/LuaScriptEngine.h>


// ActorRef is a GUID-based handle, not a raw Actor pointer. Lua holds the
// handle; each method resolves it through the current scene via
// Scene::FindActorByGUID. Methods that need a live actor call Resolve(),
// which raises a Lua error if the actor has been destroyed. Inspection
// methods (IsAlive, GetGUID) read the handle directly so a script can
// still examine a dead handle without erroring.
// 
// 
namespace
{
	// A behaviour named by its script name (stem without path or extension), its path, or its path without .lua
	OvCore::ECS::Components::Behaviour* FindBehaviour(OvCore::ECS::Actor& p_actor, const std::string& p_name)
	{
		for (auto& [key, behaviour] : p_actor.GetBehaviours())
		{
			if (std::filesystem::path(behaviour.name).stem().string() == p_name)
			{
				return &behaviour;
			}
		}

		if (auto behaviour = p_actor.GetBehaviour(p_name))
		{
			return behaviour;
		}

		if (std::filesystem::path(p_name).extension().empty())
		{
			return p_actor.GetBehaviour(p_name + ".lua");
		}

		return nullptr;
	}

	// The behaviour whose script table is the one given (a script names itself with self)
	OvCore::ECS::Components::Behaviour* FindBehaviour(OvCore::ECS::Actor& p_actor, const sol::table& p_table)
	{
		for (auto& [key, behaviour] : p_actor.GetBehaviours())
		{
			if (auto script = behaviour.GetScript(); script.has_value() && script->IsValid())
			{
				if (static_cast<OvCore::Scripting::LuaScript&>(script.value()).GetContext().table->pointer() == p_table.pointer())
				{
					return &behaviour;
				}
			}
		}

		return nullptr;
	}
}

void BindLuaActor(sol::state& p_luaState)
{
	using namespace OvCore::ECS;
	using namespace OvCore::ECS::Components;
	using namespace OvCore::Scripting;

	p_luaState.new_usertype<ActorRef>("Actor",
		/* Actor() creates an empty reference, used to declare actor script properties */
		sol::call_constructor, sol::factories([]() { return ActorRef{ 0 }; }),
		sol::meta_function::equal_to, [](const ActorRef& p_left, const ActorRef& p_right) { return p_left.guid == p_right.guid; },

		/* Methods */
		"GetName", [](ActorRef& r) -> const std::string& { return r.Resolve().GetName(); },
		"SetName", [](ActorRef& r, const std::string& p_name) { r.Resolve().SetName(p_name); },
		"GetTag", [](ActorRef& r) -> const std::string& { return r.Resolve().GetTag(); },
		"GetChildren", [](ActorRef& r) {
			std::vector<ActorRef> result;
			for (auto* child : r.Resolve().GetChildren())
				result.push_back(ActorRef{child->GetGUID()});
			return sol::as_table(std::move(result));
		},
		"FindChild", [](ActorRef& r, const std::string& p_name, bool p_recursive) -> std::optional<ActorRef> {
			if (auto* child = r.Resolve().FindChild(p_name, p_recursive))
				return ActorRef{child->GetGUID()};
			return std::nullopt;
		},
		"SetTag", [](ActorRef& r, const std::string& p_tag) { r.Resolve().SetTag(p_tag); },
		"GetID", [](ActorRef& r) { return r.Resolve().GetID(); },
		"GetGUID", [](ActorRef& r) { return std::format("{:016X}", r.guid); }, // no Resolve(); reads the handle directly
		"GetParent", [](ActorRef& r) -> std::optional<ActorRef> {
			if (auto* parent = r.Resolve().GetParent())
				return ActorRef{parent->GetGUID()};
			return std::nullopt;
		},
		"SetParent", [](ActorRef& r, ActorRef& p_parent) { r.Resolve().SetParent(p_parent.Resolve()); },
		"DetachFromParent", [](ActorRef& r) { r.Resolve().DetachFromParent(); },
		// The place among the parent's children, or among the scene's roots for an actor without a parent, from 0
		"GetSiblingIndex", [](ActorRef& r) -> std::optional<size_t> {
			auto& actor = r.Resolve();
			if (actor.HasParent())
			{
				return actor.GetSiblingIndex();
			}

			const auto scene = OVSERVICE(OvCore::SceneSystem::SceneManager).GetCurrentScene();
			return scene ? scene->GetRootIndex(actor) : std::nullopt;
		},
		"SetSiblingIndex", [](ActorRef& r, int64_t p_index) {
			auto& actor = r.Resolve();
			const auto index = static_cast<size_t>(std::max<int64_t>(p_index, 0));
			if (actor.HasParent())
			{
				actor.SetSiblingIndex(index);
			}
			else if (const auto scene = OVSERVICE(OvCore::SceneSystem::SceneManager).GetCurrentScene())
			{
				scene->SetRootIndex(actor, index);
			}
		},
		"Destroy", [](ActorRef& r) { r.Resolve().MarkAsDestroy(); },
		"IsSelfActive", [](ActorRef& r) { return r.Resolve().IsSelfActive(); },
		"IsActive", [](ActorRef& r) { return r.Resolve().IsActive(); },
		"SetActive", [](ActorRef& r, bool p_active) { r.Resolve().SetActive(p_active); },
		"IsDescendantOf", [](ActorRef& r, ActorRef& p_other) { return r.Resolve().IsDescendantOf(&p_other.Resolve()); },
		"IsAlive", [](ActorRef& r) { return r.IsAlive(); }, // no Resolve(); reads the handle directly

		/* Components Getters */
		"GetTransform", [](ActorRef& r) { return r.Resolve().GetComponent<CTransform>(); },
		"GetPhysicalObject", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalObject>(); },
		"GetPhysicalBox", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalBox>(); },
		"GetPhysicalSphere", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalSphere>(); },
		"GetPhysicalCapsule", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalCapsule>(); },
		"GetPhysicalHeightField", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalHeightField>(); },
		"GetCharacterController", [](ActorRef& r) { return r.Resolve().GetComponent<CCharacterController>(); },
		"GetPhysicalMesh", [](ActorRef& r) { return r.Resolve().GetComponent<CPhysicalMesh>(); },
		"GetCamera", [](ActorRef& r) { return r.Resolve().GetComponent<CCamera>(); },
		"GetLight", [](ActorRef& r) { return r.Resolve().GetComponent<CLight>(); },
		"GetPointLight", [](ActorRef& r) { return r.Resolve().GetComponent<CPointLight>(); },
		"GetSpotLight", [](ActorRef& r) { return r.Resolve().GetComponent<CSpotLight>(); },
		"GetDirectionalLight", [](ActorRef& r) { return r.Resolve().GetComponent<CDirectionalLight>(); },
		"GetAmbientBoxLight", [](ActorRef& r) { return r.Resolve().GetComponent<CAmbientBoxLight>(); },
		"GetAmbientSphereLight", [](ActorRef& r) { return r.Resolve().GetComponent<CAmbientSphereLight>(); },
		"GetModelRenderer", [](ActorRef& r) { return r.Resolve().GetComponent<CModelRenderer>(); },
		"GetMaterialRenderer", [](ActorRef& r) { return r.Resolve().GetComponent<CMaterialRenderer>(); },
		"GetSkinnedMeshRenderer", [](ActorRef& r) { return r.Resolve().GetComponent<CSkinnedMeshRenderer>(); },
		"GetBoneAttachment", [](ActorRef& r) { return r.Resolve().GetComponent<CBoneAttachment>(); },
		"GetAudioSource", [](ActorRef& r) { return r.Resolve().GetComponent<CAudioSource>(); },
		"GetAudioListener", [](ActorRef& r) { return r.Resolve().GetComponent<CAudioListener>(); },
		"GetPostProcessStack", [](ActorRef& r) { return r.Resolve().GetComponent<CPostProcessStack>(); },
		"GetReflectionProbe", [](ActorRef& r) { return r.Resolve().GetComponent<CReflectionProbe>(); },
		"GetParticleSystem", [](ActorRef& r) { return r.Resolve().GetComponent<CParticleSystem>(); },
		"GetTerrain", [](ActorRef& r) { return r.Resolve().GetComponent<CTerrain>(); },
		"GetVegetation", [](ActorRef& r) { return r.Resolve().GetComponent<CVegetation>(); },
		"GetAnimator", [](ActorRef& r) { return r.Resolve().GetComponent<CAnimator>(); },
		"GetLookAt", [](ActorRef& r) { return r.Resolve().GetComponent<CLookAt>(); },
		"GetTwoBoneIK", [](ActorRef& r) { return r.Resolve().GetComponent<CTwoBoneIK>(); },
		"GetSpringBones", [](ActorRef& r) { return r.Resolve().GetComponent<CSpringBones>(); },
		"GetCanvas", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CCanvas>(); },
		"GetHorizontalLayout", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CHorizontalLayout>(); },
		"GetDrawing", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CDrawing>(); },
		"GetImage", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CImage>(); },
		"GetLayoutGroup", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CLayoutGroup>(); },
		"GetText", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CText>(); },
		"GetVerticalLayout", [](ActorRef& r) { return r.Resolve().GetComponent<UI::CVerticalLayout>(); },

		/* Behaviours relatives */
		"GetBehaviour", [](ActorRef& r, const std::string& p_name) -> sol::table {
			if (auto behaviour = FindBehaviour(r.Resolve(), p_name))
			{
				if (auto script = behaviour->GetScript())
				{
					return *static_cast<OvCore::Scripting::LuaScript&>(script.value()).GetContext().table;
				}
			}
			return sol::nil;
		},
		"SetBehaviourUpdating", sol::overload(
			[](ActorRef& r, const sol::table& p_behaviour, bool p_updating) {
				auto behaviour = FindBehaviour(r.Resolve(), p_behaviour);
				if (behaviour) behaviour->SetUpdating(p_updating);
				return behaviour != nullptr;
			},
			[](ActorRef& r, const std::string& p_name, bool p_updating) {
				auto behaviour = FindBehaviour(r.Resolve(), p_name);
				if (behaviour) behaviour->SetUpdating(p_updating);
				return behaviour != nullptr;
			}
		),
		"IsBehaviourUpdating", sol::overload(
			[](ActorRef& r, const sol::table& p_behaviour) {
				auto behaviour = FindBehaviour(r.Resolve(), p_behaviour);
				return behaviour != nullptr && behaviour->IsUpdating();
			},
			[](ActorRef& r, const std::string& p_name) {
				auto behaviour = FindBehaviour(r.Resolve(), p_name);
				return behaviour != nullptr && behaviour->IsUpdating();
			}
		),

		/* Components Creators */
		"AddTransform", [](ActorRef& r) -> CTransform& { return r.Resolve().AddComponent<CTransform>(); },
		"AddModelRenderer", [](ActorRef& r) -> CModelRenderer& { return r.Resolve().AddComponent<CModelRenderer>(); },
		"AddPhysicalBox", [](ActorRef& r) -> CPhysicalBox& { return r.Resolve().AddComponent<CPhysicalBox>(); },
		"AddPhysicalSphere", [](ActorRef& r) -> CPhysicalSphere& { return r.Resolve().AddComponent<CPhysicalSphere>(); },
		"AddPhysicalCapsule", [](ActorRef& r) -> CPhysicalCapsule& { return r.Resolve().AddComponent<CPhysicalCapsule>(); },
		"AddPhysicalHeightField", [](ActorRef& r) -> CPhysicalHeightField& { return r.Resolve().AddComponent<CPhysicalHeightField>(); },
		"AddCharacterController", [](ActorRef& r) -> CCharacterController& { return r.Resolve().AddComponent<CCharacterController>(); },
		"AddPhysicalMesh", [](ActorRef& r) -> CPhysicalMesh& { return r.Resolve().AddComponent<CPhysicalMesh>(); },
		"AddCamera", [](ActorRef& r) -> CCamera& { return r.Resolve().AddComponent<CCamera>(); },
		"AddPointLight", [](ActorRef& r) -> CPointLight& { return r.Resolve().AddComponent<CPointLight>(); },
		"AddSpotLight", [](ActorRef& r) -> CSpotLight& { return r.Resolve().AddComponent<CSpotLight>(); },
		"AddDirectionalLight", [](ActorRef& r) -> CDirectionalLight& { return r.Resolve().AddComponent<CDirectionalLight>(); },
		"AddAmbientBoxLight", [](ActorRef& r) -> CAmbientBoxLight& { return r.Resolve().AddComponent<CAmbientBoxLight>(); },
		"AddAmbientSphereLight", [](ActorRef& r) -> CAmbientSphereLight& { return r.Resolve().AddComponent<CAmbientSphereLight>(); },
		"AddMaterialRenderer", [](ActorRef& r) -> CMaterialRenderer& { return r.Resolve().AddComponent<CMaterialRenderer>(); },
		"AddSkinnedMeshRenderer", [](ActorRef& r) -> CSkinnedMeshRenderer& { return r.Resolve().AddComponent<CSkinnedMeshRenderer>(); },
		"AddBoneAttachment", [](ActorRef& r) -> CBoneAttachment& { return r.Resolve().AddComponent<CBoneAttachment>(); },
		"AddAudioSource", [](ActorRef& r) -> CAudioSource& { return r.Resolve().AddComponent<CAudioSource>(); },
		"AddAudioListener", [](ActorRef& r) -> CAudioListener& { return r.Resolve().AddComponent<CAudioListener>(); },
		"AddPostProcessStack", [](ActorRef& r) -> CPostProcessStack& { return r.Resolve().AddComponent<CPostProcessStack>(); },
		"AddReflectionProbe", [](ActorRef& r) -> CReflectionProbe& { return r.Resolve().AddComponent<CReflectionProbe>(); },
		"AddParticleSystem", [](ActorRef& r) -> CParticleSystem& { return r.Resolve().AddComponent<CParticleSystem>(); },
		"AddTerrain", [](ActorRef& r) -> CTerrain& { return r.Resolve().AddComponent<CTerrain>(); },
		"AddVegetation", [](ActorRef& r) -> CVegetation& { return r.Resolve().AddComponent<CVegetation>(); },
		"AddAnimator", [](ActorRef& r) -> CAnimator& { return r.Resolve().AddComponent<CAnimator>(); },
		"AddLookAt", [](ActorRef& r) -> CLookAt& { return r.Resolve().AddComponent<CLookAt>(); },
		"AddTwoBoneIK", [](ActorRef& r) -> CTwoBoneIK& { return r.Resolve().AddComponent<CTwoBoneIK>(); },
		"AddSpringBones", [](ActorRef& r) -> CSpringBones& { return r.Resolve().AddComponent<CSpringBones>(); },
		"AddCanvas", [](ActorRef& r) -> UI::CCanvas& { return r.Resolve().AddComponent<UI::CCanvas>(); },
		"AddHorizontalLayout", [](ActorRef& r) -> UI::CHorizontalLayout& { return r.Resolve().AddComponent<UI::CHorizontalLayout>(); },
		"AddDrawing", [](ActorRef& r) -> UI::CDrawing& { return r.Resolve().AddComponent<UI::CDrawing>(); },
		"AddImage", [](ActorRef& r) -> UI::CImage& { return r.Resolve().AddComponent<UI::CImage>(); },
		"AddLayoutGroup", [](ActorRef& r) -> UI::CLayoutGroup& { return r.Resolve().AddComponent<UI::CLayoutGroup>(); },
		"AddText", [](ActorRef& r) -> UI::CText& { return r.Resolve().AddComponent<UI::CText>(); },
		"AddVerticalLayout", [](ActorRef& r) -> UI::CVerticalLayout& { return r.Resolve().AddComponent<UI::CVerticalLayout>(); },

		/* Components Destructors */
		"RemoveModelRenderer", [](ActorRef& r) { return r.Resolve().RemoveComponent<CModelRenderer>(); },
		"RemovePhysicalBox", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPhysicalBox>(); },
		"RemovePhysicalSphere", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPhysicalSphere>(); },
		"RemovePhysicalCapsule", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPhysicalCapsule>(); },
		"RemovePhysicalHeightField", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPhysicalHeightField>(); },
		"RemoveCharacterController", [](ActorRef& r) { return r.Resolve().RemoveComponent<CCharacterController>(); },
		"RemovePhysicalMesh", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPhysicalMesh>(); },
		"RemoveCamera", [](ActorRef& r) { return r.Resolve().RemoveComponent<CCamera>(); },
		"RemovePointLight", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPointLight>(); },
		"RemoveSpotLight", [](ActorRef& r) { return r.Resolve().RemoveComponent<CSpotLight>(); },
		"RemoveDirectionalLight", [](ActorRef& r) { return r.Resolve().RemoveComponent<CDirectionalLight>(); },
		"RemoveAmbientBoxLight", [](ActorRef& r) { return r.Resolve().RemoveComponent<CAmbientBoxLight>(); },
		"RemoveAmbientSphereLight", [](ActorRef& r) { return r.Resolve().RemoveComponent<CAmbientSphereLight>(); },
		"RemoveMaterialRenderer", [](ActorRef& r) { return r.Resolve().RemoveComponent<CMaterialRenderer>(); },
		"RemoveSkinnedMeshRenderer", [](ActorRef& r) { return r.Resolve().RemoveComponent<CSkinnedMeshRenderer>(); },
		"RemoveBoneAttachment", [](ActorRef& r) { return r.Resolve().RemoveComponent<CBoneAttachment>(); },
		"RemoveAudioSource", [](ActorRef& r) { return r.Resolve().RemoveComponent<CAudioSource>(); },
		"RemoveAudioListener", [](ActorRef& r) { return r.Resolve().RemoveComponent<CAudioListener>(); },
		"RemovePostProcessStack", [](ActorRef& r) { return r.Resolve().RemoveComponent<CPostProcessStack>(); },
		"RemoveReflectionProbe", [](ActorRef& r) { return r.Resolve().RemoveComponent<CReflectionProbe>(); },
		"RemoveParticleSystem", [](ActorRef& r) { return r.Resolve().RemoveComponent<CParticleSystem>(); },
		"RemoveTerrain", [](ActorRef& r) { return r.Resolve().RemoveComponent<CTerrain>(); },
		"RemoveVegetation", [](ActorRef& r) { return r.Resolve().RemoveComponent<CVegetation>(); },
		"RemoveAnimator", [](ActorRef& r) { return r.Resolve().RemoveComponent<CAnimator>(); },
		"RemoveLookAt", [](ActorRef& r) { return r.Resolve().RemoveComponent<CLookAt>(); },
		"RemoveTwoBoneIK", [](ActorRef& r) { return r.Resolve().RemoveComponent<CTwoBoneIK>(); },
		"RemoveSpringBones", [](ActorRef& r) { return r.Resolve().RemoveComponent<CSpringBones>(); },
		"RemoveCanvas", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CCanvas>(); },
		"RemoveHorizontalLayout", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CHorizontalLayout>(); },
		"RemoveDrawing", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CDrawing>(); },
		"RemoveImage", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CImage>(); },
		"RemoveLayoutGroup", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CLayoutGroup>(); },
		"RemoveText", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CText>(); },
		"RemoveVerticalLayout", [](ActorRef& r) { return r.Resolve().RemoveComponent<UI::CVerticalLayout>(); },

		/* Behaviour management */
		"AddBehaviour", [](ActorRef& r, const std::string& p_name) -> Behaviour& { return r.Resolve().AddBehaviour(p_name); },
		"RemoveBehaviour", sol::overload(
			[](ActorRef& r, Behaviour& p_behaviour) { return r.Resolve().RemoveBehaviour(p_behaviour); },
			[](ActorRef& r, const std::string& p_name) { return r.Resolve().RemoveBehaviour(p_name); }
		)
	);
}
