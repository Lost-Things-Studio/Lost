/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include <OvRendering/Resources/Texture.h>

namespace OvRendering::Resources::Loaders
{
	/**
	* Handle the Texture creation and destruction
	*/
	class TextureLoader
	{
	public:
		/**
		* Disabled constructor
		*/
		TextureLoader() = delete;

		/**
		* Create a texture from file
		* @param p_filePath
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static Texture* Create(
			const std::string& p_filepath,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Create a texture from a single SDR pixel color
		* @param p_r
		* @param p_g
		* @param p_b
		* @param p_a
		*/
		static Texture* CreatePixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

		/**
		* Create a texture from memory
		* @param p_data
		* @param p_width
		* @param p_height
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static Texture* CreateFromMemory(
			const uint8_t* p_data,
			uint32_t p_width,
			uint32_t p_height,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Create a texture from encoded image memory (png, jpg, hdr, etc.)
		* @param p_data
		* @param p_size
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static Texture* CreateFromEncodedMemory(
			const uint8_t* p_data,
			size_t p_size,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Reload a texture from file
		* @param p_texture
		* @param p_filePath
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static void Reload(
			Texture& p_texture,
			const std::string& p_filePath,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Reload a texture from raw rgba8 memory
		* @param p_texture
		* @param p_data
		* @param p_width
		* @param p_height
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static void ReloadFromMemory(
			Texture& p_texture,
			const uint8_t* p_data,
			uint32_t p_width,
			uint32_t p_height,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Reload a texture from encoded image memory (png, jpg, hdr, etc.)
		* @param p_texture
		* @param p_data
		* @param p_size
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static void ReloadFromEncodedMemory(
			Texture& p_texture,
			const uint8_t* p_data,
			size_t p_size,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Create a texture whose pixels are written later (WritePixels, or a view drawn into it), every pixel black and
		* opaque: four bytes a pixel (RGBA8), one (R8, sampled as grey and opaque, as a grey image is), or four half
		* floats (RGBA16F)
		* @param p_path The texture's resource path
		* @param p_width
		* @param p_height
		* @param p_format RGBA8, R8 or RGBA16F
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static Texture* CreateBlank(
			const std::string& p_path,
			uint32_t p_width,
			uint32_t p_height,
			baregl::types::EInternalFormat p_format,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Give a texture a new blank content, as CreateBlank makes it, in place: what uses the texture draws the new
		* content from then on
		* @param p_texture
		* @param p_width
		* @param p_height
		* @param p_format RGBA8, R8 or RGBA16F
		* @param p_minFilter
		* @param p_magFilter
		* @param p_horizontalWrapMode
		* @param p_verticalWrapMode
		* @param p_generateMipmap
		*/
		static void ReloadBlank(
			Texture& p_texture,
			uint32_t p_width,
			uint32_t p_height,
			baregl::types::EInternalFormat p_format,
			baregl::types::ETextureFilteringMode p_minFilter,
			baregl::types::ETextureFilteringMode p_magFilter,
			baregl::types::ETextureWrapMode p_horizontalWrapMode,
			baregl::types::ETextureWrapMode p_verticalWrapMode,
			bool p_generateMipmap
		);

		/**
		* Write pixels to a region of an RGBA8 or R8 texture, one byte a channel, rows tightly packed and from the top
		* of the image, as an image file's are; its mipmaps are made again if it has any. Returns false, writing
		* nothing, when the region does not fit inside the texture or the texture is of another format
		* @param p_texture
		* @param p_x Column of the region's left edge, from 0
		* @param p_y Row of the region's top edge, from 0 at the top of the image
		* @param p_width
		* @param p_height
		* @param p_data p_width * p_height pixels of the texture's channel count
		*/
		static bool WritePixels(
			Texture& p_texture,
			uint32_t p_x,
			uint32_t p_y,
			uint32_t p_width,
			uint32_t p_height,
			const uint8_t* p_data
		);

		/**
		* Read the pixels of a region of an RGBA8, R8 or RGBA16F texture back, waiting for the GPU to have drawn it: one
		* byte a channel, or one float for RGBA16F, rows tightly packed and from the top of the image. Returns false,
		* reading nothing, when the region does not fit inside the texture or the texture is of another format
		* @param p_texture
		* @param p_x Column of the region's left edge, from 0
		* @param p_y Row of the region's top edge, from 0 at the top of the image
		* @param p_width
		* @param p_height
		* @param p_read
		*/
		static bool ReadPixels(
			Texture& p_texture,
			uint32_t p_x,
			uint32_t p_y,
			uint32_t p_width,
			uint32_t p_height,
			std::string& p_read
		);

		/**
		* Destroy a texture
		* @param p_textureInstance
		*/
		static bool Destroy(Texture*& p_textureInstance);
	};
}
