/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <unordered_set>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#include <type_traits>
#include <variant>

#include <OvDebug/Logger.h>
#include <OvTools/Filesystem/SaveStorage.h>
#include <OvMaths/FVector2.h>
#include <OvMaths/FVector3.h>
#include <OvMaths/FVector4.h>
#include <OvMaths/FMatrix3.h>
#include <OvMaths/FMatrix4.h>
#include <OvTools/Time/Clock.h>
#include <OvTools/Utils/PathParser.h>
#include <OvTools/Utils/Random.h>


#include "OvCore/ECS/Actor.h"
#include "OvCore/ECS/PhysicsWrapper.h"
#include "OvCore/Global/QuitRequest.h"
#include "OvCore/Global/ServiceLocator.h"
#include "OvCore/Helpers/DistanceField.h"
#include "OvCore/Input/GameInput.h"
#include "OvCore/Helpers/InputHelpers.h"
#include "OvCore/SceneSystem/SceneManager.h"
#include "OvCore/Scripting/Lua/LuaApi.h"
#include "OvCore/ResourceManagement/ModelManager.h"
#include "OvCore/Resources/MaterialEdits.h"
#include "OvCore/ResourceManagement/ShaderManager.h"
#include "OvCore/ResourceManagement/TextureManager.h"
#include "OvCore/ResourceManagement/MaterialManager.h"
#include "OvCore/ResourceManagement/SoundManager.h"
#include "OvCore/Scripting/Common/ScriptPropertyValue.h"
#include "OvCore/Scripting/ScriptEngine.h"

#include <OvPhysics/Core/PhysicsEngine.h>
#include <OvPhysics/Entities/PhysicalObject.h>
#include <OvPhysics/Settings/PhysicsSettings.h>

#include <OvRendering/Geometry/Vertex.h>
#include <OvRendering/Resources/Mesh.h>
#include <OvRendering/Resources/Texture.h>

#include <baregl/types/EUniformType.h>

#include <OvWindowing/Cursor/ECursorShape.h>
#include <OvWindowing/Inputs/InputManager.h>

#include <OvCore/Scripting/Lua/LuaComponentRef.h>
#include <OvCore/Scripting/Lua/LuaRowSolving.h>

namespace
{
	OvCore::Input::InputActions& Actions()
	{
		return OVSERVICE(OvCore::Input::InputActions);
	}

	/**
	* Returns true if the project declares the action; an unknown one is logged once, and reads as released
	*/
	bool FindAction(const std::string& p_action, std::string_view p_function)
	{
		if (Actions().HasAction(p_action))
		{
			return true;
		}

		static std::unordered_set<std::string> reported;
		if (reported.insert(p_action).second)
		{
			OVLOG_ERROR(std::format("Inputs.{}: the project declares no action named \"{}\"", p_function, p_action));
		}

		return false;
	}

	/**
	* The gamepad a script names, 1 to 4, as the engine counts them, 0 to 3; when it names none, the first connected
	*/
	std::optional<int> ResolveGamepad(sol::optional<int> p_pad)
	{
		if (p_pad)
		{
			return *p_pad >= 1 && *p_pad <= OvWindowing::Inputs::Gamepads::kMaxGamepads ? std::optional<int>(*p_pad - 1) : std::nullopt;
		}

		return OvCore::Helpers::InputHelpers::GetFirstGamepad();
	}

	using Results = std::tuple<sol::object, sol::object>;

	/**
	* Reads the flat array of numbers p_name of p_geometry: nothing when it is absent, or an error when it is not an
	* array of finite numbers whose size is p_valuesPerVertex * p_vertexCount (any multiple of p_valuesPerVertex when
	* p_vertexCount is 0)
	*/
	std::optional<std::string> ReadNumbers(
		const sol::table& p_geometry,
		const char* p_name,
		size_t p_valuesPerVertex,
		size_t p_vertexCount,
		std::vector<float>& p_values
	)
	{
		const sol::object array = p_geometry.raw_get<sol::object>(p_name);

		if (array.get_type() == sol::type::lua_nil)
		{
			return std::nullopt;
		}

		if (array.get_type() != sol::type::table)
		{
			return std::format("{} must be an array of numbers", p_name);
		}

		const sol::table table = array.as<sol::table>();
		const size_t size = table.size();

		if (size == 0 || size % p_valuesPerVertex != 0 || (p_vertexCount != 0 && size != p_valuesPerVertex * p_vertexCount))
		{
			return p_vertexCount != 0 ?
				std::format("{} must hold {} numbers ({} per vertex), not {}", p_name, p_valuesPerVertex * p_vertexCount, p_valuesPerVertex, size) :
				std::format("{} must hold a multiple of {} numbers, not {}", p_name, p_valuesPerVertex, size);
		}

		p_values.resize(size);

		// Straight through Lua's C API: a grass tile holds hundreds of thousands of numbers, each of which sol would
		// check and wrap on its own
		lua_State* state = table.lua_state();
		table.push();
		const int tableIndex = lua_gettop(state);
		std::optional<std::string> error;

		for (size_t index = 0; index < size; ++index)
		{
			lua_rawgeti(state, tableIndex, static_cast<lua_Integer>(index + 1));
			const bool isNumber = lua_type(state, -1) == LUA_TNUMBER;
			const double value = isNumber ? static_cast<double>(lua_tonumber(state, -1)) : 0.0;
			lua_pop(state, 1);

			if (!isNumber || !std::isfinite(value))
			{
				error = std::format("{}[{}] is not a finite number", p_name, index + 1);
				break;
			}

			p_values[index] = static_cast<float>(value);
		}

		lua_pop(state, 1);
		return error;
	}

	/**
	* Model(), or nil and why: one mesh from flat arrays (Positions and Indices required, Normals, TexCoords, Tangents
	* and Bitangents optional) or from a MeshData, registered under the path or replacing the meshes of the model made
	* there before
	*/
	Results CreateModel(sol::this_state p_state, const sol::object& p_path, const sol::object& p_geometry, const sol::object& p_materialName)
	{
		using namespace OvRendering;
		using OvMaths::FVector3;

		const auto failure = [&p_state](const std::string& p_error) -> Results {
			return { sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, p_error) };
		};

		if (p_path.get_type() != sol::type::string || p_path.as<std::string>().empty())
		{
			return failure("the path must be a non-empty string");
		}

		if (p_materialName.get_type() != sol::type::lua_nil && p_materialName.get_type() != sol::type::string)
		{
			return failure("the material name must be a string");
		}

		const std::string materialName = p_materialName.get_type() == sol::type::string ? p_materialName.as<std::string>() : "Material";

		const auto registered = [&](Resources::Mesh* p_mesh) -> Results {
			auto* model = OVSERVICE(OvCore::ResourceManagement::ModelManager).CreateFromGeometry(p_path.as<std::string>(), { p_mesh }, { materialName });

			if (!model)
			{
				delete p_mesh;
				return failure("a model loaded from a file already has this path");
			}

			return { sol::make_object(p_state, model), sol::make_object(p_state, sol::lua_nil) };
		};

		if (p_geometry.is<OvCore::Helpers::MeshData>())
		{
			const auto& data = p_geometry.as<const OvCore::Helpers::MeshData&>();

			if (data.vertices.empty() || data.indices.empty())
			{
				return failure("the mesh data is empty");
			}

			return registered(new Resources::Mesh(data.vertices, data.indices, 0));
		}

		if (p_geometry.get_type() != sol::type::table)
		{
			return failure("the geometry must be a table or a MeshData");
		}

		const sol::table geometry = p_geometry.as<sol::table>();
		std::vector<float> positions, indexValues, normals, texCoords, tangents, bitangents;

		if (auto error = ReadNumbers(geometry, "Positions", 3, 0, positions))
		{
			return failure(*error);
		}

		if (auto error = ReadNumbers(geometry, "Indices", 3, 0, indexValues))
		{
			return failure(*error);
		}

		if (positions.empty() || indexValues.empty())
		{
			return failure("Positions and Indices are required");
		}

		const size_t vertexCount = positions.size() / 3;

		if (vertexCount > std::numeric_limits<uint32_t>::max())
		{
			return failure("too many vertices");
		}

		for (const auto& [name, valuesPerVertex, values] : {
			std::tuple{ "Normals", size_t{ 3 }, &normals },
			std::tuple{ "TexCoords", size_t{ 2 }, &texCoords },
			std::tuple{ "Tangents", size_t{ 3 }, &tangents },
			std::tuple{ "Bitangents", size_t{ 3 }, &bitangents }
		})
		{
			if (auto error = ReadNumbers(geometry, name, valuesPerVertex, vertexCount, *values))
			{
				return failure(*error);
			}
		}

