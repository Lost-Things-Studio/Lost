/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <assimp/IOSystem.hpp>
#include <assimp/Importer.hpp>
#include <assimp/MemoryIOWrapper.h>
#include <assimp/material.h>
#include <assimp/matrix4x4.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <OvDebug/Logger.h>
#include <OvRendering/Data/Image.h>
#include <OvRendering/Resources/Parsers/AssimpParser.h>
#include <OvTools/Filesystem/VirtualFileSystem.h>
#include <OvTools/Utils/PathParser.h>

namespace
{
	constexpr std::array kAlbedoTextureTypes{
		aiTextureType_BASE_COLOR,
		aiTextureType_DIFFUSE
	};

	constexpr std::array kNormalTextureTypes{
		aiTextureType_NORMAL_CAMERA,
		aiTextureType_NORMALS
	};

	constexpr std::array kMetallicTextureTypes{
		aiTextureType_METALNESS
	};

	constexpr std::array kRoughnessTextureTypes{
		aiTextureType_DIFFUSE_ROUGHNESS,
		aiTextureType_SHININESS
	};

	constexpr std::array kAmbientOcclusionTextureTypes{
		aiTextureType_AMBIENT_OCCLUSION,
		aiTextureType_LIGHTMAP
	};

	constexpr std::array kEmissiveTextureTypes{
		aiTextureType_EMISSION_COLOR,
		aiTextureType_EMISSIVE
	};

	constexpr std::array kHeightTextureTypes{
		aiTextureType_DISPLACEMENT,
		aiTextureType_HEIGHT
	};

    const std::array<aiTextureType, 1> kMetallicRoughnessTextureTypes = {
        aiTextureType_GLTF_METALLIC_ROUGHNESS
    };

	constexpr std::array kOpacityTextureTypes{
		aiTextureType_OPACITY
	};

	OvRendering::Resources::Parsers::EModelParserFlags FixFlags(OvRendering::Resources::Parsers::EModelParserFlags p_flags)
	{
		using enum OvRendering::Resources::Parsers::EModelParserFlags;

		if (static_cast<bool>(p_flags & GEN_NORMALS) && static_cast<bool>(p_flags & GEN_SMOOTH_NORMALS))
		{
			p_flags &= ~GEN_NORMALS;
			OVLOG_WARNING("AssimpParser: GEN_NORMALS and GEN_SMOOTH_NORMALS are mutually exclusive. GEN_NORMALS will be ignored.");
		}

		if (static_cast<bool>(p_flags & OPTIMIZE_GRAPH) && static_cast<bool>(p_flags & PRE_TRANSFORM_VERTICES))
		{
			p_flags &= ~OPTIMIZE_GRAPH;
			OVLOG_WARNING("AssimpParser: OPTIMIZE_GRAPH and PRE_TRANSFORM_VERTICES are mutually exclusive. OPTIMIZE_GRAPH will be ignored.");
		}

		return p_flags;
	}

	OvMaths::FMatrix4 ToMatrix4(const aiMatrix4x4& p_matrix)
	{
		return {
			p_matrix.a1, p_matrix.a2, p_matrix.a3, p_matrix.a4,
			p_matrix.b1, p_matrix.b2, p_matrix.b3, p_matrix.b4,
			p_matrix.c1, p_matrix.c2, p_matrix.c3, p_matrix.c4,
			p_matrix.d1, p_matrix.d2, p_matrix.d3, p_matrix.d4
		};
	}

	aiMatrix4x4 ToAiMatrix4x4(const OvMaths::FMatrix4& p_matrix)
	{
		const float* d = p_matrix.data;

		return {
			d[0], d[1], d[2], d[3],
			d[4], d[5], d[6], d[7],
			d[8], d[9], d[10], d[11],
			d[12], d[13], d[14], d[15]
		};
	}

	float ToPerceptualColor(const float p_linear)
	{
		constexpr float gamma = 2.2f;
		return std::pow(std::clamp(p_linear, 0.0f, 1.0f), 1.0f / gamma);
	}

	bool AddBoneData(OvRendering::Geometry::SkinnedVertex& p_vertex, uint32_t p_boneIndex, float p_weight)
	{
		if (!std::isfinite(p_weight) || p_weight <= 0.0f)
		{
			return false;
		}

		// aiProcess_LimitBoneWeights guarantees at most kMaxBonesPerVertex influences per vertex.
		for (uint8_t i = 0; i < OvRendering::Animation::kMaxBonesPerVertex; ++i)
		{
			if (p_vertex.boneWeights[i] <= 0.0f)
			{
				p_vertex.boneIDs[i] = p_boneIndex;
				p_vertex.boneWeights[i] = p_weight;
				return true;
			}
		}

		return false;
	}

	void AddSkeletonNodeRecursive(
		OvRendering::Animation::Skeleton& p_skeleton,
		aiNode* p_node,
		int32_t p_parentIndex,
		std::unordered_map<const aiNode*, uint32_t>* p_nodeIndexByPointer
	)
	{
		const auto currentIndex = static_cast<uint32_t>(p_skeleton.nodes.size());

		aiVector3D aiPosition, aiScale;
		aiQuaternion aiRotation;
		p_node->mTransformation.Decompose(aiScale, aiRotation, aiPosition);

		p_skeleton.nodes.push_back({
			.name = p_node->mName.C_Str(),
			.parentIndex = p_parentIndex,
			.boneIndex = -1,
			.localBindTransform = ToMatrix4(p_node->mTransformation),
			.bindPosition = { aiPosition.x, aiPosition.y, aiPosition.z },
			.bindRotation = { aiRotation.x, aiRotation.y, aiRotation.z, aiRotation.w },
			.bindScale = { aiScale.x, aiScale.y, aiScale.z }
		});

		p_skeleton.nodeByName.emplace(p_node->mName.C_Str(), currentIndex);
		if (p_nodeIndexByPointer)
		{
			p_nodeIndexByPointer->emplace(p_node, currentIndex);
		}

		for (uint32_t i = 0; i < p_node->mNumChildren; ++i)
		{
			AddSkeletonNodeRecursive(
				p_skeleton,
				p_node->mChildren[i],
				static_cast<int32_t>(currentIndex),
				p_nodeIndexByPointer
			);
		}
	}

