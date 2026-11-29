/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <filesystem>
#include <limits>
#include <vector>

#include <doctest/doctest.h>

#include <OvCore/Animation/Retarget.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvMaths/FMatrix4.h>
#include <OvMaths/FVector4.h>
#include <OvRendering/Resources/Loaders/ModelLoader.h>
#include <OvTests/TestUtils.h>

using OvMaths::FMatrix4;
using OvMaths::FVector3;
using OvMaths::FVector4;
using OvRendering::Resources::MeshData;
using OvRendering::Resources::ModelData;

namespace
{
	std::filesystem::path Rigs()
	{
		const auto engine = OvTests::FindEngineResources();
		REQUIRE_FALSE(engine.empty());
		return engine.parent_path().parent_path() / "Tests" / "GameChecks" / "Assets" / "Models" / "Rigs";
	}

	ModelData Import(const std::filesystem::path& p_file)
	{
		const auto settings = OvCore::ResourceManagement::ModelManager::ReadImportSettings(p_file.string());
		ModelData model;
		REQUIRE_MESSAGE(
			OvRendering::Resources::Loaders::ModelLoader::Import(p_file.string(), settings.parserFlags, settings.generateEmbeddedAssets, model),
			p_file.string()
		);
		return model;
	}

	// The mesh whose highest vertex stands at p_top: the pivot rig's boxes differ by their height
	const MeshData& MeshByTop(const ModelData& p_model, float p_top)
	{
		for (const auto& mesh : p_model.meshes)
		{
			float top = -std::numeric_limits<float>::max();
			for (const auto& vertex : mesh.skinnedVertices)
			{
				top = std::max(top, vertex.position[1]);
			}

			if (std::abs(top - p_top) < 1e-4f)
			{
				return mesh;
			}
		}

		FAIL("no mesh reaches ", p_top);
		return p_model.meshes.front();
	}

	FMatrix4 Compose(const FVector3& p_position, const OvMaths::FQuaternion& p_rotation)
	{
		return FMatrix4::Translation(p_position) * FMatrix4::Rotation(p_rotation);
	}
}

TEST_SUITE("Rigid parts")
{
	TEST_CASE("a rigid part under a node that a clip moves gets a bone of its own, and follows that node")
	{
		const ModelData model = Import(Rigs() / "Pivot.gltf");
		REQUIRE(model.skeleton.has_value());
		const auto& skeleton = *model.skeleton;

		// The skinned bone keeps its index; the moving node's bone comes after it; the node whose track only holds its
		// rest gets none
		REQUIRE(skeleton.FindBoneIndex("root").has_value());
		CHECK(*skeleton.FindBoneIndex("root") == 0);
		REQUIRE(skeleton.FindBoneIndex("pivot").has_value());
		const uint32_t pivotBone = *skeleton.FindBoneIndex("pivot");
		CHECK(pivotBone == 1);
		CHECK_FALSE(skeleton.FindBoneIndex("holder").has_value());

		const auto& blade = MeshByTop(model, 1.5f);
		const auto& cap = MeshByTop(model, 1.1f);

		for (const auto& vertex : blade.skinnedVertices)
		{
			CHECK(vertex.boneIDs[0] == pivotBone);
			CHECK(vertex.boneWeights[0] == doctest::Approx(1.0f));
		}

		for (const auto& vertex : cap.skinnedVertices)
		{
			CHECK(vertex.boneIDs[0] == 0);
		}

		// Posed as at the end of Swing (the pivot turned 90 degrees about Z, 1 m up), each vertex of the blade turns
		// about the pivot: its top, 0.5 m above the pivot at rest, ends 0.5 m to the side
		REQUIRE(model.animations.size() == 1);
		const auto pivotNode = skeleton.FindNodeIndex("pivot");
		REQUIRE(pivotNode.has_value());
		const auto track = model.animations[0].FindTrack(*pivotNode);
		REQUIRE(track != nullptr);
		REQUIRE_FALSE(track->rotationKeys.empty());

		const auto& node = skeleton.nodes[*pivotNode];
		const FMatrix4 turned = Compose(node.bindPosition, track->rotationKeys.back().value);
		const FMatrix4 skinning = turned * skeleton.bones[pivotBone].offsetMatrix;

		float lowestX = std::numeric_limits<float>::max();
		for (const auto& vertex : blade.skinnedVertices)
		{
			const FVector4 rest{ vertex.position[0], vertex.position[1], vertex.position[2], 1.0f };
			const FVector4 posed = skinning * rest;

			// Turned 90 degrees about Z round the pivot (0, 1, 0): (x, y) becomes (1 - y, 1 + x)
			CHECK(posed.x == doctest::Approx(1.0f - rest.y).epsilon(1e-4));
			CHECK(posed.y == doctest::Approx(1.0f + rest.x).epsilon(1e-4));
			CHECK(posed.z == doctest::Approx(rest.z).epsilon(1e-4));
			lowestX = std::min(lowestX, posed.x);
		}

		CHECK(lowestX == doctest::Approx(-0.5f).epsilon(1e-4));

		// At rest, the bone leaves every vertex where it stood
		const FMatrix4 rest = Compose(node.bindPosition, node.bindRotation) * skeleton.bones[pivotBone].offsetMatrix;
		for (const auto& vertex : blade.skinnedVertices)
		{
			const FVector4 placed = rest * FVector4{ vertex.position[0], vertex.position[1], vertex.position[2], 1.0f };
			CHECK(placed.x == doctest::Approx(vertex.position[0]).epsilon(1e-4));
			CHECK(placed.y == doctest::Approx(vertex.position[1]).epsilon(1e-4));
		}
	}

	TEST_CASE("a clip of a rig without the moving node still plays on the model, the node keeping its rest")
	{
		// Stick: Pivot's skinned bone alone, without the pivot
		const ModelData model = Import(Rigs() / "Pivot.gltf");
		const ModelData clip = Import(Rigs() / "Stick.gltf");
		REQUIRE(model.skeleton.has_value());
		REQUIRE(clip.skeleton.has_value());

		std::vector<OvCore::Animation::RetargetNode> nodes;
		const auto refusal = OvCore::Animation::Retarget::Build(*model.skeleton, *clip.skeleton, {}, nodes);
		CHECK_MESSAGE(!refusal.has_value(), refusal.value_or(""));

		// The root follows the clip's, the pivot keeps its rest
		const auto root = model.skeleton->FindNodeIndex("root");
		const auto pivot = model.skeleton->FindNodeIndex("pivot");
		REQUIRE(root.has_value());
		REQUIRE(pivot.has_value());
		REQUIRE(nodes.size() == model.skeleton->nodes.size());
		CHECK(nodes[*root].source >= 0);
		CHECK(nodes[*pivot].source < 0);
	}
}
