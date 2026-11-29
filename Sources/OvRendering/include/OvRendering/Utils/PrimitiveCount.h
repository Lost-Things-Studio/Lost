/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>

#include <baregl/types/EPrimitiveMode.h>

namespace OvRendering::Utils
{
	/**
	* Returns the number of primitives (points, lines or triangles) a draw of p_elements indices, or of p_elements
	* vertices when the mesh has no index, makes in a primitive mode. A patch counts as a triangle: 3 elements
	* @param p_mode
	* @param p_elements
	*/
	constexpr uint32_t GetPrimitiveCount(baregl::types::EPrimitiveMode p_mode, uint32_t p_elements)
	{
		using enum baregl::types::EPrimitiveMode;

		// The elements beyond the first ones of a strip each make one more primitive
		const auto strip = [p_elements](uint32_t p_first) { return p_elements >= p_first ? p_elements - p_first + 1 : 0u; };

		switch (p_mode)
		{
		case POINTS: return p_elements;
		case LINES: return p_elements / 2;
		case LINE_LOOP: return p_elements >= 2 ? p_elements : 0u;
		case LINE_STRIP: return strip(2);
		case TRIANGLES: return p_elements / 3;
		case TRIANGLE_STRIP: return strip(3);
		case TRIANGLE_FAN: return strip(3);
		case LINES_ADJACENCY: return p_elements / 4;
		case LINE_STRIP_ADJACENCY: return strip(4);
		case TRIANGLES_ADJACENCY: return p_elements / 6;
		case TRIANGLE_STRIP_ADJACENCY: return p_elements >= 6 ? (p_elements - 4) / 2 : 0u;
		case PATCHES: return p_elements / 3;
		}

		return 0;
	}
}