	std::string SanitizeTextureExtension(std::string p_extension)
	{
		if (!p_extension.empty() && p_extension.front() == '.')
		{
			p_extension.erase(p_extension.begin());
		}

		std::transform(
			p_extension.begin(),
			p_extension.end(),
			p_extension.begin(),
			[](unsigned char p_char)
			{
				return static_cast<char>(std::tolower(p_char));
			}
		);

		std::erase_if(p_extension, [](unsigned char p_char)
		{
			return !std::isalnum(p_char);
		});

		return p_extension.empty() ? "bin" : p_extension;
	}

	std::string GetTextureExtensionFromPath(const std::string& p_path)
	{
		const auto extension = std::filesystem::path{ OvTools::Utils::PathParser::MakeNonWindowsStyle(p_path) }.extension().string();
		return SanitizeTextureExtension(extension);
	}

	std::string GetTextureExtensionFromFormatHint(const aiTexture& p_texture)
	{
		std::string hint;
		hint.reserve(sizeof(p_texture.achFormatHint));

		for (char c : p_texture.achFormatHint)
		{
			if (c == '\0')
			{
				break;
			}

			hint.push_back(c);
		}

		return SanitizeTextureExtension(hint);
	}

	/**
	* Assimp's files, the model and those it names (a glTF's buffers, an OBJ's materials), read from a mounted package
	* or the disk
	*/
	class VirtualIOSystem final : public Assimp::IOSystem
	{
	public:
		bool Exists(const char* p_file) const override
		{
			return OvTools::Filesystem::VirtualFileSystem::Exists(p_file);
		}

		char getOsSeparator() const override
		{
			return '/';
		}

		Assimp::IOStream* Open(const char* p_file, const char* p_mode = "rb") override
		{
			// Read only: the engine never writes a model through Assimp
			if (p_mode && (std::strchr(p_mode, 'w') || std::strchr(p_mode, 'a') || std::strchr(p_mode, '+')))
			{
				return nullptr;
			}

			std::vector<char> bytes;
			std::string error;
			if (!OvTools::Filesystem::VirtualFileSystem::Read(p_file, bytes, error))
			{
				return nullptr;
			}

			auto* buffer = new uint8_t[bytes.size()];
			std::memcpy(buffer, bytes.data(), bytes.size());
			return new Assimp::MemoryIOStream(buffer, bytes.size(), true);
		}

		void Close(Assimp::IOStream* p_file) override
		{
			delete p_file;
		}
	};

	std::string ResolveExternalTexturePath(
		const std::string& p_texturePath,
		const std::filesystem::path& p_modelDirectory
	)
	{
		auto resolvedPath = std::filesystem::path{ OvTools::Utils::PathParser::MakeNonWindowsStyle(p_texturePath) };

		if (resolvedPath.is_relative())
		{
			resolvedPath = p_modelDirectory / resolvedPath;
		}

		std::error_code errorCode;
		resolvedPath = std::filesystem::weakly_canonical(resolvedPath, errorCode);
		if (errorCode)
		{
			resolvedPath = resolvedPath.lexically_normal();
		}

		return resolvedPath.string();
	}

	/**
	* Copy one channel of RGBA8 texels (1 red, 2 green, 3 blue, 4 alpha) into all four
	*/
	void KeepChannel(std::vector<uint8_t>& p_rgba, uint32_t p_channel)
	{
		const size_t offset = static_cast<size_t>(p_channel) - 1;

		for (size_t i = 0; i + 3 < p_rgba.size(); i += 4)
		{
			const uint8_t value = p_rgba[i + offset];
			p_rgba[i + 0] = value;
			p_rgba[i + 1] = value;
			p_rgba[i + 2] = value;
			p_rgba[i + 3] = value;
		}
	}

	/**
	* Decode an encoded image to RGBA8 texels, as the texture loader decodes one (same orientation), so that one of
	* its channels can be kept
	*/
	bool DecodeToRawRGBA8(const uint8_t* p_data, size_t p_size, OvRendering::Resources::EmbeddedTextureData& p_texture)
	{
		const OvRendering::Data::Image image{ p_data, p_size };

		if (!image || image.isHDR || image.width <= 0 || image.height <= 0)
		{
			return false;
		}

		const auto* texels = static_cast<const uint8_t*>(image.data);
		const size_t byteCount = static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4;

		p_texture.sourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType::EMBEDDED_RAW_RGBA8;
		p_texture.extension = "tga";
		p_texture.width = static_cast<uint32_t>(image.width);
		p_texture.height = static_cast<uint32_t>(image.height);
		p_texture.rawRGBAData.assign(texels, texels + byteCount);
		p_texture.compressedData.clear();
		return true;
	}

