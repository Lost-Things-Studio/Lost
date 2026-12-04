/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstddef>
#include <string>

#include <OvCore/Resources/Material.h>

namespace OvCore::ResourceManagement
{
	class MaterialManager;
}

/**
* The material properties a script changed (Material:Set). A material is a shared resource: in the editor, the game
* it plays draws with the editor's own materials, so their values are given back when the game stops, as its time
* scale and volumes are. Only a material loaded from a path is kept track of.
*/
namespace OvCore::Resources::MaterialEdits
{
	/**
	* Keeps the property's value before a script first changes it, for Restore
	* @param p_material
	* @param p_property
	*/
	void Record(const Material& p_material, const std::string& p_property);

	/**
	* How many properties were changed since the last Restore
	*/
	size_t GetCount();

	/**
	* Gives every property a script changed the value it had before, on the materials the manager still holds, then
	* forgets them
	* @param p_manager
	*/
	void Restore(ResourceManagement::MaterialManager& p_manager);
}
