/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>

#include <OvRendering/Resources/Loaders/TextureLoader.h>

#include "OvCore/ResourceManagement/AResourceManager.h"

namespace OvCore::ResourceManagement
{
	/**
	* ResourceManager of textures
	*/
	class TextureManager : public AResourceManager<OvRendering::Resources::Texture>
	{
	public:
		/**
		* What a pixel of a texture made by a script holds
		*/
		enum class EPixelFormat
		{
			RGBA,	// Four bytes (RGBA8)
			RED,	// One byte (R8), sampled as grey
			HDR		// Four half floats (RGBA16F), which a camera draws the scene into
		};

		/**
		* How a texture made from pixels is sampled and stored
		*/
		struct PixelTextureOptions
		{
			bool nearest = false;		// Nearest filtering instead of linear
			bool repeat = false;		// Repeated beyond its edges instead of clamped to them
			bool mipmaps = false;		// Made again after each write
			EPixelFormat format = EPixelFormat::RGBA;
		};

		// The longest side of a texture made from pixels
		static constexpr int64_t kMaxPixelTextureSize = 4096;

		/**
		* Why a texture of this size cannot be made from pixels, or nothing: each side from 1 to kMaxPixelTextureSize
		* @param p_width
		* @param p_height
		*/
		static std::optional<std::string> CheckPixelTextureSize(int64_t p_width, int64_t p_height);

		/**
		* Why pixels cannot be written to this region of a texture, or nothing: the region not empty and inside the
		* texture, and the data exactly its pixels, of p_channels bytes each
		* @param p_textureWidth
		* @param p_textureHeight
		* @param p_channels
		* @param p_x Column of the region's left edge, from 0
		* @param p_y Row of the region's top edge, from 0 at the top of the image
		* @param p_width
		* @param p_height
		* @param p_size Bytes given
		*/
		static std::optional<std::string> CheckPixelRegion(
			uint32_t p_textureWidth,
			uint32_t p_textureHeight,
			uint32_t p_channels,
			int64_t p_x,
			int64_t p_y,
			int64_t p_width,
			int64_t p_height,
			size_t p_size
		);

		/**
		* Registers a texture of black and opaque pixels under the given path, which needs no file, for its pixels to
		* be written by WritePixels. A texture made this way already registered there is made again instead, in place,
		* at the new size and with the new options: everything using it draws the new one. Returns nullptr when a
		* texture loaded from a file has this path, or the size is refused (CheckPixelTextureSize)
		* @param p_path
		* @param p_width
		* @param p_height
		* @param p_options
		*/
		OvRendering::Resources::Texture* CreateFromPixels(
			const std::filesystem::path& p_path,
			int64_t p_width,
			int64_t p_height,
			const PixelTextureOptions& p_options
		);

		/**
		* Returns true for a texture made by CreateFromPixels
		* @param p_texture
		*/
		bool IsMadeFromPixels(const OvRendering::Resources::Texture* p_texture) const;

		/**
		* Reads the pixels of a region of a texture made by CreateFromPixels back, waiting for the GPU to have drawn it,
		* rows tightly packed and from the top of the image: the bytes WritePixels takes, or four floats a pixel for a
		* texture in EPixelFormat::HDR. Returns why it cannot, or nothing once read
		* @param p_texture
		* @param p_x Column of the region's left edge, from 0
		* @param p_y Row of the region's top edge, from 0 at the top of the image
		* @param p_width
		* @param p_height
		* @param p_read
		*/
		std::optional<std::string> ReadPixels(
			OvRendering::Resources::Texture& p_texture,
			int64_t p_x,
			int64_t p_y,
			int64_t p_width,
			int64_t p_height,
			std::string& p_read
		) const;

		/**
		* Why a camera cannot draw into this texture, or nothing: one made by CreateFromPixels in EPixelFormat::HDR, which
		* keeps the light of the scene as it is, past what a screen shows
		* @param p_texture
		*/
		std::optional<std::string> CheckCameraTarget(OvRendering::Resources::Texture& p_texture) const;

		/**
		* Writes pixels to a region of a texture made by CreateFromPixels, one byte a channel, rows tightly packed and
		* from the top of the image. Returns why it cannot, writing nothing, or nothing once written
		* @param p_texture
		* @param p_x Column of the region's left edge, from 0
		* @param p_y Row of the region's top edge, from 0 at the top of the image
		* @param p_width
		* @param p_height
		* @param p_data
		* @param p_size Bytes at p_data
		*/
		std::optional<std::string> WritePixels(
			OvRendering::Resources::Texture& p_texture,
			int64_t p_x,
			int64_t p_y,
			int64_t p_width,
			int64_t p_height,
			const uint8_t* p_data,
			size_t p_size
		);

		/**
		* Create the resource identified by the given path
		* @param p_path
		*/
		virtual OvRendering::Resources::Texture* CreateResource(const std::filesystem::path & p_path) override;

		/**
		* Destroy the given resource
		* @param p_resource
		*/
		virtual void DestroyResource(OvRendering::Resources::Texture* p_resource) override;

		/**
		* Reload the given resource
		* @param p_resource
		* @param p_path
		*/
		virtual void ReloadResource(OvRendering::Resources::Texture* p_resource, const std::filesystem::path& p_path) override;

	private:
		std::unordered_set<const OvRendering::Resources::Texture*> m_pixelTextures;
	};
}