	std::optional<uint32_t> RegisterEmbeddedTexture(
		const aiScene& p_scene,
		const std::string& p_texturePath,
		const std::filesystem::path& p_modelDirectory,
		std::unordered_map<std::string, uint32_t>& p_textureIndexByKey,
		std::vector<OvRendering::Resources::EmbeddedTextureData>& p_embeddedTextures,
        uint32_t p_singleChannelChannelId = 0
	)
	{
		const std::string normalizedTexturePath = OvTools::Utils::PathParser::MakeNonWindowsStyle(p_texturePath);
		const aiTexture* embeddedTexture = p_scene.GetEmbeddedTexture(p_texturePath.c_str());
		std::string cacheKey = normalizedTexturePath;

		if (embeddedTexture)
		{
			cacheKey = "embedded:" + normalizedTexturePath;
		}
		else
		{
			cacheKey = ResolveExternalTexturePath(normalizedTexturePath, p_modelDirectory);
		}

		// The metallic and the roughness of a glTF material share a texture, each in its own channel: each gets an
		// entry of its own
		const std::string sourceKey = cacheKey;
		if (p_singleChannelChannelId != 0)
		{
			cacheKey += ":channel" + std::to_string(p_singleChannelChannelId);
		}

		if (const auto found = p_textureIndexByKey.find(cacheKey); found != p_textureIndexByKey.end())
		{
			return found->second;
		}

		OvRendering::Resources::EmbeddedTextureData textureData;

		if (embeddedTexture)
		{
			if (embeddedTexture->mHeight == 0)
			{
				textureData.sourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType::EMBEDDED_COMPRESSED;
				textureData.extension = GetTextureExtensionFromFormatHint(*embeddedTexture);

				const auto byteCount = static_cast<size_t>(embeddedTexture->mWidth);
				textureData.compressedData.resize(byteCount);
				std::memcpy(textureData.compressedData.data(), embeddedTexture->pcData, byteCount);

				if (p_singleChannelChannelId != 0 &&
					DecodeToRawRGBA8(textureData.compressedData.data(), textureData.compressedData.size(), textureData))
				{
					KeepChannel(textureData.rawRGBAData, p_singleChannelChannelId);
				}
			}
			else
			{
				textureData.sourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType::EMBEDDED_RAW_RGBA8;
				textureData.extension = "tga";
				textureData.width = embeddedTexture->mWidth;
				textureData.height = embeddedTexture->mHeight;

				const auto texelCount = static_cast<size_t>(textureData.width) * static_cast<size_t>(textureData.height);
				textureData.rawRGBAData.resize(texelCount * 4);

				for (size_t i = 0; i < texelCount; ++i)
				{
					const aiTexel texel = embeddedTexture->pcData[i];

                    if (p_singleChannelChannelId == 0) {
                        textureData.rawRGBAData[i * 4 + 0] = texel.r;
                        textureData.rawRGBAData[i * 4 + 1] = texel.g;
                        textureData.rawRGBAData[i * 4 + 2] = texel.b;
                        textureData.rawRGBAData[i * 4 + 3] = texel.a;
                    } else if (p_singleChannelChannelId == 1) {
                        textureData.rawRGBAData[i * 4 + 0] = texel.r;
                        textureData.rawRGBAData[i * 4 + 1] = texel.r;
                        textureData.rawRGBAData[i * 4 + 2] = texel.r;
                        textureData.rawRGBAData[i * 4 + 3] = texel.r;
                    } else if (p_singleChannelChannelId == 2) {
                        textureData.rawRGBAData[i * 4 + 0] = texel.g;
                        textureData.rawRGBAData[i * 4 + 1] = texel.g;
                        textureData.rawRGBAData[i * 4 + 2] = texel.g;
                        textureData.rawRGBAData[i * 4 + 3] = texel.g;
                    } else if (p_singleChannelChannelId == 3) {
                        textureData.rawRGBAData[i * 4 + 0] = texel.b;
                        textureData.rawRGBAData[i * 4 + 1] = texel.b;
                        textureData.rawRGBAData[i * 4 + 2] = texel.b;
                        textureData.rawRGBAData[i * 4 + 3] = texel.b;
                    } else if (p_singleChannelChannelId == 4) {
                        textureData.rawRGBAData[i * 4 + 0] = texel.a;
                        textureData.rawRGBAData[i * 4 + 1] = texel.a;
                        textureData.rawRGBAData[i * 4 + 2] = texel.a;
                        textureData.rawRGBAData[i * 4 + 3] = texel.a;
                    }
				}
			}
		}
		else
		{
			textureData.sourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType::EXTERNAL_FILE;
			textureData.sourcePath = normalizedTexturePath;
			textureData.extension = GetTextureExtensionFromPath(normalizedTexturePath);

			// One channel of a file next to the model is kept in a copy of its own; the file itself stays shared
			if (p_singleChannelChannelId != 0)
			{
				std::vector<char> encoded;
				std::string error;
				if (OvTools::Filesystem::VirtualFileSystem::Read(sourceKey, encoded, error))
				{
					if (DecodeToRawRGBA8(reinterpret_cast<const uint8_t*>(encoded.data()), encoded.size(), textureData))
					{
						textureData.sourcePath.clear();
						KeepChannel(textureData.rawRGBAData, p_singleChannelChannelId);
					}
				}
			}
		}

		const auto newIndex = static_cast<uint32_t>(p_embeddedTextures.size());
		p_embeddedTextures.push_back(std::move(textureData));
		p_textureIndexByKey.emplace(cacheKey, newIndex);

		return newIndex;
	}

	struct TextureSearchResult
	{
		uint32_t index;
		aiTextureType type;
	};

    bool HasTexture(
        aiMaterial& p_material,
        std::span<const aiTextureType> p_textureTypes
    )
    {
        for (const auto textureType : p_textureTypes)
        {
            if (p_material.GetTextureCount(textureType) > 0)
            {
                return true;
            }
        }

        return false;
    }

	std::optional<TextureSearchResult> FindFirstTexture(
		const aiScene& p_scene,
		aiMaterial& p_material,
		std::span<const aiTextureType> p_textureTypes,
		const std::filesystem::path& p_modelDirectory,
		std::unordered_map<std::string, uint32_t>& p_textureIndexByKey,
		std::vector<OvRendering::Resources::EmbeddedTextureData>& p_embeddedTextures,
        uint32_t p_singleChannelChannelId = 0
	)
	{
		aiString texturePath;

		for (const auto textureType : p_textureTypes)
		{
			const auto textureCount = p_material.GetTextureCount(textureType);
			for (uint32_t textureIndex = 0; textureIndex < textureCount; ++textureIndex)
			{
				if (p_material.GetTexture(textureType, textureIndex, &texturePath) != AI_SUCCESS)
				{
					continue;
				}

				if (texturePath.length == 0)
				{
					continue;
				}

				if (auto result = RegisterEmbeddedTexture(
					p_scene,
					texturePath.C_Str(),
					p_modelDirectory,
					p_textureIndexByKey,
					p_embeddedTextures,
                    p_singleChannelChannelId
				))
				{
					return TextureSearchResult{
						.index = result.value(),
						.type = textureType
					};
				}
			}
		}

		return std::nullopt;
	}

	std::optional<uint32_t> FindFirstTextureIndex(
		const aiScene& p_scene,
		aiMaterial& p_material,
		std::span<const aiTextureType> p_textureTypes,
		const std::filesystem::path& p_modelDirectory,
		std::unordered_map<std::string, uint32_t>& p_textureIndexByKey,
		std::vector<OvRendering::Resources::EmbeddedTextureData>& p_embeddedTextures,
        uint32_t p_singleChannelChannelId = 0
	)
	{
		if (const auto foundTexture = FindFirstTexture(
			p_scene,
			p_material,
			p_textureTypes,
			p_modelDirectory,
			p_textureIndexByKey,
			p_embeddedTextures,
            p_singleChannelChannelId
		))
		{
			return foundTexture->index;
		}

		return std::nullopt;
	}

