/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <OvCore/Scripting/Lua/LuaComponentRef.h>

#include <OvCore/ECS/Actor.h>  
#include <OvCore/ECS/Components/CAmbientBoxLight.h>  
#include <OvCore/ECS/Components/CAmbientSphereLight.h>  
#include <OvCore/ECS/Components/CAudioListener.h>  
#include <OvAudio/Core/AudioEngine.h>
#include <OvCore/ECS/Components/CAudioSource.h>  
#include <OvCore/ECS/Components/CBoneAttachment.h>
#include <OvCore/ECS/Components/CAnimator.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/ResourceManagement/MaterialManager.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvCore/ResourceManagement/TextureManager.h>
#include <OvCore/SceneSystem/SceneManager.h>
#include <OvCore/Helpers/InputHelpers.h>
#include <OvCore/Rendering/UIRenderingUtils.h>
#include <OvCore/ECS/Components/CLookAt.h>
#include <OvCore/ECS/Components/CSpringBones.h>
#include <OvCore/ECS/Components/CTwoBoneIK.h>
#include <OvCore/ECS/Components/CCamera.h>  
#include <OvCore/ECS/Components/CDirectionalLight.h>  
#include <OvCore/ECS/Components/CMaterialRenderer.h>  
#include <OvCore/ECS/Components/CModelRenderer.h>  
#include <OvCore/ECS/Components/CPhysicalBox.h>  
#include <OvCore/ECS/Components/CCharacterController.h>
#include <OvCore/ECS/Components/CPhysicalCapsule.h>  
#include <OvCore/ECS/Components/CPhysicalHeightField.h>
#include <OvCore/ECS/Components/CTerrain.h>
#include <OvCore/ECS/Components/CVegetation.h>
#include <OvCore/Terrain/Heightmap.h>
#include <OvCore/ECS/Components/CPhysicalMesh.h>
#include <OvCore/Helpers/DistanceField.h>
#include <OvCore/ECS/Components/CPhysicalSphere.h>  
#include <OvCore/ECS/Components/CParticleSystem.h>
#include <OvCore/ECS/Components/CPointLight.h>  
#include <OvCore/ECS/Components/CPostProcessStack.h>  
#include <OvCore/ECS/Components/CReflectionProbe.h>  
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/ECS/Components/CSpotLight.h>
#include <OvCore/ECS/Components/CTransform.h>
#include <OvCore/ECS/Components/UI/CCanvas.h>
#include <OvCore/ECS/Components/UI/CHorizontalLayout.h>
#include <OvCore/ECS/Components/UI/CDrawing.h>
#include <OvCore/ECS/Components/UI/CImage.h>
#include <OvCore/ECS/Components/UI/CLayoutGroup.h>
#include <OvCore/ECS/Components/UI/CText.h>
#include <OvCore/ECS/Components/UI/CVerticalLayout.h>
#include <OvCore/Scripting/Common/ScriptPropertyValue.h>
#include <OvPhysics/Settings/PhysicsSettings.h>
#include <OvDebug/Logger.h>

namespace
{
	/**
	* A transform as Lua reads it: an actor that rides a bone, or hangs under one that does, is placed on its bone first,
	* so that a script finds it where its bone stands now rather than where the last frame left it
	*/
	OvCore::ECS::Components::CTransform& Placed(OvCore::ECS::Components::CTransform& p_transform)
	{
		for (auto actor = &p_transform.owner; actor; actor = actor->GetParent())
		{
			if (actor->GetBoneAttachment())
			{
				if (auto scene = OVSERVICE(OvCore::SceneSystem::SceneManager).GetCurrentScene())
				{
					scene->PlaceBoneAttachments(p_transform.owner);
				}

				break;
			}
		}

		return p_transform;
	}

	/**
	* The parts of a mass as a script gives them: a list of { Mass, Position, HalfExtents }
	*/
	std::vector<OvPhysics::Settings::MassPart> ReadMassParts(const sol::object& p_parts)
	{
		if (p_parts.get_type() != sol::type::table)
		{
			throw sol::error("PhysicalObject:SetMassParts: the parts are a list of { Mass, Position, HalfExtents }");
		}

		std::vector<OvPhysics::Settings::MassPart> parts;
		const sol::table list = p_parts.as<sol::table>();

		for (size_t index = 1; index <= list.size(); ++index)
		{
			const sol::object entry = list[index];
			if (entry.get_type() != sol::type::table)
			{
				throw sol::error("PhysicalObject:SetMassParts: a part is a table { Mass, Position, HalfExtents }");
			}

			const auto isVector = [](const sol::object& p_value)
			{
				return p_value.is<OvMaths::FVector3>() && std::isfinite(OvMaths::FVector3::Length(p_value.as<OvMaths::FVector3>()));
			};

			const sol::object mass = entry.as<sol::table>()["Mass"];
			const sol::object position = entry.as<sol::table>()["Position"];
			const sol::object halfExtents = entry.as<sol::table>()["HalfExtents"];

			// Lua would take a string of digits for a number
			if (mass.get_type() != sol::type::number || !(mass.as<float>() > 0.0f) || !std::isfinite(mass.as<float>()))
			{
				throw sol::error("PhysicalObject:SetMassParts: a part's 'Mass' must be a number above 0");
			}

			if (!isVector(position))
			{
				throw sol::error("PhysicalObject:SetMassParts: a part's 'Position' must be a Vector3 of finite numbers");
			}

			if (halfExtents.valid() && !isVector(halfExtents))
			{
				throw sol::error("PhysicalObject:SetMassParts: a part's 'HalfExtents' must be a Vector3 of finite numbers");
			}

			parts.push_back({ mass.as<float>(), position.as<OvMaths::FVector3>() });

			if (halfExtents.valid())
			{
				parts.back().halfExtents = halfExtents.as<OvMaths::FVector3>();
			}
		}

		return parts;
	}

	/**
	* Camera:SetTargetTexture: true once the camera draws into the texture, or into the frame again for nil; false, with a
	* warning, for a texture no camera can draw into or a value that is no texture, the camera keeping what it had
	*/
	bool SetCameraTargetTexture(OvCore::ECS::Components::CCamera& p_camera, const sol::object& p_texture)
	{
		if (p_texture.get_type() == sol::type::lua_nil || p_texture.get_type() == sol::type::none)
		{
			p_camera.SetTargetTexture(nullptr);
			return true;
		}

		if (p_texture.get_type() != sol::type::userdata || !p_texture.is<OvRendering::Resources::Texture*>())
		{
			OVLOG_WARNING("Camera:SetTargetTexture: the target must be a Texture, or nil");
			return false;
		}

		auto& texture = *p_texture.as<OvRendering::Resources::Texture*>();

		if (const auto error = OVSERVICE(OvCore::ResourceManagement::TextureManager).CheckCameraTarget(texture))
		{
			OVLOG_WARNING(std::format("Camera:SetTargetTexture: {}: {}", texture.path, *error));
			return false;
		}

		p_camera.SetTargetTexture(&texture);
		return true;
	}

	// The render size a script means when it gives none: the game's view
	OvMaths::FVector2 RenderSizeOr(const std::optional<OvMaths::FVector2>& p_renderSize)
	{
		return p_renderSize.value_or(OvCore::Helpers::InputHelpers::GetViewportSize());
	}

	/**
	* A UI element as drawn for a render size, on its canvas: the matrix from the element's own space (its centre at 0,
	* Y up, its size the element's) to the canvas's (its centre at 0, Y up, in canvas units), the half of the element's
	* size in its own space, and the canvas's size. Nothing for an actor not drawn as a UI element.
	*/
	struct UIElementOnCanvas
	{
		OvMaths::FMatrix4 toCanvas;
		OvMaths::FVector2 halfSize;
		OvMaths::FVector2 canvasSize;
	};

	std::optional<UIElementOnCanvas> ResolveUIElement(const OvCore::ECS::Components::CTransform& p_transform, const OvMaths::FVector2& p_renderSize)
	{
		using namespace OvCore::Rendering::UIRenderingUtils;

		const UIFrameResolver resolver(p_renderSize, true);
		ResolvedUIElement element;
		ResolvedUICanvas canvas;

		if (!resolver.ResolveElement(p_transform.owner, element) || !element.canvasActor || !resolver.ResolveCanvas(*element.canvasActor, canvas))
		{
			return std::nullopt;
		}

		try
		{
			return UIElementOnCanvas{
				.toCanvas = OvMaths::FMatrix4::Inverse(canvas.modelMatrix) * element.modelMatrix,
				.halfSize = element.elementSize * 0.5f,
				.canvasSize = canvas.size
			};
		}
		catch (...)
		{
			return std::nullopt;
		}
	}

	// A point of the canvas's own space (centre at 0, Y up) in the space scripts use: from its top-left corner, Y down
	OvMaths::FVector2 FromCanvasCentre(const UIElementOnCanvas& p_element, const OvMaths::FVector3& p_point)
	{
		return { p_point.x + p_element.canvasSize.x * 0.5f, p_element.canvasSize.y * 0.5f - p_point.y };
	}

	/**
	* The four corners of a UI element on its canvas, from the canvas's top-left corner, X right and Y down, in canvas
	* units: its top-left, top-right, bottom-right and bottom-left corners as it stands unturned
	*/
	std::optional<std::array<OvMaths::FVector2, 4>> GetUICorners(const OvCore::ECS::Components::CTransform& p_transform, const OvMaths::FVector2& p_renderSize)
	{
		using OvCore::Rendering::UIRenderingUtils::TransformUIPoint;

		const auto element = ResolveUIElement(p_transform, p_renderSize);
		if (!element)
		{
			return std::nullopt;
		}

		const auto& half = element->halfSize;
		return std::array<OvMaths::FVector2, 4>{
			FromCanvasCentre(*element, TransformUIPoint(element->toCanvas, { -half.x, half.y })),
			FromCanvasCentre(*element, TransformUIPoint(element->toCanvas, { half.x, half.y })),
			FromCanvasCentre(*element, TransformUIPoint(element->toCanvas, { half.x, -half.y })),
			FromCanvasCentre(*element, TransformUIPoint(element->toCanvas, { -half.x, -half.y }))
		};
	}

	// Whether a point of the canvas (from its top-left corner, Y down, in canvas units) lies on a UI element, turned
	// and scaled as it is drawn
	bool IsOnUIElement(const OvCore::ECS::Components::CTransform& p_transform, const OvMaths::FVector2& p_point, const OvMaths::FVector2& p_renderSize)
	{
		const auto element = ResolveUIElement(p_transform, p_renderSize);
		if (!element)
		{
			return false;
		}

		try
		{
			const OvMaths::FVector4 centred{ p_point.x - element->canvasSize.x * 0.5f, element->canvasSize.y * 0.5f - p_point.y, 0.0f, 1.0f };
			const OvMaths::FVector4 local = OvMaths::FMatrix4::Inverse(element->toCanvas) * centred;
			return std::abs(local.x) <= element->halfSize.x && std::abs(local.y) <= element->halfSize.y;
		}
		catch (...)
		{
			return false;
		}
	}

	using OvCore::ECS::Components::CParticleSystem;
	using OvCore::Particles::ParticleSettings;

	// A setting of a particle system, read from and written to a copy of its settings
	template<typename F>
	void ChangeParticleSettings(CParticleSystem& p_system, F&& p_change)
	{
		ParticleSettings settings = p_system.GetSettings();
		p_change(settings);
		p_system.SetSettings(settings);
	}

	uint32_t ToParticleCount(double p_count, const char* p_function)
	{
		if (!std::isfinite(p_count) || p_count < 0.0 || std::floor(p_count) != p_count || p_count > ParticleSettings::kMaxParticles)
		{
			throw sol::error(std::format("ParticleSystem:{} takes a whole number from 0 to {}", p_function, ParticleSettings::kMaxParticles));
		}

		return static_cast<uint32_t>(p_count);
	}

	// The overrides of ParticleSystem:Emit, from a table: a key it does not know raises an error, a misspelt key
	// would otherwise be silently dropped
	OvCore::Particles::ParticleOverrides ToParticleOverrides(const sol::table& p_table)
	{
		OvCore::Particles::ParticleOverrides overrides;

		for (const auto& [key, value] : p_table)
		{
			const auto name = key.is<std::string>() ? key.as<std::string>() : std::string{};

			const auto expect = [&]<typename T>(const char* p_type) -> T
			{
				if (!value.is<T>())
				{
					throw sol::error(std::format("ParticleSystem:Emit: '{}' must be a {}", name, p_type));
				}
				return value.as<T>();
			};

			if (name == "position") overrides.position = expect.operator()<OvMaths::FVector3>("Vector3");
			else if (name == "direction") overrides.direction = expect.operator()<OvMaths::FVector3>("Vector3");
			else if (name == "color") overrides.color = expect.operator()<OvMaths::FVector4>("Vector4");
			else if (name == "speed") overrides.speed = expect.operator()<float>("number");
			else if (name == "size") overrides.size = expect.operator()<float>("number");
			else if (name == "lifetime") overrides.lifetime = expect.operator()<float>("number");
			else throw sol::error(std::format("ParticleSystem:Emit: unknown override '{}' (position, direction, color, speed, size, lifetime)", name));
		}

		return overrides;
	}

	constexpr uint32_t kMinimumHeightFieldSampleCount = 3;
	constexpr uint32_t kMaximumHeightFieldSampleCount = 4096;

	// true, or false and why: the heights are only applied when every argument is valid
	std::tuple<bool, std::optional<std::string>> SetHeights(
		OvCore::ECS::Components::CPhysicalHeightField& p_heightField,
		const sol::object& p_sampleCount,
		const sol::object& p_spacing,
		const sol::object& p_heights
	)
	{
		const auto count = p_sampleCount.as<sol::optional<double>>();
		if (!count || *count != std::floor(*count) || *count < kMinimumHeightFieldSampleCount || *count > kMaximumHeightFieldSampleCount)
		{
			return { false, std::format("the sample count must be a whole number from {} to {}", kMinimumHeightFieldSampleCount, kMaximumHeightFieldSampleCount) };
		}

		const auto spacing = p_spacing.as<sol::optional<double>>();
		if (!spacing || !std::isfinite(*spacing) || *spacing <= 0.0)
		{
			return { false, "the spacing must be a positive number" };
		}

		if (p_heights.get_type() != sol::type::table)
		{
			return { false, "the heights must be an array of numbers" };
		}

		const auto sampleCount = static_cast<uint32_t>(*count);
		const sol::table table = p_heights.as<sol::table>();
		const size_t expectedSize = static_cast<size_t>(sampleCount) * sampleCount;
		const size_t size = table.size();

		if (size != 0 && size != expectedSize)
		{
			return { false, std::format("{} heights given for {} samples", size, expectedSize) };
		}

		std::vector<float> heights(size);

		for (size_t index = 0; index < size; ++index)
		{
			const auto height = table.raw_get<sol::optional<double>>(index + 1);
			const bool hole = height && std::isinf(*height) && *height > 0.0;
			if (!height || (!std::isfinite(*height) && !hole))
			{
				return { false, std::format("the height {} is neither a finite number nor math.huge", index + 1) };
			}

			heights[index] = static_cast<float>(*height);
		}

		p_heightField.SetHeights(sampleCount, static_cast<float>(*spacing), std::move(heights));
		return { true, std::nullopt };
	}

	// true, or false and why: a colour per sample, as flat red, green and blue values from 0 to 1
	std::tuple<bool, std::optional<std::string>> SetTerrainColors(
		OvCore::ECS::Components::CTerrain& p_terrain,
		const sol::object& p_sampleCount,
		const sol::object& p_colors
	)
	{
		const auto count = p_sampleCount.as<sol::optional<double>>();
		if (!count || *count != std::floor(*count) || *count < 1 || *count > kMaximumHeightFieldSampleCount)
		{
			return { false, std::format("the sample count must be a whole number from 1 to {}", kMaximumHeightFieldSampleCount) };
		}

		if (p_colors.get_type() != sol::type::table)
		{
			return { false, "the colours must be an array of numbers (red, green and blue per sample)" };
		}

		const auto sampleCount = static_cast<uint32_t>(*count);
		const sol::table table = p_colors.as<sol::table>();
		const size_t expectedSize = static_cast<size_t>(sampleCount) * sampleCount * 3;
		const size_t size = table.size();

		if (size != 0 && size != expectedSize)
		{
			return { false, std::format("{} values given for {} samples (3 per sample)", size, expectedSize / 3) };
		}

		std::vector<float> colors(size);

		for (size_t index = 0; index < size; ++index)
		{
			const auto value = table.raw_get<sol::optional<double>>(index + 1);
			if (!value || !std::isfinite(*value))
			{
				return { false, std::format("the value {} is not a finite number", index + 1) };
			}

			colors[index] = static_cast<float>(*value);
		}

		p_terrain.SetColors(sampleCount, colors);
		return { true, std::nullopt };
	}

