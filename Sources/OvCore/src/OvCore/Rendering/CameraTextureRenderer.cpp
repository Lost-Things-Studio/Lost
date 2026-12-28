#include <algorithm>
#include <format>

#include <tracy/Tracy.hpp>

#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Rendering/CameraTextureRenderer.h>
#include <OvCore/Rendering/FramebufferUtil.h>
#include <OvCore/ResourceManagement/TextureManager.h>
#include <OvDebug/Logger.h>

OvCore::Rendering::CameraTextureRenderer::Target::Target(OvRendering::Context::Driver& p_driver) :
	renderer(p_driver)
{
}

OvCore::Rendering::CameraTextureRenderer::CameraTextureRenderer(OvRendering::Context::Driver& p_driver) :
	m_driver(p_driver)
{
}

void OvCore::Rendering::CameraTextureRenderer::Render(OvCore::SceneSystem::Scene& p_scene, uint8_t p_samples)
{
	ZoneScoped;

	Forget(p_scene);

	for (auto* camera : p_scene.GetFastAccessComponents().cameras)
	{
		auto* texture = camera->GetTargetTexture();

		if (!texture || !camera->owner.IsActive())
		{
			continue;
		}

		auto& target = Prepare(*texture);

		if (!target.framebuffer)
		{
			continue;
		}

		const auto& desc = texture->GetTexture().GetDesc();

		target.renderer.SetMultisampling(p_samples);
		target.renderer.AddDescriptor<SceneRenderer::SceneDescriptor>({
			.scene = p_scene,
			.targetTexture = *texture
		});

		OvRendering::Data::FrameDescriptor frameDescriptor;
		frameDescriptor.renderWidth = static_cast<uint16_t>(desc.width);
		frameDescriptor.renderHeight = static_cast<uint16_t>(desc.height);
		frameDescriptor.camera = camera->GetCamera();
		frameDescriptor.outputBuffer = *target.framebuffer;

		target.renderer.BeginFrame(frameDescriptor);
		target.renderer.DrawFrame();
		target.renderer.EndFrame();

		if (desc.useMipMaps)
		{
			texture->GetTexture().GenerateMipmaps();
		}
	}
}

OvCore::Rendering::CameraTextureRenderer::Target& OvCore::Rendering::CameraTextureRenderer::Prepare(OvRendering::Resources::Texture& p_texture)
{
	auto& target = m_targets[&p_texture];

	if (!target)
	{
		target = std::make_unique<Target>(m_driver);
	}
	else if (target->revision == p_texture.GetRevision())
	{
		return *target;
	}

	target->revision = p_texture.GetRevision();
	target->framebuffer.reset();

	// Made again at its path, a texture may no longer be one a camera draws into
	if (const auto error = OVSERVICE(OvCore::ResourceManagement::TextureManager).CheckCameraTarget(p_texture))
	{
		OVLOG_WARNING(std::format("A camera cannot draw into {}: {}", p_texture.path, *error));
		return *target;
	}

	auto framebuffer = std::make_unique<baregl::Framebuffer>(p_texture.path);

	if (!FramebufferUtil::SetupFramebuffer(*framebuffer, p_texture.ShareTexture(), true, false))
	{
		OVLOG_ERROR(std::format("A camera cannot draw into {}: the driver refuses it", p_texture.path));
		return *target;
	}

	target->framebuffer = std::move(framebuffer);
	return *target;
}

void OvCore::Rendering::CameraTextureRenderer::Forget(const OvCore::SceneSystem::Scene& p_scene)
{
	const auto& cameras = p_scene.GetFastAccessComponents().cameras;

	std::erase_if(m_targets, [&cameras](const auto& p_target) {
		return std::ranges::none_of(cameras, [&p_target](const auto* p_camera) {
			return p_camera->GetTargetTexture() == p_target.first;
		});
	});
}
