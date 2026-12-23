/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <string_view>
#include <vector>

#include <doctest/doctest.h>
#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CBoneAttachment.h>
#include <OvCore/ECS/Components/CPhysicalBox.h>
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/ECS/Components/CTwoBoneIK.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvPhysics/Core/PhysicsEngine.h>

using OvCore::SceneSystem::Scene;

namespace
{
	/**
	* A component's data node, as a scene file holds it
	*/
	struct DataNode
	{
		tinyxml2::XMLDocument doc;
		tinyxml2::XMLElement* node = doc.NewElement("data");

		DataNode()
		{
			doc.InsertFirstChild(node);
		}

		void Add(const char* p_name, const char* p_text)
		{
			tinyxml2::XMLElement* element = doc.NewElement(p_name);
			element->SetText(p_text);
			node->InsertEndChild(element);
		}

		void RemoveStartingWith(std::string_view p_prefix)
		{
			std::vector<tinyxml2::XMLElement*> removed;
			for (auto* element = node->FirstChildElement(); element; element = element->NextSiblingElement())
			{
				if (std::string_view(element->Name()).starts_with(p_prefix))
					removed.push_back(element);
			}

			for (auto* element : removed)
				node->DeleteChild(element);
		}
	};
}

TEST_SUITE("Component files")
{
	TEST_CASE("a transform read from a file without UI data has none")
	{
		// The editor reads an existing actor anew when it applies a prefab to it: UI data it had must not stay
		Scene scene("", "");
		auto& source = scene.CreateActor("Source");
		auto& target = scene.CreateActor("Target");
		target.transform.EnableUIData();
		REQUIRE(target.transform.HasUIData());

		DataNode data;
		source.transform.OnSerialize(data.doc, data.node);
		data.RemoveStartingWith("ui_");

		target.transform.OnDeserialize(data.doc, data.node);
		CHECK_FALSE(target.transform.HasUIData());
	}

	TEST_CASE("a physical object's debris setting is saved and read back, and off in a file written before it")
	{
		// Colliders need a physics engine to make their shapes, freed after them
		OvPhysics::Core::PhysicsEngine engine{ {} };
		Scene scene("", "");

		auto& piece = scene.CreateActor("Piece").AddComponent<OvCore::ECS::Components::CPhysicalBox>();
		piece.SetDebris(true);

		DataNode data;
		piece.OnSerialize(data.doc, data.node);
		REQUIRE(data.node->FirstChildElement("is_debris"));

		auto& read = scene.CreateActor("Read").AddComponent<OvCore::ECS::Components::CPhysicalBox>();
		read.OnDeserialize(data.doc, data.node);
		CHECK(read.IsDebris());

		data.RemoveStartingWith("is_debris");
		auto& former = scene.CreateActor("Former").AddComponent<OvCore::ECS::Components::CPhysicalBox>();
		former.OnDeserialize(data.doc, data.node);
		CHECK_FALSE(former.IsDebris());
	}

	TEST_CASE("a bone attachment's target is saved and read back")
	{
		Scene scene("", "");
		auto& holder = scene.CreateActor("Holder");
		auto& sword = scene.CreateActor("Sword");
		auto& copy = scene.CreateActor("Copy");

		auto& attachment = sword.AddComponent<OvCore::ECS::Components::CBoneAttachment>();
		attachment.SetTarget(&holder);

		DataNode data;
		attachment.OnSerialize(data.doc, data.node);

		const auto* target = data.node->FirstChildElement("target");
		REQUIRE(target);
		CHECK(std::string_view(target->Attribute("type")) == "actor");

		auto& read = copy.AddComponent<OvCore::ECS::Components::CBoneAttachment>();
		read.OnDeserialize(data.doc, data.node);
		CHECK(read.GetTargetGUID() == holder.GetGUID());
	}

	TEST_CASE("a two-bone IK's chains are saved and read back, with their targets, hints, offsets and settings")
	{
		using OvCore::ECS::Components::CTwoBoneIK;
		using OvMaths::FQuaternion;
		using OvMaths::FVector3;

		Scene scene("", "");
		auto& owner = scene.CreateActor("Soldier");
		auto& grip = scene.CreateActor("Grip");
		auto& elbow = scene.CreateActor("Elbow");
		auto& copy = scene.CreateActor("Copy");

		auto& ik = owner.AddComponent<CTwoBoneIK>();

		CTwoBoneIK::Chain right;
		right.name = "RightHand";
		right.tip = "hand.r";
		right.settings.weight = 0.75f;
		right.settings.positionWeight = 0.5f;
		right.settings.rotationWeight = 0.25f;
		right.settings.hintWeight = 0.6f;
		right.settings.softness = 0.05f;
		right.fadeTime = 0.4f;
		ik.SetChain(right);
		CHECK(ik.SetChainTarget("RightHand", &grip));
		CHECK(ik.SetChainTargetOffset("RightHand", { 0.01f, 0.02f, 0.03f }, FQuaternion({ 0.0f, 90.0f, 0.0f })));
		CHECK(ik.SetChainHint("RightHand", &elbow));

		CTwoBoneIK::Chain left;
		left.name = "LeftHand";
		left.tip = "hand.l";
		left.mid = "lowerarm.l";
		left.root = "upperarm.l";
		left.enabled = false;
		left.hingeAxis = FVector3{ 0.0f, 3.0f, 4.0f };
		left.hingeRest = FQuaternion({ 0.0f, 30.0f, 0.0f }) * 2.0f;
		ik.SetChain(left);
		CHECK(ik.SetChainTargetPosition("LeftHand", { 1.0f, 1.5f, 0.5f }, FQuaternion({ 10.0f, 0.0f, 0.0f })));
		CHECK(ik.SetChainHintPosition("LeftHand", { -1.0f, 1.0f, 0.0f }));

		CTwoBoneIK::Chain foot;
		foot.name = "Foot";
		foot.tip = "foot.l";
		ik.SetChain(foot);
		CHECK(ik.SetChainTargetPosition("Foot", { 0.0f, 0.1f, 0.0f }));

		DataNode data;
		ik.OnSerialize(data.doc, data.node);

		// Actors by GUID, as elements a prefab remaps
		const auto* chains = data.node->FirstChildElement("chains");
		REQUIRE(chains);
		const auto* first = chains->FirstChildElement("chain");
		REQUIRE(first);
		REQUIRE(first->FirstChildElement("target"));
		CHECK(std::string_view(first->FirstChildElement("target")->Attribute("type")) == "actor");
		CHECK(std::string_view(first->FirstChildElement("hint")->Attribute("type")) == "actor");

		auto& read = copy.AddComponent<CTwoBoneIK>();
		read.OnDeserialize(data.doc, data.node);

		const auto& chainsRead = read.GetChains();
		REQUIRE(chainsRead.size() == 3);
		CHECK(chainsRead[0].name == "RightHand");
		CHECK(chainsRead[1].name == "LeftHand");
		CHECK(chainsRead[2].name == "Foot");

		const auto& r = chainsRead[0];
		CHECK(r.tip == "hand.r");
		CHECK(r.mid.empty());
		CHECK(r.root.empty());
		CHECK(r.targetGUID == grip.GetGUID());
		CHECK_FALSE(r.targetPosition.has_value());
		CHECK(r.hintGUID == elbow.GetGUID());
		CHECK_FALSE(r.hintPosition.has_value());
		CHECK(r.positionOffset.y == doctest::Approx(0.02f));
		CHECK(std::abs(FQuaternion::DotProduct(r.rotationOffset, FQuaternion({ 0.0f, 90.0f, 0.0f }))) == doctest::Approx(1.0f));
		CHECK(r.settings.weight == doctest::Approx(0.75f));
		CHECK(r.settings.positionWeight == doctest::Approx(0.5f));
		CHECK(r.settings.rotationWeight == doctest::Approx(0.25f));
		CHECK(r.settings.hintWeight == doctest::Approx(0.6f));
		CHECK(r.settings.softness == doctest::Approx(0.05f));
		CHECK(r.fadeTime == doctest::Approx(0.4f));
		CHECK(r.enabled);

		const auto& l = chainsRead[1];
		CHECK(l.mid == "lowerarm.l");
		CHECK(l.root == "upperarm.l");
		CHECK_FALSE(l.enabled);
		CHECK(l.targetGUID == 0);
		REQUIRE(l.targetPosition.has_value());
		CHECK(l.targetPosition->z == doctest::Approx(0.5f));
		REQUIRE(l.targetRotation.has_value());
		CHECK(std::abs(FQuaternion::DotProduct(*l.targetRotation, FQuaternion({ 10.0f, 0.0f, 0.0f }))) == doctest::Approx(1.0f));
		REQUIRE(l.hintPosition.has_value());
		CHECK(l.hintPosition->x == doctest::Approx(-1.0f));
		REQUIRE(l.hingeAxis.has_value());
		CHECK(l.hingeAxis->y == doctest::Approx(0.6f));
		CHECK(l.hingeAxis->z == doctest::Approx(0.8f));
		CHECK_FALSE(r.hingeAxis.has_value());
		REQUIRE(l.hingeRest.has_value());
		CHECK(FQuaternion::DotProduct(*l.hingeRest, FQuaternion({ 0.0f, 30.0f, 0.0f })) == doctest::Approx(1.0f));
		CHECK_FALSE(r.hingeRest.has_value());

		const auto& f = chainsRead[2];
		REQUIRE(f.targetPosition.has_value());
		CHECK_FALSE(f.targetRotation.has_value());
		CHECK(f.settings.weight == doctest::Approx(1.0f));

		// Read, a chain starts at its weight, without fading in
		CHECK(read.GetChainStatus("RightHand")->currentWeight == doctest::Approx(0.75f));
		CHECK(read.GetChainStatus("LeftHand")->currentWeight == doctest::Approx(0.0f));

		// Written again, the same
		DataNode again;
		read.OnSerialize(again.doc, again.node);
		tinyxml2::XMLPrinter a, b;
		data.doc.Print(&a);
		again.doc.Print(&b);
		CHECK(std::string_view(a.CStr()) == std::string_view(b.CStr()));
	}

	TEST_CASE("a two-bone IK keeps its settings in range and its chain names unique")
	{
		using OvCore::ECS::Components::CTwoBoneIK;

		Scene scene("", "");
		auto& ik = scene.CreateActor("Soldier").AddComponent<CTwoBoneIK>();

		CTwoBoneIK::Chain chain;
		chain.name = "Hand";
		chain.tip = "hand.r";
		chain.settings.weight = 2.0f;
		chain.settings.positionWeight = -1.0f;
		chain.settings.softness = 0.9f;
		chain.fadeTime = -1.0f;
		ik.SetChain(chain);
		const auto* read = ik.FindChain("Hand");
		REQUIRE(read);
		CHECK(read->settings.weight == doctest::Approx(1.0f));
		CHECK(read->settings.positionWeight == doctest::Approx(0.0f));
		CHECK(read->settings.softness == doctest::Approx(0.5f));
		CHECK(read->fadeTime >= 0.0f);

		// The same name again replaces the chain where it stands
		CTwoBoneIK::Chain other;
		other.name = "Other";
		other.tip = "hand.l";
		ik.SetChain(other);
		chain.tip = "foot.r";
		ik.SetChain(chain);
		REQUIRE(ik.GetChains().size() == 2);
		CHECK(ik.GetChains()[0].tip == "foot.r");

		CHECK_FALSE(ik.SetChainTarget("Nope", nullptr));
		CHECK_FALSE(ik.RemoveChain("Nope"));
		CHECK(ik.RemoveChain("Hand"));
		REQUIRE(ik.GetChains().size() == 1);
		CHECK(ik.GetChains()[0].name == "Other");
		CHECK(ik.GetChainStatus("Other").has_value());
		CHECK_FALSE(ik.GetChainStatus("Hand").has_value());

		// A file naming a chain twice, or none, keeps the first and drops the nameless one
		DataNode data;
		auto* chains = data.doc.NewElement("chains");
		data.node->InsertEndChild(chains);
		for (const char* name : { "A", "A", "" })
		{
			auto* element = data.doc.NewElement("chain");
			element->SetAttribute("name", name);
			element->SetAttribute("tip", "hand.r");
			chains->InsertEndChild(element);
		}
		ik.OnDeserialize(data.doc, data.node);
		REQUIRE(ik.GetChains().size() == 1);
		CHECK(ik.GetChains()[0].name == "A");
	}

	TEST_CASE("a skinned mesh renderer of the former format keeps its animation settings")
	{
		// Before the layers, the settings were children of the component itself: they become the first layer's
		Scene scene("", "");
		auto& actor = scene.CreateActor("Character");
		auto& renderer = actor.AddComponent<OvCore::ECS::Components::CSkinnedMeshRenderer>();

		DataNode data;
		data.Add("animation", "Walk");
		data.Add("playing", "false");
		data.Add("looping", "false");
		data.Add("playback_speed", "2.5");

		renderer.OnDeserialize(data.doc, data.node);

		REQUIRE(renderer.GetLayerCount() >= 1);
		CHECK_FALSE(renderer.IsPlaying(0));
		CHECK_FALSE(renderer.IsLooping(0));
		CHECK(renderer.GetPlaybackSpeed(0) == doctest::Approx(2.5f));
	}
}
