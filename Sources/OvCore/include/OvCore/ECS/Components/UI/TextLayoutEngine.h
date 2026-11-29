/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <string_view>
#include <vector>

#include <OvMaths/FVector2.h>
#include <OvRendering/Resources/Font.h>

namespace OvCore::ECS::Components::UI
{
	/**
	* Resolves text wrapping, alignment and bounds without creating render geometry.
	*/
	class TextLayoutEngine
	{
	public:
		enum class EHorizontalAlignment
		{
			LEFT,
			CENTER,
			RIGHT
		};

		enum class EVerticalAlignment
		{
			TOP,
			CENTER,
			BOTTOM
		};

		struct Input
		{
			std::string_view text;
			OvRendering::Resources::Font* font = nullptr;
			float fontSize = 1.0f;
			OvMaths::FVector2 uiSize = OvMaths::FVector2::Zero;
			bool sizeFromContent = true; // An axis of uiSize left to zero takes the text's own size, else stays zero
			EHorizontalAlignment horizontalAlignment = EHorizontalAlignment::LEFT;
			EVerticalAlignment verticalAlignment = EVerticalAlignment::TOP;
		};

		struct Glyph
		{
			float left = 0.0f;
			float right = 0.0f;
			float bottom = 0.0f;
			float top = 0.0f;
			float uMin = 0.0f;
			float uMax = 0.0f;
			float vMin = 0.0f;
			float vMax = 0.0f;
		};

		/**
		* Where a caret stands between two characters, in the text's space (its centre at 0, Y up): its X, and the top
		* and the bottom of its line
		*/
		struct Caret
		{
			float x = 0.0f;
			float top = 0.0f;
			float bottom = 0.0f;
		};

		struct Output
		{
			OvMaths::FVector2 size = OvMaths::FVector2::Zero;
			OvMaths::FVector2 contentSize = OvMaths::FVector2::Zero;
			std::vector<Glyph> glyphs;
			std::vector<Caret> carets; // Before each character of the text, then after the last: empty without a font
		};

		static Output Layout(const Input& p_input);

		/**
		* Returns the characters of a UTF-8 text. A byte that starts no valid sequence reads as U+FFFD
		* @param p_text
		*/
		static std::vector<uint32_t> DecodeUTF8(std::string_view p_text);
	};
}
