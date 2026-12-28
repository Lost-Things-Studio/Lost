/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <filesystem>
#include <format>
#include <optional>

#include <OvDebug/Assertion.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Helpers/AssetFormat.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvCore/ResourceManagement/TextureManager.h>
#include <OvRendering/Resources/Parsers/EmbeddedAssetPath.h>
#include <OvRendering/Settings/DriverSettings.h>

#include <OvTools/Filesystem/IniFile.h>

namespace
{
	struct TextureMetadata
	{
		baregl::types::ETextureFilteringMode minFilter = baregl::types::ETextureFilteringMode::LINEAR_MIPMAP_LINEAR;
		baregl::types::ETextureFilteringMode magFilter = baregl::types::ETextureFilteringMode::LINEAR;
		baregl::types::ETextureWrapMode horizontalWrap = baregl::types::ETextureWrapMode::REPEAT;
		baregl::types::ETextureWrapMode verticalWrap = baregl::types::ETextureWrapMode::REPEAT;
		bool generateMipmap = true;
	};

	TextureMetadata LoadTextureMetadata(const std::string_view p_filePath)
	{
		auto metaFile = OvTools::Filesystem::IniFile(std::format("{}.meta", p_filePath));
		OvCore::Helpers::AssetFormat::CheckMetadata(metaFile, std::format("{}.meta", p_filePath));
		auto metadata = TextureMetadata{};

		metadata.minFilter = static_cast<baregl::types::ETextureFilteringMode>(metaFile.GetOrDefault("MIN_FILTER", static_cast<int>(metadata.minFilter)));
		metadata.magFilter = static_cast<baregl::types::ETextureFilteringMode>(metaFile.GetOrDefault("MAG_FILTER", static_cast<int>(metadata.magFilter)));
		metadata.horizontalWrap = static_cast<baregl::types::ETextureWrapMode>(metaFile.GetOrDefault("HORIZONTAL_WRAP", static_cast<int>(metadata.horizontalWrap)));
		metadata.verticalWrap = static_cast<baregl::types::ETextureWrapMode>(metaFile.GetOrDefault("VERTICAL_WRAP", static_cast<int>(metadata.verticalWrap)));
		metadata.generateMipmap = metaFile.GetOrDefault("ENABLE_MIPMAPPING", metadata.generateMipmap);

		return metadata;
	}

	struct EmbeddedTextureContext
	{
		const OvRendering::Resources::EmbeddedTextureData& textureData;
	};

	std::optional<EmbeddedTextureContext> ResolveEmbeddedTextureContext(const std::filesystem::path& p_path)
	{
		using namespace OvRendering::Resources::Parsers;

		const auto embeddedAssetPath = ParseEmbeddedAssetPath(p_path.string());
		if (!embeddedAssetPath)
		{
			return std::nullopt;
		}

		const auto textureIndex = ParseEmbeddedTextureIndex(embeddedAssetPath->assetName);
		if (!textureIndex)
		{
			return std::nullopt;
		}

		auto* model = OvCore::Global::ServiceLocator::Get<OvCore::ResourceManagement::ModelManager>().GetResource(embeddedAssetPath->modelPath);
		if (!model)
		{
			return std::nullopt;
		}

		const auto embeddedTexture = model->GetEmbeddedTexture(textureIndex.value());
		if (!embeddedTexture)
		{
			return std::nullopt;
		}

		return EmbeddedTextureContext{
			.textureData = embeddedTexture.value()
		};
	}

