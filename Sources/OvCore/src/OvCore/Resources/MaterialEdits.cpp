/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <map>
#include <utility>

#include <OvCore/ResourceManagement/MaterialManager.h>
#include <OvCore/Resources/MaterialEdits.h>

namespace
{
	// By the material's path and the property's name: a material unloaded since is not touched again
	std::map<std::pair<std::string, std::string>, OvRendering::Data::MaterialPropertyType>& Edits()
	{
		static std::map<std::pair<std::string, std::string>, OvRendering::Data::MaterialPropertyType> edits;
		return edits;
	}
}

void OvCore::Resources::MaterialEdits::Record(const Material& p_material, const std::string& p_property)
{
	if (p_material.path.empty())
	{
		return;
	}

	auto key = std::make_pair(p_material.path, p_property);

	if (Edits().contains(key))
	{
		return;
	}

	// Not GetProperty, which asserts against a material whose shader did not load
	const auto& properties = p_material.GetProperties();
	if (const auto property = properties.find(p_property); property != properties.end())
	{
		Edits().emplace(std::move(key), property->second.value);
	}
}

size_t OvCore::Resources::MaterialEdits::GetCount()
{
	return Edits().size();
}

void OvCore::Resources::MaterialEdits::Restore(ResourceManagement::MaterialManager& p_manager)
{
	for (const auto& [key, value] : Edits())
	{
		if (!p_manager.IsResourceRegistered(key.first))
		{
			continue;
		}

		if (auto* material = p_manager.GetResource(key.first, false))
		{
			material->TrySetProperty(key.second, value);
		}
	}

	Edits().clear();
}
