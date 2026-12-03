/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <soloud_wav.h>
#include <soloud_wavstream.h>

#include <OvDebug/Logger.h>
#include <OvTools/Filesystem/VirtualFileSystem.h>

#include <OvAudio/Resources/Loaders/SoundLoader.h>

namespace
{
	struct LoadedSound
	{
		std::unique_ptr<SoLoud::AudioSource> data;
		double length = 0.0;
		bool streamed = false;
	};

	/**
	* From a mounted package, or the disk. A long sound keeps a copy of its file's bytes, which it decodes as it plays;
	* a short one is decoded at once, and its bytes are not kept
	*/
	std::optional<LoadedSound> LoadSound(const std::string& p_filepath)
	{
		std::vector<char> bytes;
		std::string error;

		if (!OvTools::Filesystem::VirtualFileSystem::Read(p_filepath, bytes, error) || bytes.empty() ||
			bytes.size() > std::numeric_limits<unsigned int>::max())
		{
			return std::nullopt;
		}

		const auto* data = reinterpret_cast<const unsigned char*>(bytes.data());
		const auto size = static_cast<unsigned int>(bytes.size());

		// A stream reads only the file's header to know its length (an MP3 is gone through, not kept decoded)
		auto stream = std::make_unique<SoLoud::WavStream>();
		if (stream->loadMem(data, size, true) == SoLoud::SO_NO_ERROR && stream->getLength() >= OvAudio::Resources::Sound::kStreamedLength)
		{
			const double length = stream->getLength();
			return LoadedSound{ std::move(stream), length, true };
		}
		stream.reset();

		auto wav = std::make_unique<SoLoud::Wav>();
		if (wav->loadMem(data, size, false, false) != SoLoud::SO_NO_ERROR)
		{
			return std::nullopt;
		}

		const double length = wav->getLength();
		return LoadedSound{ std::move(wav), length, false };
	}
}

OvAudio::Resources::Sound* OvAudio::Resources::Loaders::SoundLoader::Create(const std::string& p_filepath)
{
	auto loaded = LoadSound(p_filepath);

	// A missing or unreadable file gives no sound, rather than a sound that plays nothing
	if (!loaded)
	{
		OVLOG_WARNING("Cannot read the sound \"" + p_filepath + "\": a WAV, OGG, MP3 or FLAC file was expected");
		return nullptr;
	}

	return new Sound(p_filepath, std::move(loaded->data), loaded->length, loaded->streamed);
}

void OvAudio::Resources::Loaders::SoundLoader::Reload(Sound& p_sound, const std::string& p_path)
{
	*const_cast<std::string*>(&p_sound.path) = p_path;

	// The sound before stops its voices as it goes
	if (auto loaded = LoadSound(p_path))
	{
		p_sound.audioData = std::move(loaded->data);
		p_sound.m_length = loaded->length;
		p_sound.m_streamed = loaded->streamed;
	}
}

bool OvAudio::Resources::Loaders::SoundLoader::Destroy(Sound*& p_soundInstance)
{
	if (p_soundInstance)
	{
		delete p_soundInstance;
		p_soundInstance = nullptr;
		return true;
	}

	return false;
}
