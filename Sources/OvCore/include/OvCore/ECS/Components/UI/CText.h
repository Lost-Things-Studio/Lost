/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <optional>
#include <utility>

#include <cstdint>
#include <memory>
#include <string>

#include <OvCore/ECS/Components/AComponent.h>
#include <OvCore/ECS/Components/UI/TextLayoutEngine.h>
#include <OvMaths/FVector2.h>
#include <OvMaths/FVector4.h>
#include <OvRendering/Data/Material.h>
#include <OvRendering/Resources/Font.h>
#include <OvRendering/Resources/Mesh.h>

namespace OvCore::ECS { class Actor; }

namespace OvCore::ECS::Components::UI
{
	/**
	* Represents a renderable user interface text
	*/
	class CText : public AComponent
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

		/**
		* Constructor
		* @param p_owner
		*/
		CText(ECS::Actor& p_owner);

		/**
		* Returns the name of the component
		*/
		std::string GetName() override;

		/**
		* Returns the type name of the component
		*/
		virtual std::string GetTypeName() override;

		/**
		* Sets the text content. A text key the text had is cleared: the text is now this one
		* @param p_text
		*/
		void SetText(const std::string& p_text);

		/**
		* Returns the text content: the text set, or the text its key gives in the current language
		*/
		const std::string& GetText() const;

		/**
		* Shows the text a key gives in the current language (Localization::Get), again each time the language changes.
		* An empty key leaves the text as it is. Without the localization service, the key itself is shown
		* @param p_key
		*/
		void SetTextKey(const std::string& p_key);

		/**
		* Returns the text key, or "" when the text is set as it is
		*/
		const std::string& GetTextKey() const;

		/**
		* Sets the font resource path
		* @param p_fontPath
		*/
		void SetFontPath(const std::string& p_fontPath);

		/**
		* Returns the font resource path
		*/
		const std::string& GetFontPath() const;

		/**
		* Sets the font size in canvas pixels
		* @param p_fontSize
		*/
		void SetFontSize(float p_fontSize);

		/**
		* Returns the font size in canvas pixels
		*/
		float GetFontSize() const;

		/**
		* Sets the text color
		* @param p_color
		*/
		void SetColor(const OvMaths::FVector4& p_color);

		/**
		* Returns the text color
		*/
		const OvMaths::FVector4& GetColor() const;

		/**
		* Sets the horizontal text alignment
		* @param p_alignment
		*/
		void SetHorizontalAlignment(EHorizontalAlignment p_alignment);

		/**
		* Returns the horizontal text alignment
		*/
		EHorizontalAlignment GetHorizontalAlignment() const;

		/**
		* Sets the vertical text alignment
		* @param p_alignment
		*/
		void SetVerticalAlignment(EVerticalAlignment p_alignment);

		/**
		* Returns the vertical text alignment
		*/
		EVerticalAlignment GetVerticalAlignment() const;

		/**
		* Sets whether the text is lit as the scene is: by its lights, its shadows and its fog. It only applies under a
		* world space canvas: a screen space text is drawn over the scene, unlit
		* @param p_lit
		*/
		void SetLit(bool p_lit);

		/**
		* Returns whether the text is lit under a world space canvas
		*/
		bool IsLit() const;

		/**
		* Returns the generated text mesh, or nullptr if the text cannot be rendered
		*/
		OvRendering::Resources::Mesh* GetMesh() const;

		/**
		* Returns the generated text mesh for a resolved UI size, or nullptr if the text cannot be rendered
		*/
		OvRendering::Resources::Mesh* GetMesh(const OvMaths::FVector2& p_resolvedSize) const;

		/**
		* Returns the generated text material, or nullptr if it cannot be initialized
		*/
		OvRendering::Data::Material* GetMaterial();

		/**
		* Returns the material the text is drawn with when it is lit: a copy of the host's lit text material, given the
		* text's atlas and colour. Returns nullptr if the host has none or it cannot be initialized
		*/
		OvRendering::Data::Material* GetLitMaterial();

		/**
		* Returns the generated text bounds size
		*/
		const OvMaths::FVector2& GetSize() const;

