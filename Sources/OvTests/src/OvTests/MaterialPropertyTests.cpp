/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <OvCore/ResourceManagement/MaterialManager.h>
#include <OvCore/Resources/Material.h>
#include <OvCore/Resources/MaterialEdits.h>
#include <OvCore/Scripting/Lua/LuaApi.h>
#include <OvDebug/Logger.h>
#include <OvMaths/FVector3.h>
#include <OvMaths/FVector4.h>
#include <OvTests/TestUtils.h>

namespace
{
	// A material loaded from p_path, its properties set as its shader's uniforms would give them. It has no shader, as
	// one whose shader did not load: a script reads and writes it without the engine's assertions, and with no GPU
	OvCore::Resources::Material* MakeMaterial(const std::string& p_path)
	{
		auto* material = new OvCore::Resources::Material{};
		const_cast<std::string&>(material->path) = p_path;

		auto& properties = material->GetProperties();
		properties["u_Strength"] = { 0.5f, 0.5f, false };
		properties["u_Count"] = { 3, 3, false };
		properties["u_Enabled"] = { false, false, false };
		properties["u_Tint"] = { OvMaths::FVector4{ 1.0f, 1.0f, 1.0f, 1.0f }, OvMaths::FVector4{ 1.0f, 1.0f, 1.0f, 1.0f }, false };
		return material;
	}

	sol::state BoundState()
	{
		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);
		return state;
	}

	float FloatOf(const OvCore::Resources::Material& p_material, const std::string& p_name)
	{
		return std::get<float>(p_material.GetProperties().at(p_name).value);
	}
}

