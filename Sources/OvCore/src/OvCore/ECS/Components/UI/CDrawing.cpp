/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/UI/CDrawing.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Helpers/GUIDrawer.h>
#include <OvCore/ResourceManagement/MaterialManager.h>
#include <OvCore/ResourceManagement/UIResourceRegistry.h>
#include <OvRendering/Geometry/Vertex.h>

namespace
{
	using OvMaths::FVector2;
	using OvMaths::FVector4;

	// Two points closer than this are one, and a shape thinner is not drawn
	constexpr float kSmallest = 1e-4f;

	bool IsFinite(const FVector2& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y);
	}

	bool IsFinite(const FVector4& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y) && std::isfinite(p_value.z) && std::isfinite(p_value.w);
	}

	float Length(const FVector2& p_value)
	{
		return std::sqrt(p_value.x * p_value.x + p_value.y * p_value.y);
	}

	float Dot(const FVector2& p_a, const FVector2& p_b)
	{
		return p_a.x * p_b.x + p_a.y * p_b.y;
	}

	float Cross(const FVector2& p_a, const FVector2& p_b)
	{
		return p_a.x * p_b.y - p_a.y * p_b.x;
	}

	FVector2 Normal(const FVector2& p_direction)
	{
		return { -p_direction.y, p_direction.x };
	}

	/**
	* A rectangle whose negative size goes left, or up, from its position: its top-left corner and its positive size
	*/
	void Normalize(FVector2& p_position, FVector2& p_size)
	{
		if (p_size.x < 0.0f) { p_position.x += p_size.x; p_size.x = -p_size.x; }
		if (p_size.y < 0.0f) { p_position.y += p_size.y; p_size.y = -p_size.y; }
	}

	/**
	* As many segments as a circle of this radius needs for its edges to be about 4 units long, 12 at least
	*/
	int SegmentsFor(float p_radius, float p_turn)
	{
		const float length = p_radius * p_turn;
		return std::clamp(static_cast<int>(std::ceil(length / 4.0f)), std::max(2, static_cast<int>(12.0f * p_turn / (2.0f * std::numbers::pi_v<float>))), OvCore::ECS::Components::UI::CDrawing::kMaxCircleSegments);
	}
}

OvCore::ECS::Components::UI::CDrawing::CDrawing(ECS::Actor& p_owner) :
	AComponent(p_owner)
{
	owner.transform.EnableUIData();
}

std::string OvCore::ECS::Components::UI::CDrawing::GetName()
{
	return "Drawing";
}

std::string OvCore::ECS::Components::UI::CDrawing::GetTypeName()
{
	return std::string{ ComponentTraits<CDrawing>::Name };
}

void OvCore::ECS::Components::UI::CDrawing::Clear()
{
	m_triangles.clear();
	m_shapeCount = 0;
	m_meshDirty = true;
}

void OvCore::ECS::Components::UI::CDrawing::AddTriangle(const FVector2& p_a, const FVector2& p_b, const FVector2& p_c, const FVector4& p_color)
{
	m_triangles.push_back({ p_a, p_color });
	m_triangles.push_back({ p_b, p_color });
	m_triangles.push_back({ p_c, p_color });
	m_meshDirty = true;
}

void OvCore::ECS::Components::UI::CDrawing::AddQuad(const FVector2& p_a, const FVector2& p_b, const FVector2& p_c, const FVector2& p_d, const FVector4& p_color)
{
	AddTriangle(p_a, p_b, p_c, p_color);
	AddTriangle(p_a, p_c, p_d, p_color);
}

void OvCore::ECS::Components::UI::CDrawing::AddFan(const FVector2& p_center, const std::vector<FVector2>& p_rim, const FVector4& p_color)
{
	for (size_t index = 0; index < p_rim.size(); ++index)
	{
		AddTriangle(p_center, p_rim[index], p_rim[(index + 1) % p_rim.size()], p_color);
	}
}

void OvCore::ECS::Components::UI::CDrawing::DrawRect(const FVector2& p_position, const FVector2& p_size, const FVector4& p_color)
{
	DrawGradient(p_position, p_size, p_color, p_color);
}