		std::vector<uint32_t> indices(indexValues.size());

		for (size_t index = 0; index < indexValues.size(); ++index)
		{
			const float value = indexValues[index];
			if (value < 0.0f || value != std::floor(value) || value >= static_cast<float>(vertexCount))
			{
				return failure(std::format("Indices[{}] is not the index of a vertex (from 0 to {})", index + 1, vertexCount - 1));
			}

			indices[index] = static_cast<uint32_t>(value);
		}

		std::vector<Geometry::Vertex> vertices(vertexCount, Geometry::Vertex{});

		for (size_t vertex = 0; vertex < vertexCount; ++vertex)
		{
			std::copy_n(&positions[vertex * 3], 3, vertices[vertex].position);

			if (!normals.empty())
			{
				std::copy_n(&normals[vertex * 3], 3, vertices[vertex].normals);
			}

			if (!texCoords.empty())
			{
				std::copy_n(&texCoords[vertex * 2], 2, vertices[vertex].texCoords);
			}

			if (!tangents.empty())
			{
				std::copy_n(&tangents[vertex * 3], 3, vertices[vertex].tangent);
			}

			if (!bitangents.empty())
			{
				std::copy_n(&bitangents[vertex * 3], 3, vertices[vertex].bitangent);
			}
		}

		// Missing normals are smoothed: each vertex takes the sum of its triangles' normals, weighted by their area
		if (normals.empty())
		{
			std::vector<FVector3> sums(vertexCount, FVector3::Zero);

			for (size_t index = 0; index + 2 < indices.size(); index += 3)
			{
				const auto position = [&vertices](uint32_t p_vertex) {
					const auto& vertex = vertices[p_vertex].position;
					return FVector3{ vertex[0], vertex[1], vertex[2] };
				};

				const FVector3 a = position(indices[index]);
				const FVector3 normal = FVector3::Cross(position(indices[index + 1]) - a, position(indices[index + 2]) - a);

				for (size_t corner = 0; corner < 3; ++corner)
				{
					sums[indices[index + corner]] += normal;
				}
			}

			for (size_t vertex = 0; vertex < vertexCount; ++vertex)
			{
				const float length = FVector3::Length(sums[vertex]);
				const FVector3 normal = length > 0.0f ? sums[vertex] / length : FVector3::Up;
				vertices[vertex].normals[0] = normal.x;
				vertices[vertex].normals[1] = normal.y;
				vertices[vertex].normals[2] = normal.z;
			}
		}

		return registered(new Resources::Mesh(vertices, indices, 0));
	}

	/**
	* A whole number given by a script, or nothing for a value of another kind
	*/
	std::optional<int64_t> WholeNumber(const sol::object& p_value)
	{
		if (p_value.get_type() != sol::type::number)
		{
			return std::nullopt;
		}

		const double number = p_value.as<double>();

		if (!std::isfinite(number) || std::floor(number) != number || std::abs(number) > 9.0e15)
		{
			return std::nullopt;
		}

		return static_cast<int64_t>(number);
	}

	/**
	* Resources.CreateTexture's options, or why they are refused: Filter ("Linear" or "Nearest"), Wrap ("Clamp" or
	* "Repeat"), Mipmaps (a boolean) and Format ("RGBA", "Red" or "HDR"), each optional, and no other field
	*/
	std::optional<std::string> ReadTextureOptions(const sol::object& p_options, OvCore::ResourceManagement::TextureManager::PixelTextureOptions& p_read)
	{
		if (p_options.get_type() == sol::type::lua_nil)
		{
			return std::nullopt;
		}

		if (p_options.get_type() != sol::type::table)
		{
			return "the options must be a table";
		}

		// One of two names: false for the first, the default, true for the second
		const auto choose = [](const sol::object& p_value, std::string_view p_field, std::string_view p_first, std::string_view p_second, bool& p_isSecond) -> std::optional<std::string>
		{
			const std::string name = p_value.get_type() == sol::type::string ? p_value.as<std::string>() : std::string{};

			if (name != p_first && name != p_second)
			{
				return std::format("{} must be \"{}\" or \"{}\"", p_field, p_first, p_second);
			}

			p_isSecond = name == p_second;
			return std::nullopt;
		};

		for (const auto& [key, value] : p_options.as<sol::table>())
		{
			const std::string field = key.get_type() == sol::type::string ? key.as<std::string>() : std::string{};
			std::optional<std::string> error;

			if (field == "Filter")
			{
				error = choose(value, field, "Linear", "Nearest", p_read.nearest);
			}
			else if (field == "Wrap")
			{
				error = choose(value, field, "Clamp", "Repeat", p_read.repeat);
			}
			else if (field == "Format")
			{
				using enum OvCore::ResourceManagement::TextureManager::EPixelFormat;
				const std::string name = value.get_type() == sol::type::string ? value.as<std::string>() : std::string{};

				if (name == "RGBA" || name == "Red" || name == "HDR")
				{
					p_read.format = name == "RGBA" ? RGBA : name == "Red" ? RED : HDR;
				}
				else
				{
					error = "Format must be \"RGBA\", \"Red\" or \"HDR\"";
				}
			}
			else if (field == "Mipmaps")
			{
				if (value.get_type() == sol::type::boolean)
				{
					p_read.mipmaps = value.as<bool>();
				}
				else
				{
					error = "Mipmaps must be a boolean";
				}
			}
			else
			{
				error = field.empty() ?
					std::string{ "the options are named fields (Filter, Wrap, Mipmaps, Format)" } :
					std::format("the options have no field '{}' (Filter, Wrap, Mipmaps, Format)", field);
			}

			if (error)
			{
				return error;
			}
		}

		return std::nullopt;
	}

	/**
	* The text, or nil and why: a file of the project's assets, or of the engine's with ":" in front
	*/
	Results GetTextAsset(sol::this_state p_state, const std::string& p_path)
	{
		std::string error;
		const auto text = OVSERVICE(OvCore::Scripting::ScriptEngine).ReadText(p_path, error);

		if (!text.has_value())
		{
			return { sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, error) };
		}

		return { sol::make_object(p_state, *text), sol::make_object(p_state, sol::lua_nil) };
	}

	/**
	* Texture(), or nil and why: a texture of black and opaque pixels registered under the path, which needs no file,
	* its pixels written by Texture:SetPixels, or drawn by a camera (Camera:SetTargetTexture); or the texture made there
	* before, made again at the new size
	*/
	Results CreateTexture(sol::this_state p_state, const sol::object& p_path, const sol::object& p_width, const sol::object& p_height, const sol::object& p_options)
	{
		using OvCore::ResourceManagement::TextureManager;

		const auto failure = [&p_state](const std::string& p_error) -> Results {
			return { sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, p_error) };
		};

		if (p_path.get_type() != sol::type::string || p_path.as<std::string>().empty())
		{
			return failure("the path must be a non-empty string");
		}

		const auto width = WholeNumber(p_width);
		const auto height = WholeNumber(p_height);

		if (!width || !height)
		{
			return failure("the width and the height must be whole numbers");
		}

		if (auto error = TextureManager::CheckPixelTextureSize(*width, *height))
		{
			return failure(*error);
		}

		TextureManager::PixelTextureOptions options;

		if (auto error = ReadTextureOptions(p_options, options))
		{
			return failure(*error);
		}

		auto* texture = OVSERVICE(TextureManager).CreateFromPixels(p_path.as<std::string>(), *width, *height, options);

		if (!texture)
		{
			return failure("a texture loaded from a file already has this path");
		}

		return { sol::make_object(p_state, texture), sol::make_object(p_state, sol::lua_nil) };
	}

	/**
	* Texture:SetPixels: true once the region is written; false, with a warning, for a texture loaded from a file, a
	* region out of the texture, or bytes of another count than the region's pixels
	*/
	bool SetTexturePixels(
		OvRendering::Resources::Texture& p_texture,
		const sol::object& p_x,
		const sol::object& p_y,
		const sol::object& p_width,
		const sol::object& p_height,
		const sol::object& p_bytes
	)
	{
		const auto refuse = [&p_texture](const std::string& p_why)
		{
			OVLOG_WARNING(std::format("Texture:SetPixels: {}: {}", p_texture.path.empty() ? "a texture" : p_texture.path, p_why));
			return false;
		};

		const auto x = WholeNumber(p_x);
		const auto y = WholeNumber(p_y);
		const auto width = WholeNumber(p_width);
		const auto height = WholeNumber(p_height);

		if (!x || !y || !width || !height)
		{
			return refuse("the region's x, y, width and height must be whole numbers");
		}

		if (p_bytes.get_type() != sol::type::string)
		{
			return refuse("the pixels must be a string of bytes");
		}

		// The bytes are read where Lua keeps them, without a copy
		const auto bytes = p_bytes.as<std::string_view>();

		if (auto error = OVSERVICE(OvCore::ResourceManagement::TextureManager).WritePixels(
			p_texture, *x, *y, *width, *height, reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()))
		{
			return refuse(*error);
		}

		return true;
	}

	/**
	* Texture:GetPixels: the bytes of a region, or nil and why: a texture loaded from a file, or a region out of the texture
	*/
	Results GetTexturePixels(
		sol::this_state p_state,
		OvRendering::Resources::Texture& p_texture,
		const sol::object& p_x,
		const sol::object& p_y,
		const sol::object& p_width,
		const sol::object& p_height
	)
	{
		const auto x = WholeNumber(p_x);
		const auto y = WholeNumber(p_y);
		const auto width = WholeNumber(p_width);
		const auto height = WholeNumber(p_height);

		std::string pixels;

		const auto error = x && y && width && height ?
			OVSERVICE(OvCore::ResourceManagement::TextureManager).ReadPixels(p_texture, *x, *y, *width, *height, pixels) :
			std::optional<std::string>{ "the region's x, y, width and height must be whole numbers" };

		if (error)
		{
			return { sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, *error) };
		}

		return { sol::make_object(p_state, pixels), sol::make_object(p_state, sol::lua_nil) };
	}
}

