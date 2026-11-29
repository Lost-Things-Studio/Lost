/**
* @project: baregl
* @author: Adrien Givry
* @licence: MIT
*/

#include <baregl/Renderbuffer.h>

#include <baregl/debug/Assert.h>
#include <baregl/debug/Event.h>
#include <baregl/detail/glad/glad.h>
#include <baregl/detail/Types.h>

namespace baregl
{
	Renderbuffer::Renderbuffer()
	{
		glCreateRenderbuffers(1, &m_id);
		NOTIFY_RENDERBUFFER_CREATED;
	}

	Renderbuffer::~Renderbuffer()
	{
		glDeleteRenderbuffers(1, &m_id);
		NOTIFY_RENDERBUFFER_DESTROYED;
	}

	void Renderbuffer::Bind() const
	{
		glBindRenderbuffer(GL_RENDERBUFFER, m_id);
	}

	void Renderbuffer::Unbind() const
	{
		glBindRenderbuffer(GL_RENDERBUFFER, 0);
	}

	void Renderbuffer::Allocate(uint16_t p_width, uint16_t p_height, types::EInternalFormat p_format, uint8_t p_samples)
	{
		m_width = p_width;
		m_height = p_height;
		m_format = p_format;
		m_samples = p_samples > 1 ? p_samples : 0;

		if (m_samples > 0)
		{
			glNamedRenderbufferStorageMultisample(m_id, m_samples, utils::EnumToValue<GLenum>(m_format), m_width, m_height);
		}
		else
		{
			glNamedRenderbufferStorage(m_id, utils::EnumToValue<GLenum>(m_format), m_width, m_height);
		}

		m_allocated = true;
	}

	uint8_t Renderbuffer::GetSamples() const
	{
		return m_samples;
	}

	uint8_t Renderbuffer::GetMaxSamples()
	{
		GLint samples = 0;
		glGetIntegerv(GL_MAX_SAMPLES, &samples);
		return static_cast<uint8_t>(samples > 255 ? 255 : (samples < 0 ? 0 : samples));
	}

	bool Renderbuffer::IsValid() const
	{
		return m_allocated;
	}

	void Renderbuffer::Resize(uint16_t p_width, uint16_t p_height)
	{
		BAREGL_ASSERT(IsValid(), "Cannot resize a renderbuffer that has not been allocated");

		if (m_width == p_width && m_height == p_height)
		{
			return;
		}

		Allocate(p_width, p_height, m_format, m_samples);
	}


	uint16_t Renderbuffer::GetWidth() const
	{
		BAREGL_ASSERT(IsValid(), "Cannot get width of an invalid renderbuffer");
		return m_width;
	}

	uint16_t Renderbuffer::GetHeight() const
	{
		BAREGL_ASSERT(IsValid(), "Cannot get height of an invalid renderbuffer");
		return m_height;
	}
}