void OvCore::ECS::Components::UI::CDrawing::DrawGradient(const FVector2& p_position, const FVector2& p_size, const FVector4& p_from, const FVector4& p_to, bool p_horizontal)
{
	FVector2 position = p_position;
	FVector2 size = p_size;

	if (!IsFinite(position) || !IsFinite(size) || !IsFinite(p_from) || !IsFinite(p_to))
	{
		return;
	}

	Normalize(position, size);
	if (size.x < kSmallest || size.y < kSmallest)
	{
		return;
	}

	const FVector2 topLeft = position;
	const FVector2 topRight = { position.x + size.x, position.y };
	const FVector2 bottomRight = position + size;
	const FVector2 bottomLeft = { position.x, position.y + size.y };

	// From top to bottom, or from left to right: each corner takes the colour of its side
	const FVector4& topRightColor = p_horizontal ? p_to : p_from;
	const FVector4& bottomLeftColor = p_horizontal ? p_from : p_to;

	m_triangles.push_back({ topLeft, p_from });
	m_triangles.push_back({ topRight, topRightColor });
	m_triangles.push_back({ bottomRight, p_to });
	m_triangles.push_back({ topLeft, p_from });
	m_triangles.push_back({ bottomRight, p_to });
	m_triangles.push_back({ bottomLeft, bottomLeftColor });

	++m_shapeCount;
	m_meshDirty = true;
}

void OvCore::ECS::Components::UI::CDrawing::DrawOutline(const FVector2& p_position, const FVector2& p_size, float p_thickness, const FVector4& p_color)
{
	FVector2 position = p_position;
	FVector2 size = p_size;

	if (!IsFinite(position) || !IsFinite(size) || !IsFinite(p_color) || !std::isfinite(p_thickness))
	{
		return;
	}

	Normalize(position, size);
	const float thickness = std::min({ p_thickness, size.x * 0.5f, size.y * 0.5f });
	if (thickness < kSmallest)
	{
		return;
	}

	// The top and bottom sides across the whole width, the left and right ones between them: no part drawn twice,
	// so that a translucent border is the same all round
	const float left = position.x;
	const float top = position.y;
	const float right = position.x + size.x;
	const float bottom = position.y + size.y;

	AddQuad({ left, top }, { right, top }, { right, top + thickness }, { left, top + thickness }, p_color);
	AddQuad({ left, bottom - thickness }, { right, bottom - thickness }, { right, bottom }, { left, bottom }, p_color);

	if (size.y - 2.0f * thickness >= kSmallest)
	{
		AddQuad({ left, top + thickness }, { left + thickness, top + thickness }, { left + thickness, bottom - thickness }, { left, bottom - thickness }, p_color);
		AddQuad({ right - thickness, top + thickness }, { right, top + thickness }, { right, bottom - thickness }, { right - thickness, bottom - thickness }, p_color);
	}

	++m_shapeCount;
}

void OvCore::ECS::Components::UI::CDrawing::DrawLine(const FVector2& p_from, const FVector2& p_to, float p_thickness, const FVector4& p_color)
{
	DrawPolyline({ { p_from, 0.0f }, { p_to, 0.0f } }, p_thickness, p_color);
}