namespace
{
	/**
	* Returns the physical object a script hands to a function, and raises when it is none: sol reads the handle of a
	* component without looking at what it holds
	* @param p_function
	* @param p_value
	*/
	OvCore::ECS::Components::CPhysicalObject& ReadPhysicalObject(std::string_view p_function, const sol::stack_object& p_value)
	{
		const auto* handle = OvCore::Scripting::GetComponentHandle(p_value.lua_state(), p_value.stack_index());
		auto* object = handle ? dynamic_cast<OvCore::ECS::Components::CPhysicalObject*>(&handle->Resolve()) : nullptr;

		if (!object)
		{
			throw std::runtime_error(std::format("{}: a physical object or a character controller is expected", p_function));
		}

		return *object;
	}

	// The type of the uniform a material's property stands for, as its shader declares it, or nothing without a shader
	std::optional<baregl::types::EUniformType> UniformTypeOf(OvCore::Resources::Material& p_material, const std::string& p_name)
	{
		if (const auto* shader = p_material.GetShader())
		{
			for (const auto& featureVariants : shader->GetVariants() | std::views::values)
			{
				for (const auto& program : featureVariants | std::views::values)
				{
					if (const auto uniform = program->GetUniformInfo(p_name))
					{
						return uniform->get().type;
					}
				}
			}
		}

		return std::nullopt;
	}

	// The kind of value a material property holds, as a script is told it
	const char* MaterialPropertyKind(const OvRendering::Data::MaterialPropertyType& p_value)
	{
		return std::visit([](const auto& p_held) -> const char*
		{
			using T = std::decay_t<decltype(p_held)>;
			if constexpr (std::is_same_v<T, bool>) return "a boolean";
			else if constexpr (std::is_same_v<T, int>) return "a whole number";
			else if constexpr (std::is_same_v<T, float>) return "a number";
			else if constexpr (std::is_same_v<T, OvMaths::FVector2>) return "a Vector2";
			else if constexpr (std::is_same_v<T, OvMaths::FVector3>) return "a Vector3";
			else if constexpr (std::is_same_v<T, OvMaths::FVector4>) return "a Vector4";
			else if constexpr (std::is_same_v<T, OvMaths::FMatrix3>) return "a Matrix3";
			else if constexpr (std::is_same_v<T, OvMaths::FMatrix4>) return "a Matrix4";
			else if constexpr (std::is_same_v<T, OvRendering::Resources::Texture*> || std::is_same_v<T, baregl::Texture*>) return "a Texture";
			else return "nothing a script can set";
		}, p_value);
	}

	// Material:Get: a boolean, a number, a vector, a matrix or a Texture; nil for no texture, a texture the engine made
	// for itself, or a name it has no property of. Read
	// from the material's properties, not with GetProperty, which asserts against a material whose shader did not load
	sol::object GetMaterialProperty(const OvCore::Resources::Material& p_material, const std::string& p_name, sol::this_state p_state)
	{
		const auto& properties = p_material.GetProperties();
		const auto property = properties.find(p_name);

		if (property == properties.end())
		{
			return sol::lua_nil;
		}

		return std::visit([&p_state](const auto& p_held) -> sol::object
		{
			using T = std::decay_t<decltype(p_held)>;
			if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, int> || std::is_same_v<T, float> ||
				std::is_same_v<T, OvMaths::FVector2> || std::is_same_v<T, OvMaths::FVector3> || std::is_same_v<T, OvMaths::FVector4> ||
				std::is_same_v<T, OvMaths::FMatrix3> || std::is_same_v<T, OvMaths::FMatrix4>)
			{
				return sol::make_object(p_state, p_held);
			}
			else if constexpr (std::is_same_v<T, OvRendering::Resources::Texture*>)
			{
				if (p_held)
				{
					return sol::make_object(p_state, p_held);
				}

				return sol::lua_nil;
			}
			else
			{
				return sol::lua_nil;
			}
		}, property->second.value);
	}

	// Material:Set: the value, of the property's own kind, for every renderer drawing with the material (a Texture for a
	// sampler2D); false, with a warning, for a name it has no property of, a value of another kind, or a cube map
	bool SetMaterialProperty(OvCore::Resources::Material& p_material, const std::string& p_name, const sol::object& p_value)
	{
		auto& properties = p_material.GetProperties();
		const auto found = properties.find(p_name);

		if (found == properties.end())
		{
			OVLOG_WARNING(std::format("Material:Set: {} has no property '{}'", p_material.path.empty() ? "the material" : p_material.path, p_name));
			return false;
		}

		const bool texture =
			std::holds_alternative<OvRendering::Resources::Texture*>(found->second.value) ||
			std::holds_alternative<baregl::Texture*>(found->second.value);

		if (texture && UniformTypeOf(p_material, p_name) == baregl::types::EUniformType::SAMPLER_CUBE)
		{
			OVLOG_WARNING(std::format("Material:Set: '{}' of {} takes a cube map, which a script cannot set", p_name, p_material.path.empty() ? "the material" : p_material.path));
			return false;
		}

		const auto converted = std::visit([&p_value](const auto& p_held) -> std::optional<OvRendering::Data::MaterialPropertyType>
		{
			using T = std::decay_t<decltype(p_held)>;
			if constexpr (std::is_same_v<T, bool>)
			{
				if (p_value.get_type() == sol::type::boolean) return p_value.as<bool>();
			}
			else if constexpr (std::is_same_v<T, int>)
			{
				if (p_value.get_type() == sol::type::number)
				{
					const double number = p_value.as<double>();
					if (std::floor(number) == number && std::abs(number) <= static_cast<double>(std::numeric_limits<int>::max()))
						return static_cast<int>(number);
				}
			}
			else if constexpr (std::is_same_v<T, float>)
			{
				if (p_value.get_type() == sol::type::number) return static_cast<float>(p_value.as<double>());
			}
			else if constexpr (std::is_same_v<T, OvMaths::FVector2> || std::is_same_v<T, OvMaths::FVector3> || std::is_same_v<T, OvMaths::FVector4> ||
				std::is_same_v<T, OvMaths::FMatrix3> || std::is_same_v<T, OvMaths::FMatrix4>)
			{
				if (p_value.is<T>()) return p_value.as<T>();
			}
			else if constexpr (std::is_same_v<T, OvRendering::Resources::Texture*> || std::is_same_v<T, baregl::Texture*>)
			{
				// A nil passes as a null pointer: only a texture itself is taken
				if (p_value.get_type() == sol::type::userdata && p_value.is<OvRendering::Resources::Texture*>())
				{
					return p_value.as<OvRendering::Resources::Texture*>();
				}
			}

			return std::nullopt;
		}, found->second.value);

		if (!converted.has_value())
		{
			OVLOG_WARNING(std::format("Material:Set: '{}' of {} takes {}", p_name, p_material.path.empty() ? "the material" : p_material.path, MaterialPropertyKind(found->second.value)));
			return false;
		}

		OvCore::Resources::MaterialEdits::Record(p_material, p_name);
		p_material.TrySetProperty(p_name, converted.value());
		return true;
	}
}