	// The settings of a vegetation layer a table gives, over the layer's current ones: an unknown key or a value of
	// the wrong kind raises an error naming it
	void ApplyVegetationSettings(OvCore::ECS::Components::CVegetation::Layer& p_layer, const sol::table& p_settings, std::string_view p_function)
	{
		const auto fail = [&](const std::string& p_why) { throw sol::error(std::format("Vegetation:{}: {}", p_function, p_why)); };

		const auto number = [&](const std::string& p_key, const sol::object& p_value, float p_min, float p_max) {
			const auto value = p_value.as<sol::optional<double>>();
			if (!value || !std::isfinite(*value) || *value < p_min || *value > p_max)
			{
				fail(std::format("'{}' must be a number from {} to {}", p_key, p_min, p_max));
			}
			return static_cast<float>(*value);
		};

		const auto boolean = [&](const std::string& p_key, const sol::object& p_value) {
			if (p_value.get_type() != sol::type::boolean)
			{
				fail(std::format("'{}' must be true or false", p_key));
			}
			return p_value.as<bool>();
		};

		const auto text = [&](const std::string& p_key, const sol::object& p_value) {
			if (p_value.get_type() != sol::type::string)
			{
				fail(std::format("'{}' must be a string", p_key));
			}
			return p_value.as<std::string>();
		};

		for (const auto& [key, value] : p_settings)
		{
			if (key.get_type() != sol::type::string)
			{
				fail("the settings are named, as { density = 2 }");
			}

			const std::string name = key.as<std::string>();
			auto& scatter = p_layer.scatter;

			if (name == "name") p_layer.name = text(name, value);
			else if (name == "model")
			{
				const auto model = value.as<sol::optional<OvRendering::Resources::Model*>>();
				if (!model || !*model) fail("'model' must be a model (Resources.GetModel)");
				p_layer.model = *model;
			}
			else if (name == "material")
			{
				const auto material = value.as<sol::optional<OvCore::Resources::Material*>>();
				if (!material || !*material) fail("'material' must be a material (Resources.GetMaterial)");
				p_layer.material = *material;
			}
			else if (name == "density") scatter.density = number(name, value, 0.0f, OvCore::Terrain::kMaxScatterDensity);
			else if (name == "minScale") scatter.minScale = number(name, value, 0.0f, 100.0f);
			else if (name == "maxScale") scatter.maxScale = number(name, value, 0.0f, 100.0f);
			else if (name == "randomYaw") scatter.randomYaw = boolean(name, value);
			else if (name == "slopeAlignment") scatter.slopeAlignment = number(name, value, 0.0f, 1.0f);
			else if (name == "maxSlope") scatter.maxSlope = number(name, value, 0.0f, 90.0f);
			else if (name == "minHeight") scatter.minHeight = number(name, value, -10000.0f, 10000.0f);
			else if (name == "maxHeight") scatter.maxHeight = number(name, value, -10000.0f, 10000.0f);
			else if (name == "seed")
			{
				// Read as a double: a float holds whole numbers exactly only up to 2^24, and rounds 4294967295 up past the range
				const auto seed = value.as<sol::optional<double>>();
				if (!seed || !std::isfinite(*seed) || *seed < 0.0 || *seed > 4294967295.0 || *seed != std::floor(*seed))
				{
					fail("'seed' must be a whole number from 0 to 4294967295");
				}
				scatter.seed = static_cast<uint32_t>(*seed);
			}
			else if (name == "drawDistance") p_layer.drawDistance = number(name, value, 0.0f, 100000.0f);
			else if (name == "castShadows") p_layer.castShadows = boolean(name, value);
			else if (name == "densityMap") p_layer.densityMap = text(name, value);
			else fail(std::format("unknown setting '{}'", name));
		}
	}

	sol::table VegetationLayerTable(sol::state_view p_lua, const OvCore::ECS::Components::CVegetation::Layer& p_layer)
	{
		sol::table table = p_lua.create_table();
		table["name"] = p_layer.name;
		table["model"] = p_layer.model;
		table["material"] = p_layer.material;
		table["density"] = p_layer.scatter.density;
		table["minScale"] = p_layer.scatter.minScale;
		table["maxScale"] = p_layer.scatter.maxScale;
		table["randomYaw"] = p_layer.scatter.randomYaw;
		table["slopeAlignment"] = p_layer.scatter.slopeAlignment;
		table["maxSlope"] = p_layer.scatter.maxSlope;
		table["minHeight"] = p_layer.scatter.minHeight;
		table["maxHeight"] = p_layer.scatter.maxHeight;
		table["seed"] = p_layer.scatter.seed;
		table["drawDistance"] = p_layer.drawDistance;
		table["castShadows"] = p_layer.castShadows;
		table["densityMap"] = p_layer.densityMap;
		return table;
	}

	uint32_t ToVegetationLayer(OvCore::ECS::Components::CVegetation& p_vegetation, int p_index, std::string_view p_function)
	{
		if (p_index < 0 || static_cast<uint32_t>(p_index) >= p_vegetation.GetLayerCount())
		{
			throw sol::error(std::format("Vegetation:{}: no layer {} (layers from 0 to {})", p_function, p_index, static_cast<int>(p_vegetation.GetLayerCount()) - 1));
		}
		return static_cast<uint32_t>(p_index);
	}

	// true, or false and why: the triangles are only applied when both arrays are valid
	std::tuple<bool, std::optional<std::string>> SetTriangles(
		OvCore::ECS::Components::CPhysicalMesh& p_mesh,
		const sol::object& p_positions,
		const sol::object& p_indices
	)
	{
		if (p_positions.get_type() != sol::type::table || p_indices.get_type() != sol::type::table)
		{
			return { false, "the positions and the indices must be arrays of numbers" };
		}

		const sol::table positionTable = p_positions.as<sol::table>();
		const sol::table indexTable = p_indices.as<sol::table>();
		const size_t positionCount = positionTable.size();
		const size_t indexCount = indexTable.size();

		if (positionCount % 3 != 0 || indexCount % 3 != 0)
		{
			return { false, std::format("{} positions and {} indices are not whole vertices and triangles", positionCount, indexCount) };
		}

		std::vector<float> positions(positionCount);

		for (size_t index = 0; index < positionCount; ++index)
		{
			const auto value = positionTable.raw_get<sol::optional<double>>(index + 1);
			if (!value || !std::isfinite(*value))
			{
				return { false, std::format("the position {} is not a finite number", index + 1) };
			}

			positions[index] = static_cast<float>(*value);
		}

		const size_t vertexCount = positionCount / 3;
		if (vertexCount == 0 && indexCount > 0)
		{
			return { false, std::string("the indices name vertices, but no positions are given") };
		}

		std::vector<uint32_t> indices(indexCount);

		for (size_t index = 0; index < indexCount; ++index)
		{
			const auto value = indexTable.raw_get<sol::optional<double>>(index + 1);
			if (!value || *value != std::floor(*value) || *value < 0.0 || *value >= static_cast<double>(vertexCount))
			{
				return { false, std::format("the index {} is not a vertex from 0 to {}", index + 1, vertexCount - 1) };
			}

			indices[index] = static_cast<uint32_t>(*value);
		}

		p_mesh.SetTriangles(std::move(positions), std::move(indices));
		return { true, std::nullopt };
	}
}

