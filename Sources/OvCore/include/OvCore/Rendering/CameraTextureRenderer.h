#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>

#include <baregl/Framebuffer.h>

#include <OvCore/ECS/Components/CCamera.h>
#include <OvCore/Rendering/SceneRenderer.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvRendering/Context/Driver.h>
#include <OvRendering/Resources/Texture.h>

namespace OvCore::Rendering
{
	/**
	* Draws the cameras of a scene that have a texture to draw into (see CCamera::SetTargetTexture): called before the
	* views that show these textures, so that they show this frame
	*/
	class CameraTextureRenderer
	{
	public:
		/**
		* Constructor
		* @param p_driver
		*/
		CameraTextureRenderer(OvRendering::Context::Driver& p_driver);

		/**
		* Draws the scene into the texture of each active camera that has one, in the order of the cameras
		* @param p_scene
		* @param p_samples Samples per pixel (see SceneRenderer::SetMultisampling)
		*/
		void Render(OvCore::SceneSystem::Scene& p_scene, uint8_t p_samples);

	private:
		/**
		* What a texture is drawn with. The renderer is its own: its buffers have the texture's size, and would be made
		* again twice a frame if another view shared them
		*/
		struct Target
		{
			Target(OvRendering::Context::Driver& p_driver);

			SceneRenderer renderer;
			std::unique_ptr<baregl::Framebuffer> framebuffer; // None for a texture that cannot be drawn into
			uint64_t revision = 0;
		};

		/**
		* Returns what a texture is drawn with, made when it is not there and made again when the texture was
		* @param p_texture
		*/
		Target& Prepare(OvRendering::Resources::Texture& p_texture);

		/**
		* Forgets the textures no camera of the scene has any more
		* @param p_scene
		*/
		void Forget(const OvCore::SceneSystem::Scene& p_scene);

	private:
		OvRendering::Context::Driver& m_driver;
		std::unordered_map<const OvRendering::Resources::Texture*, std::unique_ptr<Target>> m_targets;
	};
}