void OvCore::ECS::Components::UI::CDrawing::DrawPolyline(const std::vector<PolylinePoint>& p_points, float p_thickness, const FVector4& p_color, bool p_closed)
{
	if (!IsFinite(p_color) || !std::isfinite(p_thickness))
	{
		return;
	}

	// A point at the place of the one before makes no segment
	std::vector<PolylinePoint> points;
	points.reserve(p_points.size());
	for (const auto& point : p_points)
	{
		if (IsFinite(point.position) && std::isfinite(point.width) &&
			(points.empty() || Length(point.position - points.back().position) > kSmallest))
		{
			points.push_back(point);
		}
	}

	if (p_closed && points.size() > 2 && Length(points.front().position - points.back().position) <= kSmallest)
	{
		points.pop_back();
	}

	const size_t count = points.size();
	if (count < 2)
	{
		return;
	}

	const bool closed = p_closed && count > 2;
	const size_t segments = closed ? count : count - 1;

	const auto halfWidth = [&](size_t p_point)
	{
		const float width = points[p_point].width > 0.0f ? points[p_point].width : p_thickness;
		return std::max(width, 0.0f) * 0.5f;
	};

	const auto direction = [&](size_t p_segment)
	{
		const FVector2 along = points[(p_segment + 1) % count].position - points[p_segment].position;
		return along / Length(along);
	};

	// The two edges of each segment where it starts and where it ends: its own, or its joint's when it is mitred
	struct Edges { FVector2 left; FVector2 right; };
	std::vector<Edges> starts(segments);
	std::vector<Edges> ends(segments);
	bool visible = false;

	for (size_t segment = 0; segment < segments; ++segment)
	{
		const size_t from = segment;
		const size_t to = (segment + 1) % count;
		const FVector2 normal = Normal(direction(segment));
		starts[segment] = { points[from].position + normal * halfWidth(from), points[from].position - normal * halfWidth(from) };
		ends[segment] = { points[to].position + normal * halfWidth(to), points[to].position - normal * halfWidth(to) };
		visible = visible || halfWidth(from) >= kSmallest || halfWidth(to) >= kSmallest;
	}

	if (!visible)
	{
		return;
	}

	// The joints: between the segment that ends at a point and the one that starts there
	for (size_t point = closed ? 0 : 1; point < (closed ? count : count - 1); ++point)
	{
		const size_t before = (point + segments - 1) % segments;
		const size_t after = point % segments;
		const FVector2 beforeDirection = direction(before);
		const FVector2 afterDirection = direction(after);
		const FVector2 beforeNormal = Normal(beforeDirection);
		const FVector2 afterNormal = Normal(afterDirection);
		const FVector2& at = points[point].position;
		const float half = halfWidth(point);

		// The corner where both edges meet, along the halfway normal: as far as the turn is sharp
		const FVector2 miter = beforeNormal + afterNormal;
		const float miterLength = Length(miter);
		const float cosHalfTurn = miterLength > kSmallest ? Dot(miter / miterLength, beforeNormal) : 0.0f;

		if (cosHalfTurn * kMiterLimit >= 1.0f)
		{
			const FVector2 offset = (miter / miterLength) * (half / cosHalfTurn);
			ends[before] = { at + offset, at - offset };
			starts[after] = { at + offset, at - offset };
		}
		else if (half >= kSmallest)
		{
			// Too sharp: each segment keeps its edges, and a triangle fills the outer side of the corner, cut square across
			const bool turnsLeft = Cross(beforeDirection, afterDirection) > 0.0f;
			const float side = turnsLeft ? -1.0f : 1.0f;
			AddTriangle(at, at + beforeNormal * (half * side), at + afterNormal * (half * side), p_color);
		}
	}

	for (size_t segment = 0; segment < segments; ++segment)
	{
		AddQuad(starts[segment].left, ends[segment].left, ends[segment].right, starts[segment].right, p_color);
	}

	++m_shapeCount;
}

void OvCore::ECS::Components::UI::CDrawing::DrawCircle(const FVector2& p_center, float p_radius, const FVector4& p_color, int p_segments)
{
	if (!IsFinite(p_center) || !IsFinite(p_color) || !std::isfinite(p_radius) || p_radius < kSmallest)
	{
		return;
	}

	constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
	const int segments = p_segments > 0 ? std::clamp(p_segments, 3, kMaxCircleSegments) : SegmentsFor(p_radius, kTurn);

	std::vector<FVector2> rim;
	rim.reserve(static_cast<size_t>(segments));
	for (int index = 0; index < segments; ++index)
	{
		const float angle = kTurn * static_cast<float>(index) / static_cast<float>(segments);
		rim.push_back({ p_center.x + p_radius * std::cos(angle), p_center.y + p_radius * std::sin(angle) });
	}

	AddFan(p_center, rim, p_color);
	++m_shapeCount;
}

void OvCore::ECS::Components::UI::CDrawing::DrawRoundedRect(const FVector2& p_position, const FVector2& p_size, float p_radius, const FVector4& p_color)
{
	FVector2 position = p_position;
	FVector2 size = p_size;

	if (!IsFinite(position) || !IsFinite(size) || !IsFinite(p_color) || !std::isfinite(p_radius))
	{
		return;
	}

	Normalize(position, size);
	if (size.x < kSmallest || size.y < kSmallest)
	{
		return;
	}

	const float radius = std::clamp(p_radius, 0.0f, std::min(size.x, size.y) * 0.5f);
	if (radius < kSmallest)
	{
		DrawRect(position, size, p_color);
		return;
	}

	// Its rim, a quarter of a circle at each corner, clockwise on screen from the top-left one: a convex shape, filled
	// from its centre
	constexpr float kQuarter = 0.5f * std::numbers::pi_v<float>;
	const int segments = SegmentsFor(radius, kQuarter);
	const FVector2 centers[4] = {
		{ position.x + radius, position.y + radius },
		{ position.x + size.x - radius, position.y + radius },
		{ position.x + size.x - radius, position.y + size.y - radius },
		{ position.x + radius, position.y + size.y - radius }
	};

	std::vector<FVector2> rim;
	rim.reserve(static_cast<size_t>(4 * (segments + 1)));
	for (int corner = 0; corner < 4; ++corner)
	{
		// Y down: the top-left corner's arc goes from the left (pi) to the top (3 pi / 2)
		const float start = std::numbers::pi_v<float> + kQuarter * static_cast<float>(corner);
		for (int index = 0; index <= segments; ++index)
		{
			const float angle = start + kQuarter * static_cast<float>(index) / static_cast<float>(segments);
			rim.push_back({ centers[corner].x + radius * std::cos(angle), centers[corner].y + radius * std::sin(angle) });
		}
	}

	AddFan(position + size * 0.5f, rim, p_color);
	++m_shapeCount;
}

