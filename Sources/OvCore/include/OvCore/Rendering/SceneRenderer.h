/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <memory>

#include <baregl/Buffer.h>
#include <baregl/Framebuffer.h>
#include <baregl/Texture.h>

#include <OvRendering/Core/CompositeRenderer.h>
#include <OvRendering/Data/Frustum.h>
#include <OvRendering/Entities/Drawable.h>
#include <OvRendering/Resources/Mesh.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CCamera.h>
#include <OvCore/Rendering/EVisibilityFlags.h>
#include <OvCore/Resources/Material.h>
#include <OvCore/SceneSystem/Scene.h>

namespace OvCore::Rendering
{
	/**
	* Extension of the CompositeRenderer adding support for the scene system (parsing/drawing entities)
	*/
	class SceneRenderer : public OvRendering::Core::CompositeRenderer
	{
	public:
		/**
		* Input data for the scene renderer.
		*/
		struct SceneDescriptor
		{
			OvCore::SceneSystem::Scene& scene;
			OvTools::Utils::OptRef<const OvRendering::Data::Frustum> frustumOverride;
			OvTools::Utils::OptRef<OvRendering::Data::Material> overrideMaterial;
			OvTools::Utils::OptRef<OvRendering::Data::Material> fallbackMaterial;
			bool includeUI = true;
			bool renderUIInScreenSpace = true;

			// The texture this view is drawn into (see CameraTextureRenderer), for the surfaces of another view to show:
			// the scene as it is lit, without the post processing nor the interface drawn over a finished view, which
			// the other view has. What wears the texture is left out, a texture being read and written at once
			// otherwise, and the reflection probes are captured by the other view
			OvTools::Utils::OptRef<OvRendering::Resources::Texture> targetTexture;
		};

		/**
		* Constructor of the Renderer
		* @param p_driver
		* @param p_stencilWrite (if set to true, also write all the scene geometry to the stencil buffer)
		*/
		SceneRenderer(OvRendering::Context::Driver& p_driver, bool p_stencilWrite = false);

		/**
		* Begin Frame
		* @param p_frameDescriptor
		*/
		virtual void BeginFrame(const OvRendering::Data::FrameDescriptor& p_frameDescriptor) override;

		/**
		* Draws the scene with p_samples samples per pixel (multisample antialiasing) into a buffer of its own, resolved
		* into the frame's output before the post processing. 0 or 1 draws it with one sample, into the output itself.
		* It applies from the next frame
		* @param p_samples
		*/
		void SetMultisampling(uint8_t p_samples);

		/**
		* Returns the samples per pixel the scene is drawn with: 0 for one
		*/
		uint8_t GetMultisampling() const;

		/**
		* Returns the depth of the scene as the opaque pass left it, a texture of the render size that the transparent
		* materials and the post processing read (`_SceneDepth`), or nothing before the first frame drawn with a depth
		*/
		OvTools::Utils::OptRef<baregl::Texture> GetSceneDepth();

		/**
		* Copies the depth the frame holds into the scene's depth texture (see GetSceneDepth). Called after the opaque
		* pass
		*/
		void CopySceneDepth();

		/**
		* Resolves the multisampled buffer into the frame's output, which the passes draw into from then on. Called
		* before the post processing; does nothing without multisampling
		*/
		void ResolveMultisampling();

		/**
		* Draw a model with a single material
		* @param p_pso
		* @param p_model
		* @param p_material
		* @param p_modelMatrix
		*/
		virtual void DrawModelWithSingleMaterial(
			OvRendering::Data::PipelineState p_pso,
			OvRendering::Resources::Model& p_model,
			OvRendering::Data::Material& p_material,
			const OvMaths::FMatrix4& p_modelMatrix
		);

	private:
		/**
		* Makes the multisampled buffer match the output: its size, its colour format and the samples asked for
		*/
		void PrepareMultisampleBuffer(baregl::Framebuffer& p_output);

	private:
		uint8_t m_samples = 0;
		std::unique_ptr<baregl::Framebuffer> m_multisampleBuffer;
		uint8_t m_multisampleBufferSamples = 0;
		baregl::types::EInternalFormat m_multisampleColorFormat = baregl::types::EInternalFormat::RGBA;
		baregl::Framebuffer* m_resolveTarget = nullptr;
		bool m_resolveStencil = false;
		std::unique_ptr<baregl::Framebuffer> m_sceneDepthBuffer;
		std::shared_ptr<baregl::Texture> m_sceneDepthTexture;
		bool m_sceneDepthValid = false;
	};
}
