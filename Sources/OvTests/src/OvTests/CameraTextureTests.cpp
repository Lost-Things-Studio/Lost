#include <cstddef>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CCamera.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvCore/Scripting/Lua/LuaApi.h>
#include <OvTests/TestUtils.h>

using OvCore::ECS::Components::CCamera;
using OvCore::SceneSystem::Scene;

namespace
{
	// A texture needs the graphics' context to be made: one that is only held, never read
	OvRendering::Resources::Texture* HeldTexture()
	{
		alignas(std::max_align_t) static std::byte storage[1];
		return reinterpret_cast<OvRendering::Resources::Texture*>(&storage);
	}
}

TEST_SUITE("Camera textures")
{
	TEST_CASE("a camera that draws into a texture is not the main camera")
	{
		Scene scene("", "");
		auto& scope = scene.CreateActor("Scope").AddComponent<CCamera>();
		auto& eyes = scene.CreateActor("Eyes").AddComponent<CCamera>();
		CHECK(scene.FindMainCamera() == &scope);

		scope.SetTargetTexture(HeldTexture());
		CHECK(scope.GetTargetTexture() == HeldTexture());
		CHECK(scene.FindMainCamera() == &eyes);

		// Alone, it leaves the scene without one
		eyes.owner.SetActive(false);
		CHECK(scene.FindMainCamera() == nullptr);

		scope.SetTargetTexture(nullptr);
		CHECK(scene.FindMainCamera() == &scope);
	}

	TEST_CASE("Camera:SetTargetTexture refuses what is no texture, the camera keeping what it had")
	{
		OvTests::LogCapture logs;
		Scene scene("", "");
		auto& camera = scene.CreateActor("Scope").AddComponent<CCamera>();
		camera.SetTargetTexture(HeldTexture());

		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);
		state["camera"] = &camera;

		state.script(R"(
			number = camera:SetTargetTexture(1)
			path = camera:SetTargetTexture("Scope")
			reference = camera:SetTargetTexture(Texture())
		)");

		CHECK_FALSE(state.get<bool>("number"));
		CHECK_FALSE(state.get<bool>("path"));
		CHECK_FALSE(state.get<bool>("reference"));
		CHECK(camera.GetTargetTexture() == HeldTexture());
		CHECK(logs.Contains(OvDebug::ELogLevel::LOG_WARNING, "Camera:SetTargetTexture: the target must be a Texture, or nil"));

		state.script("cleared = camera:SetTargetTexture(nil) and camera:GetTargetTexture() == nil");
		CHECK(state.get<bool>("cleared"));
		CHECK(camera.GetTargetTexture() == nullptr);
	}
}