size_t OvCore::ECS::Components::UI::CDrawing::GetShapeCount() const
{
	return m_shapeCount;
}

const std::vector<OvCore::ECS::Components::UI::CDrawing::ShapeVertex>& OvCore::ECS::Components::UI::CDrawing::GetTriangles() const
{
	return m_triangles;
}

OvRendering::Resources::Mesh* OvCore::ECS::Components::UI::CDrawing::GetMesh(const FVector2& p_size)
{
	if (m_triangles.empty())
	{
		m_mesh.reset();
		return nullptr;
	}

	if (!m_mesh || m_meshDirty || p_size.x != m_meshSize.x || p_size.y != m_meshSize.y)
	{
		// From the element's top-left corner, Y down, to its frame: its centre at 0, Y up
		std::vector<OvRendering::Geometry::Vertex> vertices;
		std::vector<uint32_t> indices;
		vertices.reserve(m_triangles.size());
		indices.reserve(m_triangles.size());

		for (const auto& corner : m_triangles)
		{
			vertices.push_back(OvRendering::Geometry::Vertex{
				{ corner.position.x - p_size.x * 0.5f, p_size.y * 0.5f - corner.position.y, 0.0f },
				{ 0.0f, 0.0f },
				{ corner.color.x, corner.color.y, corner.color.z },
				{ corner.color.w, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f }
			});
			indices.push_back(static_cast<uint32_t>(indices.size()));
		}

		m_mesh = std::make_unique<OvRendering::Resources::Mesh>(vertices, indices);
		m_meshSize = p_size;
		m_meshDirty = false;
	}

	return m_mesh.get();
}

OvCore::Resources::Material* OvCore::ECS::Components::UI::CDrawing::GetMaterial()
{
	RefreshMaterial();
	return m_material && m_material->IsValid() ? m_material.get() : nullptr;
}

void OvCore::ECS::Components::UI::CDrawing::RefreshMaterial()
{
	auto& materialManager = Global::ServiceLocator::Get<ResourceManagement::MaterialManager>();

	if (!m_material)
	{
		m_material = std::make_unique<OvCore::Resources::Material>();
		m_materialStateDirty = true;
	}

	if (m_materialManagerRevision != materialManager.GetResourcesRevision())
	{
		m_materialStateDirty = true;
	}

	if (!m_materialStateDirty)
	{
		return;
	}

	// The host's drawing material gives its shader: the settings are the UI's, and the clip uniforms the drawing's own
	const auto& drawingMaterialPath = Global::ServiceLocator::Get<ResourceManagement::UIResourceRegistry>().GetDefinition().drawingMaterialPath;
	auto* source = drawingMaterialPath.empty() ? nullptr : materialManager.GetResource(drawingMaterialPath);
	m_materialManagerRevision = materialManager.GetResourcesRevision();
	m_materialStateDirty = false;

	auto* shader = source && source->HasShader() ? source->GetShader() : nullptr;
	if (m_material->GetShader() != shader)
	{
		m_material->SetShader(shader);
	}

	m_material->SetOrthographicSupport(true);
	m_material->SetPerspectiveSupport(true);
	m_material->SetBlendable(true);
	m_material->SetUserInterface(true);
	m_material->SetBackfaceCulling(false);
	m_material->SetFrontfaceCulling(false);
	m_material->SetDepthTest(false);
	m_material->SetDepthWriting(false);
	m_material->SetColorWriting(true);
	m_material->SetCastShadows(false);
	m_material->SetReceiveShadows(false);
	m_material->SetCapturedByReflectionProbes(false);
	m_material->SetReceiveReflections(false);
	m_material->SetGPUInstances(1);
}

void OvCore::ECS::Components::UI::CDrawing::OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
}

void OvCore::ECS::Components::UI::CDrawing::OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node)
{
}

void OvCore::ECS::Components::UI::CDrawing::OnInspector(OvUI::Internal::WidgetContainer& p_root)
{
	Helpers::GUIDrawer::DrawReadOnlyString(p_root, "Shapes", [this]
	{
		return std::to_string(GetShapeCount()) + ", drawn by its scripts";
	});
}
