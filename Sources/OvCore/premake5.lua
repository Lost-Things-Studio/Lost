project "OvCore"
	kind "StaticLib"
	language "C++"
	cppdialect "C++20"
	targetdir (outputdir .. "%{cfg.buildcfg}/%{prj.name}")
	objdir (objoutdir .. "%{cfg.buildcfg}/%{prj.name}")
	fatalwarnings { "All" }

	-- Clang's common warnings (-Wall), errors like the others
	filter { "toolset:clang" }
		buildoptions { "-Wall" }
	filter {}

	-- If MSVC, set big obj flag
	filter { "toolset:msc" }
		buildoptions { "/bigobj" }
	filter {}

	-- sol2 gives a type's bindings to one tuple, and libstdc++ 14 folds over it: the Actor has more of them than the 256
	-- that Clang 18 nests by default
	filter { "toolset:clang" }
		buildoptions { "-fbracket-depth=1024" }
	filter {}

	files {
		"**.h",
		"**.inl",
		"**.cpp",
		"**.lua",
		"**.ini"
	}

	includedirs {
		-- Dependencies
		dependdir .. "baregl/include",
		dependdir .. "ImGui/include",
		dependdir .. "lua/include",
		dependdir .. "recastnavigation/Recast/Include",
		dependdir .. "recastnavigation/Detour/Include",
		dependdir .. "sol/include",
		dependdir .. "stb_image/include",
		dependdir .. "tinyxml2/include",
		dependdir .. "tracy",

		-- Lost SDK
		"%{wks.location}/Sources/OvAudio/include",
		"%{wks.location}/Sources/OvDebug/include",
		"%{wks.location}/Sources/OvMaths/include",
		"%{wks.location}/Sources/OvPhysics/include",
		"%{wks.location}/Sources/OvRendering/include",
		"%{wks.location}/Sources/OvTools/include",
		"%{wks.location}/Sources/OvUI/include",
		"%{wks.location}/Sources/OvWindowing/include",

		-- Current project
		"include",
	}
	

	filter { "configurations:Debug" }
		defines { "DEBUG", "_DEBUG" }
		symbols "On"

	filter { "configurations:Release or configurations:Publish" }
		defines { "NDEBUG" }
		optimize "On"