void BindLuaComponents(sol::state& p_luaState)
{
	using namespace OvMaths;
	using namespace OvCore::ECS;
	using namespace OvCore::ECS::Components;

	// Lua holds components through handles checked on every use (LuaComponentRef.h)
	p_luaState.new_usertype<AComponent>("Component",
		"GetOwner", [](AComponent& p_component) { return OvCore::Scripting::ActorRef{ p_component.owner.GetGUID() }; },
		"IsAlive", &OvCore::Scripting::LuaComponentIsAlive
	);

	p_luaState.new_usertype<CTransform>("Transform",
		sol::base_classes, sol::bases<AComponent>(),
		"SetPosition", &CTransform::SetLocalPosition,
		"SetRotation", &CTransform::SetLocalRotation,
		"SetScale", &CTransform::SetLocalScale,
		"SetLocalPosition", &CTransform::SetLocalPosition,
		"SetLocalRotation", &CTransform::SetLocalRotation,
		"SetLocalScale", &CTransform::SetLocalScale,
		// A world value is made local through the parent's place: a parent riding a bone is placed first
		"SetWorldPosition", [](CTransform& p_this, const FVector3& p_value) { Placed(p_this).SetWorldPosition(p_value); },
		"SetWorldRotation", [](CTransform& p_this, const FQuaternion& p_value) { Placed(p_this).SetWorldRotation(p_value); },
		"SetWorldScale", [](CTransform& p_this, const FVector3& p_value) { Placed(p_this).SetWorldScale(p_value); },
		"GetPosition", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldPosition(); },
		"GetRotation", [](CTransform& p_this) -> FQuaternion { return Placed(p_this).GetWorldRotation(); },
		"GetScale", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldScale(); },
		"GetLocalPosition", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetLocalPosition(); },
		"GetLocalRotation", [](CTransform& p_this) -> FQuaternion { return Placed(p_this).GetLocalRotation(); },
		"GetLocalScale", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetLocalScale(); },
		"GetWorldPosition", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldPosition(); },
		"GetWorldRotation", [](CTransform& p_this) -> FQuaternion { return Placed(p_this).GetWorldRotation(); },
		"GetWorldScale", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldScale(); },
		"GetForward", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldForward(); },
		"GetUp", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldUp(); },
		"GetRight", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldRight(); },
		"GetLocalForward", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetLocalForward(); },
		"GetLocalUp", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetLocalUp(); },
		"GetLocalRight", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetLocalRight(); },
		"GetWorldForward", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldForward(); },
		"GetWorldUp", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldUp(); },
		"GetWorldRight", [](CTransform& p_this) -> FVector3 { return Placed(p_this).GetWorldRight(); },
		"GetUICorners", [](CTransform& p_this, std::optional<FVector2> p_renderSize, sol::this_state p_state) -> sol::variadic_results {
			sol::variadic_results results;
			if (const auto corners = GetUICorners(p_this, RenderSizeOr(p_renderSize)))
			{
				for (const auto& corner : *corners)
				{
					results.push_back(sol::make_object(p_state, corner));
				}
			}
			return results;
		},
		"GetUIRect", [](CTransform& p_this, std::optional<FVector2> p_renderSize) -> std::tuple<std::optional<FVector2>, std::optional<FVector2>> {
			const auto corners = GetUICorners(p_this, RenderSizeOr(p_renderSize));
			if (!corners)
			{
				return { std::nullopt, std::nullopt };
			}

			FVector2 lowest = (*corners)[0];
			FVector2 highest = (*corners)[0];
			for (const auto& corner : *corners)
			{
				lowest = { std::min(lowest.x, corner.x), std::min(lowest.y, corner.y) };
				highest = { std::max(highest.x, corner.x), std::max(highest.y, corner.y) };
			}

			return { lowest, highest - lowest };
		},
		"IsUIPointInside", [](CTransform& p_this, const FVector2& p_point, std::optional<FVector2> p_renderSize) {
			return IsOnUIElement(p_this, p_point, RenderSizeOr(p_renderSize));
		},
		"EnableUIData", &CTransform::EnableUIData,
		"DisableUIData", &CTransform::DisableUIData,
		"HasUIData", &CTransform::HasUIData,
		"HasActiveUIData", &CTransform::HasActiveUIData,
		"GetUIPosition", [](CTransform& p_this) -> FVector2 { return p_this.GetUIPosition(); },
		"SetUIPosition", &CTransform::SetUIPosition,
		"GetUIRotation", &CTransform::GetUIRotation,
		"SetUIRotation", &CTransform::SetUIRotation,
		"GetUIScale", [](CTransform& p_this) -> FVector2 { return p_this.GetUIScale(); },
		"SetUIScale", &CTransform::SetUIScale,
		"GetUISize", [](CTransform& p_this) -> FVector2 { return p_this.GetUISize(); },
		"SetUISize", &CTransform::SetUISize,
		"GetUIPivot", [](CTransform& p_this) -> FVector2 { return p_this.GetUIPivot(); },
		"SetUIPivot", &CTransform::SetUIPivot,
		"GetUIAnchorPreset", &CTransform::GetUIAnchorPreset,
		"SetUIAnchorPreset", &CTransform::SetUIAnchorPreset,
		"GetUIClipChildren", &CTransform::GetUIClipChildren,
		"SetUIClipChildren", &CTransform::SetUIClipChildren,
		"IsUISizeFromContent", &CTransform::IsUISizeFromContent,
		"SetUISizeFromContent", &CTransform::SetUISizeFromContent
	);

	p_luaState.new_enum<OvCore::ECS::Components::CModelRenderer::EFrustumBehaviour>("FrustumBehaviour", {
		{"DISABLED", OvCore::ECS::Components::CModelRenderer::EFrustumBehaviour::DISABLED},
		// {"DEPRECATED_MODEL_BOUNDS", OvCore::ECS::Components::CModelRenderer::EFrustumBehaviour::DEPRECATED_MODEL_BOUNDS},
		{"MESH_BOUNDS", OvCore::ECS::Components::CModelRenderer::EFrustumBehaviour::MESH_BOUNDS},
		{"CUSTOM_BOUNDS", OvCore::ECS::Components::CModelRenderer::EFrustumBehaviour::CUSTOM_BOUNDS}
	});

	p_luaState.new_usertype<CModelRenderer>("ModelRenderer",
		sol::base_classes, sol::bases<AComponent>(),
		"GetModel", &CModelRenderer::GetModel,
		"SetModel", [](CModelRenderer& p_this, OvRendering::Resources::Model* p_model)
		{
			p_this.SetModel(p_model);
		},
		"GetFrustumBehaviour", &CModelRenderer::GetFrustumBehaviour,
		"SetFrustumBehaviour", &CModelRenderer::SetFrustumBehaviour,
		"GetMaxDrawDistance", &CModelRenderer::GetMaxDrawDistance,
		"SetMaxDrawDistance", &CModelRenderer::SetMaxDrawDistance,
		"SetLodModels", [](CModelRenderer& p_this, sol::table p_levels)
		{
			const size_t count = p_levels.size();
			if (count > CModelRenderer::kMaxLodLevels)
			{
				throw sol::error(std::format("ModelRenderer:SetLodModels: at most {} levels besides the model", CModelRenderer::kMaxLodLevels));
			}

			std::vector<CModelRenderer::LodLevel> levels;
			float previous = 0.0f;

			for (size_t i = 1; i <= count; ++i)
			{
				const auto entry = p_levels.get<sol::object>(i);
				if (entry.get_type() != sol::type::table)
				{
					throw sol::error(std::format("ModelRenderer:SetLodModels: level {} is not a table {{ model, distance }}", i));
				}

				const auto level = entry.as<sol::table>();
				const auto model = level.get<sol::optional<OvRendering::Resources::Model*>>(1);
				const auto distance = level.get<sol::optional<float>>(2);

				if (!model || !model.value())
				{
					throw sol::error(std::format("ModelRenderer:SetLodModels: level {} has no model", i));
				}

				if (!distance || !std::isfinite(distance.value()) || distance.value() <= previous)
				{
					throw sol::error(std::format("ModelRenderer:SetLodModels: level {} must start beyond the level before ({} m)", i, previous));
				}

				if (const auto* own = p_this.GetModel())
				{
					if (const auto why = OvCore::Rendering::LodSelection::CompareBones(own->GetSkeleton(), model.value()->GetSkeleton()))
					{
						throw sol::error(std::format("ModelRenderer:SetLodModels: level {} cannot take the model's pose: {}", i, why.value()));
					}
				}

				levels.push_back({ model.value(), distance.value() });
				previous = distance.value();
			}

			p_this.SetLods(levels);
		},
		"GetLodModels", [](CModelRenderer& p_this, sol::this_state p_state)
		{
			sol::state_view lua{ p_state };
			sol::table result = lua.create_table();
			for (const auto& level : p_this.GetLods())
			{
				result.add(lua.create_table_with(1, level.model, 2, level.distance));
			}
			return result;
		},
		"GetLodLevel", &CModelRenderer::GetLodLevel,
		"GetLodError", [](CModelRenderer& p_this) { return p_this.GetLodError(); },
		"SetLodBias", [](CModelRenderer& p_this, float p_bias)
		{
			if (!std::isfinite(p_bias) || p_bias <= 0.0f)
			{
				throw sol::error("ModelRenderer:SetLodBias: the bias must be a positive number");
			}
			p_this.SetLodBias(p_bias);
		},
		"GetLodBias", &CModelRenderer::GetLodBias
	);

	p_luaState.new_enum<OvCore::Rendering::EVisibilityFlags>("VisibilityFlags", {
		{ "NONE", OvCore::Rendering::EVisibilityFlags::NONE },
		{ "GEOMETRY", OvCore::Rendering::EVisibilityFlags::GEOMETRY },
		{ "SHADOW", OvCore::Rendering::EVisibilityFlags::SHADOW },
		{ "REFLECTION", OvCore::Rendering::EVisibilityFlags::REFLECTION },
		{ "ALL", OvCore::Rendering::EVisibilityFlags::ALL }
	});

	p_luaState.new_usertype<CMaterialRenderer>("MaterialRenderer",
		sol::base_classes, sol::bases<AComponent>(),
		"SetMaterial", &CMaterialRenderer::SetMaterialAtIndex,
		"SetUserMatrixElement", &CMaterialRenderer::SetUserMatrixElement,
		"GetUserMatrixElement", &CMaterialRenderer::GetUserMatrixElement,
		"SetVisibilityFlags", &CMaterialRenderer::SetVisibilityFlags,
		"GetVisibilityFlags", &CMaterialRenderer::GetVisibilityFlags
	);

	p_luaState.new_usertype<CBoneAttachment>("BoneAttachment",
		sol::base_classes, sol::bases<AComponent>(),
		"SetBone", &CBoneAttachment::SetBone,
		"GetBone", &CBoneAttachment::GetBone,
		"SetOffsetPosition", &CBoneAttachment::SetOffsetPosition,
		"GetOffsetPosition", &CBoneAttachment::GetOffsetPosition,
		"SetOffsetRotation", &CBoneAttachment::SetOffsetRotation,
		"GetOffsetRotation", &CBoneAttachment::GetOffsetRotation,
		"SetOffsetScale", &CBoneAttachment::SetOffsetScale,
		"GetOffsetScale", &CBoneAttachment::GetOffsetScale,
		"SetTarget", [](CBoneAttachment& p_this, std::optional<OvCore::Scripting::ActorRef> p_target) {
			p_this.SetTarget(p_target && p_target->guid != 0 ? &p_target->Resolve() : nullptr);
		},
		"GetTarget", [](CBoneAttachment& p_this) -> std::optional<OvCore::Scripting::ActorRef> {
			if (p_this.GetTargetGUID() == 0) return std::nullopt;
			return OvCore::Scripting::ActorRef{ p_this.GetTargetGUID() };
		},
		"IsAttached", &CBoneAttachment::IsAttached
	);

	p_luaState.new_enum<CSkinnedMeshRenderer::EUpdateMode>("AnimationUpdateMode", {
		{ "ALWAYS", CSkinnedMeshRenderer::EUpdateMode::ALWAYS },
		{ "WHEN_VISIBLE", CSkinnedMeshRenderer::EUpdateMode::WHEN_VISIBLE }
	});

	p_luaState.new_usertype<CSkinnedMeshRenderer>("SkinnedMeshRenderer",
		sol::base_classes, sol::bases<AComponent>(),
		"GetLayerCount", &CSkinnedMeshRenderer::GetLayerCount,
		"AddLayer", &CSkinnedMeshRenderer::AddLayer,
		"RemoveLayer", &CSkinnedMeshRenderer::RemoveLayer,
		"Play", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { p_this.Play(p_layer.value_or(0)); },
		"Pause", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { p_this.Pause(p_layer.value_or(0)); },
		"Stop", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { p_this.Stop(p_layer.value_or(0)); },
		"IsPlaying", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.IsPlaying(p_layer.value_or(0)); },
		"SetLooping", [](CSkinnedMeshRenderer& p_this, bool p_value, std::optional<uint32_t> p_layer) { p_this.SetLooping(p_value, p_layer.value_or(0)); },
		"IsLooping", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.IsLooping(p_layer.value_or(0)); },
		"SetPlaybackSpeed", [](CSkinnedMeshRenderer& p_this, float p_value, std::optional<uint32_t> p_layer) { p_this.SetPlaybackSpeed(p_value, p_layer.value_or(0)); },
		"GetPlaybackSpeed", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetPlaybackSpeed(p_layer.value_or(0)); },
		"SetLayerWeight", [](CSkinnedMeshRenderer& p_this, float p_value, std::optional<uint32_t> p_layer) { p_this.SetLayerWeight(p_value, p_layer.value_or(0)); },
		"GetLayerWeight", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetLayerWeight(p_layer.value_or(0)); },
		"SetLayerMask", [](CSkinnedMeshRenderer& p_this, const std::string& p_nodeName, std::optional<uint32_t> p_layer) { p_this.SetLayerMask(p_nodeName, p_layer.value_or(0)); },
		"GetLayerMask", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetLayerMask(p_layer.value_or(0)); },
		"SetMeshBoundsScale", &CSkinnedMeshRenderer::SetMeshBoundsScale,
		"GetMeshBoundsScale", &CSkinnedMeshRenderer::GetMeshBoundsScale,
		"SetAnimationBoneMap", [](CSkinnedMeshRenderer& p_this, sol::table p_map, std::optional<uint32_t> p_layer)
		{
			OvCore::Animation::BoneMap boneMap;

			for (const auto& [key, value] : p_map)
			{
				if (!key.is<std::string>() || !value.is<std::string>())
				{
					throw sol::error("SkinnedMeshRenderer:SetAnimationBoneMap takes a table of model bone names to clip bone names");
				}

				boneMap[key.as<std::string>()] = value.as<std::string>();
			}

			p_this.SetAnimationBoneMap(boneMap, p_layer.value_or(0));
		},
		"GetAnimationBoneMap", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer, sol::this_state p_state)
		{
			sol::state_view lua(p_state);
			sol::table result = lua.create_table();

			for (const auto& [modelBone, clipBone] : p_this.GetAnimationBoneMap(p_layer.value_or(0)))
			{
				result[modelBone] = clipBone;
			}

			return result;
		},
		"GetAnimationSourceError", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetAnimationSourceError(p_layer.value_or(0)); },
		"SetUpdateMode", &CSkinnedMeshRenderer::SetUpdateMode,
		"GetUpdateMode", &CSkinnedMeshRenderer::GetUpdateMode,
		"WasVisible", &CSkinnedMeshRenderer::WasVisible,
		"GetPoseEvaluationCount", &CSkinnedMeshRenderer::GetPoseEvaluationCount,
		"GetSkeletonUpdateCount", &CSkinnedMeshRenderer::GetSkeletonUpdateCount,
		"SetTime", [](CSkinnedMeshRenderer& p_this, float p_timeSeconds, std::optional<uint32_t> p_layer) { p_this.SetTime(p_timeSeconds, p_layer.value_or(0)); },
		"GetTime", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetTime(p_layer.value_or(0)); },
		"SetAnimationSourceModel", sol::overload(
			[](CSkinnedMeshRenderer& p_this, OvRendering::Resources::Model* p_model, std::optional<uint32_t> p_layer) { p_this.SetAnimationSourceModel(p_model, p_layer.value_or(0)); },
			[](CSkinnedMeshRenderer& p_this, const OvCore::Scripting::AssetRef& p_asset, std::optional<uint32_t> p_layer) { p_this.SetAnimationSourceModel(p_asset.path, p_layer.value_or(0)); }
		),
		"GetAnimationSourceModel", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetAnimationSourceModel(p_layer.value_or(0)); },
		"IsAnimationSourceCompatible", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.IsAnimationSourceCompatible(p_layer.value_or(0)); },
		"GetAnimationCount", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetAnimationCount(p_layer.value_or(0)); },
		"GetAnimationName", [](CSkinnedMeshRenderer& p_this, uint32_t p_index, std::optional<uint32_t> p_layer) { return p_this.GetAnimationName(p_index, p_layer.value_or(0)); },
		"SetAnimation", sol::overload(
			[](CSkinnedMeshRenderer& p_this, const std::string& p_name, std::optional<uint32_t> p_layer)
			{
				return p_this.SetAnimation(p_name, p_layer.value_or(0));
			},
			[](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_index, std::optional<uint32_t> p_layer)
			{
				return p_this.SetAnimation(p_index, p_layer.value_or(0));
			}
		),
		"GetActiveAnimationIndex", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetActiveAnimationIndex(p_layer.value_or(0)); },
		"GetActiveAnimationName", [](CSkinnedMeshRenderer& p_this, std::optional<uint32_t> p_layer) { return p_this.GetActiveAnimationName(p_layer.value_or(0)); },
		"GetBoneCount", &CSkinnedMeshRenderer::GetBoneCount,
		"GetBoneName", &CSkinnedMeshRenderer::GetBoneName,
		"GetBoneIndex", &CSkinnedMeshRenderer::GetBoneIndex,
		"GetBoneLocalPosition", &CSkinnedMeshRenderer::GetBoneLocalPosition,
		"GetBoneLocalRotation", &CSkinnedMeshRenderer::GetBoneLocalRotation,
		"GetBoneLocalScale", &CSkinnedMeshRenderer::GetBoneLocalScale,
		"GetBoneGlobalPosition", &CSkinnedMeshRenderer::GetBoneGlobalPosition,
		"GetBoneGlobalRotation", &CSkinnedMeshRenderer::GetBoneGlobalRotation,
		"GetBoneGlobalScale", &CSkinnedMeshRenderer::GetBoneGlobalScale,
		"SetBoneLocalPosition", &CSkinnedMeshRenderer::SetBoneLocalPosition,
		"SetBoneLocalRotation", &CSkinnedMeshRenderer::SetBoneLocalRotation,
		"SetBoneLocalScale", &CSkinnedMeshRenderer::SetBoneLocalScale,
		"StartRagdoll", [](CSkinnedMeshRenderer& p_this, sol::table p_parts, sol::optional<FVector3> p_linearVelocity, sol::optional<sol::object> p_drive)
		{
			std::vector<CSkinnedMeshRenderer::RagdollPart> parts;

			for (size_t index = 1; index <= p_parts.size(); ++index)
			{
				const sol::optional<sol::table> entry = p_parts[index];
				if (!entry.has_value())
				{
					continue;
				}

				CSkinnedMeshRenderer::RagdollPart part;
				part.bone = entry->get_or<std::string>("Bone", "");
				part.to = entry->get_or<std::string>("To", "");
				part.length = entry->get_or("Length", part.length);
				part.radius = entry->get_or("Radius", part.radius);
				part.mass = entry->get_or("Mass", part.mass);
				part.swing = entry->get_or("Swing", part.swing);
				part.twist = entry->get_or("Twist", part.twist);

				const auto read = [&entry](const char* p_field, const char* p_type, auto& p_value)
				{
					using Value = std::decay_t<decltype(*p_value)>;
					const sol::object value = (*entry)[p_field];

					if (value.get_type() == sol::type::lua_nil)
					{
						return;
					}

					// Lua would take a string of digits for a number
					if (!value.is<Value>() || (std::is_same_v<Value, float> && value.get_type() != sol::type::number))
					{
						throw sol::error(std::format("SkinnedMeshRenderer:StartRagdoll: a part's '{}' must be a {}", p_field, p_type));
					}

					p_value = value.as<Value>();
				};

				std::optional<float> width;
				std::optional<float> swingAcross;
				read("Direction", "Vector3", part.direction);
				read("Width", "number", width);
				read("WidthAxis", "Vector3", part.widthAxis);
				read("Rest", "Quaternion", part.rest);
				read("SwingAxis", "Vector3", part.swingAxis);
				read("SwingAcross", "number", swingAcross);
				part.width = width.value_or(part.width);
				part.swingAcross = swingAcross.value_or(part.swingAcross);
				parts.push_back(std::move(part));
			}

			// The drive is a table of known keys, each of its type, or nothing
			CSkinnedMeshRenderer::RagdollDrive drive;
			const sol::type driveType = p_drive.has_value() ? p_drive->get_type() : sol::type::lua_nil;

			if (driveType != sol::type::lua_nil && driveType != sol::type::none)
			{
				if (driveType != sol::type::table)
				{
					throw sol::error("SkinnedMeshRenderer:StartRagdoll: the drive is a table { Driven, Strength, RootStrength, JointLoad, KeepMasses }");
				}

				for (const auto& [key, value] : p_drive->as<sol::table>())
				{
					const std::string name = key.is<std::string>() ? key.as<std::string>() : std::string{};
					const sol::type type = value.get_type();

					if (name == "Driven" && type == sol::type::boolean) drive.driven = value.as<bool>();
					else if (name == "Strength" && type == sol::type::number) drive.strength = value.as<float>();
					else if (name == "RootStrength" && type == sol::type::number) drive.rootStrength = value.as<float>();
					else if (name == "JointLoad" && type == sol::type::number) drive.jointLoad = value.as<float>();
					else if (name == "KeepMasses" && type == sol::type::boolean) drive.keepMasses = value.as<bool>();
					else if (name == "Driven" || name == "KeepMasses") throw sol::error(std::format("SkinnedMeshRenderer:StartRagdoll: '{}' must be a boolean", name));
					else if (name == "Strength" || name == "RootStrength" || name == "JointLoad") throw sol::error(std::format("SkinnedMeshRenderer:StartRagdoll: '{}' must be a number", name));
					else throw sol::error(std::format("SkinnedMeshRenderer:StartRagdoll: unknown drive setting '{}' (Driven, Strength, RootStrength, JointLoad, KeepMasses)", name));
				}
			}

			return p_this.StartRagdoll(parts, p_linearVelocity.value_or(FVector3::Zero), drive);
		},
		"StopRagdoll", &CSkinnedMeshRenderer::StopRagdoll,
		"IsRagdoll", &CSkinnedMeshRenderer::IsRagdoll,
		"AddRagdollImpulse", &CSkinnedMeshRenderer::AddRagdollImpulse,
		"IsRagdollDriven", &CSkinnedMeshRenderer::IsRagdollDriven,
		"KeepRagdollTargets", &CSkinnedMeshRenderer::KeepRagdollTargets,
		// Lua would take a string of digits for a number: a strength is refused unless it is one
		"SetRagdollStrength", [](CSkinnedMeshRenderer& p_this, sol::object p_strength, sol::object p_boneName)
		{
			if (p_strength.get_type() != sol::type::number)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollStrength: the strength must be a number");
			}

			if (p_boneName.valid() && p_boneName.get_type() != sol::type::lua_nil && p_boneName.get_type() != sol::type::string)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollStrength: the bone must be a name");
			}

			return p_this.SetRagdollStrength(p_strength.as<float>(), p_boneName.is<std::string>() ? p_boneName.as<std::string>() : std::string{});
		},
		"SetRagdollRootStrength", [](CSkinnedMeshRenderer& p_this, sol::object p_strength)
		{
			if (p_strength.get_type() != sol::type::number)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollRootStrength: the strength must be a number");
			}

			return p_this.SetRagdollRootStrength(p_strength.as<float>());
		},
		"SetRagdollRange", [](CSkinnedMeshRenderer& p_this, sol::object p_share, sol::object p_boneName)
		{
			if (p_share.get_type() != sol::type::number)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollRange: the share must be a number");
			}

			if (p_boneName.valid() && p_boneName.get_type() != sol::type::lua_nil && p_boneName.get_type() != sol::type::string)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollRange: the bone must be a name");
			}

			return p_this.SetRagdollRange(p_share.as<float>(), p_boneName.is<std::string>() ? p_boneName.as<std::string>() : std::string{});
		},
		"SetRagdollLoads", [](CSkinnedMeshRenderer& p_this, sol::object p_boneName, sol::object p_loads)
		{
			if (p_boneName.get_type() != sol::type::string)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollLoads: the bone must be a name");
			}

			if (p_loads.get_type() != sol::type::table)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollLoads: the loads are a list of { Mass, Position }");
			}

			std::vector<OvPhysics::Settings::RagdollLoad> loads;
			const sol::table list = p_loads.as<sol::table>();

			for (size_t index = 1; index <= list.size(); ++index)
			{
				const sol::object entry = list[index];
				if (entry.get_type() != sol::type::table)
				{
					throw sol::error("SkinnedMeshRenderer:SetRagdollLoads: a load is a table { Mass, Position }");
				}

				const sol::object mass = entry.as<sol::table>()["Mass"];
				const sol::object position = entry.as<sol::table>()["Position"];

				// Lua would take a string of digits for a number
				if (mass.get_type() != sol::type::number || !(mass.as<float>() > 0.0f) || !std::isfinite(mass.as<float>()))
				{
					throw sol::error("SkinnedMeshRenderer:SetRagdollLoads: a load's 'Mass' must be a number above 0");
				}

				if (!position.is<FVector3>() || !std::isfinite(FVector3::Length(position.as<FVector3>())))
				{
					throw sol::error("SkinnedMeshRenderer:SetRagdollLoads: a load's 'Position' must be a Vector3 of finite numbers");
				}

				loads.push_back({ mass.as<float>(), position.as<FVector3>() });
			}

			return p_this.SetRagdollLoads(p_boneName.as<std::string>(), loads);
		},
		"SetRagdollIterations", [](CSkinnedMeshRenderer& p_this, sol::object p_velocity, sol::object p_position)
		{
			const auto read = [](const sol::object& p_count, const char* p_name)
			{
				const double count = p_count.get_type() == sol::type::number ? p_count.as<double>() : -1.0;

				if (count < 0.0 || count != std::floor(count))
				{
					throw sol::error(std::format("SkinnedMeshRenderer:SetRagdollIterations: the {} iterations must be a positive integer, or 0", p_name));
				}

				return static_cast<uint32_t>(std::min(count, 255.0));
			};

			return p_this.SetRagdollIterations(read(p_velocity, "velocity"), read(p_position, "position"));
		},
		"SetRagdollCollisionLayer", [](CSkinnedMeshRenderer& p_this, sol::object p_layer, sol::object p_boneName)
		{
			constexpr int kLastLayer = OvPhysics::Settings::PhysicsSettings::kLayerCount - 1;

			const double number = p_layer.get_type() == sol::type::number ? p_layer.as<double>() : std::numeric_limits<double>::quiet_NaN();

			if (number != std::floor(number))
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollCollisionLayer: the layer must be an integer");
			}

			if (p_boneName.valid() && p_boneName.get_type() != sol::type::lua_nil && p_boneName.get_type() != sol::type::string)
			{
				throw sol::error("SkinnedMeshRenderer:SetRagdollCollisionLayer: the bone must be a name");
			}

			const auto layer = static_cast<uint16_t>(std::clamp(number, 0.0, static_cast<double>(kLastLayer)));
			if (layer != number)
			{
				OVLOG_WARNING(std::format("SkinnedMeshRenderer:SetRagdollCollisionLayer: no layer {}, {} is used", number, layer));
			}

			return p_this.SetRagdollCollisionLayer(layer, p_boneName.is<std::string>() ? p_boneName.as<std::string>() : std::string{});
		},
		"GetRagdollCenterOfMass", &CSkinnedMeshRenderer::GetRagdollCenterOfMass,
		"GetRagdollPartVelocity", &CSkinnedMeshRenderer::GetRagdollPartVelocity,
		"GetRagdollRootOffset", &CSkinnedMeshRenderer::GetRagdollRootOffset,
		"CastRay", [](CSkinnedMeshRenderer& p_this, const FVector3& p_origin, const FVector3& p_direction, float p_distance)
		{
			return sol::as_table(p_this.CastRay(p_origin, p_direction, p_distance));
		}
	);

	// The vectors are given as copies, as those of a PhysicsHit are
	p_luaState.new_usertype<OvCore::Animation::SkinHit>("SkinHit",
		sol::no_constructor,
		"Point", sol::readonly_property([](const OvCore::Animation::SkinHit& p_hit) { return p_hit.point; }),
		"Normal", sol::readonly_property([](const OvCore::Animation::SkinHit& p_hit) { return p_hit.normal; }),
		"Distance", sol::readonly(&OvCore::Animation::SkinHit::distance),
		"Bone", sol::readonly_property([](const OvCore::Animation::SkinHit& p_hit) { return p_hit.bone; }),
		"Material", sol::readonly(&OvCore::Animation::SkinHit::materialIndex),
		"Entering", sol::readonly(&OvCore::Animation::SkinHit::entering)
	);

	p_luaState.new_enum<OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode>("CollisionDetectionMode", {
		{"DISCRETE", OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode::DISCRETE},
		{"CONTINUOUS", OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode::CONTINUOUS}
	});

	p_luaState.new_usertype<CPhysicalObject>("PhysicalObject",
		sol::base_classes, sol::bases<AComponent>(),
		"GetMass", &CPhysicalObject::GetMass,
		"SetMass", &CPhysicalObject::SetMass,
		"SetMassParts", [](CPhysicalObject& p_this, sol::object p_parts) { p_this.SetMassParts(ReadMassParts(p_parts)); },
		"GetCenterOfMass", &CPhysicalObject::GetCenterOfMass,
		"GetFriction", &CPhysicalObject::GetFriction,
		"SetFriction", &CPhysicalObject::SetFriction,
		"GetBounciness", &CPhysicalObject::GetBounciness,
		"SetBounciness", &CPhysicalObject::SetBounciness,
		"SetLinearVelocity", &CPhysicalObject::SetLinearVelocity,
		"SetAngularVelocity", &CPhysicalObject::SetAngularVelocity,
		"GetLinearVelocity", &CPhysicalObject::GetLinearVelocity,
		"GetAngularVelocity", &CPhysicalObject::GetAngularVelocity,
		"SetLinearFactor", &CPhysicalObject::SetLinearFactor,
		"SetAngularFactor", &CPhysicalObject::SetAngularFactor,
		"GetLinearFactor", &CPhysicalObject::GetLinearFactor,
		"GetAngularFactor", &CPhysicalObject::GetAngularFactor,
		"IsTrigger", &CPhysicalObject::IsTrigger,
		"SetTrigger", &CPhysicalObject::SetTrigger,
		"AddForce", &CPhysicalObject::AddForce,
		"AddImpulse", &CPhysicalObject::AddImpulse,
		"AddForceAtPoint", &CPhysicalObject::AddForceAtPoint,
		"AddImpulseAtPoint", &CPhysicalObject::AddImpulseAtPoint,
		"AddTorque", &CPhysicalObject::AddTorque,
		"AddAngularImpulse", &CPhysicalObject::AddAngularImpulse,
		"GetTorqueFor", &CPhysicalObject::GetTorqueFor,
		"ClearForces", &CPhysicalObject::ClearForces,
		"SetCollisionDetectionMode", &CPhysicalObject::SetCollisionDetectionMode,
		"GetCollisionMode", &CPhysicalObject::GetCollisionDetectionMode,
		"SetKinematic", &CPhysicalObject::SetKinematic,
		"IsStatic", &CPhysicalObject::IsStatic,
		"SetStatic", &CPhysicalObject::SetStatic,
		"IsDebris", &CPhysicalObject::IsDebris,
		"SetDebris", &CPhysicalObject::SetDebris,
		"IsSleeping", &CPhysicalObject::IsSleeping,
		"WakeUp", &CPhysicalObject::WakeUp,
		"IsInterpolated", &CPhysicalObject::IsInterpolated,
		"SetInterpolated", &CPhysicalObject::SetInterpolated,
		"GetCollisionLayer", [](CPhysicalObject& p_this) { return static_cast<int>(p_this.GetCollisionLayer()); },
		"SetCollisionLayer", [](CPhysicalObject& p_this, int p_layer)
		{
			constexpr int kLastLayer = OvPhysics::Settings::PhysicsSettings::kLayerCount - 1;
			if (p_layer < 0 || p_layer > kLastLayer)
			{
				OVLOG_WARNING(std::format("PhysicalObject:SetCollisionLayer: no layer {}, {} is used", p_layer, std::clamp(p_layer, 0, kLastLayer)));
			}

			p_this.SetCollisionLayer(static_cast<uint16_t>(std::clamp(p_layer, 0, kLastLayer)));
		}
	);

	p_luaState.new_usertype<CPhysicalBox>("PhysicalBox",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"GetSize", &CPhysicalBox::GetSize,
		"SetSize", &CPhysicalBox::SetSize
	);

	p_luaState.new_usertype<CPhysicalSphere>("PhysicalSphere",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"GetRadius", &CPhysicalSphere::GetRadius,
		"SetRadius", &CPhysicalSphere::SetRadius
	);

	p_luaState.new_usertype<CPhysicalCapsule>("PhysicalCapsule",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"GetRadius", &CPhysicalCapsule::GetRadius,
		"SetRadius", &CPhysicalCapsule::SetRadius,
		"GetHeight", &CPhysicalCapsule::GetHeight,
		"SetHeight", &CPhysicalCapsule::SetHeight
	);

	p_luaState.new_usertype<CPhysicalHeightField>("PhysicalHeightField",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"SetHeights", &SetHeights,
		"GetHeights", [](CPhysicalHeightField& p_this) {
			// A hole as math.huge, as SetHeights takes it
			std::vector<double> heights(p_this.GetHeights().begin(), p_this.GetHeights().end());
			for (double& height : heights)
			{
				if (OvCore::Terrain::IsHole(static_cast<float>(height)))
				{
					height = std::numeric_limits<double>::infinity();
				}
			}
			return sol::as_table(std::move(heights));
		},
		"GetSampleCount", &CPhysicalHeightField::GetSampleCount,
		"GetSpacing", &CPhysicalHeightField::GetSpacing,
		"SetSpacing", [](CPhysicalHeightField& p_this, float p_spacing) {
			if (!std::isfinite(p_spacing) || p_spacing <= 0.0f)
			{
				throw sol::error("PhysicalHeightField:SetSpacing: the spacing must be a positive number");
			}
			p_this.SetSpacing(p_spacing);
		},
		"SetHeightmap", [](CPhysicalHeightField& p_this, const std::string& p_path) { p_this.SetHeightmap(p_path); },
		"GetHeightmap", &CPhysicalHeightField::GetHeightmap,
		"GetHeightmapError", [](CPhysicalHeightField& p_this) { return p_this.GetHeightmapError(); },
		"SetHeightScale", &CPhysicalHeightField::SetHeightScale,
		"GetHeightScale", &CPhysicalHeightField::GetHeightScale,
		"SetHeightOffset", &CPhysicalHeightField::SetHeightOffset,
		"GetHeightOffset", &CPhysicalHeightField::GetHeightOffset,
		"GetHeightAt", &CPhysicalHeightField::GetHeightAt,
		"GetNormalAt", &CPhysicalHeightField::GetNormalAt
	);

	p_luaState.new_enum<CCharacterController::EGroundState>("CharacterGroundState", {
		{"ON_GROUND", CCharacterController::EGroundState::ON_GROUND},
		{"ON_STEEP_GROUND", CCharacterController::EGroundState::ON_STEEP_GROUND},
		{"NOT_SUPPORTED", CCharacterController::EGroundState::NOT_SUPPORTED},
		{"IN_AIR", CCharacterController::EGroundState::IN_AIR}
	});

	p_luaState.new_usertype<CCharacterController>("CharacterController",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"GetRadius", &CCharacterController::GetRadius,
		"SetRadius", &CCharacterController::SetRadius,
		"GetHeight", &CCharacterController::GetHeight,
		"SetHeight", &CCharacterController::SetHeight,
		"GetMaxSlopeAngle", &CCharacterController::GetMaxSlopeAngle,
		"SetMaxSlopeAngle", &CCharacterController::SetMaxSlopeAngle,
		"GetStepHeight", &CCharacterController::GetStepHeight,
		"SetStepHeight", &CCharacterController::SetStepHeight,
		"GetGroundSnapDistance", &CCharacterController::GetGroundSnapDistance,
		"SetGroundSnapDistance", &CCharacterController::SetGroundSnapDistance,
		"GetGravityFactor", &CCharacterController::GetGravityFactor,
		"SetGravityFactor", &CCharacterController::SetGravityFactor,
		"GetPushStrength", &CCharacterController::GetPushStrength,
		"SetPushStrength", &CCharacterController::SetPushStrength,
		"GetObstacleMass", &CCharacterController::GetObstacleMass,
		"SetObstacleMass", &CCharacterController::SetObstacleMass,
		"GetRealVelocity", &CCharacterController::GetRealVelocity,
		"GetGroundState", &CCharacterController::GetGroundState,
		"IsGrounded", &CCharacterController::IsGrounded,
		"GetGroundNormal", &CCharacterController::GetGroundNormal,
		"GetGroundPoint", &CCharacterController::GetGroundPoint,
		"GetGroundVelocity", &CCharacterController::GetGroundVelocity,
		"GetGroundObject", &CCharacterController::GetGroundObject
	);

	p_luaState.new_usertype<CPhysicalMesh>("PhysicalMesh",
		sol::base_classes, sol::bases<CPhysicalObject, AComponent>(),
		"SetTriangles", &SetTriangles,
		"SetMesh", [](CPhysicalMesh& p_mesh, const OvCore::Helpers::MeshData& p_data) {
			std::vector<float> positions;
			positions.reserve(p_data.vertices.size() * 3);

			for (const auto& vertex : p_data.vertices)
			{
				positions.insert(positions.end(), { vertex.position[0], vertex.position[1], vertex.position[2] });
			}

			return p_mesh.SetTriangles(std::move(positions), p_data.indices);
		},
		"GetTriangleCount", &CPhysicalMesh::GetTriangleCount
	);

	p_luaState.new_enum<OvRendering::Settings::EProjectionMode>("ProjectionMode", {
		{"ORTHOGRAPHIC", OvRendering::Settings::EProjectionMode::ORTHOGRAPHIC},
		{"PERSPECTIVE", OvRendering::Settings::EProjectionMode::PERSPECTIVE}
		});

	p_luaState.new_usertype<CCamera>("Camera",
		sol::base_classes, sol::bases<AComponent>(),
		"GetFov", &CCamera::GetFov,
		"GetSize", &CCamera::GetSize,
		"GetNear", &CCamera::GetNear,
		"GetFar", &CCamera::GetFar,
		"GetClearColor", &CCamera::GetClearColor,
		"SetFov", &CCamera::SetFov,
		"SetSize", &CCamera::SetSize,
		"SetNear", &CCamera::SetNear,
		"SetFar", &CCamera::SetFar,
		"SetClearColor", &CCamera::SetClearColor,
		"HasFrustumGeometryCulling", &CCamera::HasFrustumGeometryCulling,
		"HasFrustumLightCulling", &CCamera::HasFrustumLightCulling,
		"HasDepthPrePass", &CCamera::HasDepthPrePass,
		"GetProjectionMode", &CCamera::GetProjectionMode,
		"SetFrustumGeometryCulling", &CCamera::SetFrustumGeometryCulling,
		"SetFrustumLightCulling", &CCamera::SetFrustumLightCulling,
		"SetDepthPrePass", &CCamera::SetDepthPrePass,
		"SetProjectionMode", &CCamera::SetProjectionMode,
		"SetTargetTexture", &SetCameraTargetTexture,
		"GetTargetTexture", &CCamera::GetTargetTexture,
		// From the camera's transform as it stands now, for a view of the given size (the game's view by default)
		"GetViewMatrix", [](CCamera& p_this) { return p_this.GetCamera().CalculateViewMatrix(); },
		"GetProjectionMatrix", [](CCamera& p_this, std::optional<FVector2> p_renderSize) {
			const auto size = RenderSizeOr(p_renderSize);
			const auto width = static_cast<uint16_t>(std::clamp(size.x, 1.0f, 65535.0f));
			const auto height = static_cast<uint16_t>(std::clamp(size.y, 1.0f, 65535.0f));
			return p_this.GetCamera().CalculateProjectionMatrix(width, height);
		},
		// A world position on the view, in pixels from its top-left corner, and its depth in front of the camera; nothing
		// for a position on or behind the camera's plane
		"WorldToScreen", [](CCamera& p_this, const FVector3& p_position, std::optional<FVector2> p_renderSize) -> std::tuple<std::optional<FVector2>, std::optional<float>> {
			const auto size = RenderSizeOr(p_renderSize);
			const auto width = static_cast<uint16_t>(std::clamp(size.x, 1.0f, 65535.0f));
			const auto height = static_cast<uint16_t>(std::clamp(size.y, 1.0f, 65535.0f));
			const auto& camera = p_this.GetCamera();
			const FVector4 viewPosition = camera.CalculateViewMatrix() * FVector4{ p_position.x, p_position.y, p_position.z, 1.0f };
			const FVector4 clip = camera.CalculateProjectionMatrix(width, height) * viewPosition;
			const float depth = -viewPosition.z;

			if (depth <= 0.0f || clip.w == 0.0f)
			{
				return { std::nullopt, std::nullopt };
			}

			return { FVector2{ (clip.x / clip.w * 0.5f + 0.5f) * size.x, (0.5f - clip.y / clip.w * 0.5f) * size.y }, depth };
		}
	);

	p_luaState.new_enum<UI::CCanvas::EScalerMode>("CanvasScalerMode", {
		{"CONSTANT_PIXEL_SIZE", UI::CCanvas::EScalerMode::CONSTANT_PIXEL_SIZE},
		{"SCALE_WITH_SCREEN_SIZE", UI::CCanvas::EScalerMode::SCALE_WITH_SCREEN_SIZE}
	});

	p_luaState.new_enum<UI::CCanvas::EScreenMatchMode>("CanvasScreenMatchMode", {
		{"MATCH_WIDTH_OR_HEIGHT", UI::CCanvas::EScreenMatchMode::MATCH_WIDTH_OR_HEIGHT},
		{"EXPAND", UI::CCanvas::EScreenMatchMode::EXPAND},
		{"SHRINK", UI::CCanvas::EScreenMatchMode::SHRINK}
	});

	p_luaState.new_enum<UI::CCanvas::ERenderMode>("CanvasRenderMode", {
		{"SCREEN_SPACE", UI::CCanvas::ERenderMode::SCREEN_SPACE},
		{"WORLD_SPACE", UI::CCanvas::ERenderMode::WORLD_SPACE}
	});

	p_luaState.new_enum<CTransform::EUIAnchorPreset>("AnchorPreset", {
		{"TOP_LEFT", CTransform::EUIAnchorPreset::TOP_LEFT},
		{"TOP_CENTER", CTransform::EUIAnchorPreset::TOP_CENTER},
		{"TOP_RIGHT", CTransform::EUIAnchorPreset::TOP_RIGHT},
		{"MIDDLE_LEFT", CTransform::EUIAnchorPreset::MIDDLE_LEFT},
		{"CENTER", CTransform::EUIAnchorPreset::CENTER},
		{"MIDDLE_RIGHT", CTransform::EUIAnchorPreset::MIDDLE_RIGHT},
		{"BOTTOM_LEFT", CTransform::EUIAnchorPreset::BOTTOM_LEFT},
		{"BOTTOM_CENTER", CTransform::EUIAnchorPreset::BOTTOM_CENTER},
		{"BOTTOM_RIGHT", CTransform::EUIAnchorPreset::BOTTOM_RIGHT},
		{"HORIZONTAL_STRETCH_TOP", CTransform::EUIAnchorPreset::HORIZONTAL_STRETCH_TOP},
		{"HORIZONTAL_STRETCH_MIDDLE", CTransform::EUIAnchorPreset::HORIZONTAL_STRETCH_MIDDLE},
		{"HORIZONTAL_STRETCH_BOTTOM", CTransform::EUIAnchorPreset::HORIZONTAL_STRETCH_BOTTOM},
		{"VERTICAL_STRETCH_LEFT", CTransform::EUIAnchorPreset::VERTICAL_STRETCH_LEFT},
		{"VERTICAL_STRETCH_CENTER", CTransform::EUIAnchorPreset::VERTICAL_STRETCH_CENTER},
		{"VERTICAL_STRETCH_RIGHT", CTransform::EUIAnchorPreset::VERTICAL_STRETCH_RIGHT},
		{"STRETCH_BOTH", CTransform::EUIAnchorPreset::STRETCH_BOTH}
	});

	p_luaState.new_enum<UI::CLayoutGroup::EDirection>("LayoutDirection", {
		{"HORIZONTAL", UI::CLayoutGroup::EDirection::HORIZONTAL},
		{"VERTICAL", UI::CLayoutGroup::EDirection::VERTICAL}
	});

	p_luaState.new_enum<UI::CLayoutGroup::EHorizontalAlignment>("LayoutHorizontalAlignment", {
		{"LEFT", UI::CLayoutGroup::EHorizontalAlignment::LEFT},
		{"CENTER", UI::CLayoutGroup::EHorizontalAlignment::CENTER},
		{"RIGHT", UI::CLayoutGroup::EHorizontalAlignment::RIGHT}
	});

	p_luaState.new_enum<UI::CLayoutGroup::EVerticalAlignment>("LayoutVerticalAlignment", {
		{"TOP", UI::CLayoutGroup::EVerticalAlignment::TOP},
		{"CENTER", UI::CLayoutGroup::EVerticalAlignment::CENTER},
		{"BOTTOM", UI::CLayoutGroup::EVerticalAlignment::BOTTOM}
	});

	p_luaState.new_enum<UI::CText::EHorizontalAlignment>("TextHorizontalAlignment", {
		{"LEFT", UI::CText::EHorizontalAlignment::LEFT},
		{"CENTER", UI::CText::EHorizontalAlignment::CENTER},
		{"RIGHT", UI::CText::EHorizontalAlignment::RIGHT}
	});

	p_luaState.new_enum<UI::CText::EVerticalAlignment>("TextVerticalAlignment", {
		{"TOP", UI::CText::EVerticalAlignment::TOP},
		{"CENTER", UI::CText::EVerticalAlignment::CENTER},
		{"BOTTOM", UI::CText::EVerticalAlignment::BOTTOM}
	});

	p_luaState.new_usertype<UI::CCanvas>("Canvas",
		sol::base_classes, sol::bases<AComponent>(),
		"GetReferenceResolution", [](UI::CCanvas& p_this) -> FVector2 { return p_this.GetReferenceResolution(); },
		"SetReferenceResolution", &UI::CCanvas::SetReferenceResolution,
		"GetScaleFactor", &UI::CCanvas::GetScaleFactor,
		"SetScaleFactor", &UI::CCanvas::SetScaleFactor,
		"GetScalerMode", &UI::CCanvas::GetScalerMode,
		"SetScalerMode", &UI::CCanvas::SetScalerMode,
		"GetScreenMatchMode", &UI::CCanvas::GetScreenMatchMode,
		"SetScreenMatchMode", &UI::CCanvas::SetScreenMatchMode,
		"GetMatchWidthOrHeight", &UI::CCanvas::GetMatchWidthOrHeight,
		"SetMatchWidthOrHeight", &UI::CCanvas::SetMatchWidthOrHeight,
		"GetRenderMode", &UI::CCanvas::GetRenderMode,
		"SetRenderMode", &UI::CCanvas::SetRenderMode,
		"GetWorldScale", &UI::CCanvas::GetWorldScale,
		"SetWorldScale", &UI::CCanvas::SetWorldScale,
		// As the engine draws it, for a view of the given size (the game's view by default)
		"GetScale", [](UI::CCanvas& p_this, std::optional<FVector2> p_renderSize) {
			return OvCore::Rendering::UIRenderingUtils::GetCanvasScale(p_this, RenderSizeOr(p_renderSize));
		},
		"GetSize", [](UI::CCanvas& p_this, std::optional<FVector2> p_renderSize) -> FVector2 {
			return OvCore::Rendering::UIRenderingUtils::GetCanvasSize(p_this, RenderSizeOr(p_renderSize));
		}
	);

	// Shapes drawn on a UI element, in its space: from its top-left corner, Y down
	p_luaState.new_usertype<UI::CDrawing>("Drawing",
		sol::base_classes, sol::bases<AComponent>(),
		"Clear", &UI::CDrawing::Clear,
		"DrawRect", [](UI::CDrawing& p_this, float p_x, float p_y, float p_width, float p_height, const FVector4& p_color)
		{
			p_this.DrawRect({ p_x, p_y }, { p_width, p_height }, p_color);
		},
		"DrawGradient", [](UI::CDrawing& p_this, float p_x, float p_y, float p_width, float p_height, const FVector4& p_from, const FVector4& p_to, sol::optional<bool> p_horizontal)
		{
			p_this.DrawGradient({ p_x, p_y }, { p_width, p_height }, p_from, p_to, p_horizontal.value_or(false));
		},
		"DrawOutline", [](UI::CDrawing& p_this, float p_x, float p_y, float p_width, float p_height, float p_thickness, const FVector4& p_color)
		{
			p_this.DrawOutline({ p_x, p_y }, { p_width, p_height }, p_thickness, p_color);
		},
		"DrawLine", [](UI::CDrawing& p_this, float p_x1, float p_y1, float p_x2, float p_y2, float p_thickness, const FVector4& p_color)
		{
			p_this.DrawLine({ p_x1, p_y1 }, { p_x2, p_y2 }, p_thickness, p_color);
		},
		"DrawPolyline", [](UI::CDrawing& p_this, const sol::table& p_points, float p_thickness, const FVector4& p_color, sol::optional<bool> p_closed)
		{
			// A point is a Vector2, or a table with x, y and its own width w
			std::vector<UI::CDrawing::PolylinePoint> points;
			const size_t count = p_points.size();
			points.reserve(count);

			for (size_t index = 1; index <= count; ++index)
			{
				const sol::object point = p_points[index];

				if (point.is<FVector2>())
				{
					points.push_back({ point.as<FVector2>(), 0.0f });
				}
				else if (point.get_type() == sol::type::table)
				{
					const sol::table fields = point.as<sol::table>();
					const sol::optional<float> x = fields["x"];
					const sol::optional<float> y = fields["y"];
					if (!x || !y)
					{
						throw sol::error("Drawing:DrawPolyline: point " + std::to_string(index) + " has no x or no y");
					}
					points.push_back({ { *x, *y }, fields.get_or("w", 0.0f) });
				}
				else
				{
					throw sol::error("Drawing:DrawPolyline: point " + std::to_string(index) + " is a Vector2, or a table with x, y and w");
				}
			}

			p_this.DrawPolyline(points, p_thickness, p_color, p_closed.value_or(false));
		},
		"DrawCircle", [](UI::CDrawing& p_this, float p_x, float p_y, float p_radius, const FVector4& p_color, sol::optional<int> p_segments)
		{
			p_this.DrawCircle({ p_x, p_y }, p_radius, p_color, p_segments.value_or(0));
		},
		"DrawRoundedRect", [](UI::CDrawing& p_this, float p_x, float p_y, float p_width, float p_height, float p_radius, const FVector4& p_color)
		{
			p_this.DrawRoundedRect({ p_x, p_y }, { p_width, p_height }, p_radius, p_color);
		},
		"GetShapeCount", [](UI::CDrawing& p_this) { return static_cast<int>(p_this.GetShapeCount()); }
	);

	p_luaState.new_usertype<UI::CImage>("Image",
		sol::base_classes, sol::bases<AComponent>(),
		"GetTexture", &UI::CImage::GetTexture,
		"SetTexture", &UI::CImage::SetTexture,
		"GetSize", [](UI::CImage& p_this) -> FVector2 { return p_this.GetSize(); },
		"SetSize", &UI::CImage::SetSize,
		"GetTint", [](UI::CImage& p_this) -> FVector4 { return p_this.GetTint(); },
		"SetTint", &UI::CImage::SetTint,
		"GetPreserveAspect", &UI::CImage::GetPreserveAspect,
		"SetPreserveAspect", &UI::CImage::SetPreserveAspect,
		"IsLit", &UI::CImage::IsLit,
		"SetLit", &UI::CImage::SetLit
	);

	p_luaState.new_usertype<UI::CLayoutGroup>("LayoutGroup",
		sol::base_classes, sol::bases<AComponent>(),
		"GetDirection", &UI::CLayoutGroup::GetDirection,
		"SetDirection", &UI::CLayoutGroup::SetDirection,
		"GetSpacing", &UI::CLayoutGroup::GetSpacing,
		"SetSpacing", &UI::CLayoutGroup::SetSpacing,
		"GetPadding", [](UI::CLayoutGroup& p_this) -> FVector4 { return p_this.GetPadding(); },
		"SetPadding", &UI::CLayoutGroup::SetPadding,
		"GetHorizontalAlignment", &UI::CLayoutGroup::GetHorizontalAlignment,
		"SetHorizontalAlignment", &UI::CLayoutGroup::SetHorizontalAlignment,
		"GetVerticalAlignment", &UI::CLayoutGroup::GetVerticalAlignment,
		"SetVerticalAlignment", &UI::CLayoutGroup::SetVerticalAlignment,
		"GetControlChildrenWidth", &UI::CLayoutGroup::GetControlChildrenWidth,
		"SetControlChildrenWidth", &UI::CLayoutGroup::SetControlChildrenWidth,
		"GetControlChildrenHeight", &UI::CLayoutGroup::GetControlChildrenHeight,
		"SetControlChildrenHeight", &UI::CLayoutGroup::SetControlChildrenHeight,
		"GetForceExpandWidth", &UI::CLayoutGroup::GetForceExpandWidth,
		"SetForceExpandWidth", &UI::CLayoutGroup::SetForceExpandWidth,
		"GetForceExpandHeight", &UI::CLayoutGroup::GetForceExpandHeight,
		"SetForceExpandHeight", &UI::CLayoutGroup::SetForceExpandHeight
	);

	p_luaState.new_usertype<UI::CHorizontalLayout>("HorizontalLayout",
		sol::base_classes, sol::bases<AComponent, UI::CLayoutGroup>(),
		"GetSpacing", &UI::CHorizontalLayout::GetSpacing,
		"SetSpacing", &UI::CHorizontalLayout::SetSpacing,
		"GetPadding", [](UI::CHorizontalLayout& p_this) -> FVector4 { return p_this.GetPadding(); },
		"SetPadding", &UI::CHorizontalLayout::SetPadding,
		"GetHorizontalAlignment", &UI::CHorizontalLayout::GetHorizontalAlignment,
		"SetHorizontalAlignment", &UI::CHorizontalLayout::SetHorizontalAlignment,
		"GetVerticalAlignment", &UI::CHorizontalLayout::GetVerticalAlignment,
		"SetVerticalAlignment", &UI::CHorizontalLayout::SetVerticalAlignment,
		"GetControlChildrenWidth", &UI::CHorizontalLayout::GetControlChildrenWidth,
		"SetControlChildrenWidth", &UI::CHorizontalLayout::SetControlChildrenWidth,
		"GetControlChildrenHeight", &UI::CHorizontalLayout::GetControlChildrenHeight,
		"SetControlChildrenHeight", &UI::CHorizontalLayout::SetControlChildrenHeight,
		"GetForceExpandWidth", &UI::CHorizontalLayout::GetForceExpandWidth,
		"SetForceExpandWidth", &UI::CHorizontalLayout::SetForceExpandWidth,
		"GetForceExpandHeight", &UI::CHorizontalLayout::GetForceExpandHeight,
		"SetForceExpandHeight", &UI::CHorizontalLayout::SetForceExpandHeight
	);

	p_luaState.new_usertype<UI::CVerticalLayout>("VerticalLayout",
		sol::base_classes, sol::bases<AComponent, UI::CLayoutGroup>(),
		"GetSpacing", &UI::CVerticalLayout::GetSpacing,
		"SetSpacing", &UI::CVerticalLayout::SetSpacing,
		"GetPadding", [](UI::CVerticalLayout& p_this) -> FVector4 { return p_this.GetPadding(); },
		"SetPadding", &UI::CVerticalLayout::SetPadding,
		"GetHorizontalAlignment", &UI::CVerticalLayout::GetHorizontalAlignment,
		"SetHorizontalAlignment", &UI::CVerticalLayout::SetHorizontalAlignment,
		"GetVerticalAlignment", &UI::CVerticalLayout::GetVerticalAlignment,
		"SetVerticalAlignment", &UI::CVerticalLayout::SetVerticalAlignment,
		"GetControlChildrenWidth", &UI::CVerticalLayout::GetControlChildrenWidth,
		"SetControlChildrenWidth", &UI::CVerticalLayout::SetControlChildrenWidth,
		"GetControlChildrenHeight", &UI::CVerticalLayout::GetControlChildrenHeight,
		"SetControlChildrenHeight", &UI::CVerticalLayout::SetControlChildrenHeight,
		"GetForceExpandWidth", &UI::CVerticalLayout::GetForceExpandWidth,
		"SetForceExpandWidth", &UI::CVerticalLayout::SetForceExpandWidth,
		"GetForceExpandHeight", &UI::CVerticalLayout::GetForceExpandHeight,
		"SetForceExpandHeight", &UI::CVerticalLayout::SetForceExpandHeight
	);

	p_luaState.new_usertype<UI::CText>("Text",
		sol::base_classes, sol::bases<AComponent>(),
		"GetText", &UI::CText::GetText,
		"SetText", &UI::CText::SetText,
		"GetContentSize", &UI::CText::GetContentSize,
		"GetCaretPosition", [](UI::CText& p_this, int64_t p_characters) -> std::tuple<std::optional<FVector2>, std::optional<float>> {
			if (const auto caret = p_this.GetCaretPosition(p_characters))
			{
				return { caret->first, caret->second };
			}

			return { std::nullopt, std::nullopt };
		},
		"GetFontPath", &UI::CText::GetFontPath,
		"SetFontPath", &UI::CText::SetFontPath,
		"GetFontSize", &UI::CText::GetFontSize,
		"SetFontSize", &UI::CText::SetFontSize,
		"GetColor", [](UI::CText& p_this) -> FVector4 { return p_this.GetColor(); },
		"SetColor", &UI::CText::SetColor,
		"GetHorizontalAlignment", &UI::CText::GetHorizontalAlignment,
		"SetHorizontalAlignment", &UI::CText::SetHorizontalAlignment,
		"GetVerticalAlignment", &UI::CText::GetVerticalAlignment,
		"SetVerticalAlignment", &UI::CText::SetVerticalAlignment,
		"IsLit", &UI::CText::IsLit,
		"SetLit", &UI::CText::SetLit,
		"GetTextKey", &UI::CText::GetTextKey,
		"SetTextKey", &UI::CText::SetTextKey
	);

	p_luaState.new_usertype<CLight>("Light",
		sol::base_classes, sol::bases<AComponent>(),
		"GetColor", &CPointLight::GetColor,
		"GetIntensity", &CPointLight::GetIntensity,
		"SetColor", &CPointLight::SetColor,
		"SetIntensity", &CPointLight::SetIntensity
	);

	p_luaState.new_usertype<CPointLight>("PointLight",
		sol::base_classes, sol::bases<CLight, AComponent>(),
		"GetConstant", &CPointLight::GetConstant,
		"GetLinear", &CPointLight::GetLinear,
		"GetQuadratic", &CPointLight::GetQuadratic,
		"SetConstant", &CPointLight::SetConstant,
		"SetLinear", &CPointLight::SetLinear,
		"SetQuadratic", &CPointLight::SetQuadratic
	);

	p_luaState.new_usertype<CSpotLight>("SpotLight",
		sol::base_classes, sol::bases<CLight, AComponent>(),
		"GetConstant", &CSpotLight::GetConstant,
		"GetLinear", &CSpotLight::GetLinear,
		"GetQuadratic", &CSpotLight::GetQuadratic,
		"GetCutOff", &CSpotLight::GetCutoff,
		"GetOuterCutOff", &CSpotLight::GetOuterCutoff,
		"SetConstant", &CSpotLight::SetConstant,
		"SetLinear", &CSpotLight::SetLinear,
		"SetQuadratic", &CSpotLight::SetQuadratic,
		"SetCutOff", &CSpotLight::SetCutoff,
		"SetOuterCutOff", &CSpotLight::SetOuterCutoff
	);

	p_luaState.new_usertype<CAmbientBoxLight>("AmbientBoxLight",
		sol::base_classes, sol::bases<CLight, AComponent>(),
		"GetSize", &CAmbientBoxLight::GetSize,
		"SetSize", &CAmbientBoxLight::SetSize
	);

	p_luaState.new_usertype<CAmbientSphereLight>("AmbientSphereLight",
		sol::base_classes, sol::bases<CLight, AComponent>(),
		"GetRadius", &CAmbientSphereLight::GetRadius,
		"SetRadius", &CAmbientSphereLight::SetRadius
	);

	p_luaState.new_enum<OvRendering::Settings::EShadowMapUpdateMode>("ShadowMapUpdateMode", {
		{ "REALTIME", OvRendering::Settings::EShadowMapUpdateMode::REALTIME },
		{ "ON_CHANGE", OvRendering::Settings::EShadowMapUpdateMode::ON_CHANGE }
	});

	p_luaState.new_usertype<CDirectionalLight>("DirectionalLight",
		sol::base_classes, sol::bases<CLight, AComponent>(),
		"GetCastShadow", &CDirectionalLight::GetCastShadows,
		"SetCastShadow", &CDirectionalLight::SetCastShadows,
		"GetShadowAreaSize", &CDirectionalLight::GetShadowAreaSize,
		"SetShadowAreaSize", &CDirectionalLight::SetShadowAreaSize,
		"GetShadowFollowCamera", &CDirectionalLight::GetShadowFollowCamera,
		"SetShadowFollowCamera", &CDirectionalLight::SetShadowFollowCamera,
		"GetShadowMapResolution", &CDirectionalLight::GetShadowMapResolution,
		"SetShadowMapResolution", &CDirectionalLight::SetShadowMapResolution,
		"GetShadowMapUpdateMode", &CDirectionalLight::GetShadowMapUpdateMode,
		"SetShadowMapUpdateMode", &CDirectionalLight::SetShadowMapUpdateMode,
		"RequestShadowMapUpdate", &CDirectionalLight::RequestShadowMapUpdate
	);

	p_luaState.new_enum<OvAudio::Settings::EAttenuationModel>("AttenuationModel", {
		{ "NONE", OvAudio::Settings::EAttenuationModel::NONE },
		{ "INVERSE_DISTANCE", OvAudio::Settings::EAttenuationModel::INVERSE_DISTANCE },
		{ "LINEAR_DISTANCE", OvAudio::Settings::EAttenuationModel::LINEAR_DISTANCE },
		{ "EXPONENTIAL_DISTANCE", OvAudio::Settings::EAttenuationModel::EXPONENTIAL_DISTANCE }
	});

	p_luaState.new_usertype<CAudioSource>("AudioSource",
		sol::base_classes, sol::bases<AComponent>(),
		"Play", &CAudioSource::Play,
		"PlayOneShot", [](CAudioSource& p_this, OvAudio::Resources::Sound* p_sound, sol::optional<float> p_volume)
		{
			if (!p_sound)
			{
				throw sol::error("AudioSource:PlayOneShot: a sound is needed (Resources.GetSound)");
			}
			p_this.PlayOneShot(*p_sound, p_volume.value_or(1.0f));
		},
		"SetBus", [](CAudioSource& p_this, const std::string& p_bus)
		{
			if (!p_bus.empty() && !OVSERVICE(OvAudio::Core::AudioEngine).HasBus(p_bus))
			{
				throw sol::error("AudioSource:SetBus: no bus '" + p_bus + "' (Master, or one of the project's audio_buses)");
			}
			p_this.SetBus(p_bus);
		},
		"GetBus", [](CAudioSource& p_this)
		{
			return p_this.GetBus().empty() ? std::string(OvAudio::Core::AudioEngine::kMasterBus) : p_this.GetBus();
		},
		"SetPitchVariation", &CAudioSource::SetPitchVariation,
		"GetPitchVariation", &CAudioSource::GetPitchVariation,
		"SetDopplerFactor", &CAudioSource::SetDopplerFactor,
		"GetDopplerFactor", &CAudioSource::GetDopplerFactor,
		"SetDistanceDelay", &CAudioSource::SetDistanceDelay,
		"HasDistanceDelay", &CAudioSource::HasDistanceDelay,
		"GetVelocity", [](CAudioSource& p_this) { return p_this.GetVelocity(); },
		"SetAttenuationModel", &CAudioSource::SetAttenuationModel,
		"GetAttenuationModel", &CAudioSource::GetAttenuationModel,
		"SetRolloff", &CAudioSource::SetRolloff,
		"GetRolloff", &CAudioSource::GetRolloff,
		"SetMaxDistance", &CAudioSource::SetMaxDistance,
		"GetMaxDistance", &CAudioSource::GetMaxDistance,
		"Stop", &CAudioSource::Stop,
		"Pause", &CAudioSource::Pause,
		"Resume", &CAudioSource::Resume,
		"GetSound", &CAudioSource::GetSound,
		"GetVolume", &CAudioSource::GetVolume,
		"GetPan", &CAudioSource::GetPan,
		"IsLooped", &CAudioSource::IsLooped,
		"GetPitch", &CAudioSource::GetPitch,
		"IsPlaying", &CAudioSource::IsPlaying,
		"IsSpatial", &CAudioSource::IsSpatial,
		"GetAttenuationThreshold", &CAudioSource::GetAttenuationThreshold,
		"SetSound", &CAudioSource::SetSound,
		"SetVolume", &CAudioSource::SetVolume,
		"SetPan", &CAudioSource::SetPan,
		"SetLooped", &CAudioSource::SetLooped,
		"SetPitch", &CAudioSource::SetPitch,
		"SetSpatial", &CAudioSource::SetSpatial,
		"SetAttenuationThreshold", &CAudioSource::SetAttenuationThreshold
	);

	p_luaState.new_usertype<CAudioListener>("AudioListener",
		sol::base_classes, sol::bases<AComponent>()
	);

	p_luaState.new_usertype<OvCore::Rendering::PostProcess::EffectSettings>("EffectSettings",
		"Enabled", &OvCore::Rendering::PostProcess::EffectSettings::enabled
	);

	p_luaState.new_usertype<OvCore::Rendering::PostProcess::BloomSettings>("BloomSettings",
		sol::base_classes, sol::bases<OvCore::Rendering::PostProcess::EffectSettings>(),
		"Intensity", &OvCore::Rendering::PostProcess::BloomSettings::intensity,
		"Passes", &OvCore::Rendering::PostProcess::BloomSettings::passes
	);

	p_luaState.new_usertype<OvCore::Rendering::PostProcess::AutoExposureSettings>("AutoExposureSettings",
		sol::base_classes, sol::bases<OvCore::Rendering::PostProcess::EffectSettings>(),
		"CenterWeightBias", &OvCore::Rendering::PostProcess::AutoExposureSettings::centerWeightBias,
		"MinLuminanceEV", &OvCore::Rendering::PostProcess::AutoExposureSettings::minLuminanceEV,
		"MaxLuminanceEV", &OvCore::Rendering::PostProcess::AutoExposureSettings::maxLuminanceEV,
		"ExposureCompensationEV", &OvCore::Rendering::PostProcess::AutoExposureSettings::exposureCompensationEV,
		"Progressive", &OvCore::Rendering::PostProcess::AutoExposureSettings::progressive,
		"SpeedDown", &OvCore::Rendering::PostProcess::AutoExposureSettings::speedDown,
		"SpeedUp", &OvCore::Rendering::PostProcess::AutoExposureSettings::speedUp
	);

	p_luaState.new_enum<OvCore::Rendering::PostProcess::ETonemappingMode>("TonemappingMode", {
		{"NEUTRAL", OvCore::Rendering::PostProcess::ETonemappingMode::NEUTRAL},
		{"REINHARD", OvCore::Rendering::PostProcess::ETonemappingMode::REINHARD},
		{"REINHARD_JODIE", OvCore::Rendering::PostProcess::ETonemappingMode::REINHARD_JODIE},
		{"UNCHARTED2", OvCore::Rendering::PostProcess::ETonemappingMode::UNCHARTED2},
		{"UNCHARTED2_FILMIC", OvCore::Rendering::PostProcess::ETonemappingMode::UNCHARTED2_FILMIC},
		{"ACES", OvCore::Rendering::PostProcess::ETonemappingMode::ACES}
		});

	p_luaState.new_usertype<OvCore::Rendering::PostProcess::TonemappingSettings>("TonemappingSettings",
		sol::base_classes, sol::bases<OvCore::Rendering::PostProcess::EffectSettings>(),
		"Exposure", &OvCore::Rendering::PostProcess::TonemappingSettings::exposure,
		"Mode", &OvCore::Rendering::PostProcess::TonemappingSettings::mode,
		"GammaCorrection", &OvCore::Rendering::PostProcess::TonemappingSettings::gammaCorrection,
		"Temperature", &OvCore::Rendering::PostProcess::TonemappingSettings::temperature,
		"Tint", &OvCore::Rendering::PostProcess::TonemappingSettings::tint,
		"Saturation", &OvCore::Rendering::PostProcess::TonemappingSettings::saturation,
		"Contrast", &OvCore::Rendering::PostProcess::TonemappingSettings::contrast,
		"VignetteIntensity", &OvCore::Rendering::PostProcess::TonemappingSettings::vignetteIntensity,
		"VignetteSmoothness", &OvCore::Rendering::PostProcess::TonemappingSettings::vignetteSmoothness
	);

	p_luaState.new_usertype<OvCore::Rendering::PostProcess::FXAASettings>("FXAASettings",
		sol::base_classes, sol::bases<OvCore::Rendering::PostProcess::EffectSettings>()
	);

	p_luaState.new_usertype<OvCore::Rendering::FogSettings>("FogSettings",
		"Enabled", &OvCore::Rendering::FogSettings::enabled,
		"Color", &OvCore::Rendering::FogSettings::color,
		"Intensity", &OvCore::Rendering::FogSettings::intensity,
		"Start", &OvCore::Rendering::FogSettings::start,
		"Density", &OvCore::Rendering::FogSettings::density,
		"MaxOpacity", &OvCore::Rendering::FogSettings::maxOpacity
	);

	p_luaState.new_usertype<OvCore::Rendering::WorldSettings>("WorldSettings",
		"WindStrength", &OvCore::Rendering::WorldSettings::windStrength,
		"WindSway", &OvCore::Rendering::WorldSettings::windSway,
		"WindTravel", &OvCore::Rendering::WorldSettings::windTravel,
		"Wetness", &OvCore::Rendering::WorldSettings::wetness,
		"Daylight", &OvCore::Rendering::WorldSettings::daylight,
		"Snow", &OvCore::Rendering::WorldSettings::snow,
		"Flash", &OvCore::Rendering::WorldSettings::flash,
		"Night", &OvCore::Rendering::WorldSettings::night
	);

	p_luaState.new_usertype<CPostProcessStack>("PostProcessStack",
		sol::base_classes, sol::bases<AComponent>(),
		"GetTonemappingSettings", &CPostProcessStack::GetTonemappingSettings,
		"GetBloomSettings", &CPostProcessStack::GetBloomSettings,
		"GetAutoExposureSettings", &CPostProcessStack::GetAutoExposureSettings,
		"GetFXAASettings", &CPostProcessStack::GetFXAASettings,
		"SetTonemappingSettings", &CPostProcessStack::SetTonemappingSettings,
		"SetBloomSettings", &CPostProcessStack::SetBloomSettings,
		"SetAutoExposureSettings", &CPostProcessStack::SetAutoExposureSettings,
		"SetFXAASettings", &CPostProcessStack::SetFXAASettings,
		"GetFogSettings", &CPostProcessStack::GetFogSettings,
		"SetFogSettings", &CPostProcessStack::SetFogSettings,
		"GetWorldSettings", &CPostProcessStack::GetWorldSettings,
		"SetWorldSettings", &CPostProcessStack::SetWorldSettings,
		// Slots from 1, as Lua counts: an index out of range reads nil and changes nothing
		"GetCustomEffect", [](CPostProcessStack& p_this, int p_index) -> OvCore::Resources::Material*
		{
			return p_index >= 1 ? p_this.GetCustomEffect(static_cast<size_t>(p_index - 1)) : nullptr;
		},
		"SetCustomEffect", [](CPostProcessStack& p_this, int p_index, OvCore::Resources::Material* p_material)
		{
			if (p_index >= 1)
			{
				p_this.SetCustomEffect(static_cast<size_t>(p_index - 1), p_material);
			}
		},
		"GetCustomEffectCount", [](CPostProcessStack&) { return static_cast<int>(CPostProcessStack::kMaxCustomEffects); }
	);

	p_luaState.new_enum<CReflectionProbe::ERefreshMode>("ReflectionProbeRefreshMode", {
		{ "REALTIME", CReflectionProbe::ERefreshMode::REALTIME },
		{ "ONCE", CReflectionProbe::ERefreshMode::ONCE },
		{ "ON_DEMAND", CReflectionProbe::ERefreshMode::ON_DEMAND }
	});

	p_luaState.new_enum<CReflectionProbe::ECaptureSpeed>("ReflectionProbeCaptureSpeed", {
		{ "ONE_FACE", CReflectionProbe::ECaptureSpeed::ONE_FACE },
		{ "TWO_FACES", CReflectionProbe::ECaptureSpeed::TWO_FACES },
		{ "THREE_FACES", CReflectionProbe::ECaptureSpeed::THREE_FACES },
		{ "SIX_FACES", CReflectionProbe::ECaptureSpeed::SIX_FACES }
	});

	p_luaState.new_enum<CReflectionProbe::EInfluencePolicy>("ReflectionProbeInfluencePolicy", {
		{ "GLOBAL", CReflectionProbe::EInfluencePolicy::GLOBAL },
		{ "LOCAL", CReflectionProbe::EInfluencePolicy::LOCAL }
	});

	// Add bindings for the new CReflectionProbe component
	p_luaState.new_usertype<CReflectionProbe>("ReflectionProbe",
		sol::base_classes, sol::bases<AComponent>(),
		"SetRefreshMode", &CReflectionProbe::SetRefreshMode,
		"GetRefreshMode", &CReflectionProbe::GetRefreshMode,
		"SetCaptureSpeed", &CReflectionProbe::SetCaptureSpeed,
		"GetCaptureSpeed", &CReflectionProbe::GetCaptureSpeed,
		"SetCubemapResolution", &CReflectionProbe::SetCubemapResolution,
		"GetCubemapResolution", &CReflectionProbe::GetCubemapResolution,
		"SetCapturePosition", &CReflectionProbe::SetCapturePosition,
		"GetCapturePosition", &CReflectionProbe::GetCapturePosition,
		"SetInfluencePolicy", &CReflectionProbe::SetInfluencePolicy,
		"GetInfluencePolicy", &CReflectionProbe::GetInfluencePolicy,
		"SetInfluenceSize", &CReflectionProbe::SetInfluenceSize,
		"GetInfluenceSize", &CReflectionProbe::GetInfluenceSize,
		"SetBoxProjection", &CReflectionProbe::SetBoxProjection,
		"SetBrightness", &CReflectionProbe::SetBrightness,
		"GetBrightness", &CReflectionProbe::GetBrightness,
		"IsBoxProjectionEnabled", &CReflectionProbe::IsBoxProjectionEnabled,
		// The argument is optional in Lua as in C++: sol gives no default to a bound member function
		"RequestCapture", [](CReflectionProbe& p_probe, sol::optional<bool> p_forceImmediate) { p_probe.RequestCapture(p_forceImmediate.value_or(false)); },
		"GetCubemap", &CReflectionProbe::GetCubemap
	);

	p_luaState.new_enum<OvCore::Particles::EParticleShape>("ParticleShape", {
		{ "POINT", OvCore::Particles::EParticleShape::POINT },
		{ "SPHERE", OvCore::Particles::EParticleShape::SPHERE },
		{ "HEMISPHERE", OvCore::Particles::EParticleShape::HEMISPHERE },
		{ "CONE", OvCore::Particles::EParticleShape::CONE },
		{ "BOX", OvCore::Particles::EParticleShape::BOX }
	});

	p_luaState.new_enum<OvCore::Particles::EParticleSpace>("ParticleSpace", {
		{ "WORLD", OvCore::Particles::EParticleSpace::WORLD },
		{ "LOCAL", OvCore::Particles::EParticleSpace::LOCAL }
	});

	p_luaState.new_usertype<CTerrain>("Terrain",
		sol::base_classes, sol::bases<AComponent>(),
		"SetChunkSize", [](CTerrain& p_this, int p_cells) {
			if (p_cells < 1 || p_cells > 256)
			{
				throw sol::error("Terrain:SetChunkSize: a chunk is 1 to 256 cells wide");
			}
			p_this.SetChunkSize(static_cast<uint32_t>(p_cells));
		},
		"GetChunkSize", &CTerrain::GetChunkSize,
		"SetLodCount", [](CTerrain& p_this, int p_count) {
			if (p_count < 1 || p_count > static_cast<int>(OvCore::Terrain::kMaxLodCount))
			{
				throw sol::error(std::format("Terrain:SetLodCount: from 1 to {} levels", OvCore::Terrain::kMaxLodCount));
			}
			p_this.SetLodCount(static_cast<uint32_t>(p_count));
		},
		"GetLodCount", &CTerrain::GetLodCount,
		"SetLodDistance", &CTerrain::SetLodDistance,
		"GetLodDistance", &CTerrain::GetLodDistance,
		"SetMaterialPath", &CTerrain::SetMaterialPath,
		"GetMaterialPath", &CTerrain::GetMaterialPath,
		"SetColorMap", &CTerrain::SetColorMap,
		"GetColorMap", &CTerrain::GetColorMap,
		"SetColors", &SetTerrainColors,
		"HasColors", &CTerrain::HasColors,
		"GetError", &CTerrain::GetError,
		"GetChunkCount", &CTerrain::GetChunkCount,
		"GetChunkLod", [](CTerrain& p_this, int p_chunk) {
			return p_chunk >= 0 ? p_this.GetChunkLod(static_cast<uint32_t>(p_chunk)) : std::nullopt;
		},
		"GetTriangleCount", &CTerrain::GetTriangleCount
	);

	p_luaState.new_usertype<CVegetation>("Vegetation",
		sol::base_classes, sol::bases<AComponent>(),
		"AddLayer", [](CVegetation& p_this, sol::optional<sol::table> p_settings) {
			if (p_this.GetLayerCount() >= CVegetation::kMaxLayers)
			{
				throw sol::error(std::format("Vegetation:AddLayer: at most {} layers", CVegetation::kMaxLayers));
			}

			CVegetation::Layer layer;
			layer.name = std::format("Layer {}", p_this.GetLayerCount() + 1);
			if (OvCore::Global::ServiceLocator::Has<OvCore::ResourceManagement::MaterialManager>())
			{
				layer.material = OVSERVICE(OvCore::ResourceManagement::MaterialManager).GetResource(":Materials/Default.lomat");
			}

			if (p_settings)
			{
				ApplyVegetationSettings(layer, *p_settings, "AddLayer");
			}

			return p_this.AddLayer(layer).value_or(0);
		},
		"SetLayer", [](CVegetation& p_this, int p_index, sol::table p_settings) {
			const uint32_t index = ToVegetationLayer(p_this, p_index, "SetLayer");
			auto layer = p_this.GetLayer(index).value();
			ApplyVegetationSettings(layer, p_settings, "SetLayer");
			p_this.SetLayer(index, layer);
		},
		"GetLayer", [](CVegetation& p_this, int p_index, sol::this_state p_state) -> sol::object {
			if (p_index < 0)
			{
				return sol::lua_nil;
			}
			const auto layer = p_this.GetLayer(static_cast<uint32_t>(p_index));
			return layer ? sol::object(VegetationLayerTable(p_state, *layer)) : sol::object(sol::lua_nil);
		},
		"RemoveLayer", [](CVegetation& p_this, int p_index) {
			p_this.RemoveLayer(ToVegetationLayer(p_this, p_index, "RemoveLayer"));
		},
		"GetLayerCount", &CVegetation::GetLayerCount,
		"SetDensityMap", [](CVegetation& p_this, int p_index, const sol::object& p_size, const sol::object& p_weights) -> std::tuple<bool, std::optional<std::string>> {
			const uint32_t index = ToVegetationLayer(p_this, p_index, "SetDensityMap");
			const auto size = p_size.as<sol::optional<double>>();
			if (!size || *size != std::floor(*size) || *size < 0 || *size > 4096)
			{
				return { false, std::string{ "the size must be a whole number from 2 to 4096, or 0 to clear the map" } };
			}

			std::vector<float> weights;
			if (p_weights.get_type() == sol::type::table)
			{
				const auto table = p_weights.as<sol::table>();
				weights.resize(table.size());
				for (size_t i = 0; i < weights.size(); ++i)
				{
					const auto value = table.raw_get<sol::optional<double>>(i + 1);
					if (!value)
					{
						return { false, std::format("the weight {} is not a number", i + 1) };
					}
					weights[i] = static_cast<float>(*value);
				}
			}
			else if (*size != 0)
			{
				return { false, std::string{ "the weights must be an array of numbers from 0 to 1" } };
			}

			if (auto error = p_this.SetDensityMap(index, static_cast<uint32_t>(*size), weights))
			{
				return { false, error };
			}
			return { true, std::nullopt };
		},
		"GetError", &CVegetation::GetError,
		"GetInstanceCount", [](CVegetation& p_this, sol::optional<int> p_index) {
			if (p_index)
			{
				return p_this.GetInstanceCount(ToVegetationLayer(p_this, *p_index, "GetInstanceCount"));
			}
			return p_this.GetInstanceCount();
		}
	);

	p_luaState.new_usertype<CParticleSystem>("ParticleSystem",
		sol::base_classes, sol::bases<AComponent>(),
		"Play", &CParticleSystem::Play,
		"Stop", &CParticleSystem::Stop,
		"Clear", &CParticleSystem::Clear,
		"IsPlaying", &CParticleSystem::IsPlaying,
		"GetAliveCount", &CParticleSystem::GetAliveCount,
		"Emit", [](CParticleSystem& p_this, double p_count, sol::optional<sol::table> p_overrides) {
			const uint32_t count = ToParticleCount(p_count, "Emit");
			return p_this.Emit(count, p_overrides ? ToParticleOverrides(*p_overrides) : OvCore::Particles::ParticleOverrides{});
		},
		"GetModel", &CParticleSystem::GetModel,
		"SetModel", [](CParticleSystem& p_this, OvRendering::Resources::Model* p_model) { p_this.SetModel(p_model); },
		"GetMaterial", &CParticleSystem::GetMaterial,
		"SetMaterial", [](CParticleSystem& p_this, OvCore::Resources::Material* p_material) { p_this.SetMaterial(p_material); },
		"GetMaxParticles", [](CParticleSystem& p_this) { return p_this.GetSettings().maxParticles; },
		"SetMaxParticles", [](CParticleSystem& p_this, double p_count) {
			const uint32_t count = ToParticleCount(p_count, "SetMaxParticles");
			ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.maxParticles = count; });
		},
		"GetRate", [](CParticleSystem& p_this) { return p_this.GetSettings().rate; },
		"SetRate", [](CParticleSystem& p_this, float p_rate) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.rate = p_rate; }); },
		"GetBursts", [](CParticleSystem& p_this, sol::this_state p_state) {
			sol::state_view lua(p_state);
			sol::table bursts = lua.create_table();
			for (const auto& burst : p_this.GetSettings().bursts)
			{
				bursts.add(lua.create_table_with("time", burst.time, "count", burst.count));
			}
			return bursts;
		},
		"SetBursts", [](CParticleSystem& p_this, sol::table p_bursts) {
			std::vector<OvCore::Particles::ParticleBurst> bursts;
			for (size_t i = 1; i <= p_bursts.size(); ++i)
			{
				const sol::optional<sol::table> entry = p_bursts[i];
				const sol::optional<float> time = entry ? (*entry)["time"] : sol::optional<float>{};
				const sol::optional<double> count = entry ? (*entry)["count"] : sol::optional<double>{};
				if (!time || !count)
				{
					throw sol::error(std::format("ParticleSystem:SetBursts: burst {} must be a table {{ time = seconds, count = particles }}", i));
				}
				bursts.push_back({ *time, ToParticleCount(*count, "SetBursts") });
			}
			ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.bursts = std::move(bursts); });
		},
		"GetDuration", [](CParticleSystem& p_this) { return p_this.GetSettings().duration; },
		"SetDuration", [](CParticleSystem& p_this, float p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.duration = p_value; }); },
		"IsLooping", [](CParticleSystem& p_this) { return p_this.GetSettings().looping; },
		"SetLooping", [](CParticleSystem& p_this, bool p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.looping = p_value; }); },
		"GetPlayOnStart", [](CParticleSystem& p_this) { return p_this.GetSettings().playOnStart; },
		"SetPlayOnStart", [](CParticleSystem& p_this, bool p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.playOnStart = p_value; }); },
		"GetLifetime", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().lifetimeMin, p_this.GetSettings().lifetimeMax); },
		"SetLifetime", [](CParticleSystem& p_this, float p_min, sol::optional<float> p_max) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.lifetimeMin = p_min; s.lifetimeMax = p_max.value_or(p_min); }); },
		"GetSpeed", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().speedMin, p_this.GetSettings().speedMax); },
		"SetSpeed", [](CParticleSystem& p_this, float p_min, sol::optional<float> p_max) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.speedMin = p_min; s.speedMax = p_max.value_or(p_min); }); },
		"GetShape", [](CParticleSystem& p_this) { return p_this.GetSettings().shape; },
		"SetShape", [](CParticleSystem& p_this, OvCore::Particles::EParticleShape p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.shape = p_value; }); },
		"GetShapeRadius", [](CParticleSystem& p_this) { return p_this.GetSettings().shapeRadius; },
		"SetShapeRadius", [](CParticleSystem& p_this, float p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.shapeRadius = p_value; }); },
		"GetShapeAngle", [](CParticleSystem& p_this) { return p_this.GetSettings().shapeAngle; },
		"SetShapeAngle", [](CParticleSystem& p_this, float p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.shapeAngle = p_value; }); },
		"GetShapeSize", [](CParticleSystem& p_this) { return p_this.GetSettings().shapeSize; },
		"SetShapeSize", [](CParticleSystem& p_this, const OvMaths::FVector3& p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.shapeSize = p_value; }); },
		"GetGravity", [](CParticleSystem& p_this) { return p_this.GetSettings().gravity; },
		"SetGravity", [](CParticleSystem& p_this, const OvMaths::FVector3& p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.gravity = p_value; }); },
		"GetDrag", [](CParticleSystem& p_this) { return p_this.GetSettings().drag; },
		"SetDrag", [](CParticleSystem& p_this, float p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.drag = p_value; }); },
		"GetSize", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().sizeStart, p_this.GetSettings().sizeEnd); },
		"SetSize", [](CParticleSystem& p_this, float p_start, sol::optional<float> p_end) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.sizeStart = p_start; s.sizeEnd = p_end.value_or(p_start); }); },
		"GetColor", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().colorStart, p_this.GetSettings().colorEnd); },
		"SetColor", [](CParticleSystem& p_this, const OvMaths::FVector4& p_start, sol::optional<OvMaths::FVector4> p_end) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.colorStart = p_start; s.colorEnd = p_end.value_or(p_start); }); },
		"GetFade", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().fadeIn, p_this.GetSettings().fadeOut); },
		"SetFade", [](CParticleSystem& p_this, float p_in, float p_out) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.fadeIn = p_in; s.fadeOut = p_out; }); },
		"GetSpin", [](CParticleSystem& p_this) { return std::make_tuple(p_this.GetSettings().spinMin, p_this.GetSettings().spinMax); },
		"SetSpin", [](CParticleSystem& p_this, float p_min, sol::optional<float> p_max) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.spinMin = p_min; s.spinMax = p_max.value_or(p_min); }); },
		"HasRandomRotation", [](CParticleSystem& p_this) { return p_this.GetSettings().randomRotation; },
		"SetRandomRotation", [](CParticleSystem& p_this, bool p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.randomRotation = p_value; }); },
		"GetSpace", [](CParticleSystem& p_this) { return p_this.GetSettings().space; },
		"SetSpace", [](CParticleSystem& p_this, OvCore::Particles::EParticleSpace p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.space = p_value; }); },
		"IsUnscaled", [](CParticleSystem& p_this) { return p_this.GetSettings().unscaled; },
		"SetUnscaled", [](CParticleSystem& p_this, bool p_value) { ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.unscaled = p_value; }); },
		"GetSeed", [](CParticleSystem& p_this) { return p_this.GetSettings().seed; },
		"SetSeed", [](CParticleSystem& p_this, double p_seed) {
			if (!std::isfinite(p_seed) || p_seed < 0.0 || std::floor(p_seed) != p_seed || p_seed > std::numeric_limits<uint32_t>::max())
			{
				throw sol::error("ParticleSystem:SetSeed takes a whole number from 0 to 4294967295");
			}
			ChangeParticleSettings(p_this, [&](ParticleSettings& s) { s.seed = static_cast<uint32_t>(p_seed); });
		}
	);

	// The look's bounds and speed, one setter each over the whole settings
	const auto lookAtSetting = [](float OvCore::Animation::LookAtSettings::* p_field)
	{
		return [p_field](CLookAt& p_this, float p_value)
		{
			auto settings = p_this.GetSettings();
			settings.*p_field = p_value;
			p_this.SetSettings(settings);
		};
	};

	const auto lookAtGetting = [](float OvCore::Animation::LookAtSettings::* p_field)
	{
		return [p_field](CLookAt& p_this) { return p_this.GetSettings().*p_field; };
	};

	p_luaState.new_usertype<CLookAt>("LookAt",
		sol::base_classes, sol::bases<AComponent>(),
		"SetBones", [](CLookAt& p_this, sol::table p_bones)
		{
			std::vector<CLookAt::BonePart> parts;

			for (size_t i = 1; i <= p_bones.size(); ++i)
			{
				const auto entry = p_bones.get<sol::object>(i);
				if (entry.get_type() != sol::type::table)
				{
					throw sol::error("LookAt:SetBones takes a list of { bone, weight } pairs, from the root to the tip");
				}

				const sol::table pair = entry.as<sol::table>();
				const auto bone = pair.get<sol::object>(1);
				const auto weight = pair.get<sol::object>(2);

				if (bone.get_type() != sol::type::string || (weight.valid() && weight.get_type() != sol::type::number && weight.get_type() != sol::type::lua_nil))
				{
					throw sol::error("LookAt:SetBones takes a list of { bone, weight } pairs, from the root to the tip");
				}

				parts.push_back({ bone.as<std::string>(), weight.get_type() == sol::type::number ? weight.as<float>() : 1.0f });
			}

			p_this.SetBones(parts);
		},
		"GetBones", [](CLookAt& p_this, sol::this_state p_state)
		{
			sol::state_view lua(p_state);
			sol::table result = lua.create_table();
			for (const auto& part : p_this.GetBones())
			{
				result.add(lua.create_table_with(1, part.bone, 2, part.weight));
			}
			return result;
		},
		"SetTarget", [](CLookAt& p_this, std::optional<OvCore::Scripting::ActorRef> p_target)
		{
			p_this.SetTarget(p_target && p_target->guid != 0 ? &p_target->Resolve() : nullptr);
		},
		"GetTarget", [](CLookAt& p_this) -> std::optional<OvCore::Scripting::ActorRef>
		{
			if (p_this.GetTargetGUID() == 0) return std::nullopt;
			return OvCore::Scripting::ActorRef{ p_this.GetTargetGUID() };
		},
		"SetTargetPosition", &CLookAt::SetTargetPosition,
		"GetTargetPosition", &CLookAt::GetTargetPosition,
		"ClearTarget", &CLookAt::ClearTarget,
		"HasTarget", &CLookAt::HasTarget,
		"SetTargetOffset", &CLookAt::SetTargetOffset,
		"GetTargetOffset", [](CLookAt& p_this) { return p_this.GetTargetOffset(); },
		"SetMaxYaw", lookAtSetting(&OvCore::Animation::LookAtSettings::maxYaw),
		"GetMaxYaw", lookAtGetting(&OvCore::Animation::LookAtSettings::maxYaw),
		"SetMinPitch", lookAtSetting(&OvCore::Animation::LookAtSettings::minPitch),
		"GetMinPitch", lookAtGetting(&OvCore::Animation::LookAtSettings::minPitch),
		"SetMaxPitch", lookAtSetting(&OvCore::Animation::LookAtSettings::maxPitch),
		"GetMaxPitch", lookAtGetting(&OvCore::Animation::LookAtSettings::maxPitch),
		"SetTurnTime", lookAtSetting(&OvCore::Animation::LookAtSettings::turnTime),
		"GetTurnTime", lookAtGetting(&OvCore::Animation::LookAtSettings::turnTime),
		"SetMaxTurnSpeed", lookAtSetting(&OvCore::Animation::LookAtSettings::maxTurnSpeed),
		"GetMaxTurnSpeed", lookAtGetting(&OvCore::Animation::LookAtSettings::maxTurnSpeed),
		"SetWeight", &CLookAt::SetWeight,
		"GetWeight", &CLookAt::GetWeight,
		"GetCurrentWeight", &CLookAt::GetCurrentWeight,
		"SetFadeTime", &CLookAt::SetFadeTime,
		"GetFadeTime", &CLookAt::GetFadeTime,
		"GetYaw", &CLookAt::GetYaw,
		"GetPitch", &CLookAt::GetPitch,
		"GetLookDirection", &CLookAt::GetLookDirection,
		"IsAtRest", &CLookAt::IsAtRest,
		"Reset", &CLookAt::Reset,
		"GetError", [](CLookAt& p_this) { return p_this.GetError(); }
	);

	// A spring group's settings from a table: a key it does not know raises an error, a misspelt one would be lost
	const auto readSpringSettings = [](const sol::optional<sol::table>& p_table, OvCore::Animation::SpringSettings p_settings)
	{
		if (!p_table)
		{
			return p_settings;
		}

		for (const auto& [key, value] : *p_table)
		{
			const std::string name = key.is<std::string>() ? key.as<std::string>() : std::string{};
			float* setting =
				name == "stiffness" ? &p_settings.stiffness :
				name == "damping" ? &p_settings.damping :
				name == "gravity" ? &p_settings.gravity :
				name == "radius" ? &p_settings.radius :
				name == "maxAngle" ? &p_settings.maxAngle :
				name == "link" ? &p_settings.link :
				nullptr;

			if (!setting)
			{
				throw sol::error("SpringBones: unknown setting '" + name + "' (stiffness, damping, gravity, radius, maxAngle, link)");
			}

			if (value.get_type() != sol::type::number)
			{
				throw sol::error("SpringBones: setting '" + name + "' must be a number");
			}

			*setting = value.as<float>();
		}

		return p_settings;
	};

	const auto readNames = [](const sol::table& p_table, const char* p_what)
	{
		std::vector<std::string> names;
		for (size_t i = 1; i <= p_table.size(); ++i)
		{
			const auto entry = p_table.get<sol::object>(i);
			if (entry.get_type() != sol::type::string)
			{
				throw sol::error(std::string{ "SpringBones: " } + p_what + " takes a list of names");
			}
			names.push_back(entry.as<std::string>());
		}
		return names;
	};

	const auto writeNames = [](sol::this_state p_state, const std::vector<std::string>& p_names)
	{
		sol::state_view lua(p_state);
		sol::table result = lua.create_table();
		for (const auto& name : p_names)
		{
			result.add(name);
		}
		return result;
	};

	p_luaState.new_usertype<CSpringBones>("SpringBones",
		sol::base_classes, sol::bases<AComponent>(),
		"SetGroup", [readSpringSettings](CSpringBones& p_this, const std::string& p_name, sol::optional<sol::table> p_settings)
		{
			const auto* group = p_this.FindGroup(p_name);
			p_this.SetGroup(p_name, readSpringSettings(p_settings, group ? group->settings : OvCore::Animation::SpringSettings{}));
		},
		"GetGroupSettings", [](CSpringBones& p_this, const std::string& p_name, sol::this_state p_state) -> sol::object
		{
			const auto* group = p_this.FindGroup(p_name);
			if (!group) return sol::lua_nil;
			sol::state_view lua(p_state);
			const auto& s = group->settings;
			return lua.create_table_with("stiffness", s.stiffness, "damping", s.damping, "gravity", s.gravity, "radius", s.radius, "maxAngle", s.maxAngle, "link", s.link);
		},
		"RemoveGroup", &CSpringBones::RemoveGroup,
		"GetGroupNames", [writeNames](CSpringBones& p_this, sol::this_state p_state)
		{
			std::vector<std::string> names;
			for (const auto& group : p_this.GetGroups()) names.push_back(group.name);
			return writeNames(p_state, names);
		},
		"SetGroupChains", [readNames](CSpringBones& p_this, const std::string& p_name, sol::table p_chains)
		{
			return p_this.SetGroupChains(p_name, readNames(p_chains, "SetGroupChains"));
		},
		"GetGroupChains", [writeNames](CSpringBones& p_this, const std::string& p_name, sol::this_state p_state) -> sol::object
		{
			const auto* group = p_this.FindGroup(p_name);
			if (!group) return sol::lua_nil;
			return writeNames(p_state, group->chains);
		},
		"SetGroupColliders", [readNames](CSpringBones& p_this, const std::string& p_name, sol::table p_colliders)
		{
			return p_this.SetGroupColliders(p_name, readNames(p_colliders, "SetGroupColliders"));
		},
		"GetGroupColliders", [writeNames](CSpringBones& p_this, const std::string& p_name, sol::this_state p_state) -> sol::object
		{
			const auto* group = p_this.FindGroup(p_name);
			if (!group) return sol::lua_nil;
			return writeNames(p_state, group->colliders);
		},
		"SetCollider", [](CSpringBones& p_this, const std::string& p_name, sol::table p_spec)
		{
			CSpringBones::Collider collider;
			collider.name = p_name;

			for (const auto& [key, value] : p_spec)
			{
				const std::string field = key.is<std::string>() ? key.as<std::string>() : std::string{};
				const bool isText = field == "from" || field == "to" || field == "away";
				const bool isNumber = field == "start" || field == "end" || field == "radius";

				if (!isText && !isNumber)
				{
					throw sol::error("SpringBones:SetCollider: unknown field '" + field + "' (from, to, away, start, end, radius)");
				}

				if ((isText && value.get_type() != sol::type::string) || (isNumber && value.get_type() != sol::type::number))
				{
					throw sol::error("SpringBones:SetCollider: field '" + field + "' must be a " + (isText ? "bone name" : "number"));
				}

				if (field == "from") collider.from = value.as<std::string>();
				else if (field == "to") collider.to = value.as<std::string>();
				else if (field == "away") collider.away = value.as<std::string>();
				else if (field == "start") collider.start = value.as<float>();
				else if (field == "end") collider.end = value.as<float>();
				else collider.radius = value.as<float>();
			}

			if (collider.from.empty() || (collider.to.empty() == collider.away.empty()))
			{
				throw sol::error("SpringBones:SetCollider takes a 'from' bone, and either a 'to' bone or an 'away' bone");
			}

			p_this.SetCollider(collider);
		},
		"RemoveCollider", &CSpringBones::RemoveCollider,
		"GetColliderNames", [writeNames](CSpringBones& p_this, sol::this_state p_state)
		{
			std::vector<std::string> names;
			for (const auto& collider : p_this.GetColliders()) names.push_back(collider.name);
			return writeNames(p_state, names);
		},
		"SetGround", [](CSpringBones& p_this, bool p_enabled, sol::optional<float> p_offset) { p_this.SetGround(p_enabled, p_offset.value_or(0.0f)); },
		"IsGroundEnabled", &CSpringBones::IsGroundEnabled,
		"GetGroundOffset", &CSpringBones::GetGroundOffset,
		"SetSleepWhenHidden", &CSpringBones::SetSleepWhenHidden,
		"GetSleepWhenHidden", &CSpringBones::GetSleepWhenHidden,
		"Reset", &CSpringBones::Reset,
		"IsAsleep", &CSpringBones::IsAsleep,
		"GetChainCount", &CSpringBones::GetChainCount,
		"GetJointPosition", &CSpringBones::GetJointPosition,
		"GetError", [](CSpringBones& p_this) { return p_this.GetError(); }
	);

	// A two-bone chain's settings from a table, over the ones it has: a key it does not know raises an error
	const auto readChain = [](const sol::table& p_table, CTwoBoneIK::Chain p_chain)
	{
		for (const auto& [key, value] : p_table)
		{
			const std::string name = key.is<std::string>() ? key.as<std::string>() : std::string{};
			std::string* bone =
				name == "tip" ? &p_chain.tip :
				name == "mid" ? &p_chain.mid :
				name == "root" ? &p_chain.root :
				nullptr;
			float* number =
				name == "weight" ? &p_chain.settings.weight :
				name == "positionWeight" ? &p_chain.settings.positionWeight :
				name == "rotationWeight" ? &p_chain.settings.rotationWeight :
				name == "hintWeight" ? &p_chain.settings.hintWeight :
				name == "softness" ? &p_chain.settings.softness :
				name == "fadeTime" ? &p_chain.fadeTime :
				nullptr;

			if (bone)
			{
				if (value.get_type() != sol::type::string)
				{
					throw sol::error("TwoBoneIK: setting '" + name + "' must be a bone name");
				}
				*bone = value.as<std::string>();
			}
			else if (number)
			{
				if (value.get_type() != sol::type::number)
				{
					throw sol::error("TwoBoneIK: setting '" + name + "' must be a number");
				}
				*number = value.as<float>();
			}
			else if (name == "enabled")
			{
				if (value.get_type() != sol::type::boolean)
				{
					throw sol::error("TwoBoneIK: setting 'enabled' must be a boolean");
				}
				p_chain.enabled = value.as<bool>();
			}
			else if (name == "hingeAxis")
			{
				if (!value.is<OvMaths::FVector3>())
				{
					throw sol::error("TwoBoneIK: setting 'hingeAxis' must be a Vector3");
				}
				p_chain.hingeAxis = value.as<OvMaths::FVector3>();
			}
			else if (name == "hingeRest")
			{
				if (!value.is<OvMaths::FQuaternion>())
				{
					throw sol::error("TwoBoneIK: setting 'hingeRest' must be a Quaternion");
				}
				p_chain.hingeRest = value.as<OvMaths::FQuaternion>();
			}
			else
			{
				throw sol::error("TwoBoneIK: unknown setting '" + name + "' (tip, mid, root, hingeAxis, hingeRest, weight, positionWeight, rotationWeight, hintWeight, softness, fadeTime, enabled)");
			}
		}

		return p_chain;
	};

	// Every call that names a chain raises an error for a name the component does not have: a typo is not lost
	const auto requireChain = [](const CTwoBoneIK& p_this, const std::string& p_name) -> const CTwoBoneIK::Chain&
	{
		const auto* chain = p_this.FindChain(p_name);
		if (!chain)
		{
			throw sol::error("TwoBoneIK: no chain '" + p_name + "'");
		}
		return *chain;
	};

	const auto requireStatus = [requireChain](const CTwoBoneIK& p_this, const std::string& p_name)
	{
		requireChain(p_this, p_name);
		return *p_this.GetChainStatus(p_name);
	};

	p_luaState.new_usertype<CTwoBoneIK>("TwoBoneIK",
		sol::base_classes, sol::bases<AComponent>(),
		"SetChain", [readChain](CTwoBoneIK& p_this, const std::string& p_name, sol::optional<sol::table> p_settings)
		{
			if (p_name.empty())
			{
				throw sol::error("TwoBoneIK:SetChain: a chain needs a name");
			}

			const auto* existing = p_this.FindChain(p_name);
			CTwoBoneIK::Chain chain = existing ? *existing : CTwoBoneIK::Chain{};
			chain.name = p_name;

			if (p_settings)
			{
				chain = readChain(*p_settings, chain);
			}

			if (chain.tip.empty())
			{
				throw sol::error("TwoBoneIK:SetChain: chain '" + p_name + "' needs a 'tip' bone");
			}

			p_this.SetChain(chain);
		},
		"GetChainSettings", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, sol::this_state p_state)
		{
			const auto& chain = requireChain(p_this, p_name);
			sol::state_view lua(p_state);
			sol::table result = lua.create_table();
			result["tip"] = chain.tip;
			result["mid"] = chain.mid;
			result["root"] = chain.root;
			result["hingeAxis"] = chain.hingeAxis ? sol::make_object(lua, *chain.hingeAxis) : sol::make_object(lua, sol::lua_nil);
			result["hingeRest"] = chain.hingeRest ? sol::make_object(lua, *chain.hingeRest) : sol::make_object(lua, sol::lua_nil);
			result["weight"] = chain.settings.weight;
			result["positionWeight"] = chain.settings.positionWeight;
			result["rotationWeight"] = chain.settings.rotationWeight;
			result["hintWeight"] = chain.settings.hintWeight;
			result["softness"] = chain.settings.softness;
			result["fadeTime"] = chain.fadeTime;
			result["enabled"] = chain.enabled;
			return result;
		},
		"RemoveChain", &CTwoBoneIK::RemoveChain,
		"HasChain", [](CTwoBoneIK& p_this, const std::string& p_name) { return p_this.FindChain(p_name) != nullptr; },
		"GetChainNames", [writeNames](CTwoBoneIK& p_this, sol::this_state p_state)
		{
			std::vector<std::string> names;
			for (const auto& chain : p_this.GetChains()) names.push_back(chain.name);
			return writeNames(p_state, names);
		},
		"SetChainTarget", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, std::optional<OvCore::Scripting::ActorRef> p_target)
		{
			requireChain(p_this, p_name);
			p_this.SetChainTarget(p_name, p_target && p_target->guid != 0 ? &p_target->Resolve() : nullptr);
		},
		"GetChainTarget", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) -> std::optional<OvCore::Scripting::ActorRef>
		{
			const auto& chain = requireChain(p_this, p_name);
			if (chain.targetGUID == 0) return std::nullopt;
			return OvCore::Scripting::ActorRef{ chain.targetGUID };
		},
		"SetChainTargetPosition", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, const OvMaths::FVector3& p_position, sol::optional<OvMaths::FQuaternion> p_rotation)
		{
			requireChain(p_this, p_name);
			p_this.SetChainTargetPosition(p_name, p_position, p_rotation ? std::optional<OvMaths::FQuaternion>{ *p_rotation } : std::nullopt);
		},
		"GetChainTargetPosition", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) { return requireChain(p_this, p_name).targetPosition; },
		"GetChainTargetRotation", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) { return requireChain(p_this, p_name).targetRotation; },
		"SetChainTargetOffset", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, const OvMaths::FVector3& p_position, sol::optional<OvMaths::FQuaternion> p_rotation)
		{
			requireChain(p_this, p_name);
			p_this.SetChainTargetOffset(p_name, p_position, p_rotation.value_or(OvMaths::FQuaternion::Identity));
		},
		"GetChainTargetOffset", [requireChain](CTwoBoneIK& p_this, const std::string& p_name)
		{
			const auto& chain = requireChain(p_this, p_name);
			return std::make_tuple(chain.positionOffset, chain.rotationOffset);
		},
		"ClearChainTarget", [requireChain](CTwoBoneIK& p_this, const std::string& p_name)
		{
			requireChain(p_this, p_name);
			p_this.ClearChainTarget(p_name);
		},
		"HasChainTarget", [requireChain](CTwoBoneIK& p_this, const std::string& p_name)
		{
			const auto& chain = requireChain(p_this, p_name);
			return chain.targetGUID != 0 || chain.targetPosition.has_value();
		},
		"SetChainHint", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, std::optional<OvCore::Scripting::ActorRef> p_hint)
		{
			requireChain(p_this, p_name);
			p_this.SetChainHint(p_name, p_hint && p_hint->guid != 0 ? &p_hint->Resolve() : nullptr);
		},
		"GetChainHint", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) -> std::optional<OvCore::Scripting::ActorRef>
		{
			const auto& chain = requireChain(p_this, p_name);
			if (chain.hintGUID == 0) return std::nullopt;
			return OvCore::Scripting::ActorRef{ chain.hintGUID };
		},
		"SetChainHintPosition", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, const OvMaths::FVector3& p_position)
		{
			requireChain(p_this, p_name);
			p_this.SetChainHintPosition(p_name, p_position);
		},
		"GetChainHintPosition", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) { return requireChain(p_this, p_name).hintPosition; },
		"ClearChainHint", [requireChain](CTwoBoneIK& p_this, const std::string& p_name)
		{
			requireChain(p_this, p_name);
			p_this.ClearChainHint(p_name);
		},
		"HasChainHint", [requireChain](CTwoBoneIK& p_this, const std::string& p_name)
		{
			const auto& chain = requireChain(p_this, p_name);
			return chain.hintGUID != 0 || chain.hintPosition.has_value();
		},
		"SetChainWeight", [requireChain](CTwoBoneIK& p_this, const std::string& p_name, float p_weight)
		{
			requireChain(p_this, p_name);
			p_this.SetChainWeight(p_name, p_weight);
		},
		"GetChainWeight", [requireChain](CTwoBoneIK& p_this, const std::string& p_name) { return requireChain(p_this, p_name).settings.weight; },
		"GetChainCurrentWeight", [requireStatus](CTwoBoneIK& p_this, const std::string& p_name) { return requireStatus(p_this, p_name).currentWeight; },
		"GetChainReachError", [requireStatus](CTwoBoneIK& p_this, const std::string& p_name) { return requireStatus(p_this, p_name).reachError; },
		"GetChainState", [requireStatus](CTwoBoneIK& p_this, const std::string& p_name) { return std::string{ ToString(requireStatus(p_this, p_name).state) }; },
		"GetChainError", [requireStatus](CTwoBoneIK& p_this, const std::string& p_name) { return requireStatus(p_this, p_name).error; },
		"Reset", &CTwoBoneIK::Reset,
		"GetError", [](CTwoBoneIK& p_this) { return p_this.GetError(); }
	);

	// A layer given by its index (from 0) or its name; the first layer when none is given
	const auto animatorLayer = [](CAnimator& p_this, const sol::optional<sol::object>& p_layer) -> std::optional<size_t>
	{
		if (!p_layer || p_layer->get_type() == sol::type::lua_nil)
		{
			return 0;
		}

		if (p_layer->get_type() == sol::type::number)
		{
			const double index = p_layer->as<double>();
			if (!std::isfinite(index) || index != std::floor(index))
			{
				throw sol::error("Animator: a layer index is a whole number, from 0");
			}

			// Past the layers, a whole number names none
			return index >= 0.0 && index < 1e9 ? std::optional<size_t>{ static_cast<size_t>(index) } : std::nullopt;
		}

		if (p_layer->get_type() == sol::type::string)
		{
			return p_this.FindLayer(p_layer->as<std::string>());
		}

		throw sol::error("Animator: a layer is given by its index, from 0, or its name");
	};

	const auto animatorNames = [](sol::this_state p_state, const std::vector<std::string>& p_names)
	{
		sol::state_view lua(p_state);
		sol::table result = lua.create_table();
		for (const auto& name : p_names)
		{
			result.add(name);
		}
		return result;
	};

	p_luaState.new_usertype<CAnimator>("Animator",
		sol::base_classes, sol::bases<AComponent>(),
		"SetGraphPath", &CAnimator::SetGraphPath,
		"GetGraphPath", &CAnimator::GetGraphPath,
		"SetAnimationSourceModel", sol::overload(
			[](CAnimator& p_this, OvRendering::Resources::Model* p_model) { p_this.SetAnimationSource(p_model); },
			[](CAnimator& p_this, const OvCore::Scripting::AssetRef& p_asset)
			{
				p_this.SetAnimationSource(p_asset.path.empty() ? nullptr : OVSERVICE(OvCore::ResourceManagement::ModelManager).GetResource(p_asset.path));
			}
		),
		"GetAnimationSourceModel", &CAnimator::GetAnimationSource,
		"SetBoneMap", [](CAnimator& p_this, sol::table p_map)
		{
			OvCore::Animation::BoneMap boneMap;

			for (const auto& [key, value] : p_map)
			{
				if (!key.is<std::string>() || !value.is<std::string>())
				{
					throw sol::error("Animator:SetBoneMap takes a table of model bone names to clip bone names");
				}

				boneMap[key.as<std::string>()] = value.as<std::string>();
			}

			p_this.SetBoneMap(boneMap);
		},
		"GetBoneMap", [](CAnimator& p_this, sol::this_state p_state)
		{
			sol::state_view lua(p_state);
			sol::table result = lua.create_table();

			for (const auto& [modelBone, clipBone] : p_this.GetBoneMap())
			{
				result[modelBone] = clipBone;
			}

			return result;
		},
		"Reload", &CAnimator::Reload,
		"IsLoaded", &CAnimator::IsLoaded,
		"GetError", [](CAnimator& p_this) { return p_this.GetError(); },
		"SetFloat", &CAnimator::SetFloat,
		"GetFloat", &CAnimator::GetFloat,
		"SetBool", &CAnimator::SetBool,
		"GetBool", &CAnimator::GetBool,
		"SetTrigger", &CAnimator::SetTrigger,
		"ResetTrigger", &CAnimator::ResetTrigger,
		"GetParameterNames", [animatorNames](CAnimator& p_this, sol::this_state p_state) { return animatorNames(p_state, p_this.GetParameterNames()); },
		"GetLayerNames", [animatorNames](CAnimator& p_this, sol::this_state p_state) { return animatorNames(p_state, p_this.GetLayerNames()); },
		"GetState", [animatorLayer](CAnimator& p_this, sol::optional<sol::object> p_layer) -> std::optional<std::string>
		{
			const auto layer = animatorLayer(p_this, p_layer);
			return layer ? p_this.GetState(*layer) : std::nullopt;
		},
		"GetStateTime", [animatorLayer](CAnimator& p_this, sol::optional<sol::object> p_layer)
		{
			const auto layer = animatorLayer(p_this, p_layer);
			return layer ? p_this.GetStateTime(*layer) : 0.0f;
		},
		"IsInTransition", [animatorLayer](CAnimator& p_this, sol::optional<sol::object> p_layer)
		{
			const auto layer = animatorLayer(p_this, p_layer);
			return layer && p_this.IsInTransition(*layer);
		},
		"SetLayerWeight", [animatorLayer](CAnimator& p_this, sol::object p_layer, float p_weight)
		{
			const auto layer = animatorLayer(p_this, p_layer);
			return layer && p_this.SetLayerWeight(*layer, p_weight);
		},
		"GetLayerWeight", [animatorLayer](CAnimator& p_this, sol::optional<sol::object> p_layer) -> std::optional<float>
		{
			const auto layer = animatorLayer(p_this, p_layer);
			return layer ? p_this.GetLayerWeight(*layer) : std::nullopt;
		},
		"Play", [animatorLayer](CAnimator& p_this, const std::string& p_state, sol::optional<float> p_fade, sol::optional<sol::object> p_layer)
		{
			std::optional<size_t> layer;
			if (p_layer && p_layer->get_type() != sol::type::lua_nil)
			{
				layer = animatorLayer(p_this, p_layer);
				if (!layer)
				{
					return false;
				}
			}

			return p_this.Play(p_state, p_fade.value_or(0.0f), layer);
		},
		"Reset", &CAnimator::Reset
	);

	OvCore::Scripting::MarkComponentUsertypes<
		AComponent, CTransform, CModelRenderer, CMaterialRenderer, CBoneAttachment, CSkinnedMeshRenderer,
		CPhysicalObject, CPhysicalBox, CPhysicalSphere, CPhysicalCapsule, CPhysicalHeightField, CPhysicalMesh, CCharacterController,
		CCamera, UI::CCanvas, UI::CDrawing, UI::CImage, UI::CLayoutGroup, UI::CHorizontalLayout, UI::CVerticalLayout, UI::CText,
		CLight, CPointLight, CSpotLight, CAmbientBoxLight, CAmbientSphereLight, CDirectionalLight,
		CAudioSource, CAudioListener, CPostProcessStack, CReflectionProbe, CParticleSystem, CLookAt, CSpringBones, CAnimator,
		CTerrain, CVegetation
	>(p_luaState.lua_state());
}