	void ProcessMaterials(
		const aiScene* p_scene,
		const std::filesystem::path& p_modelDirectory,
		std::vector<std::string>& p_materials,
		std::vector<OvRendering::Resources::EmbeddedMaterialData>& p_embeddedMaterials,
		std::vector<OvRendering::Resources::EmbeddedTextureData>& p_embeddedTextures,
		const bool p_generateEmbeddedAssets
	)
	{
		if (!p_scene)
		{
			return;
		}

		std::unordered_map<std::string, uint32_t> textureIndexByKey;
		textureIndexByKey.reserve(p_scene->mNumMaterials * 2);

		p_materials.reserve(p_scene->mNumMaterials);
		if (p_generateEmbeddedAssets)
		{
			p_embeddedMaterials.reserve(p_scene->mNumMaterials);
		}

		for (uint32_t i = 0; i < p_scene->mNumMaterials; ++i)
		{
			aiMaterial* material = p_scene->mMaterials[i];
			if (!material)
			{
				const std::string fallbackName = "Material_" + std::to_string(i);
				p_materials.push_back(fallbackName);

				if (p_generateEmbeddedAssets)
				{
					OvRendering::Resources::EmbeddedMaterialData fallbackMaterial;
					fallbackMaterial.name = fallbackName;
					p_embeddedMaterials.push_back(std::move(fallbackMaterial));
				}

				continue;
			}

			aiString materialName;
			aiGetMaterialString(material, AI_MATKEY_NAME, &materialName);

			std::string safeMaterialName = materialName.C_Str();
			if (safeMaterialName.empty())
			{
				safeMaterialName = "Material_" + std::to_string(i);
			}

			p_materials.push_back(safeMaterialName);

			if (!p_generateEmbeddedAssets)
			{
				continue;
			}

			OvRendering::Resources::EmbeddedMaterialData embeddedMaterial;
			embeddedMaterial.name = safeMaterialName;

			embeddedMaterial.albedoTexture = FindFirstTextureIndex(
				*p_scene,
				*material,
				std::span{ kAlbedoTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);

			const auto normalTexture = FindFirstTexture(
				*p_scene,
				*material,
				std::span{ kNormalTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);
			embeddedMaterial.normalTexture = normalTexture ? std::optional<uint32_t>{ normalTexture->index } : std::nullopt;


            if (HasTexture(*material, kMetallicRoughnessTextureTypes)) {
                embeddedMaterial.metallicTexture = FindFirstTextureIndex(
                    *p_scene,
                    *material,
                    std::span{ kMetallicRoughnessTextureTypes },
                    p_modelDirectory,
                    textureIndexByKey,
                    p_embeddedTextures,
                    3 // B = Metallic
                );

                embeddedMaterial.roughnessTexture = FindFirstTextureIndex(
                    *p_scene,
                    *material,
                    std::span{ kMetallicRoughnessTextureTypes },
                    p_modelDirectory,
                    textureIndexByKey,
                    p_embeddedTextures,
                    2 // G = Roughness
                );
            } else {
                embeddedMaterial.metallicTexture = FindFirstTextureIndex(
                    *p_scene,
                    *material,
                    std::span{ kMetallicTextureTypes },
                    p_modelDirectory,
                    textureIndexByKey,
                    p_embeddedTextures
                );

                embeddedMaterial.roughnessTexture = FindFirstTextureIndex(
                    *p_scene,
                    *material,
                    std::span{ kRoughnessTextureTypes },
                    p_modelDirectory,
                    textureIndexByKey,
                    p_embeddedTextures
                );
            }

			embeddedMaterial.ambientOcclusionTexture = FindFirstTextureIndex(
				*p_scene,
				*material,
				std::span{ kAmbientOcclusionTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);

			embeddedMaterial.emissiveTexture = FindFirstTextureIndex(
				*p_scene,
				*material,
				std::span{ kEmissiveTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);

			const auto heightTexture = FindFirstTexture(
				*p_scene,
				*material,
				std::span{ kHeightTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);
			embeddedMaterial.heightTexture = heightTexture ? std::optional<uint32_t>{ heightTexture->index } : std::nullopt;

			embeddedMaterial.opacityTexture = FindFirstTextureIndex(
				*p_scene,
				*material,
				std::span{ kOpacityTextureTypes },
				p_modelDirectory,
				textureIndexByKey,
				p_embeddedTextures
			);

			const bool useHeightAsNormal =
				heightTexture.has_value() &&
				heightTexture->type == aiTextureType_HEIGHT &&
				(
					!normalTexture.has_value() ||
					heightTexture->index == normalTexture->index
				);

			if (useHeightAsNormal)
			{
				embeddedMaterial.normalTexture = heightTexture->index;
				embeddedMaterial.heightTexture.reset();
			}

			if (!embeddedMaterial.albedoTexture.has_value())
			{
				aiColor4D albedoColor{};
				bool hasBaseColor = false;
#if defined(AI_MATKEY_BASE_COLOR)
				hasBaseColor = material->Get(AI_MATKEY_BASE_COLOR, albedoColor) == AI_SUCCESS;
#endif

				if (hasBaseColor)
				{
					embeddedMaterial.albedo.x = ToPerceptualColor(albedoColor.r);
					embeddedMaterial.albedo.y = ToPerceptualColor(albedoColor.g);
					embeddedMaterial.albedo.z = ToPerceptualColor(albedoColor.b);
					embeddedMaterial.albedo.w = std::clamp(albedoColor.a, 0.0f, 1.0f);
				}
				else
				{
					aiColor3D diffuseColor{};
					if (material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColor) == AI_SUCCESS)
					{
						embeddedMaterial.albedo.x = ToPerceptualColor(diffuseColor.r);
						embeddedMaterial.albedo.y = ToPerceptualColor(diffuseColor.g);
						embeddedMaterial.albedo.z = ToPerceptualColor(diffuseColor.b);
					}
				}
			}

			float opacity = 1.0f;
			if (material->Get(AI_MATKEY_OPACITY, opacity) == AI_SUCCESS)
			{
				embeddedMaterial.albedo.w = std::clamp(embeddedMaterial.albedo.w * opacity, 0.0f, 1.0f);
			}

#if defined(AI_MATKEY_METALLIC_FACTOR)
			float metallicFactor = 0.0f;
			const bool hasMetallicFactor = material->Get(AI_MATKEY_METALLIC_FACTOR, metallicFactor) == AI_SUCCESS;

			if (embeddedMaterial.metallicTexture.has_value())
			{
				embeddedMaterial.metallic = 1.0f;
			}
			else if (hasMetallicFactor)
			{
				embeddedMaterial.metallic = std::clamp(metallicFactor, 0.0f, 1.0f);
			}
#if defined(AI_MATKEY_REFLECTIVITY)
			else
			{
				float reflectivityFactor = 0.0f;
				if (material->Get(AI_MATKEY_REFLECTIVITY, reflectivityFactor) == AI_SUCCESS && reflectivityFactor > 0.0f)
				{
					// FBX can expose metallic as ReflectionFactor when no metallic data is available.
					embeddedMaterial.metallic = std::clamp(reflectivityFactor, 0.0f, 1.0f);
				}
			}
#endif
#else
			if (embeddedMaterial.metallicTexture.has_value())
			{
				embeddedMaterial.metallic = 1.0f;
			}
#endif

#if defined(AI_MATKEY_ROUGHNESS_FACTOR)
			float roughnessFactor = 0.0f;
			if (embeddedMaterial.roughnessTexture.has_value())
			{
				embeddedMaterial.roughness = 1.0f;
			}
			else if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughnessFactor) == AI_SUCCESS)
			{
				embeddedMaterial.roughness = std::clamp(roughnessFactor, 0.0f, 1.0f);
			}
#else
			if (embeddedMaterial.roughnessTexture.has_value())
			{
				embeddedMaterial.roughness = 1.0f;
			}
#endif

			aiColor3D emissiveColor{};
			if (material->Get(AI_MATKEY_COLOR_EMISSIVE, emissiveColor) == AI_SUCCESS)
			{
				embeddedMaterial.emissiveColor = {
					ToPerceptualColor(emissiveColor.r),
					ToPerceptualColor(emissiveColor.g),
					ToPerceptualColor(emissiveColor.b)
				};
			}

			float emissiveIntensity = 0.0f;
#if defined(AI_MATKEY_EMISSIVE_INTENSITY)
			if (material->Get(AI_MATKEY_EMISSIVE_INTENSITY, emissiveIntensity) == AI_SUCCESS)
			{
				embeddedMaterial.emissiveIntensity = std::max(emissiveIntensity, 0.0f);
			}
			else
#endif
			{
				const bool hasEmissiveColor = embeddedMaterial.emissiveColor.x > 0.0f
					|| embeddedMaterial.emissiveColor.y > 0.0f
					|| embeddedMaterial.emissiveColor.z > 0.0f;

				if (hasEmissiveColor || embeddedMaterial.emissiveTexture.has_value())
				{
					embeddedMaterial.emissiveIntensity = 1.0f;
				}
			}

			p_embeddedMaterials.push_back(std::move(embeddedMaterial));
		}
	}

	void ProcessAnimations(
		const aiScene* p_scene,
		const OvRendering::Animation::Skeleton& p_skeleton,
		std::vector<OvRendering::Animation::SkeletalAnimation>& p_animations
	)
	{
		auto findAnimationNodeIndex = [&](std::string_view p_name) -> std::optional<uint32_t>
		{
			std::optional<uint32_t> fallbackIndex;
			for (uint32_t nodeIndex = 0; nodeIndex < p_skeleton.nodes.size(); ++nodeIndex)
			{
				const auto& node = p_skeleton.nodes[nodeIndex];
				if (node.name != p_name)
				{
					continue;
				}

				if (!fallbackIndex.has_value())
				{
					fallbackIndex = nodeIndex;
				}

				// Prefer the node that is effectively used by the skinning bones.
				if (node.boneIndex >= 0)
				{
					return nodeIndex;
				}
			}

			return fallbackIndex;
		};

		p_animations.reserve(p_scene->mNumAnimations);

		for (uint32_t animIndex = 0; animIndex < p_scene->mNumAnimations; ++animIndex)
		{
			const auto* animation = p_scene->mAnimations[animIndex];

			OvRendering::Animation::SkeletalAnimation outAnimation{
				.name = animation->mName.length > 0 ? animation->mName.C_Str() : ("Animation_" + std::to_string(animIndex)),
				.duration = static_cast<float>(animation->mDuration),
				.ticksPerSecond = animation->mTicksPerSecond > 0.0 ? static_cast<float>(animation->mTicksPerSecond) : 25.0f
			};

			outAnimation.tracks.reserve(animation->mNumChannels);

			for (uint32_t channelIndex = 0; channelIndex < animation->mNumChannels; ++channelIndex)
			{
				const auto* channel = animation->mChannels[channelIndex];
				const std::string nodeName = channel->mNodeName.C_Str();

				if (auto foundNode = findAnimationNodeIndex(nodeName))
				{
					OvRendering::Animation::NodeAnimationTrack track;
					track.nodeIndex = foundNode.value();

					track.positionKeys.reserve(channel->mNumPositionKeys);
					for (uint32_t i = 0; i < channel->mNumPositionKeys; ++i)
					{
						const auto& key = channel->mPositionKeys[i];
						track.positionKeys.push_back({
							.time = static_cast<float>(key.mTime),
							.value = { key.mValue.x, key.mValue.y, key.mValue.z }
						});
					}

					track.rotationKeys.reserve(channel->mNumRotationKeys);
					for (uint32_t i = 0; i < channel->mNumRotationKeys; ++i)
					{
						const auto& key = channel->mRotationKeys[i];
						track.rotationKeys.push_back({
							.time = static_cast<float>(key.mTime),
							.value = { key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w }
						});
					}

					track.scaleKeys.reserve(channel->mNumScalingKeys);
					for (uint32_t i = 0; i < channel->mNumScalingKeys; ++i)
					{
						const auto& key = channel->mScalingKeys[i];
						track.scaleKeys.push_back({
							.time = static_cast<float>(key.mTime),
							.value = { key.mValue.x, key.mValue.y, key.mValue.z }
						});
					}

					const auto trackIndex = static_cast<uint32_t>(outAnimation.tracks.size());
					outAnimation.trackByNodeIndex.emplace(track.nodeIndex, trackIndex);
					outAnimation.tracks.push_back(std::move(track));
				}
			}

			p_animations.push_back(std::move(outAnimation));
		}
	}

	std::optional<OvRendering::Resources::MeshData> ProcessMesh(
		const aiMatrix4x4& p_transform,
		aiMesh* p_mesh,
		OvRendering::Animation::Skeleton* p_skeleton,
		const std::unordered_map<const aiNode*, uint32_t>* p_nodeIndexByPointer,
		std::optional<uint32_t> p_rigidBone = std::nullopt
	)
	{
		std::vector<uint32_t> indices;
		indices.reserve(p_mesh->mNumFaces * 3);

		for (uint32_t faceID = 0; faceID < p_mesh->mNumFaces; ++faceID)
		{
			const auto& face = p_mesh->mFaces[faceID];

			if (face.mNumIndices < 3)
			{
				continue;
			}

			const auto a = face.mIndices[0];
			const auto b = face.mIndices[1];
			const auto c = face.mIndices[2];
			if (a >= p_mesh->mNumVertices || b >= p_mesh->mNumVertices || c >= p_mesh->mNumVertices)
			{
				continue;
			}

			indices.push_back(a);
			indices.push_back(b);
			indices.push_back(c);
		}

		if (p_mesh->mNumVertices == 0 || indices.empty())
		{
			return std::nullopt;
		}

		OvRendering::Resources::MeshData result;
		result.indices = std::move(indices);
		result.materialIndex = p_mesh->mMaterialIndex;

		// Directions take the node's rotation and scale, never its translation. Normals take its cofactors, the inverse
		// transpose times the determinant: no division, so a node flattened or scaled down to nothing still gives them
		const aiMatrix3x3 directionTransform(p_transform);
		const aiMatrix3x3& m = directionTransform;
		const float handedness = m.Determinant() < 0.0f ? -1.0f : 1.0f;
		const aiMatrix3x3 normalTransform(
			handedness * (m.b2 * m.c3 - m.b3 * m.c2), handedness * (m.b3 * m.c1 - m.b1 * m.c3), handedness * (m.b1 * m.c2 - m.b2 * m.c1),
			handedness * (m.a3 * m.c2 - m.a2 * m.c3), handedness * (m.a1 * m.c3 - m.a3 * m.c1), handedness * (m.a2 * m.c1 - m.a1 * m.c2),
			handedness * (m.a2 * m.b3 - m.a3 * m.b2), handedness * (m.a3 * m.b1 - m.a1 * m.b3), handedness * (m.a1 * m.b2 - m.a2 * m.b1)
		);

		auto fillGeometry = [&](OvRendering::Geometry::Vertex& v, uint32_t i)
		{
			const aiVector3D position = p_transform * p_mesh->mVertices[i];
			const aiVector3D texCoords = p_mesh->mTextureCoords[0] ? p_mesh->mTextureCoords[0][i] : aiVector3D(0.0f, 0.0f, 0.0f);
			const aiVector3D sourceNormal = p_mesh->mNormals ? p_mesh->mNormals[i] : aiVector3D(0.0f, 0.0f, 0.0f);
			aiVector3D normal = (normalTransform * sourceNormal).NormalizeSafe();

			if (const float length = normal.SquareLength(); !std::isfinite(length) || length == 0.0f)
			{
				normal = aiVector3D(sourceNormal).NormalizeSafe();
			}

			const aiVector3D tangent = (directionTransform * (p_mesh->mTangents ? p_mesh->mTangents[i] : aiVector3D(0.0f, 0.0f, 0.0f))).NormalizeSafe();
			const aiVector3D bitangent = (directionTransform * (p_mesh->mBitangents ? p_mesh->mBitangents[i] : aiVector3D(0.0f, 0.0f, 0.0f))).NormalizeSafe();

			v.position[0] = position.x;
			v.position[1] = position.y;
			v.position[2] = position.z;
			v.texCoords[0] = texCoords.x;
			v.texCoords[1] = texCoords.y;
			v.normals[0] = normal.x;
			v.normals[1] = normal.y;
			v.normals[2] = normal.z;
			v.tangent[0] = tangent.x;
			v.tangent[1] = tangent.y;
			v.tangent[2] = tangent.z;
			// Assimp calculates the tangent space vectors in a right-handed system.
			// But our shader code expects a left-handed system.
			// Multiplying the bitangent by -1 will convert it to a left-handed system.
			// Learn OpenGL also uses a left-handed tangent space for normal mapping and parallax mapping.
			v.bitangent[0] = -bitangent.x;
			v.bitangent[1] = -bitangent.y;
			v.bitangent[2] = -bitangent.z;
		};

		if (p_rigidBone)
		{
			auto& vertices = result.skinnedVertices;
			vertices.resize(p_mesh->mNumVertices);
			for (uint32_t i = 0; i < p_mesh->mNumVertices; ++i)
			{
				fillGeometry(vertices[i], i);
				AddBoneData(vertices[i], *p_rigidBone, 1.0f);
			}

			return result;
		}

		if (p_skeleton && p_mesh->HasBones())
		{
			const OvMaths::FMatrix4 meshGlobalBindTransform = ToMatrix4(p_transform);
			std::optional<OvMaths::FMatrix4> meshGlobalBindTransformInverse;

			try
			{
				meshGlobalBindTransformInverse = OvMaths::FMatrix4::Inverse(meshGlobalBindTransform);
			}
			catch (...)
			{
				meshGlobalBindTransformInverse = std::nullopt;
			}

			auto& vertices = result.skinnedVertices;
			vertices.resize(p_mesh->mNumVertices);
			for (uint32_t i = 0; i < p_mesh->mNumVertices; ++i)
			{
				fillGeometry(vertices[i], i);
			}

			for (uint32_t boneID = 0; boneID < p_mesh->mNumBones; ++boneID)
			{
				const aiBone* bone = p_mesh->mBones[boneID];
				const std::string boneName = bone->mName.C_Str();
				const OvMaths::FMatrix4 rawOffsetMatrix = ToMatrix4(bone->mOffsetMatrix);

				std::optional<uint32_t> nodeIndex;
#ifndef ASSIMP_BUILD_NO_ARMATUREPOPULATE_PROCESS
				if (p_nodeIndexByPointer && bone->mNode)
				{
					if (const auto foundNode = p_nodeIndexByPointer->find(bone->mNode); foundNode != p_nodeIndexByPointer->end())
					{
						nodeIndex = foundNode->second;
					}
				}
#endif

				if (!nodeIndex)
				{
					nodeIndex = p_skeleton->FindNodeIndex(boneName);
				}

				if (!nodeIndex.has_value())
				{
					OVLOG_WARNING("AssimpParser: Bone '" + boneName + "' has no matching node in hierarchy and will be ignored.");
					continue;
				}

				OvMaths::FMatrix4 normalizedOffsetMatrix = rawOffsetMatrix;
				if (meshGlobalBindTransformInverse)
				{
					// Assimp FBX stores aiBone::mOffsetMatrix relative to the source mesh bind space.
					// Our importer bakes mesh vertices to scene/root space via p_transform, so we must
					// remap the offset to the same space for consistent skinning across sub-meshes.
					normalizedOffsetMatrix = rawOffsetMatrix * meshGlobalBindTransformInverse.value();
				}

				uint32_t boneIndex = 0;
				const int32_t existingNodeBoneIndex = p_skeleton->nodes[nodeIndex.value()].boneIndex;
				if (existingNodeBoneIndex >= 0)
				{
					boneIndex = static_cast<uint32_t>(existingNodeBoneIndex);
				}
				else
				{
					boneIndex = static_cast<uint32_t>(p_skeleton->bones.size());
					if (!p_skeleton->boneByName.contains(boneName))
					{
						p_skeleton->boneByName.emplace(boneName, boneIndex);
					}

					p_skeleton->bones.push_back({
						.name = boneName,
						.nodeIndex = nodeIndex.value(),
						.offsetMatrix = normalizedOffsetMatrix
					});

					p_skeleton->nodes[nodeIndex.value()].boneIndex = static_cast<int32_t>(boneIndex);
				}

				for (uint32_t weightID = 0; weightID < bone->mNumWeights; ++weightID)
				{
					const auto& weight = bone->mWeights[weightID];
					if (weight.mVertexId < vertices.size())
					{
						AddBoneData(vertices[weight.mVertexId], boneIndex, weight.mWeight);
					}
				}
			}

			return result;
		}

		auto& vertices = result.vertices;
		vertices.resize(p_mesh->mNumVertices);
		for (uint32_t i = 0; i < p_mesh->mNumVertices; ++i)
		{
			fillGeometry(vertices[i], i);
		}

		return result;
	}

	struct RigidMesh
	{
		size_t slot;
		aiMesh* mesh;
		const aiNode* node;
		aiMatrix4x4 transform;
	};

	aiMatrix4x4 GetGlobalTransform(const aiNode* p_node)
	{
		aiMatrix4x4 transform = p_node->mTransformation;

		for (const aiNode* parent = p_node->mParent; parent; parent = parent->mParent)
		{
			transform = parent->mTransformation * transform;
		}

		return transform;
	}

	/**
	* The nodes that a clip of the file moves away from their rest, by a key of position, rotation or scale. A track
	* that only holds the rest, as some exporters write one for every node, moves nothing.
	*/
	std::unordered_set<const aiNode*> CollectMovingNodes(const aiScene* p_scene)
	{
		std::unordered_set<const aiNode*> result;

		for (uint32_t animationIndex = 0; animationIndex < p_scene->mNumAnimations; ++animationIndex)
		{
			const aiAnimation* animation = p_scene->mAnimations[animationIndex];

			for (uint32_t channelIndex = 0; animation && channelIndex < animation->mNumChannels; ++channelIndex)
			{
				const aiNodeAnim* channel = animation->mChannels[channelIndex];
				const aiNode* node = channel ? p_scene->mRootNode->FindNode(channel->mNodeName) : nullptr;

				if (!node || result.contains(node))
				{
					continue;
				}

				aiVector3D restScale, restPosition;
				aiQuaternion restRotation;
				node->mTransformation.Decompose(restScale, restRotation, restPosition);

				// A tenth of a millimetre for a model in metres, and as much of the rest's own length when it is longer
				const float tolerance = 1e-4f * std::max(1.0f, restPosition.Length());
				bool moves = false;

				for (uint32_t i = 0; !moves && i < channel->mNumPositionKeys; ++i)
				{
					moves = (channel->mPositionKeys[i].mValue - restPosition).Length() > tolerance;
				}

				for (uint32_t i = 0; !moves && i < channel->mNumRotationKeys; ++i)
				{
					const aiQuaternion& key = channel->mRotationKeys[i].mValue;
					const float dot = key.x * restRotation.x + key.y * restRotation.y + key.z * restRotation.z + key.w * restRotation.w;
					moves = 1.0f - std::abs(dot) > 1e-6f; // About a sixth of a degree
				}

				for (uint32_t i = 0; !moves && i < channel->mNumScalingKeys; ++i)
				{
					moves = (channel->mScalingKeys[i].mValue - restScale).Length() > 1e-4f;
				}

				if (moves)
				{
					result.insert(node);
				}
			}
		}

		return result;
	}

	/**
	* The bone of a node, made when it has none: placed where the node stands at rest, it moves as the node does. A new
	* bone comes after every other, so that the bones' indices stay what they were. Nothing when the node's rest
	* cannot be inverted.
	*/
	std::optional<uint32_t> EnsureBone(
		const aiNode* p_node,
		OvRendering::Animation::Skeleton& p_skeleton,
		const std::unordered_map<const aiNode*, uint32_t>& p_nodeIndexByPointer
	)
	{
		const auto found = p_nodeIndexByPointer.find(p_node);
		if (found == p_nodeIndexByPointer.end() || found->second >= p_skeleton.nodes.size())
		{
			return std::nullopt;
		}

		auto& node = p_skeleton.nodes[found->second];
		if (node.boneIndex >= 0 && static_cast<size_t>(node.boneIndex) < p_skeleton.bones.size())
		{
			return static_cast<uint32_t>(node.boneIndex);
		}

		aiMatrix4x4 offset = GetGlobalTransform(p_node);
		if (std::abs(offset.Determinant()) <= std::numeric_limits<float>::epsilon())
		{
			return std::nullopt;
		}

		offset.Inverse();

		const auto boneIndex = static_cast<uint32_t>(p_skeleton.bones.size());
		const std::string name = p_node->mName.C_Str();

		if (!p_skeleton.boneByName.contains(name))
		{
			p_skeleton.boneByName.emplace(name, boneIndex);
		}

		p_skeleton.bones.push_back({ .name = name, .nodeIndex = found->second, .offsetMatrix = ToMatrix4(offset) });
		node.boneIndex = static_cast<int32_t>(boneIndex);

		return boneIndex;
	}

	/**
	* A mesh without weights in a skinned model, such as a helmet parented to the head, is bound whole to the
	* nearest bone above it, and baked so that this bone at rest puts it exactly where it stood. When a node between
	* the mesh and that bone moves in a clip of the file (a lid on a hinge, a blade on a pivot under the hand), the
	* nearest such node gets a bone of its own and the mesh is bound to it: it follows the node, and the bone above
	* through it. The new bone hangs under a bone, so a clip of another rig without it still plays, the node keeping
	* its rest. Without a bone above it, the mesh stays static.
	*/
	std::optional<OvRendering::Resources::MeshData> ProcessRigidMesh(
		const RigidMesh& p_rigid,
		OvRendering::Animation::Skeleton& p_skeleton,
		const std::unordered_map<const aiNode*, uint32_t>& p_nodeIndexByPointer,
		const std::unordered_set<const aiNode*>& p_movingNodes
	)
	{
		const aiNode* moving = nullptr;

		for (const aiNode* node = p_rigid.node; node; node = node->mParent)
		{
			if (!moving && p_movingNodes.contains(node))
			{
				moving = node;
			}

			const auto found = p_nodeIndexByPointer.find(node);
			if (found == p_nodeIndexByPointer.end())
			{
				continue;
			}

			const int32_t ancestorBone = p_skeleton.nodes[found->second].boneIndex;
			if (ancestorBone < 0 || static_cast<size_t>(ancestorBone) >= p_skeleton.bones.size())
			{
				continue;
			}

			// The moving node nearest the mesh, else this bone
			const aiNode* target = node;
			std::optional<uint32_t> boneIndex = static_cast<uint32_t>(ancestorBone);

			if (moving && moving != node)
			{
				if (const auto movingBone = EnsureBone(moving, p_skeleton, p_nodeIndexByPointer))
				{
					target = moving;
					boneIndex = movingBone;
				}
			}

			aiMatrix4x4 bake = GetGlobalTransform(target) * ToAiMatrix4x4(p_skeleton.bones[*boneIndex].offsetMatrix);
			if (std::abs(bake.Determinant()) <= std::numeric_limits<float>::epsilon())
			{
				break;
			}

			bake.Inverse();

			return ProcessMesh(bake * p_rigid.transform, p_rigid.mesh, nullptr, nullptr, *boneIndex);
		}

		return ProcessMesh(p_rigid.transform, p_rigid.mesh, nullptr, nullptr);
	}

	void ProcessNode(
		const aiMatrix4x4& p_transform,
		aiNode* p_node,
		const aiScene* p_scene,
		std::vector<std::optional<OvRendering::Resources::MeshData>>& p_meshes,
		OvRendering::Animation::Skeleton* p_skeleton,
		const std::unordered_map<const aiNode*, uint32_t>* p_nodeIndexByPointer,
		std::vector<RigidMesh>* p_rigidMeshes
	)
	{
		const aiMatrix4x4 nodeTransform = p_transform * p_node->mTransformation;

		for (uint32_t i = 0; i < p_node->mNumMeshes; ++i)
		{
			aiMesh* mesh = p_scene->mMeshes[p_node->mMeshes[i]];

			// Bound once every bone of the skinned meshes exists; its slot keeps the order of the meshes
			if (p_skeleton && p_rigidMeshes && !mesh->HasBones())
			{
				p_rigidMeshes->push_back({ p_meshes.size(), mesh, p_node, nodeTransform });
				p_meshes.push_back(std::nullopt);
				continue;
			}

			if (auto result = ProcessMesh(nodeTransform, mesh, p_skeleton, p_nodeIndexByPointer))
			{
				p_meshes.push_back(std::move(result));
			}
		}

		for (uint32_t i = 0; i < p_node->mNumChildren; ++i)
		{
			ProcessNode(
				nodeTransform,
				p_node->mChildren[i],
				p_scene,
				p_meshes,
				p_skeleton,
				p_nodeIndexByPointer,
				p_rigidMeshes
			);
		}
	}
}

bool OvRendering::Resources::Parsers::AssimpParser::Import(
	const std::string& p_fileName,
	EModelParserFlags p_parserFlags,
	bool p_generateEmbeddedAssets,
	ModelData& p_model
)
{
	p_model = ModelData{};

	Assimp::Importer import;
	import.SetIOHandler(new VirtualIOSystem()); // The importer owns it

	// Fix the flags to avoid conflicts/invalid scenarios.
	// This is a workaround, ideally the editor UI should not allow this to happen.
	p_parserFlags = FixFlags(p_parserFlags);
	uint32_t assimpFlags = static_cast<uint32_t>(p_parserFlags);

#ifndef ASSIMP_BUILD_NO_ARMATUREPOPULATE_PROCESS
	assimpFlags |= aiProcess_PopulateArmatureData;
#endif

	const aiScene* scene = import.ReadFile(p_fileName, assimpFlags);

	if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
	{
		return false;
	}

	const auto modelDirectory = std::filesystem::path{ p_fileName }.parent_path();
	ProcessMaterials(
		scene,
		modelDirectory,
		p_model.materialNames,
		p_model.embeddedMaterials,
		p_model.embeddedTextures,
		p_generateEmbeddedAssets
	);

	bool hasBones = false;
	for (uint32_t i = 0; i < scene->mNumMeshes && !hasBones; ++i)
	{
		hasBones = scene->mMeshes[i] && scene->mMeshes[i]->HasBones();
	}
	const bool hasAnimations = scene->mNumAnimations > 0;

	auto& skeleton = p_model.skeleton;
	std::unordered_map<const aiNode*, uint32_t> nodeIndexByPointer;

	if (hasBones || hasAnimations)
	{
		skeleton.emplace();
		nodeIndexByPointer.reserve(512);
		AddSkeletonNodeRecursive(skeleton.value(), scene->mRootNode, -1, &nodeIndexByPointer);
	}

	// A rigid mesh of a skinned model keeps its slot, filled once every bone exists
	std::vector<std::optional<MeshData>> meshes;
	std::vector<RigidMesh> rigidMeshes;

	ProcessNode(
		aiMatrix4x4{},
		scene->mRootNode,
		scene,
		meshes,
		skeleton ? &skeleton.value() : nullptr,
		skeleton ? &nodeIndexByPointer : nullptr,
		&rigidMeshes
	);

	const auto movingNodes = rigidMeshes.empty() ? std::unordered_set<const aiNode*>{} : CollectMovingNodes(scene);

	for (const auto& rigid : rigidMeshes)
	{
		meshes[rigid.slot] = ProcessRigidMesh(rigid, skeleton.value(), nodeIndexByPointer, movingNodes);
	}

	for (auto& mesh : meshes)
	{
		if (mesh)
		{
			p_model.meshes.push_back(std::move(*mesh));
		}
	}

	if (hasAnimations && skeleton.has_value())
	{
		ProcessAnimations(scene, skeleton.value(), p_model.animations);
	}

	if (skeleton && skeleton->bones.empty() && p_model.animations.empty())
	{
		skeleton.reset();
		p_model.animations.clear();
	}

	return true;
}
