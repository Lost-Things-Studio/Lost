/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <string>
#include <memory>

namespace SoLoud
{
	class AudioSource;
}

namespace OvAudio::Resources
{
	namespace Loaders { class SoundLoader; }

	/**
	* Playable sound
	*/
	class Sound
	{
		friend class Loaders::SoundLoader;

	public:
		/**
		* In seconds: a sound at least this long is streamed, its file kept and decoded as it plays, rather than read
		* whole into memory (decoded, a minute of stereo takes about 21 MB)
		*/
		static constexpr double kStreamedLength = 30.0;

	private:
		Sound(const std::string& p_path, std::unique_ptr<SoLoud::AudioSource>&& p_audioData, double p_length, bool p_streamed);
		virtual ~Sound();

	public:
		/**
		* Returns its length, in seconds
		*/
		double GetLength() const;

		/**
		* Returns true if it is streamed from its file as it plays, rather than read whole into memory
		*/
		bool IsStreamed() const;

	public:
		const std::string path;
		std::unique_ptr<SoLoud::AudioSource> audioData; // A SoLoud::WavStream when streamed, a SoLoud::Wav otherwise

	private:
		double m_length = 0.0;
		bool m_streamed = false;
	};
}
