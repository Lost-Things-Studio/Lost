/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <iterator>
#include <span>
#include <utility>

#include "OvRendering/Resources/Loaders/ModelLoader.h"

OvRendering::Resources::Parsers::AssimpParser OvRendering::Resources::Loaders::ModelLoader::__ASSIMP;

namespace
{
	// What a mesh of a skinned model keeps in memory once its vertices are on the graphics card
	OvRendering::Geometry::SkinGeometry KeepSkin(const OvRendering::Resources::MeshData& p_mesh)
	{
		OvRendering::Geometry::SkinGeometry skin{ .materialIndex = p_mesh.materialIndex };
		skin.points.reserve(p_mesh.GetVertexCount());

		const auto keep = [&skin](const OvRendering::Geometry::Vertex& p_vertex) -> OvRendering::Geometry::SkinPoint&
		{
			auto& point = skin.points.emplace_back();
			std::ranges::copy(p_vertex.position, point.position);
			return point;
		};

		for (const auto& vertex : p_mesh.vertices)
		{
			keep(vertex);
		}

		for (const auto& vertex : p_mesh.skinnedVertices)
		{
			auto& point = keep(vertex);
			std::ranges::copy(vertex.boneIDs, point.boneIDs);
			std::ranges::copy(vertex.boneWeights, point.boneWeights);
		}

		skin.parts = OvRendering::Geometry::DivideSkin(skin.points, p_mesh.indices);

		return skin;
	}
}

OvRendering::Resources::Model* OvRendering::Resources::Loaders::ModelLoader::Create(
	const std::string& p_filepath,
	Parsers::EModelParserFlags p_parserFlags,
	bool p_generateEmbeddedAssets
)
{
	ModelData data;
	if (!Import(p_filepath, p_parserFlags, p_generateEmbeddedAssets, data))
	{
		return nullptr;
	}

	return Create(p_filepath, std::move(data));
}

void OvRendering::Resources::Loaders::ModelLoader::Reload(
	Model& p_model,
	const std::string& p_filePath,
	Parsers::EModelParserFlags p_parserFlags,
	bool p_generateEmbeddedAssets
)
{
	ModelData data;
	if (Import(p_filePath, p_parserFlags, p_generateEmbeddedAssets, data))
	{
		Reload(p_model, std::move(data));
	}
}

OvRendering::Resources::Model* OvRendering::Resources::Loaders::ModelLoader::Create(const std::string& p_path, ModelData&& p_data)
{
	Model* result = new Model(p_path);

	result->m_meshes.reserve(p_data.meshes.size());
	for (const auto& mesh : p_data.meshes)
	{
		// The model owns its meshes
		result->m_meshes.push_back(mesh.IsSkinned() ?
			new Mesh(std::span(mesh.skinnedVertices), std::span(mesh.indices), mesh.materialIndex) :
			new Mesh(std::span(mesh.vertices), std::span(mesh.indices), mesh.materialIndex));
	}

	result->m_materialNames = std::move(p_data.materialNames);
	result->m_skeleton = std::move(p_data.skeleton);

	if (result->IsSkinned())
	{
		std::ranges::transform(p_data.meshes, std::back_inserter(result->m_skin), KeepSkin);
	}

	result->m_animations = std::move(p_data.animations);
	result->m_embeddedMaterials = std::move(p_data.embeddedMaterials);
	result->m_embeddedTextures = std::move(p_data.embeddedTextures);
	result->ComputeBoundingSphere();

	return result;
}

void OvRendering::Resources::Loaders::ModelLoader::Reload(Model& p_model, ModelData&& p_data)
{
	Model* newModel = Create(p_model.path, std::move(p_data));

	p_model.m_meshes = newModel->m_meshes;
	p_model.m_materialNames = newModel->m_materialNames;
	p_model.m_embeddedMaterials = std::move(newModel->m_embeddedMaterials);
	p_model.m_embeddedTextures = std::move(newModel->m_embeddedTextures);
	p_model.m_skeleton = std::move(newModel->m_skeleton);
	p_model.m_skin = std::move(newModel->m_skin);
	p_model.m_animations = std::move(newModel->m_animations);
	p_model.m_boundingSphere = newModel->m_boundingSphere;
	newModel->m_meshes.clear();
	delete newModel;
}

bool OvRendering::Resources::Loaders::ModelLoader::Import(
	const std::string& p_filepath,
	Parsers::EModelParserFlags p_parserFlags,
	bool p_generateEmbeddedAssets,
	ModelData& p_data
)
{
	return __ASSIMP.Import(p_filepath, p_parserFlags, p_generateEmbeddedAssets, p_data);
}

OvRendering::Resources::Model* OvRendering::Resources::Loaders::ModelLoader::Create(
	const std::string& p_path,
	std::vector<Mesh*> p_meshes,
	std::vector<std::string> p_materialNames
)
{
	Model* result = new Model(p_path);
	Replace(*result, std::move(p_meshes), std::move(p_materialNames));
	return result;
}

void OvRendering::Resources::Loaders::ModelLoader::Replace(
	Model& p_model,
	std::vector<Mesh*> p_meshes,
	std::vector<std::string> p_materialNames
)
{
	for (auto mesh : p_model.m_meshes)
	{
		delete mesh;
	}

	p_model.m_meshes = std::move(p_meshes);
	p_model.m_materialNames = std::move(p_materialNames);
	p_model.m_embeddedMaterials.clear();
	p_model.m_embeddedTextures.clear();
	p_model.m_skeleton.reset();
	p_model.m_skin.clear();
	p_model.m_animations.clear();
	p_model.ComputeBoundingSphere();
}

bool OvRendering::Resources::Loaders::ModelLoader::Destroy(Model*& p_modelInstance)
{
	if (p_modelInstance)
	{
		delete p_modelInstance;
		p_modelInstance = nullptr;

		return true;
	}

	return false;
}
