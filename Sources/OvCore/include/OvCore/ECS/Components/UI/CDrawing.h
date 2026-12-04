/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <OvCore/ECS/Components/AComponent.h>
#include <OvCore/Resources/Material.h>
#include <OvMaths/FVector2.h>
#include <OvMaths/FVector4.h>
#include <OvRendering/Resources/Mesh.h>

namespace OvCore::ECS { class Actor; }

namespace OvCore::ECS::Components::UI
{
	/**
	* Shapes a script draws on a user interface element: rectangles, gradients, outlines, lines, polylines with their
	* joints, circles and rounded rectangles, each in its colour. They are in the element's space: from its top-left
	* corner, Y down, in UI units, as a panel's Paint(width, height) sees it. They stay until Clear, so that a panel
	* draws them again when it changes rather than at every frame. They are drawn above the element's image and below
	* its text, clipped as they are
	*/
	class CDrawing : public AComponent
	{
	public:
		/**
		* A point of a polyline, and its width there: the polyline's thickness when not above 0
		*/
		struct PolylinePoint
		{
			OvMaths::FVector2 position;
			float width = 0.0f;
		};

		/**
		* A corner of the triangles the shapes are made of: in the element's space, and its colour
		*/
		struct ShapeVertex
		{
			OvMaths::FVector2 position;
			OvMaths::FVector4 color;
		};

		/**
		* How far a polyline's corner may reach, in half its width: a sharper corner is cut square across (a bevel)
		*/
		static constexpr float kMiterLimit = 4.0f;

		/**
		* The most segments a circle, or a rounded rectangle's corner, is made of
		*/
		static constexpr int kMaxCircleSegments = 128;

		/**
		* Constructor
		* @param p_owner
		*/
		CDrawing(ECS::Actor& p_owner);

		/**
		* Returns the name of the component
		*/
		std::string GetName() override;

		/**
		* Returns the type name of the component
		*/
		virtual std::string GetTypeName() override;

		/**
		* Takes every shape away
		*/
		void Clear();

		/**
		* Draws a rectangle, filled. A negative size goes left, or up, from the position
		* @param p_position (its top-left corner)
		* @param p_size
		* @param p_color
		*/
		void DrawRect(const OvMaths::FVector2& p_position, const OvMaths::FVector2& p_size, const OvMaths::FVector4& p_color);

		/**
		* Draws a rectangle that goes from one colour to the other: from top to bottom, or from left to right
		* @param p_position
		* @param p_size
		* @param p_from
		* @param p_to
		* @param p_horizontal
		*/
		void DrawGradient(const OvMaths::FVector2& p_position, const OvMaths::FVector2& p_size, const OvMaths::FVector4& p_from, const OvMaths::FVector4& p_to, bool p_horizontal = false);

		/**
		* Draws the border of a rectangle, inside it: as thick as given, half the rectangle at most
		* @param p_position
		* @param p_size
		* @param p_thickness
		* @param p_color
		*/
		void DrawOutline(const OvMaths::FVector2& p_position, const OvMaths::FVector2& p_size, float p_thickness, const OvMaths::FVector4& p_color);

		/**
		* Draws a line, its ends square and on its points
		* @param p_from
		* @param p_to
		* @param p_thickness
		* @param p_color
		*/
		void DrawLine(const OvMaths::FVector2& p_from, const OvMaths::FVector2& p_to, float p_thickness, const OvMaths::FVector4& p_color);

		/**
		* Draws a line through points, its joints filled: mitred, or cut square across past kMiterLimit. A point can be
		* given its own width. A point at the place of the one before is left out
		* @param p_points
		* @param p_thickness (where a point has no width of its own)
		* @param p_color
		* @param p_closed (joins the last point to the first)
		*/
		void DrawPolyline(const std::vector<PolylinePoint>& p_points, float p_thickness, const OvMaths::FVector4& p_color, bool p_closed = false);

		/**
		* Draws a circle, filled
		* @param p_center
		* @param p_radius
		* @param p_color
		* @param p_segments (0 for as many as its size needs)
		*/
		void DrawCircle(const OvMaths::FVector2& p_center, float p_radius, const OvMaths::FVector4& p_color, int p_segments = 0);

		/**
		* Draws a rectangle with rounded corners, filled. The radius is half the rectangle's smaller side at most
		* @param p_position
		* @param p_size
		* @param p_radius
		* @param p_color
		*/
		void DrawRoundedRect(const OvMaths::FVector2& p_position, const OvMaths::FVector2& p_size, float p_radius, const OvMaths::FVector4& p_color);

		/**
		* Returns the number of shapes drawn since the last Clear (a shape too small to be seen is not one)
		*/
		size_t GetShapeCount() const;

		/**
		* Returns the triangles of the shapes, three corners each, in the element's space
		*/
		const std::vector<ShapeVertex>& GetTriangles() const;

		/**
		* Returns the mesh of the shapes, made again when they or the size change: in the element's frame, its centre at
		* 0 and Y up, each corner's colour in its normal (red, green, blue) and in its tangent's X (alpha). nullptr
		* without shapes
		* @param p_size (the element's size, as it is drawn)
		*/
		OvRendering::Resources::Mesh* GetMesh(const OvMaths::FVector2& p_size);

		/**
		* Returns the material the shapes are drawn with, if the host provides one (UIResourceRegistry)
		*/
		OvCore::Resources::Material* GetMaterial();

		/**
		* Serialize the component: a drawing's shapes are its scripts' to draw, and are not saved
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
		void AddTriangle(const OvMaths::FVector2& p_a, const OvMaths::FVector2& p_b, const OvMaths::FVector2& p_c, const OvMaths::FVector4& p_color);
		void AddQuad(const OvMaths::FVector2& p_a, const OvMaths::FVector2& p_b, const OvMaths::FVector2& p_c, const OvMaths::FVector2& p_d, const OvMaths::FVector4& p_color);
		void AddFan(const OvMaths::FVector2& p_center, const std::vector<OvMaths::FVector2>& p_rim, const OvMaths::FVector4& p_color);
		void RefreshMaterial();

	private:
		std::vector<ShapeVertex> m_triangles;
		size_t m_shapeCount = 0;

		std::unique_ptr<OvRendering::Resources::Mesh> m_mesh;
		OvMaths::FVector2 m_meshSize = OvMaths::FVector2::Zero;
		bool m_meshDirty = true;

		std::unique_ptr<OvCore::Resources::Material> m_material;
		uint64_t m_materialManagerRevision = 0;
		bool m_materialStateDirty = true;
	};
}

namespace OvCore::ECS::Components
{
	template<>
	struct ComponentTraits<OvCore::ECS::Components::UI::CDrawing>
	{
		static constexpr std::string_view Name = "class OvCore::ECS::Components::UI::CDrawing";
	};
}
