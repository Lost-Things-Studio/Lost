/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <OvAudio/Resources/Sound.h>

#include <soloud.h>

OvAudio::Resources::Sound::Sound(const std::string& p_path, std::unique_ptr<SoLoud::AudioSource>&& p_audioData, double p_length, bool p_streamed) :
	path(p_path),
	audioData(std::move(p_audioData)),
	m_length(p_length),
	m_streamed(p_streamed)
{
}

OvAudio::Resources::Sound::~Sound() = default;

double OvAudio::Resources::Sound::GetLength() const
{
	return m_length;
}

bool OvAudio::Resources::Sound::IsStreamed() const
{
	return m_streamed;
}
