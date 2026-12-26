/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace OvGame::Core
{
	/**
	* What the command line asks of a run. Without any option, the game runs as a built game: its project in
	* Data/User, the engine's resources in Data/Engine, until it quits
	*/
	struct LaunchOptions
	{
		/**
		* The project file (.loproject, or Overload's .ovproject) to run, its assets in the Assets folder next to it
		*/
		std::optional<std::filesystem::path> projectFile;

		/**
		* The engine's resources (a Lost checkout's Resources/Engine)
		*/
		std::optional<std::filesystem::path> engineAssets;

		/**
		* The scene to start on, relative to the project's assets, instead of the project's start_scene
		*/
		std::optional<std::string> scene;

		/**
		* The number of frames to run before quitting
		*/
		std::optional<uint32_t> frames;

		/**
		* The time every frame lasts in the game, in seconds, whatever the time it takes to the machine
		*/
		std::optional<float> frameTime;

		/**
		* Where to write the last frame, as a PNG image (with frames only)
		*/
		std::optional<std::filesystem::path> screenshot;

		bool hiddenWindow = false;

		/**
		* The width and the height of the window, in pixels, instead of the project's: never full screen
		*/
		std::optional<std::array<int, 2>> windowSize;

		/**
		* Whether the run ends with exit code 2 when an error was logged
		*/
		bool failOnError = false;

		/**
		* Whether to print the engine's Lua API, one name per line, instead of running the game
		*/
		bool dumpLuaApi = false;

		/**
		* --audio null: play the sounds on the null driver, mixed and discarded, even with an audio device
		*/
		bool nullAudio = false;

		struct ParseResult;

		/**
		* Reads the arguments that follow the program's name
		* @param p_arguments
		*/
		static ParseResult Parse(const std::vector<std::string>& p_arguments);

		/**
		* The project file the run reads: the one given, or a built game's Data/User/Game.ini
		*/
		std::filesystem::path GetProjectSettingsFile() const;

		/**
		* The project's assets: the Assets folder next to the project file given, or a built game's Data/User/Assets
		*/
		std::filesystem::path GetProjectAssetsFolder() const;

		/**
		* The engine's resources: the folder given, or a built game's Data/Engine
		*/
		std::filesystem::path GetEngineAssetsFolder() const;

		/**
		* The options, as --help prints them
		*/
		static std::string GetUsage();
	};

	/**
	* Mounts the package of an asset folder, if there is one: the folder's name followed by ".lopak", next to it
	* (Data/User/Assets.lopak, Data/Engine.lopak). True when there is none, or when it is mounted, with what was
	* mounted in the message; false when the package is refused, with why
	* @param p_folder
	* @param p_message
	*/
	bool MountAssetPackage(const std::filesystem::path& p_folder, std::string& p_message);

	/**
	* The outcome of reading a command line: options, or an error message, or a request for the usage
	*/
	struct LaunchOptions::ParseResult
	{
		std::optional<LaunchOptions> options;
		std::string error;
		bool help = false;

		/**
		* The arguments that are no options (they do not start with --), left aside: a file dropped on the game, or
		* what a launcher adds
		*/
		std::vector<std::string> ignored;
	};
}
