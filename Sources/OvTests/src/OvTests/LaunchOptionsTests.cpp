/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <doctest/doctest.h>

#include <OvGame/Core/LaunchOptions.h>
#include <OvTests/TestUtils.h>

using OvGame::Core::LaunchOptions;

TEST_SUITE("OvGame command line")
{
	TEST_CASE("no option runs the built game")
	{
		const auto result = LaunchOptions::Parse({});
		REQUIRE(result.options);
		CHECK_FALSE(result.help);
		CHECK_FALSE(result.options->projectFile);
		CHECK_FALSE(result.options->engineAssets);
		CHECK_FALSE(result.options->scene);
		CHECK_FALSE(result.options->frames);
		CHECK_FALSE(result.options->frameTime);
		CHECK_FALSE(result.options->screenshot);
		CHECK_FALSE(result.options->hiddenWindow);
		CHECK_FALSE(result.options->windowSize);
		CHECK_FALSE(result.options->failOnError);
		CHECK_FALSE(result.options->dumpLuaApi);
		CHECK_FALSE(result.options->nullAudio);
		CHECK(result.options->GetProjectSettingsFile() == std::filesystem::current_path() / "Data" / "User" / "Game.ini");
	}

	TEST_CASE("help stops the parsing")
	{
		CHECK(LaunchOptions::Parse({ "--help" }).help);
		CHECK(LaunchOptions::Parse({ "--frames", "5", "-h", "--unknown" }).help);
		CHECK(LaunchOptions::GetUsage().find("--project") != std::string::npos);
	}

	TEST_CASE("every option is read")
	{
		OvTests::TempFolder folder;
		const auto projectFile = folder.WriteFile("Game/Game.ovproject", "start_scene=Scenes/A.ovscene\n");
		std::filesystem::create_directories(folder.GetPath() / "Engine");

		const auto result = LaunchOptions::Parse({
			"--project", (folder.GetPath() / "Game").string(),
			"--engine", (folder.GetPath() / "Engine").string(),
			"--scene", "Scenes/B.ovscene",
			"--frames", "120",
			"--frame-time", "0.02",
			"--screenshot", (folder.GetPath() / "shot.png").string(),
			"--hidden-window",
			"--window-size", "320x180",
			"--fail-on-error",
			"--dump-lua-api",
			"--audio", "null"
		});

		REQUIRE_MESSAGE(result.options, result.error);
		CHECK(std::filesystem::equivalent(*result.options->projectFile, projectFile));
		CHECK(std::filesystem::equivalent(*result.options->engineAssets, folder.GetPath() / "Engine"));
		CHECK(*result.options->scene == "Scenes/B.ovscene");
		CHECK(*result.options->frames == 120);
		CHECK(*result.options->frameTime == 0.02f);
		CHECK(result.options->screenshot->filename() == "shot.png");
		CHECK(result.options->hiddenWindow);
		CHECK(*result.options->windowSize == std::array{ 320, 180 });
		CHECK(result.options->failOnError);
		CHECK(result.options->dumpLuaApi);
		CHECK(result.options->nullAudio);

		// auto is the system's device, as without the option
		const auto device = LaunchOptions::Parse({ "--audio", "auto" });
		REQUIRE_MESSAGE(device.options, device.error);
		CHECK_FALSE(device.options->nullAudio);
	}

	TEST_CASE("a project is a .loproject or .ovproject file, or the folder that holds exactly one")
	{
		OvTests::TempFolder folder;
		const auto file = folder.WriteFile("One/One.ovproject", "");
		const auto lost = folder.WriteFile("Lost/Lost.loproject", "");
		folder.WriteFile("Two/A.ovproject", "");
		folder.WriteFile("Two/B.loproject", "");
		folder.WriteFile("None/readme.txt", "");

		const auto byFile = LaunchOptions::Parse({ "--project", file.string() });
		REQUIRE(byFile.options);
		CHECK(std::filesystem::equivalent(*byFile.options->projectFile, file));

		const auto byFolder = LaunchOptions::Parse({ "--project", (folder.GetPath() / "Lost").string() });
		REQUIRE(byFolder.options);
		CHECK(std::filesystem::equivalent(*byFolder.options->projectFile, lost));
		CHECK(std::filesystem::equivalent(byFolder.options->GetProjectSettingsFile(), lost));

		// Whatever the way the folder is named, its path is the plain one: the assets' paths are compared with it
		for (const auto& path : { folder.GetPath() / "Lost" / ".", folder.GetPath() / "One" / ".." / "Lost" })
		{
			const auto byDots = LaunchOptions::Parse({ "--project", path.string() });
			REQUIRE(byDots.options);
			CHECK(*byDots.options->projectFile == *byFolder.options->projectFile);
			CHECK(byDots.options->GetProjectAssetsFolder() == byFolder.options->GetProjectAssetsFolder());
		}

		CHECK(LaunchOptions::Parse({ "--project", (folder.GetPath() / "Two").string() }).error.find("several") != std::string::npos);
		CHECK(LaunchOptions::Parse({ "--project", (folder.GetPath() / "None").string() }).error.find("holds no project file") != std::string::npos);
		CHECK(LaunchOptions::Parse({ "--project", (folder.GetPath() / "None/readme.txt").string() }).error.find("is not a project file") != std::string::npos);
		CHECK(LaunchOptions::Parse({ "--project", (folder.GetPath() / "Missing").string() }).error.find("no file or folder") != std::string::npos);
	}

	TEST_CASE("a project file's extension is read whatever its case")
	{
		OvTests::TempFolder folder;
		const auto file = folder.WriteFile("Upper/Game.OVPROJECT", "");

		const auto byFile = LaunchOptions::Parse({ "--project", file.string() });
		REQUIRE(byFile.options);
		CHECK(std::filesystem::equivalent(*byFile.options->projectFile, file));

		const auto byFolder = LaunchOptions::Parse({ "--project", (folder.GetPath() / "Upper").string() });
		REQUIRE(byFolder.options);
		CHECK(std::filesystem::equivalent(*byFolder.options->projectFile, file));
	}

	TEST_CASE("an argument that is no option is left aside")
	{
		// A file dropped on the game, or what a launcher adds, must not keep the game from starting
		const auto result = LaunchOptions::Parse({ "C:/Saves/slot1.sav", "--frames", "5", "-launcher" });
		REQUIRE(result.options);
		CHECK(result.options->frames == 5u);
		CHECK(result.ignored == std::vector<std::string>{ "C:/Saves/slot1.sav", "-launcher" });
		CHECK(result.error.empty());
	}

	TEST_CASE("bad options are refused with a message")
	{
		const auto check = [](const std::vector<std::string>& p_arguments, std::string_view p_expected)
		{
			const auto result = LaunchOptions::Parse(p_arguments);
			CHECK_FALSE(result.options);
			CHECK_FALSE(result.help);
			CHECK_MESSAGE(result.error.find(p_expected) != std::string::npos, result.error);
		};

		check({ "--bogus" }, "unknown option --bogus");
		check({ "save.dat", "--bogus" }, "unknown option --bogus");
		check({ "--frames" }, "needs a value");
		check({ "--frames", "--hidden-window" }, "needs a value");
		check({ "--frames", "0" }, "above 0");
		check({ "--frames", "-3" }, "above 0");
		check({ "--frames", "12x" }, "above 0");
		check({ "--frames", "99999999999" }, "above 0");
		check({ "--frame-time" }, "needs a value");
		check({ "--frame-time", "0" }, "from 0.001 to 1 seconds");
		check({ "--frame-time", "-0.02" }, "from 0.001 to 1 seconds");
		check({ "--frame-time", "nan" }, "from 0.001 to 1 seconds");
		check({ "--frame-time", "20ms" }, "from 0.001 to 1 seconds");
		check({ "--window-size" }, "needs a value");

		for (const auto size : { "320", "320x", "x180", "0x180", "320x-180", "320x180x2", "320 x 180", "320x180px", "wide", "320x16385", "99999999999x180" })
		{
			check({ "--window-size", size }, "is not a width and a height from 1 to 16384 pixels");
		}

		check({ "--screenshot", "a.png" }, "needs --frames");
		check({ "--engine", "/no/such/folder/anywhere" }, "--engine: no folder");
		check({ "--audio" }, "needs a value");
		check({ "--audio", "alsa" }, "--audio: alsa is not a driver");
	}
}
