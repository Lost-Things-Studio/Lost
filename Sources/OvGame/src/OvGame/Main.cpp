/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <OvCore/Helpers/AssetFormat.h>
#include <OvCore/Scripting/Lua/LuaApi.h>
#include <OvDebug/Logger.h>
#include <OvGame/Core/Application.h>
#include <OvGame/Core/LaunchOptions.h>
#include <OvRendering/Utils/Defines.h>
#include <OvTools/Filesystem/IniFile.h>
#include <OvTools/Profiling/TracyAllocators.h>

FORCE_DEDICATED_GPU

namespace
{
	int RunGame(int p_argc, char** p_argv)
	{
		std::vector<std::string> arguments;
		for (int index = 1; index < p_argc; ++index)
			arguments.emplace_back(p_argv[index]);

		const auto result = OvGame::Core::LaunchOptions::Parse(arguments);

		for (const std::string& ignored : result.ignored)
			std::cerr << "OvGame: " << ignored << " is no option, it is left aside\n";

		if (result.help)
		{
			std::cout << OvGame::Core::LaunchOptions::GetUsage();
			return EXIT_SUCCESS;
		}

		if (!result.options)
		{
			std::cerr << "OvGame: " << result.error << "\n\n" << OvGame::Core::LaunchOptions::GetUsage();
			return EXIT_FAILURE;
		}

		if (result.options->dumpLuaApi)
		{
			for (const auto& name : OvCore::Scripting::LuaApi::Describe())
				std::cout << name << '\n';
			return EXIT_SUCCESS;
		}

		// A project newer than this engine is not run: its settings may mean what this engine does not know
		{
			const auto projectFile = result.options->GetProjectSettingsFile();
			std::string error;
			if (!OvCore::Helpers::AssetFormat::ReadVersion(OvTools::Filesystem::IniFile(projectFile.string()), OvCore::Helpers::AssetFormat::kProjectVersion, projectFile.filename().string(), error))
			{
				std::cerr << "OvGame: " << error << '\n';
				return EXIT_FAILURE;
			}
		}

		// The packages next to the asset folders, mounted before anything is read from them. A package that cannot be
		// read is not run around: the game would miss its files one by one
		for (const auto& folder : { result.options->GetProjectAssetsFolder(), result.options->GetEngineAssetsFolder() })
		{
			std::string message;
			if (!OvGame::Core::MountAssetPackage(folder, message))
			{
				std::cerr << "OvGame: " << message << '\n';
				return EXIT_FAILURE;
			}

			if (!message.empty())
			{
				OVLOG_INFO(message);
			}
		}

		// Errors are counted over the whole run, from the start scene's loading to the game's destruction
		std::atomic<uint32_t> errorCount = 0;
		const auto logListener = OvDebug::Logger::LogEvent += [&errorCount](const OvDebug::LogData& p_log)
		{
			if (p_log.logLevel == OvDebug::ELogLevel::LOG_ERROR)
				++errorCount;
		};

		int exitCode = EXIT_SUCCESS;

		try
		{
			OvGame::Core::Application app(*result.options);
			exitCode = app.Run();
		}
		catch (const std::exception& p_exception)
		{
			// The window or its OpenGL context could not be made (no display, no OpenGL 4.5): said, not a crash
			OVLOG_ERROR(std::string("The game cannot start: ") + p_exception.what());
			exitCode = EXIT_FAILURE;
		}

		OvDebug::Logger::LogEvent -= logListener;

		if (exitCode == EXIT_SUCCESS && result.options->failOnError && errorCount > 0)
			exitCode = 2;

		return exitCode;
	}
}

#ifdef _DEBUG
int main(int argc, char** argv)
{
	return RunGame(argc, argv);
}
#else
	#ifdef _WIN32
		#undef APIENTRY
		#include "Windows.h"

		namespace
		{
			// Whether the program was started with an output sent to a file or to a pipe
			bool IsRedirected(DWORD p_standardHandle)
			{
				const HANDLE handle = GetStdHandle(p_standardHandle);
				const DWORD type = handle && handle != INVALID_HANDLE_VALUE ? GetFileType(handle) : FILE_TYPE_UNKNOWN;

				return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
			}
		}

		INT WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR lpCmdLine, INT nCmdShow)
		{
			// Read before the console is attached, which may set the handles again
			const bool outputRedirected = IsRedirected(STD_OUTPUT_HANDLE);
			const bool errorRedirected = IsRedirected(STD_ERROR_HANDLE);

			// A windowed build has no console: started from a terminal with options, it writes to that terminal, except
			// for what was sent elsewhere
			if (__argc > 1 && AttachConsole(ATTACH_PARENT_PROCESS))
			{
				FILE* stream = nullptr;

				if (!outputRedirected)
					freopen_s(&stream, "CONOUT$", "w", stdout);

				if (!errorRedirected)
					freopen_s(&stream, "CONOUT$", "w", stderr);
			}

			return RunGame(__argc, __argv);
		}
	#else
		int main(int argc, char** argv)
		{
			return RunGame(argc, argv);
		}
	#endif
#endif