void BindLuaGlobal(sol::state& p_luaState)
{
	using namespace OvWindowing;
	using namespace OvWindowing::Inputs;
	using namespace OvMaths;
	using namespace OvCore::Scripting;
	using namespace OvCore::ECS;
	using namespace OvCore::SceneSystem;
	using namespace OvCore::ResourceManagement;

	// Asset reference type, used in script local tables to declare asset properties.
	// The inspector renders an asset picker for any field initialised with one of the
	// factory functions below (Model(), Texture(), Shader(), Material(), Sound(), Prefab()).
	// An asset reference is made by Model(), Texture()... and filled by the engine
	p_luaState.new_usertype<AssetRef>("AssetRef",
		sol::no_constructor,
		"path", &AssetRef::path
	);

	using EFT = OvTools::Utils::PathParser::EFileType;
	p_luaState["Model"]    = []() { return AssetRef{EFT::MODEL,    ""}; };
	// Texture() makes an asset reference too; a texture itself, from Resources.GetTexture or Resources.CreateTexture,
	// tells its size, and one a script made has its pixels written by it
	p_luaState.new_usertype<OvRendering::Resources::Texture>("Texture",
		sol::call_constructor, sol::factories([]() { return AssetRef{EFT::TEXTURE, ""}; }),
		"GetPath", [](OvRendering::Resources::Texture& p_this) { return p_this.path; },
		"GetWidth", [](OvRendering::Resources::Texture& p_this) { return p_this.GetTexture().GetDesc().width; },
		"GetHeight", [](OvRendering::Resources::Texture& p_this) { return p_this.GetTexture().GetDesc().height; },
		"SetPixels", &SetTexturePixels,
		"GetPixels", &GetTexturePixels
	);
	p_luaState["Shader"]   = []() { return AssetRef{EFT::SHADER,   ""}; };
	// Material() makes an asset reference too; a material itself, from Resources.GetMaterial, has its properties read
	// and written by a script: a change is the material's own, for every renderer drawing with it, and the editor gives
	// them back when the game it plays stops (OvCore::Resources::MaterialEdits)
	p_luaState.new_usertype<OvCore::Resources::Material>("Material",
		sol::call_constructor, sol::factories([]() { return AssetRef{EFT::MATERIAL, ""}; }),
		"GetPath", [](const OvCore::Resources::Material& p_this) { return p_this.path; },
		"HasProperty", [](const OvCore::Resources::Material& p_this, const std::string& p_name) { return p_this.GetProperties().contains(p_name); },
		"Get", &GetMaterialProperty,
		"Set", &SetMaterialProperty
	);
	// Sound() makes an asset reference too; a sound itself, from Resources.GetSound, tells its length and whether it is
	// streamed
	p_luaState.new_usertype<OvAudio::Resources::Sound>("Sound",
		sol::call_constructor, sol::factories([]() { return AssetRef{EFT::SOUND, ""}; }),
		"GetPath", [](const OvAudio::Resources::Sound& p_this) { return p_this.path; },
		"GetLength", &OvAudio::Resources::Sound::GetLength,
		"IsStreamed", &OvAudio::Resources::Sound::IsStreamed
	);
	p_luaState["Prefab"]   = []() { return AssetRef{EFT::PREFAB,   ""}; };

	// Colours, enumerations and lists are declared the same way: Color(r, g, b[, a]), Enum({ "A", "B" }[, "A"]) and
	// List("number" | "string" | "bool"[, { ... }]). The script receives a Vector4, the chosen name and a plain table
	p_luaState.new_usertype<ColorValue>("ColorProperty", sol::no_constructor);
	p_luaState.new_usertype<EnumValue>("EnumProperty", sol::no_constructor);
	p_luaState.new_usertype<ListValue>("ListProperty", sol::no_constructor);

	p_luaState["Color"] = [](sol::optional<float> p_r, sol::optional<float> p_g, sol::optional<float> p_b, sol::optional<float> p_a)
	{
		return ColorValue{ { p_r.value_or(1.0f), p_g.value_or(1.0f), p_b.value_or(1.0f), p_a.value_or(1.0f) } };
	};

	p_luaState["Enum"] = [](sol::table p_choices, sol::optional<std::string> p_default)
	{
		EnumValue property;

		for (size_t index = 1; index <= p_choices.size(); ++index)
		{
			if (const auto choice = p_choices.get<sol::optional<std::string>>(index))
				property.choices.push_back(*choice);
		}

		if (property.choices.empty())
			throw std::runtime_error("Enum: give at least one choice, as a list of strings");

		const bool knownDefault = p_default && std::find(property.choices.begin(), property.choices.end(), *p_default) != property.choices.end();
		if (p_default && !knownDefault)
			throw std::runtime_error(std::format("Enum: \"{}\" is not one of the choices", *p_default));

		property.value = knownDefault ? *p_default : property.choices.front();
		return property;
	};

	p_luaState["List"] = [](const std::string& p_itemType, sol::optional<sol::table> p_items)
	{
		const auto itemType = ListValue::ParseItemType(p_itemType);
		if (!itemType)
			throw std::runtime_error(std::format("List: \"{}\" is no item type (number, string or bool)", p_itemType));

		ListValue property{ *itemType, {} };

		for (size_t index = 1; p_items && index <= p_items->size(); ++index)
		{
			const sol::object item = (*p_items)[index];
			const std::string text = item.is<bool>() ? (item.as<bool>() ? "true" : "false") : item.is<double>() ? std::format("{}", item.as<double>()) : item.is<std::string>() ? item.as<std::string>() : std::string{};

			const auto normalized = ListValue::NormalizeItem(*itemType, text);
			if (!normalized || (item.get_type() == sol::type::boolean) != (*itemType == ListValue::EItemType::BOOL))
				throw std::runtime_error(std::format("List: item {} is not a {}", index, p_itemType));

			property.items.push_back(*normalized);
		}

		return property;
	};

	// A scene, a hit and a ray's result come from the engine only: no script makes one
	p_luaState.new_usertype<Scene>("Scene",
		sol::no_constructor,
		"FindActorByName", [](Scene& s, const std::string& name) -> std::optional<ActorRef> {
			if (auto* actor = s.FindActorByName(name))
				return ActorRef{actor->GetGUID()};
			return std::nullopt;
		},
		"GetMainCamera", [](Scene& s) { return s.FindMainCamera(); },
		"FindActorByTag", [](Scene& s, const std::string& tag) -> std::optional<ActorRef> {
			if (auto* actor = s.FindActorByTag(tag))
				return ActorRef{actor->GetGUID()};
			return std::nullopt;
		},
		"FindActorsByName", [](Scene& s, const std::string& name) {
			std::vector<ActorRef> result;
			for (auto& actor : s.FindActorsByName(name))
				result.push_back(ActorRef{actor.get().GetGUID()});
			return sol::as_table(std::move(result));
		},
		"FindActorsByTag", [](Scene& s, const std::string& tag) {
			std::vector<ActorRef> result;
			for (auto& actor : s.FindActorsByTag(tag))
				result.push_back(ActorRef{actor.get().GetGUID()});
			return sol::as_table(std::move(result));
		},
		"CreateActor", sol::overload(
			[](Scene& s) -> ActorRef {
				auto& actor = s.CreateActor();
				return ActorRef{actor.GetGUID()};
			},
			[](Scene& s, const std::string& name, const std::string& tag) -> ActorRef {
				auto& actor = s.CreateActor(name, tag);
				return ActorRef{actor.GetGUID()};
			}
		),
		"InstantiatePrefab", sol::overload(
			[](Scene& s, const AssetRef& prefab) -> std::optional<ActorRef> {
				if (auto* actor = s.InstantiatePrefab(prefab.path))
					return ActorRef{actor->GetGUID()};
				return std::nullopt;
			},
			[](Scene& s, const AssetRef& prefab, ActorRef& parent) -> std::optional<ActorRef> {
				if (auto* actor = s.InstantiatePrefab(prefab.path, parent.Resolve()))
					return ActorRef{actor->GetGUID()};
				return std::nullopt;
			}
		)
	);

	

	p_luaState.new_enum<EKey>("Key", {
		{"UNKNOWN",			EKey::KEY_UNKNOWN},
		{"SPACE",			EKey::KEY_SPACE},
		{"APOSTROPHE",		EKey::KEY_APOSTROPHE},
		{"COMMA",			EKey::KEY_COMMA},
		{"MINUS",			EKey::KEY_MINUS},
		{"PERIOD",			EKey::KEY_PERIOD},
		{"SLASH",			EKey::KEY_SLASH},
		{"ALPHA_0",			EKey::KEY_0},
		{"ALPHA_1",			EKey::KEY_1},
		{"ALPHA_2",			EKey::KEY_2},
		{"ALPHA_3",			EKey::KEY_3},
		{"ALPHA_4",			EKey::KEY_4},
		{"ALPHA_5",			EKey::KEY_5},
		{"ALPHA_6",			EKey::KEY_6},
		{"ALPHA_7",			EKey::KEY_7},
		{"ALPHA_8",			EKey::KEY_8},
		{"ALPHA_9",			EKey::KEY_9},
		{"SEMICOLON",		EKey::KEY_SEMICOLON},
		{"EQUAL",			EKey::KEY_EQUAL},
		{"A",				EKey::KEY_A},
		{"B",				EKey::KEY_B},
		{"C",				EKey::KEY_C},
		{"D",				EKey::KEY_D},
		{"E",				EKey::KEY_E},
		{"F",				EKey::KEY_F},
		{"G",				EKey::KEY_G},
		{"H",				EKey::KEY_H},
		{"I",				EKey::KEY_I},
		{"J",				EKey::KEY_J},
		{"K",				EKey::KEY_K},
		{"L",				EKey::KEY_L},
		{"M",				EKey::KEY_M},
		{"N",				EKey::KEY_N},
		{"O",				EKey::KEY_O},
		{"P",				EKey::KEY_P},
		{"Q",				EKey::KEY_Q},
		{"R",				EKey::KEY_R},
		{"S",				EKey::KEY_S},
		{"T",				EKey::KEY_T},
		{"U",				EKey::KEY_U},
		{"V",				EKey::KEY_V},
		{"W",				EKey::KEY_W},
		{"X",				EKey::KEY_X},
		{"Y",				EKey::KEY_Y},
		{"Z",				EKey::KEY_Z},
		{"LEFT_BRACKET",	EKey::KEY_LEFT_BRACKET},
		{"BACKSLASH",		EKey::KEY_BACKSLASH},
		{"RIGHT_BRACKET",	EKey::KEY_RIGHT_BRACKET},
		{"GRAVE_ACCENT",	EKey::KEY_GRAVE_ACCENT},
		{"WORLD_1",			EKey::KEY_WORLD_1},
		{"WORLD_2",			EKey::KEY_WORLD_2},
		{"ESCAPE",			EKey::KEY_ESCAPE},
		{"ENTER",			EKey::KEY_ENTER},
		{"TAB",				EKey::KEY_TAB},
		{"BACKSPACE",		EKey::KEY_BACKSPACE},
		{"INSERT",			EKey::KEY_INSERT},
		{"DELETE",			EKey::KEY_DELETE},
		{"RIGHT",			EKey::KEY_RIGHT},
		{"LEFT",			EKey::KEY_LEFT},
		{"DOWN",			EKey::KEY_DOWN},
		{"UP",				EKey::KEY_UP},
		{"PAGE_UP",			EKey::KEY_PAGE_UP},
		{"PAGE_DOWN",		EKey::KEY_PAGE_DOWN},
		{"HOME",			EKey::KEY_HOME},
		{"END",				EKey::KEY_END},
		{"CAPS_LOCK",		EKey::KEY_CAPS_LOCK},
		{"SCROLL_LOCK",		EKey::KEY_SCROLL_LOCK},
		{"NUM_LOCK",		EKey::KEY_NUM_LOCK},
		{"PRINT_SCREEN",	EKey::KEY_PRINT_SCREEN},
		{"PAUSE",			EKey::KEY_PAUSE},
		{"F1",				EKey::KEY_F1},
		{"F2",				EKey::KEY_F2},
		{"F3",				EKey::KEY_F3},
		{"F4",				EKey::KEY_F4},
		{"F5",				EKey::KEY_F5},
		{"F6",				EKey::KEY_F6},
		{"F7",				EKey::KEY_F7},
		{"F8",				EKey::KEY_F8},
		{"F9",				EKey::KEY_F9},
		{"F10",				EKey::KEY_F10},
		{"F11",				EKey::KEY_F11},
		{"F12",				EKey::KEY_F12},
		{"F13",				EKey::KEY_F13},
		{"F14",				EKey::KEY_F14},
		{"F15",				EKey::KEY_F15},
		{"F16",				EKey::KEY_F16},
		{"F17",				EKey::KEY_F17},
		{"F18",				EKey::KEY_F18},
		{"F19",				EKey::KEY_F19},
		{"F20",				EKey::KEY_F20},
		{"F21",				EKey::KEY_F21},
		{"F22",				EKey::KEY_F22},
		{"F23",				EKey::KEY_F23},
		{"F24",				EKey::KEY_F24},
		{"F25",				EKey::KEY_F25},
		{"KP_0",			EKey::KEY_KP_0},
		{"KP_1",			EKey::KEY_KP_1},
		{"KP_2",			EKey::KEY_KP_2},
		{"KP_3",			EKey::KEY_KP_3},
		{"KP_4",			EKey::KEY_KP_4},
		{"KP_5",			EKey::KEY_KP_5},
		{"KP_6",			EKey::KEY_KP_6},
		{"KP_7",			EKey::KEY_KP_7},
		{"KP_8",			EKey::KEY_KP_8},
		{"KP_9",			EKey::KEY_KP_9},
		{"KP_DECIMAL",		EKey::KEY_KP_DECIMAL},
		{"KP_DIVIDE",		EKey::KEY_KP_DIVIDE},
		{"KP_MULTIPLY",		EKey::KEY_KP_MULTIPLY},
		{"KP_SUBTRACT",		EKey::KEY_KP_SUBTRACT},
		{"KP_ADD",			EKey::KEY_KP_ADD},
		{"KP_ENTER",		EKey::KEY_KP_ENTER},
		{"KP_EQUAL",		EKey::KEY_KP_EQUAL},
		{"LEFT_SHIFT",		EKey::KEY_LEFT_SHIFT},
		{"LEFT_CONTROL",	EKey::KEY_LEFT_CONTROL},
		{"LEFT_ALT",		EKey::KEY_LEFT_ALT},
		{"LEFT_SUPER",		EKey::KEY_LEFT_SUPER},
		{"RIGHT_SHIFT",		EKey::KEY_RIGHT_SHIFT},
		{"RIGHT_CONTROL",	EKey::KEY_RIGHT_CONTROL},
		{"RIGHT_ALT",		EKey::KEY_RIGHT_ALT},
		{"RIGHT_SUPER",		EKey::KEY_RIGHT_SUPER},
		{"MENU",			EKey::KEY_MENU}
	});

	p_luaState.new_enum<EMouseButton>("MouseButton", {
		{"BUTTON_1",		EMouseButton::MOUSE_BUTTON_1},
		{"BUTTON_2",		EMouseButton::MOUSE_BUTTON_2},
		{"BUTTON_3",		EMouseButton::MOUSE_BUTTON_3},
		{"BUTTON_4",		EMouseButton::MOUSE_BUTTON_4},
		{"BUTTON_5",		EMouseButton::MOUSE_BUTTON_5},
		{"BUTTON_6",		EMouseButton::MOUSE_BUTTON_6},
		{"BUTTON_7",		EMouseButton::MOUSE_BUTTON_7},
		{"BUTTON_8",		EMouseButton::MOUSE_BUTTON_8},
		{"BUTTON_LEFT",		EMouseButton::MOUSE_BUTTON_LEFT},
		{"BUTTON_RIGHT",	EMouseButton::MOUSE_BUTTON_RIGHT},
		{"BUTTON_MIDDLE",	EMouseButton::MOUSE_BUTTON_MIDDLE},
	});

	p_luaState.new_enum<EGamepadButton>("GamepadButton", {
		{"A",				EGamepadButton::GAMEPAD_BUTTON_A},
		{"B",				EGamepadButton::GAMEPAD_BUTTON_B},
		{"X",				EGamepadButton::GAMEPAD_BUTTON_X},
		{"Y",				EGamepadButton::GAMEPAD_BUTTON_Y},
		{"LEFT_BUMPER",		EGamepadButton::GAMEPAD_BUTTON_LEFT_BUMPER},
		{"RIGHT_BUMPER",	EGamepadButton::GAMEPAD_BUTTON_RIGHT_BUMPER},
		{"BACK",			EGamepadButton::GAMEPAD_BUTTON_BACK},
		{"START",			EGamepadButton::GAMEPAD_BUTTON_START},
		{"GUIDE",			EGamepadButton::GAMEPAD_BUTTON_GUIDE},
		{"LEFT_THUMB",		EGamepadButton::GAMEPAD_BUTTON_LEFT_THUMB},
		{"RIGHT_THUMB",		EGamepadButton::GAMEPAD_BUTTON_RIGHT_THUMB},
		{"DPAD_UP",			EGamepadButton::GAMEPAD_BUTTON_DPAD_UP},
		{"DPAD_RIGHT",		EGamepadButton::GAMEPAD_BUTTON_DPAD_RIGHT},
		{"DPAD_DOWN",		EGamepadButton::GAMEPAD_BUTTON_DPAD_DOWN},
		{"DPAD_LEFT",		EGamepadButton::GAMEPAD_BUTTON_DPAD_LEFT},
	});

	p_luaState.new_enum<EGamepadAxis>("GamepadAxis", {
		{"LEFT_X",			EGamepadAxis::GAMEPAD_AXIS_LEFT_X},
		{"LEFT_Y",			EGamepadAxis::GAMEPAD_AXIS_LEFT_Y},
		{"RIGHT_X",			EGamepadAxis::GAMEPAD_AXIS_RIGHT_X},
		{"RIGHT_Y",			EGamepadAxis::GAMEPAD_AXIS_RIGHT_Y},
		{"LEFT_TRIGGER",	EGamepadAxis::GAMEPAD_AXIS_LEFT_TRIGGER},
		{"RIGHT_TRIGGER",	EGamepadAxis::GAMEPAD_AXIS_RIGHT_TRIGGER},
	});

	p_luaState.new_enum<Cursor::ECursorShape>("CursorShape", {
		{"ARROW",		Cursor::ECursorShape::ARROW},
		{"IBEAM",		Cursor::ECursorShape::IBEAM},
		{"CROSSHAIR",	Cursor::ECursorShape::CROSSHAIR},
		{"HAND",		Cursor::ECursorShape::HAND},
		{"HRESIZE",		Cursor::ECursorShape::HRESIZE},
		{"VRESIZE",		Cursor::ECursorShape::VRESIZE}
	});

	p_luaState.create_named_table("Debug",
		"Log", [](const std::string& p_message) { OVLOG(p_message); },
		"LogInfo", [](const std::string& p_message) { OVLOG_INFO(p_message); },
		"LogWarning", [](const std::string& p_message) { OVLOG_WARNING(p_message); },
		"LogError", [](const std::string& p_message) { OVLOG_ERROR(p_message); }
	);

	p_luaState.create_named_table("Inputs",
		"GetKeyDown", [](EKey p_key, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetKeyDown(p_key, p_includeConsumed.value_or(false)); },
		"GetKeyUp", [](EKey p_key, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetKeyUp(p_key, p_includeConsumed.value_or(false)); },
		"GetKey", [](EKey p_key, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetKey(p_key, p_includeConsumed.value_or(false)); },
		"GetKeyName", [](EKey p_key) { return OVSERVICE(InputManager).GetKeyName(p_key); },
		"GetKeyRepeatCount", [](EKey p_key, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetKeyRepeatCount(p_key, p_includeConsumed.value_or(false)); },
		"GetTypedText", [](sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetTypedText(p_includeConsumed.value_or(false)); },
		"GetMouseButtonDown", [](EMouseButton p_button, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetMouseButtonDown(p_button, p_includeConsumed.value_or(false)); },
		"GetMouseButtonUp", [](EMouseButton p_button, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetMouseButtonUp(p_button, p_includeConsumed.value_or(false)); },
		"GetMouseButton", [](EMouseButton p_button, sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetMouseButton(p_button, p_includeConsumed.value_or(false)); },
		"GetMousePos", []() { return OvCore::Helpers::InputHelpers::GetMousePosition(); },
		"GetViewportSize", []() { return OvCore::Helpers::InputHelpers::GetViewportSize(); },
		"GetMouseScroll", [](sol::optional<bool> p_includeConsumed) { return OvCore::Helpers::InputHelpers::GetMouseScroll(p_includeConsumed.value_or(false)); },
		"LockMouse", []() { OvCore::Helpers::InputHelpers::SetMouseLocked(true); },
		"UnlockMouse", []() { OvCore::Helpers::InputHelpers::SetMouseLocked(false); },
		"SetCursorShape", [](Cursor::ECursorShape p_shape) { OvCore::Helpers::InputHelpers::SetCursorShape(p_shape); },
		"IsGamepadConnected", [](sol::optional<int> p_pad) { const auto pad = ResolveGamepad(p_pad); return pad && OvCore::Helpers::InputHelpers::IsGamepadConnected(*pad); },
		"GetGamepadName", [](sol::optional<int> p_pad) { const auto pad = ResolveGamepad(p_pad); return pad ? OvCore::Helpers::InputHelpers::GetGamepadName(*pad) : std::string{}; },
		"GetGamepadButton", [](EGamepadButton p_button, sol::optional<int> p_pad, sol::optional<bool> p_includeConsumed) { const auto pad = ResolveGamepad(p_pad); return pad && OvCore::Helpers::InputHelpers::GetGamepadButton(*pad, p_button, p_includeConsumed.value_or(false)); },
		"GetGamepadButtonDown", [](EGamepadButton p_button, sol::optional<int> p_pad, sol::optional<bool> p_includeConsumed) { const auto pad = ResolveGamepad(p_pad); return pad && OvCore::Helpers::InputHelpers::GetGamepadButtonDown(*pad, p_button, p_includeConsumed.value_or(false)); },
		"GetGamepadButtonUp", [](EGamepadButton p_button, sol::optional<int> p_pad, sol::optional<bool> p_includeConsumed) { const auto pad = ResolveGamepad(p_pad); return pad && OvCore::Helpers::InputHelpers::GetGamepadButtonUp(*pad, p_button, p_includeConsumed.value_or(false)); },
		"GetGamepadAxis", [](EGamepadAxis p_axis, sol::optional<int> p_pad, sol::optional<bool> p_includeConsumed) { const auto pad = ResolveGamepad(p_pad); return pad ? OvCore::Helpers::InputHelpers::GetGamepadAxis(*pad, p_axis, p_includeConsumed.value_or(false)) : 0.0f; },
		"SetGamepadDeadZone", [](float p_deadZone) { OvCore::Helpers::InputHelpers::SetGamepadDeadZone(p_deadZone); },
		"GetGamepadDeadZone", []() { return OvCore::Helpers::InputHelpers::GetGamepadDeadZone(); },
		"GetAction", [](const std::string& p_action) { return FindAction(p_action, "GetAction") && Actions().IsHeld(p_action); },
		"GetActionDown", [](const std::string& p_action) { return FindAction(p_action, "GetActionDown") && Actions().IsPressed(p_action); },
		"GetActionUp", [](const std::string& p_action) { return FindAction(p_action, "GetActionUp") && Actions().IsReleased(p_action); },
		"GetActionValue", [](const std::string& p_action) { return FindAction(p_action, "GetActionValue") ? Actions().GetValue(p_action) : 0.0f; },
		"GetActionNames", [](sol::this_state p_state) { return sol::as_table(Actions().GetActionNames()); },
		"GetBindings", [](const std::string& p_action, sol::this_state p_state) -> sol::object
		{
			const auto bindings = Actions().GetBindings(p_action);
			if (!bindings)
			{
				return sol::make_object(p_state, sol::lua_nil);
			}

			std::vector<std::string> names;
			for (const auto& binding : *bindings)
			{
				names.push_back(binding ? OvCore::Input::GetInputName(*binding) : std::string{});
			}

			return sol::make_object(p_state, sol::as_table(names));
		},
		"SetBinding", [](const std::string& p_action, int p_slot, sol::optional<std::string> p_input) -> std::tuple<bool, sol::optional<std::string>>
		{
			std::optional<OvCore::Input::InputId> input;
			if (p_input && !p_input->empty())
			{
				input = OvCore::Input::ParseInput(*p_input);
				if (!input)
				{
					return { false, std::format("no input named \"{}\"", *p_input) };
				}
			}

			std::string error;
			if (p_slot < 1 || !Actions().SetBinding(p_action, static_cast<size_t>(p_slot - 1), input, error))
			{
				return { false, error.empty() ? std::format("no slot {}: an action has {}", p_slot, OvCore::Input::InputActions::kSlotCount) : error };
			}

			OvCore::Input::SaveBindings(OVSERVICE(OvTools::Filesystem::SaveStorage), Actions());
			return { true, sol::nullopt };
		},
		"ResetBindings", [](sol::optional<std::string> p_action)
		{
			Actions().ResetBindings(p_action ? std::optional<std::string_view>(*p_action) : std::nullopt);
			OvCore::Input::SaveBindings(OVSERVICE(OvTools::Filesystem::SaveStorage), Actions());
		},
		"GetPressedInput", []() -> sol::optional<std::string>
		{
			const auto input = Actions().GetPressedInput();
			return input ? sol::optional<std::string>(OvCore::Input::GetInputName(*input)) : sol::nullopt;
		},
		"GetInputName", [](const std::string& p_input)
		{
			const auto input = OvCore::Input::ParseInput(p_input);
			return input ? OvCore::Input::GetInputLabel(*input) : std::string{};
		},
		"Consume", [](const std::string& p_input, sol::optional<int> p_pad) -> std::tuple<bool, sol::optional<std::string>>
		{
			const auto input = OvCore::Input::ParseInput(p_input);
			if (!input)
			{
				return { false, std::format("no input named \"{}\"", p_input) };
			}

			const bool gamepad = input->device == OvCore::Input::InputId::EDevice::GAMEPAD_BUTTON || input->device == OvCore::Input::InputId::EDevice::GAMEPAD_AXIS;
			const auto pad = gamepad ? ResolveGamepad(p_pad) : std::optional<int>(0);
			if (!pad)
			{
				return { false, sol::nullopt };
			}

			const bool hidden = OvCore::Helpers::InputHelpers::Consume(*input, *pad);

			// The actions read this frame's inputs before the scripts: they leave the input out at once
			Actions().Refresh(OvCore::Input::GameInputSource{});
			return { hidden, sol::nullopt };
		},
		"ConsumeMouseScroll", []() { OvCore::Helpers::InputHelpers::ConsumeMouseScroll(); },
		"SetKeyboardCaptured", [](bool p_captured)
		{
			OvCore::Helpers::InputHelpers::SetKeyboardCaptured(p_captured);
			Actions().Refresh(OvCore::Input::GameInputSource{});
		},
		"IsKeyboardCaptured", []() { return OvCore::Helpers::InputHelpers::IsKeyboardCaptured(); }
	);

	p_luaState.create_named_table("Scenes",
		"GetCurrentScene", []() -> Scene& { return *OVSERVICE(SceneManager).GetCurrentScene(); },
		"Load", [](const std::string& p_path) { OVSERVICE(SceneManager).LoadAndPlayDelayed(p_path); }
	);

	p_luaState.create_named_table("Resources",
		"GetModel", [](const std::string& p_resPath) { return OVSERVICE(ModelManager).GetResource(p_resPath); },
		"GetShader", [](const std::string& p_resPath) { return OVSERVICE(ShaderManager).GetResource(p_resPath); },
		"GetTexture", [](const std::string& p_resPath) { return OVSERVICE(TextureManager).GetResource(p_resPath); },
		"GetMaterial", [](const std::string& p_resPath) { return OVSERVICE(MaterialManager).GetResource(p_resPath); },
		"GetSound", [](const std::string& p_resPath) { return OVSERVICE(SoundManager).GetResource(p_resPath); },
		"GetScript", [](const std::string& p_resPath) { return OVSERVICE(ScriptEngine).GetScript(p_resPath); },
		"GetText", &GetTextAsset,
		"CreateModel", &CreateModel,
		"CreateTexture", &CreateTexture
	);

	// The sandbox's own require: a module of the project's assets, or of the engine's with ":"
	p_luaState.set_function("require", [](const std::string& p_path) { return OVSERVICE(ScriptEngine).RequireScript(p_path); });

	// Frame events outside any Behaviour, for the modules that keep a clock (timers, tweens), and the game's end, for
	// those that keep something to write (saves): an owner, an actor, ends its callback with it
	using EFrameEvent = OvCore::Scripting::LuaScriptEngine::EFrameEvent;
	const auto addFrameCallback = [](EFrameEvent p_event, std::string_view p_name)
	{
		return [p_event, p_name](const sol::object& p_callback, const sol::object& p_owner) -> uint64_t
		{
			if (p_callback.get_type() != sol::type::function)
			{
				throw std::runtime_error(std::format("Events.{}: a function is expected", p_name));
			}

			// The owner is an actor, or a Behaviour's table, whose actor is taken, as in the standard library
			std::optional<ActorRef> owner;
			if (p_owner.is<ActorRef>())
			{
				owner = p_owner.as<ActorRef>();
			}
			else if (p_owner.get_type() == sol::type::table && p_owner.as<sol::table>()["owner"].is<ActorRef>())
			{
				owner = p_owner.as<sol::table>()["owner"].get<ActorRef>();
			}
			else if (p_owner.get_type() != sol::type::lua_nil && p_owner.get_type() != sol::type::none)
			{
				throw std::runtime_error(std::format("Events.{}: the owner is an actor, or a Behaviour's table", p_name));
			}

			return OVSERVICE(ScriptEngine).AddFrameCallback(p_event, p_callback, owner);
		};
	};

	p_luaState.create_named_table("Events",
		"AddUpdate", addFrameCallback(EFrameEvent::UPDATE, "AddUpdate"),
		"AddLateUpdate", addFrameCallback(EFrameEvent::LATE_UPDATE, "AddLateUpdate"),
		"AddQuit", addFrameCallback(EFrameEvent::QUIT, "AddQuit"),
		"Remove", [](uint64_t p_id) { return OVSERVICE(ScriptEngine).RemoveFrameCallback(p_id); }
	);

	p_luaState.create_named_table("Math",
		"RandomInt", [](int p_min, int p_max) { return OvTools::Utils::Random::Generate(p_min, p_max); },
		"RandomFloat", [](float p_min, float p_max) { return OvTools::Utils::Random::Generate(p_min, p_max); },
		"CheckPercentage", [](float p_percentage) { return OvTools::Utils::Random::CheckPercentage(p_percentage); },
		"Lerp", [](float a, float b, float t) -> float { return a + t * (b - a); }
	);

	// Its objects are given as a copy, as the vectors of a PhysicsHit are below
	p_luaState.new_usertype<PhysicsWrapper::RaycastHit>("RaycastHit",
		sol::no_constructor,
		"FirstResultObject", &PhysicsWrapper::RaycastHit::FirstResultObject,
		"ResultObjects", sol::readonly_property([](const PhysicsWrapper::RaycastHit& p_hit) { return p_hit.ResultObjects; })
	);

	// A layer from Lua is an index (0 to PhysicsSettings::kLayerCount - 1), as in the files and the project settings
	const auto isLayer = [](int p_layer)
	{
		return p_layer >= 0 && p_layer < OvPhysics::Settings::PhysicsSettings::kLayerCount;
	};

	// A whole number, as Lua holds it in an integer or in a float
	const auto asInteger = [](const sol::object& p_value) -> std::optional<lua_Integer>
	{
		if (p_value.get_type() != sol::type::number)
		{
			return std::nullopt;
		}

		const lua_Number value = p_value.as<lua_Number>();
		if (value != std::floor(value) || !(std::abs(value) < 1.0e15))
		{
			return std::nullopt;
		}

		return static_cast<lua_Integer>(value);
	};

	// A query's optional arguments: the layers it sees (a mask, every layer when nil) and whether it reports triggers.
	// An argument of another type is said, and the default is used
	const auto querySettings = [asInteger](std::string_view p_query, const sol::object& p_layerMask, const sol::object& p_includeTriggers)
	{
		OvPhysics::Settings::QuerySettings settings{ 0xFFFF, false };

		if (const auto mask = asInteger(p_layerMask))
		{
			settings.layerMask = static_cast<uint16_t>(*mask & 0xFFFF);
		}
		else if (p_layerMask.get_type() != sol::type::lua_nil && p_layerMask.get_type() != sol::type::none)
		{
			OVLOG_WARNING(std::format("Physics.{}: the layer mask is an integer (Physics.GetLayerMask), every layer is seen", p_query));
		}

		if (p_includeTriggers.is<bool>())
		{
			settings.includeTriggers = p_includeTriggers.as<bool>();
		}
		else if (p_includeTriggers.get_type() != sol::type::lua_nil && p_includeTriggers.get_type() != sol::type::none)
		{
			OVLOG_WARNING(std::format("Physics.{}: includeTriggers is a boolean, triggers are left out", p_query));
		}

		return settings;
	};

	// The vectors of a hit are given as copies: a member bound as such hands out a reference into the hit, that a
	// script could change, and that points into freed memory once the hit is collected
	p_luaState.new_usertype<PhysicsWrapper::Hit>("PhysicsHit",
		sol::no_constructor,
		"Object", sol::readonly(&PhysicsWrapper::Hit::Object),
		"Point", sol::readonly_property([](const PhysicsWrapper::Hit& p_hit) { return p_hit.Point; }),
		"Normal", sol::readonly_property([](const PhysicsWrapper::Hit& p_hit) { return p_hit.Normal; }),
		"Distance", sol::readonly(&PhysicsWrapper::Hit::Distance)
	);

	p_luaState.create_named_table("Physics",
		"Raycast", [](const OvMaths::FVector3& p_origin, const OvMaths::FVector3& p_direction, float p_distance) { return PhysicsWrapper::Raycast(p_origin, p_direction, p_distance); },
		"GetLayerIndex", [](const std::string& p_name) -> std::optional<int>
		{
			if (const auto layer = OVSERVICE(OvPhysics::Core::PhysicsEngine).FindLayer(p_name))
			{
				return static_cast<int>(*layer);
			}

			return std::nullopt;
		},
		"GetLayerName", [isLayer](int p_layer) -> std::string
		{
			return isLayer(p_layer) ? OVSERVICE(OvPhysics::Core::PhysicsEngine).GetLayerName(static_cast<uint16_t>(p_layer)) : std::string{};
		},
		"DoLayersCollide", [isLayer](int p_layer1, int p_layer2)
		{
			return isLayer(p_layer1) && isLayer(p_layer2) &&
				OVSERVICE(OvPhysics::Core::PhysicsEngine).DoLayersCollide(static_cast<uint16_t>(p_layer1), static_cast<uint16_t>(p_layer2));
		},
		"SetLayersCollide", [isLayer](int p_layer1, int p_layer2, bool p_collide)
		{
			if (!isLayer(p_layer1) || !isLayer(p_layer2))
			{
				OVLOG_WARNING(std::format("Physics.SetLayersCollide: no layer {} or {}", p_layer1, p_layer2));
				return;
			}

			OVSERVICE(OvPhysics::Core::PhysicsEngine).SetLayersCollide(static_cast<uint16_t>(p_layer1), static_cast<uint16_t>(p_layer2), p_collide);
		},
		"DoObjectsCollide", [](const sol::stack_object& p_object1, const sol::stack_object& p_object2)
		{
			const auto& object1 = ReadPhysicalObject("Physics.DoObjectsCollide", p_object1);
			const auto& object2 = ReadPhysicalObject("Physics.DoObjectsCollide", p_object2);

			return &object1 != &object2 && !object1.IsIgnoring(object2) &&
				OVSERVICE(OvPhysics::Core::PhysicsEngine).DoLayersCollide(object1.GetCollisionLayer(), object2.GetCollisionLayer());
		},
		"SetObjectsCollide", [](const sol::stack_object& p_object1, const sol::stack_object& p_object2, bool p_collide)
		{
			auto& object1 = ReadPhysicalObject("Physics.SetObjectsCollide", p_object1);
			auto& object2 = ReadPhysicalObject("Physics.SetObjectsCollide", p_object2);

			object1.SetIgnored(object2, !p_collide);
		},
		"GetLayerMask", [isLayer, asInteger](sol::variadic_args p_layers)
		{
			int mask = 0;

			for (const auto layer : p_layers)
			{
				if (const auto index = asInteger(layer); index && isLayer(static_cast<int>(std::clamp<lua_Integer>(*index, -1, 16))))
				{
					mask |= 1 << *index;
				}
				else if (layer.get_type() == sol::type::string)
				{
					if (const auto index = OVSERVICE(OvPhysics::Core::PhysicsEngine).FindLayer(layer.as<std::string>()))
					{
						mask |= 1 << *index;
					}
					else
					{
						OVLOG_WARNING("Physics.GetLayerMask: no layer \"" + layer.as<std::string>() + "\"");
					}
				}
				else
				{
					OVLOG_WARNING("Physics.GetLayerMask: a layer is a name or an index from 0 to 15");
				}
			}

			return mask;
		},
		"GetUpdateTime", []() { return OVSERVICE(OvPhysics::Core::PhysicsEngine).GetUpdateDuration(); },
		"CastRay", [querySettings](const OvMaths::FVector3& p_origin, const OvMaths::FVector3& p_direction, float p_distance, const sol::object& p_layerMask, const sol::object& p_includeTriggers)
		{
			return sol::as_table(PhysicsWrapper::CastRay(p_origin, p_direction, p_distance, querySettings("CastRay", p_layerMask, p_includeTriggers)));
		},
		"CastRow", [querySettings](const OvMaths::FVector3& p_origin, const OvMaths::FVector3& p_step, int p_count, const OvMaths::FVector3& p_direction, float p_distance, const sol::object& p_layerMask, const sol::object& p_includeTriggers, sol::this_state p_state)
		{
			const auto hits = OVSERVICE(OvPhysics::Core::PhysicsEngine).CastRow(
				p_origin, p_step, static_cast<uint32_t>(std::max(p_count, 0)), p_direction, p_distance, querySettings("CastRow", p_layerMask, p_includeTriggers)
			);

			auto distances = sol::table::create(p_state.L, static_cast<int>(hits.size()));
			auto normals = sol::table::create(p_state.L, static_cast<int>(hits.size()));

			for (size_t index = 0; index < hits.size(); ++index)
			{
				if (const auto& hit = hits[index])
				{
					distances.raw_set(index + 1, hit->distance);
					normals.raw_set(index + 1, hit->normal);
				}
				else
				{
					distances.raw_set(index + 1, false);
					normals.raw_set(index + 1, false);
				}
			}

			return std::make_tuple(distances, normals);
		},
		"SolveRows", &OvCore::Scripting::SolveRows,
		"CastSphere", [querySettings](const OvMaths::FVector3& p_origin, float p_radius, const OvMaths::FVector3& p_direction, float p_distance, const sol::object& p_layerMask, const sol::object& p_includeTriggers)
		{
			return sol::as_table(PhysicsWrapper::CastSphere(p_origin, p_radius, p_direction, p_distance, querySettings("CastSphere", p_layerMask, p_includeTriggers)));
		},
		"OverlapSphere", [querySettings](const OvMaths::FVector3& p_center, float p_radius, const sol::object& p_layerMask, const sol::object& p_includeTriggers)
		{
			return sol::as_table(PhysicsWrapper::OverlapSphere(p_center, p_radius, querySettings("OverlapSphere", p_layerMask, p_includeTriggers)));
		},
		"OverlapBox", [querySettings](const OvMaths::FVector3& p_center, const OvMaths::FVector3& p_halfExtents, sol::optional<OvMaths::FQuaternion> p_rotation, const sol::object& p_layerMask, const sol::object& p_includeTriggers)
		{
			return sol::as_table(PhysicsWrapper::OverlapBox(p_center, p_halfExtents, p_rotation.value_or(OvMaths::FQuaternion::Identity), querySettings("OverlapBox", p_layerMask, p_includeTriggers)));
		}
	);

	p_luaState.create_named_table("Time",
		"GetScale", []() { return OVSERVICE(OvTools::Time::Clock).GetTimeScale(); },
		"SetScale", [](float p_scale) { OVSERVICE(OvTools::Time::Clock).SetTimeScale(std::max(p_scale, 0.0f)); },
		"GetUnscaledDeltaTime", []() { return OVSERVICE(OvTools::Time::Clock).GetDeltaTimeUnscaled(); },
		"GetGameTime", []() { return OVSERVICE(OvTools::Time::Clock).GetTimeSinceStart(); },
		"GetPreciseTime", []() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
	);

	p_luaState.create_named_table("Application",
		"Quit", []() { OvCore::Global::QuitRequest::RequestedEvent.Invoke(); },
		"GetEngineVersion", []() { return std::string(LOST_VERSION); },
		"GetApiVersion", []() { return std::make_tuple(OvCore::Scripting::LuaApi::kVersionMajor, OvCore::Scripting::LuaApi::kVersionMinor); }
	);
}