	OvRendering::Resources::Texture* CreateEmbeddedTexture(
		const std::filesystem::path& p_resourcePath,
		const EmbeddedTextureContext& p_context
	)
	{
		const auto settings = TextureMetadata{};
		const auto& textureData = p_context.textureData;
		using SourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType;

		OvRendering::Resources::Texture* texture = nullptr;

		switch (textureData.sourceType)
		{
		case SourceType::EXTERNAL_FILE:
			OVASSERT(false, "External embedded textures should resolve to regular texture resources.");
			break;

		case SourceType::EMBEDDED_COMPRESSED:
			if (!textureData.compressedData.empty())
			{
				texture = OvRendering::Resources::Loaders::TextureLoader::CreateFromEncodedMemory(
					textureData.compressedData.data(),
					textureData.compressedData.size(),
					settings.minFilter,
					settings.magFilter,
					settings.horizontalWrap,
					settings.verticalWrap,
					settings.generateMipmap
				);
			}
			break;

		case SourceType::EMBEDDED_RAW_RGBA8:
			if (!textureData.rawRGBAData.empty() && textureData.width > 0 && textureData.height > 0)
			{
				texture = OvRendering::Resources::Loaders::TextureLoader::CreateFromMemory(
					textureData.rawRGBAData.data(),
					textureData.width,
					textureData.height,
					settings.minFilter,
					settings.magFilter,
					settings.horizontalWrap,
					settings.verticalWrap,
					settings.generateMipmap
				);
			}
			break;
		}

		if (texture)
		{
			const_cast<std::string&>(texture->path) = p_resourcePath.string();
		}

		return texture;
	}

	void ReloadEmbeddedTexture(
		OvRendering::Resources::Texture& p_texture,
		const EmbeddedTextureContext& p_context
	)
	{
		const auto settings = TextureMetadata{};
		const auto& textureData = p_context.textureData;
		using SourceType = OvRendering::Resources::EmbeddedTextureData::ESourceType;

		switch (textureData.sourceType)
		{
		case SourceType::EXTERNAL_FILE:
			OVASSERT(false, "External embedded textures should resolve to regular texture resources.");
			break;

		case SourceType::EMBEDDED_COMPRESSED:
			if (!textureData.compressedData.empty())
			{
				OvRendering::Resources::Loaders::TextureLoader::ReloadFromEncodedMemory(
					p_texture,
					textureData.compressedData.data(),
					textureData.compressedData.size(),
					settings.minFilter,
					settings.magFilter,
					settings.horizontalWrap,
					settings.verticalWrap,
					settings.generateMipmap
				);
			}
			break;

		case SourceType::EMBEDDED_RAW_RGBA8:
			if (!textureData.rawRGBAData.empty() && textureData.width > 0 && textureData.height > 0)
			{
				OvRendering::Resources::Loaders::TextureLoader::ReloadFromMemory(
					p_texture,
					textureData.rawRGBAData.data(),
					textureData.width,
					textureData.height,
					settings.minFilter,
					settings.magFilter,
					settings.horizontalWrap,
					settings.verticalWrap,
					settings.generateMipmap
				);
			}
			break;
		}
	}

	/**
	* Why a region is not one of a texture, or nothing: not empty and inside the texture
	*/
	std::optional<std::string> CheckRegion(
		uint32_t p_textureWidth,
		uint32_t p_textureHeight,
		int64_t p_x,
		int64_t p_y,
		int64_t p_width,
		int64_t p_height
	)
	{
		if (p_width < 1 || p_height < 1)
		{
			return std::format("the region of {} by {} pixels is empty", p_width, p_height);
		}

		// Compared without adding, so that no sum wraps around
		if (p_x < 0 || p_y < 0 ||
			p_x >= p_textureWidth || p_width > p_textureWidth - p_x ||
			p_y >= p_textureHeight || p_height > p_textureHeight - p_y)
		{
			return std::format("the region of {} by {} pixels at ({}, {}) goes out of the texture of {} by {}", p_width, p_height, p_x, p_y, p_textureWidth, p_textureHeight);
		}

		return std::nullopt;
	}
}

