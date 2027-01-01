project "lua"
	kind "StaticLib"
	language "C"
	cdialect "C17"
	files { "**.h", "**.c", "**.lua" }

	-- All of Lua is compiled as one unit: see lua_unit.c
	filter { "files:src/**.c" }
		flags { "ExcludeFromBuild" }
	filter {}

	includedirs { "include" }
	targetdir (outputdir .. "%{cfg.buildcfg}/%{prj.name}")
	objdir (objoutdir .. "%{cfg.buildcfg}/%{prj.name}")

	filter { "configurations:Debug" }
		defines { "DEBUG", "_DEBUG" }
		optimize "On"
		symbols "Off"
		runtime "Debug" -- Ensures /MDd is used

	filter { "configurations:Release or configurations:Publish" }
		defines { "NDEBUG" }
		optimize "Speed"
