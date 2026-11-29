/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <OvRendering/Features/FrameInfoRenderFeature.h>
#include <OvRendering/Utils/PrimitiveCount.h>
#include <OvRendering/Core/CompositeRenderer.h>
#include <OvTools/Eventing/Event.h>

OvRendering::Features::FrameInfoRenderFeature::FrameInfoRenderFeature(
	OvRendering::Core::CompositeRenderer& p_renderer,
	OvRendering::Features::EFeatureExecutionPolicy p_executionPolicy
) :
	ARenderFeature(p_renderer, p_executionPolicy),
	m_isFrameInfoDataValid(true)
{
	m_postDrawListener = m_renderer.postDrawEntityEvent += std::bind(&FrameInfoRenderFeature::OnAfterDraw, this, std::placeholders::_1);
}

OvRendering::Features::FrameInfoRenderFeature::~FrameInfoRenderFeature()
{
	m_renderer.postDrawEntityEvent.RemoveListener(m_postDrawListener);
}

const OvRendering::Data::FrameInfo& OvRendering::Features::FrameInfoRenderFeature::GetFrameInfo() const
{
	OVASSERT(m_isFrameInfoDataValid, "Invalid FrameInfo data! Make sure to retrieve frame info after the frame got fully rendered");
	return m_frameInfo;
}

void OvRendering::Features::FrameInfoRenderFeature::OnBeginFrame(const Data::FrameDescriptor& p_frameDescriptor)
{
	m_frameInfo.batchCount = 0;
	m_frameInfo.instanceCount = 0;
	m_frameInfo.polyCount = 0;
	m_frameInfo.vertexCount = 0;

	m_isFrameInfoDataValid = false;
}

void OvRendering::Features::FrameInfoRenderFeature::OnEndFrame()
{
	m_isFrameInfoDataValid = true;
}

void OvRendering::Features::FrameInfoRenderFeature::OnAfterDraw(const OvRendering::Entities::Drawable& p_drawable)
{
	const int instances = static_cast<int>(p_drawable.gpuInstancesOverride.value_or(p_drawable.material.value().GetGPUInstances()));

	if (instances > 0)
	{
		// A mesh without indices is drawn from its vertices, in order
		const auto& mesh = p_drawable.mesh.value();
		const uint32_t elements = mesh.GetIndexCount() > 0 ? mesh.GetIndexCount() : mesh.GetVertexCount();

		++m_frameInfo.batchCount;
		m_frameInfo.instanceCount += instances;
		m_frameInfo.polyCount += Utils::GetPrimitiveCount(p_drawable.primitiveMode, elements) * instances;
		m_frameInfo.vertexCount += mesh.GetVertexCount() * instances;
	}
}
