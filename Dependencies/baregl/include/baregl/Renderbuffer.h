/**
* @project: baregl
* @author: Adrien Givry
* @licence: MIT
*/

#pragma once

#include <baregl/detail/NativeObject.h>
#include <baregl/types/EInternalFormat.h>

namespace baregl
{
	/**
	* Represents a renderbuffer, used to store render data for the graphics context to use.
	*/
	class Renderbuffer final : public detail::NativeObject
	{
	public:
		/**
		* Create the render buffer
		*/
		Renderbuffer();

		/**
		* Destructor
		*/
		~Renderbuffer();

		/**
		* Bind the framebuffer
		*/
		void Bind() const;

		/**
		* Unbind the framebuffer
		*/
		void Unbind() const;

		/**
		* Uploads the buffer configuration to the GPU
		* @param p_width
		* @param p_height
		* @param p_format
		* @param p_samples samples per pixel: 0 or 1 for a single sample, more for a multisampled buffer
		*/
		void Allocate(uint16_t p_width, uint16_t p_height, types::EInternalFormat p_format, uint8_t p_samples = 0);

		/**
		* Returns true if the render buffer has been properly allocated
		*/
		bool IsValid() const;

		/**
		* Resizes the render buffer
		* @param p_width
		* @param p_height
		*/
		void Resize(uint16_t p_width, uint16_t p_height);

		/**
		* Returns the samples per pixel the buffer was allocated with: 0 for a single sample
		*/
		uint8_t GetSamples() const;

		/**
		* Returns the most samples per pixel the driver allows a buffer
		*/
		static uint8_t GetMaxSamples();

		/**
		* Returns the width of the framebuffer
		*/
		uint16_t GetWidth() const;

		/**
		* Returns the width of the framebuffer
		*/
		uint16_t GetHeight() const;

	private:
		uint16_t m_width = 0;
		uint16_t m_height = 0;
		types::EInternalFormat m_format = types::EInternalFormat::RGBA;
		uint8_t m_samples = 0;
		bool m_allocated = false;
	};
}