OvRendering::Resources::Texture* OvCore::ResourceManagement::TextureManager::CreateResource(const std::filesystem::path & p_path)
{
	if (const auto embeddedTextureContext = ResolveEmbeddedTextureContext(p_path))
	{
		return CreateEmbeddedTexture(p_path, embeddedTextureContext.value());
	}

	std::string realPath = GetRealPath(p_path).string();

	const auto metadata = LoadTextureMetadata(realPath);

	OvRendering::Resources::Texture* texture = OvRendering::Resources::Loaders::TextureLoader::Create(
		realPath,
		metadata.minFilter,
		metadata.magFilter,
		metadata.horizontalWrap,
		metadata.verticalWrap,
		metadata.generateMipmap
	);

	if (texture)
	{
		const_cast<std::string&>(texture->path) = p_path.string(); // Force the resource path to fit the given path
	}

	return texture;
}

void OvCore::ResourceManagement::TextureManager::DestroyResource(OvRendering::Resources::Texture* p_resource)
{
	m_pixelTextures.erase(p_resource);
	OvRendering::Resources::Loaders::TextureLoader::Destroy(p_resource);
}

void OvCore::ResourceManagement::TextureManager::ReloadResource(OvRendering::Resources::Texture* p_resource, const std::filesystem::path& p_path)
{
	// A texture made from pixels has no file to be reloaded from
	if (m_pixelTextures.contains(p_resource))
	{
		return;
	}

	if (const auto embeddedTextureContext = ResolveEmbeddedTextureContext(p_path))
	{
		ReloadEmbeddedTexture(*p_resource, embeddedTextureContext.value());
		return;
	}

	std::string realPath = GetRealPath(p_path).string();

	const auto metadata = LoadTextureMetadata(realPath);

	OvRendering::Resources::Loaders::TextureLoader::Reload(
		*p_resource,
		realPath,
		metadata.minFilter,
		metadata.magFilter,
		metadata.horizontalWrap,
		metadata.verticalWrap,
		metadata.generateMipmap
	);
}

std::optional<std::string> OvCore::ResourceManagement::TextureManager::CheckPixelTextureSize(int64_t p_width, int64_t p_height)
{
	if (p_width < 1 || p_height < 1 || p_width > kMaxPixelTextureSize || p_height > kMaxPixelTextureSize)
	{
		return std::format("a texture is 1 to {} pixels on each side, not {} by {}", kMaxPixelTextureSize, p_width, p_height);
	}

	return std::nullopt;
}

std::optional<std::string> OvCore::ResourceManagement::TextureManager::CheckPixelRegion(
	uint32_t p_textureWidth,
	uint32_t p_textureHeight,
	uint32_t p_channels,
	int64_t p_x,
	int64_t p_y,
	int64_t p_width,
	int64_t p_height,
	size_t p_size
)
{
	if (auto error = CheckRegion(p_textureWidth, p_textureHeight, p_x, p_y, p_width, p_height))
	{
		return error;
	}

	const auto expected = static_cast<size_t>(p_width) * static_cast<size_t>(p_height) * p_channels;

	if (p_size != expected)
	{
		return std::format("{} by {} pixels of {} byte{} are {} bytes, not {}", p_width, p_height, p_channels, p_channels == 1 ? "" : "s", expected, p_size);
	}

	return std::nullopt;
}

OvRendering::Resources::Texture* OvCore::ResourceManagement::TextureManager::CreateFromPixels(
	const std::filesystem::path& p_path,
	int64_t p_width,
	int64_t p_height,
	const PixelTextureOptions& p_options
)
{
	using namespace baregl::types;

	if (CheckPixelTextureSize(p_width, p_height))
	{
		return nullptr;
	}

	const auto width = static_cast<uint32_t>(p_width);
	const auto height = static_cast<uint32_t>(p_height);
	const auto magFilter = p_options.nearest ? ETextureFilteringMode::NEAREST : ETextureFilteringMode::LINEAR;
	const auto minFilter =
		!p_options.mipmaps ? magFilter :
		p_options.nearest ? ETextureFilteringMode::NEAREST_MIPMAP_NEAREST :
		ETextureFilteringMode::LINEAR_MIPMAP_LINEAR;
	const auto wrap = p_options.repeat ? ETextureWrapMode::REPEAT : ETextureWrapMode::CLAMP_TO_EDGE;
	const auto format =
		p_options.format == EPixelFormat::RED ? EInternalFormat::R8 :
		p_options.format == EPixelFormat::HDR ? EInternalFormat::RGBA16F :
		EInternalFormat::RGBA8;

	if (auto existing = GetResource(p_path, false))
	{
		if (!m_pixelTextures.contains(existing))
		{
			return nullptr;
		}

		// The texture keeps its address, but not its content: what caches its handle (UI images) learns it through the
		// revision
		OvRendering::Resources::Loaders::TextureLoader::ReloadBlank(*existing, width, height, format, minFilter, magFilter, wrap, wrap, p_options.mipmaps);
		MarkResourcesChanged();
		return existing;
	}

	auto texture = OvRendering::Resources::Loaders::TextureLoader::CreateBlank(p_path.string(), width, height, format, minFilter, magFilter, wrap, wrap, p_options.mipmaps);
	m_pixelTextures.insert(texture);
	return RegisterResource(p_path, texture);
}