TEST_SUITE("Material properties from Lua")
{
	TEST_CASE("a script reads and writes a material's properties, each of its own kind")
	{
		OvTests::LogCapture logs;
		OvCore::ResourceManagement::MaterialManager manager;
		OvCore::Resources::MaterialEdits::Restore(manager); // starts clean
		auto* material = MakeMaterial("Materials/Test.lomat");
		sol::state state = BoundState();
		state["material"] = material;

		state.script(R"(
			path = material:GetPath()
			has, hasNot = material:HasProperty("u_Strength"), material:HasProperty("u_Nothing")
			strength, count, enabled, tint, nothing = material:Get("u_Strength"), material:Get("u_Count"), material:Get("u_Enabled"), material:Get("u_Tint"), material:Get("u_Nothing")
			setFloat = material:Set("u_Strength", 2.0)
			setCount = material:Set("u_Count", 7)
			setEnabled = material:Set("u_Enabled", true)
			setTint = material:Set("u_Tint", Vector4.new(0.25, 0.5, 0.75, 1.0))
			wrongKind = material:Set("u_Strength", "loud")
			notWhole = material:Set("u_Count", 2.5)
			unknown = material:Set("u_Nothing", 1.0)
			after = material:Get("u_Strength")
		)");

		CHECK(state.get<std::string>("path") == "Materials/Test.lomat");
		CHECK(state.get<bool>("has"));
		CHECK_FALSE(state.get<bool>("hasNot"));
		CHECK(state.get<float>("strength") == doctest::Approx(0.5f));
		CHECK(state.get<int>("count") == 3);
		CHECK_FALSE(state.get<bool>("enabled"));
		CHECK(state.get<OvMaths::FVector4>("tint").w == doctest::Approx(1.0f));
		CHECK(state.get<sol::object>("nothing").get_type() == sol::type::lua_nil);

		CHECK(state.get<bool>("setFloat"));
		CHECK(state.get<bool>("setCount"));
		CHECK(state.get<bool>("setEnabled"));
		CHECK(state.get<bool>("setTint"));
		CHECK(FloatOf(*material, "u_Strength") == doctest::Approx(2.0f));
		CHECK(state.get<float>("after") == doctest::Approx(2.0f));
		CHECK(std::get<int>(material->GetProperties().at("u_Count").value) == 7);
		CHECK(std::get<bool>(material->GetProperties().at("u_Enabled").value));
		CHECK(std::get<OvMaths::FVector4>(material->GetProperties().at("u_Tint").value).y == doctest::Approx(0.5f));

		// A value of another kind, a fraction for a whole number, a name it has none of: refused, and told
		CHECK_FALSE(state.get<bool>("wrongKind"));
		CHECK_FALSE(state.get<bool>("notWhole"));
		CHECK_FALSE(state.get<bool>("unknown"));
		CHECK(std::get<int>(material->GetProperties().at("u_Count").value) == 7);
		CHECK(logs.Contains(OvDebug::ELogLevel::LOG_WARNING, "Material:Set: 'u_Strength' of Materials/Test.lomat takes a number"));
		CHECK(logs.Contains(OvDebug::ELogLevel::LOG_WARNING, "Material:Set: 'u_Count' of Materials/Test.lomat takes a whole number"));
		CHECK(logs.Contains(OvDebug::ELogLevel::LOG_WARNING, "Material:Set: Materials/Test.lomat has no property 'u_Nothing'"));

		// Four properties changed, each kept once
		CHECK(OvCore::Resources::MaterialEdits::GetCount() == 4);
		delete material;
		OvCore::Resources::MaterialEdits::Restore(manager);
	}

	TEST_CASE("a texture property reads nil without a texture, and takes nothing but a texture")
	{
		OvTests::LogCapture logs;
		OvCore::ResourceManagement::MaterialManager manager;
		OvCore::Resources::MaterialEdits::Restore(manager); // starts clean
		auto* material = MakeMaterial("Materials/Mapped.lomat");
		const auto noTexture = static_cast<OvRendering::Resources::Texture*>(nullptr);
		material->GetProperties()["u_Map"] = { noTexture, noTexture, false };
		sol::state state = BoundState();
		state["material"] = material;

		state.script(R"(
			none = material:Get("u_Map")
			number = material:Set("u_Map", 1.0)
			empty = material:Set("u_Map", nil)
			reference = material:Set("u_Map", Texture())
			other = material:Set("u_Map", material)
		)");

		// No texture reads nil; a number, nil, an asset reference and a userdata of another type are refused, and told
		CHECK(state.get<sol::object>("none").get_type() == sol::type::lua_nil);
		CHECK_FALSE(state.get<bool>("number"));
		CHECK_FALSE(state.get<bool>("empty"));
		CHECK_FALSE(state.get<bool>("reference"));
		CHECK_FALSE(state.get<bool>("other"));
		CHECK(std::get<OvRendering::Resources::Texture*>(material->GetProperties().at("u_Map").value) == nullptr);
		CHECK(logs.Contains(OvDebug::ELogLevel::LOG_WARNING, "Material:Set: 'u_Map' of Materials/Mapped.lomat takes a Texture"));
		CHECK(OvCore::Resources::MaterialEdits::GetCount() == 0);
		delete material;
		OvCore::Resources::MaterialEdits::Restore(manager);
	}

	TEST_CASE("Material() still makes an asset reference")
	{
		sol::state state = BoundState();
		state.script(R"(
			local reference = Material()
			isReference = type(reference) == "userdata" and reference.path == ""
		)");
		CHECK(state.get<bool>("isReference"));
	}

	TEST_CASE("the materials a script changed get back the values they had before its first change")
	{
		OvCore::ResourceManagement::MaterialManager manager;
		auto* material = manager.RegisterResource("Materials/Kept.lomat", MakeMaterial("Materials/Kept.lomat"));
		auto* gone = MakeMaterial("Materials/Gone.lomat");
		auto* loose = MakeMaterial("");
		sol::state state = BoundState();
		state["material"] = material;
		state["gone"] = gone;
		state["loose"] = loose;

		state.script(R"(
			material:Set("u_Strength", 4.0)
			material:Set("u_Strength", 8.0)
			gone:Set("u_Strength", 4.0)
			loose:Set("u_Strength", 4.0)
		)");

		// Its first value kept, not the one between; a material without a path is not kept track of
		CHECK(OvCore::Resources::MaterialEdits::GetCount() == 2);
		CHECK(FloatOf(*material, "u_Strength") == doctest::Approx(8.0f));

		OvCore::Resources::MaterialEdits::Restore(manager);
		CHECK(FloatOf(*material, "u_Strength") == doctest::Approx(0.5f));
		CHECK(FloatOf(*gone, "u_Strength") == doctest::Approx(4.0f)); // not the manager's: left alone
		CHECK(OvCore::Resources::MaterialEdits::GetCount() == 0);

		// Restored once: a second stop changes nothing
		material->TrySetProperty("u_Strength", 1.5f);
		OvCore::Resources::MaterialEdits::Restore(manager);
		CHECK(FloatOf(*material, "u_Strength") == doctest::Approx(1.5f));

		delete gone;
		delete loose;
	}
}