		/**
		* Returns the generated text bounds size for a resolved UI size
		*/
		OvMaths::FVector2 GetSize(const OvMaths::FVector2& p_resolvedSize) const;

		/**
		* Returns the size the text's lines take, wrapped at the element's width when it has one
		*/
		OvMaths::FVector2 GetContentSize() const;

		/**
		* Returns where the caret stands after p_characters characters of the text (0 before the first, the number of
		* characters after the last, clamped between them), from the top-left corner of the text's box, X right and Y
		* down, in the element's units: the top of its line, then the line's height. Nothing without a font.
		* @param p_characters
		*/
		std::optional<std::pair<OvMaths::FVector2, float>> GetCaretPosition(int64_t p_characters) const;

		/**
		* Serialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Deserialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Defines how the component should be drawn in the inspector
		* @param p_root
		*/
		virtual void OnInspector(OvUI::Internal::WidgetContainer& p_root) override;

	private:
		const std::string& GetDisplayedFontPath() const;
		OvRendering::Resources::Font* GetFont() const;
		void ResolveTextKey() const;
		void MarkMeshDirty();
		void MarkMaterialSourceDirty();
		void MarkMaterialColorDirty();
		void RebuildLayout() const;
		void RebuildLayout(const OvMaths::FVector2& p_uiSize) const;
		void RebuildMesh() const;
		void RebuildMesh(const OvMaths::FVector2& p_uiSize) const;
		void RefreshMaterial();
		void RefreshLitMaterial();

	private:
		mutable std::string m_text = "Text"; // Given again by its key when the language changes
		std::string m_textKey;
		mutable uint64_t m_textKeyRevision = 0;
		mutable bool m_textKeyDirty = false;
		std::string m_fontPath;
		float m_fontSize = 32.0f;
		OvMaths::FVector4 m_color = { 1.0f, 1.0f, 1.0f, 1.0f };
		EHorizontalAlignment m_horizontalAlignment = EHorizontalAlignment::LEFT;
		EVerticalAlignment m_verticalAlignment = EVerticalAlignment::TOP;
		mutable std::string m_unavailableFontPath;

		mutable bool m_layoutDirty = true;
		mutable bool m_layoutAvailable = false;
		mutable OvMaths::FVector2 m_lastLayoutUISize = OvMaths::FVector2::Zero;
		mutable bool m_lastLayoutSizeFromContent = true;
		mutable OvRendering::Resources::Font* m_layoutFont = nullptr;
		mutable uint64_t m_layoutFontRevision = 0;
		mutable uint64_t m_layoutFontManagerRevision = 0;
		mutable bool m_meshDirty = true;
		mutable OvMaths::FVector2 m_lastMeshUISize = OvMaths::FVector2::Zero;
		mutable OvMaths::FVector2 m_size = OvMaths::FVector2::Zero;
		mutable TextLayoutEngine::Output m_layout;
		mutable std::unique_ptr<OvRendering::Resources::Mesh> m_mesh;
		std::unique_ptr<OvRendering::Data::Material> m_material;
		OvRendering::Resources::Font* m_materialFont = nullptr;
		OvRendering::Resources::Shader* m_materialShader = nullptr;
		uint64_t m_materialFontRevision = 0;
		uint64_t m_materialFontManagerRevision = 0;
		uint64_t m_materialManagerRevision = 0;
		bool m_materialSourceDirty = true;
		bool m_materialColorDirty = true;

		bool m_lit = false;
		std::unique_ptr<OvRendering::Data::Material> m_litMaterial;
		const OvRendering::Data::Material* m_litSource = nullptr;
		OvRendering::Resources::Shader* m_litShader = nullptr;
		OvRendering::Resources::Texture* m_litAtlas = nullptr;
		uint64_t m_litManagerRevision = 0;
		bool m_litColorDirty = true;
	};
}

namespace OvCore::ECS::Components
{
	template<>
	struct ComponentTraits<OvCore::ECS::Components::UI::CText>
	{
		static constexpr std::string_view Name = "class OvCore::ECS::Components::UI::CText";
	};
}