bool OvCore::ResourceManagement::TextureManager::IsMadeFromPixels(const OvRendering::Resources::Texture* p_texture) const
{
	return m_pixelTextures.contains(p_texture);
}

std::optional<std::string> OvCore::ResourceManagement::TextureManager::ReadPixels(
	OvRendering::Resources::Texture& p_texture,
	int64_t p_x,
	int64_t p_y,
	int64_t p_width,
	int64_t p_height,
	std::string& p_read
) const
{
	if (!IsMadeFromPixels(&p_texture))
	{
		return std::string{ "it was not made from pixels (Resources.CreateTexture)" };
	}

	const auto& desc = p_texture.GetTexture().GetDesc();

	if (auto error = CheckRegion(desc.width, desc.height, p_x, p_y, p_width, p_height))
	{
		return error;
	}

	if (!OvRendering::Resources::Loaders::TextureLoader::ReadPixels(
		p_texture,
		static_cast<uint32_t>(p_x),
		static_cast<uint32_t>(p_y),
		static_cast<uint32_t>(p_width),
		static_cast<uint32_t>(p_height),
		p_read
	))
	{
		return std::string{ "its pixels could not be read" };
	}

	return std::nullopt;
}

std::optional<std::string> OvCore::ResourceManagement::TextureManager::CheckCameraTarget(OvRendering::Resources::Texture& p_texture) const
{
	if (!IsMadeFromPixels(&p_texture) || p_texture.GetTexture().GetDesc().internalFormat != baregl::types::EInternalFormat::RGBA16F)
	{
		return std::string{ "it was not made for a camera (Resources.CreateTexture, with the Format \"HDR\")" };
	}

	return std::nullopt;
}

std::optional<std::string> OvCore::ResourceManagement::TextureManager::WritePixels(
	OvRendering::Resources::Texture& p_texture,
	int64_t p_x,
	int64_t p_y,
	int64_t p_width,
	int64_t p_height,
	const uint8_t* p_data,
	size_t p_size
)
{
	if (!IsMadeFromPixels(&p_texture))
	{
		return std::string{ "it was not made from pixels (Resources.CreateTexture)" };
	}

	const auto& desc = p_texture.GetTexture().GetDesc();

	if (desc.internalFormat == baregl::types::EInternalFormat::RGBA16F)
	{
		return std::string{ "a camera draws its pixels (its Format is \"HDR\")" };
	}

	const uint32_t channels = desc.internalFormat == baregl::types::EInternalFormat::R8 ? 1 : 4;

	if (auto error = CheckPixelRegion(desc.width, desc.height, channels, p_x, p_y, p_width, p_height, p_size))
	{
		return error;
	}

	if (!OvRendering::Resources::Loaders::TextureLoader::WritePixels(
		p_texture,
		static_cast<uint32_t>(p_x),
		static_cast<uint32_t>(p_y),
		static_cast<uint32_t>(p_width),
		static_cast<uint32_t>(p_height),
		p_data
	))
	{
		return std::string{ "its pixels could not be written" };
	}

	return std::nullopt;
}
