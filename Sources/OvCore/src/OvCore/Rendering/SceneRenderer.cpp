/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <functional>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>

#include <tracy/Tracy.hpp>

#include <baregl/Renderbuffer.h>

#include <OvCore/ECS/Components/CPostProcessStack.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Rendering/EngineBufferRenderFeature.h>
#include <OvCore/Rendering/EngineDrawableDescriptor.h>
#include <OvCore/Rendering/FrameBuilder.h>
#include <OvCore/Rendering/ParticleRenderFeature.h>
#include <OvCore/Rendering/PostProcessRenderPass.h>
#include <OvCore/Rendering/ReflectionRenderFeature.h>
#include <OvCore/Rendering/ReflectionRenderPass.h>
#include <OvCore/Rendering/SceneRenderer.h>
#include <OvCore/Rendering/ShadowRenderFeature.h>
#include <OvCore/Rendering/ShadowRenderPass.h>
#include <OvCore/Rendering/SkinningRenderFeature.h>
#include <OvCore/Rendering/UIRenderingUtils.h>
#include <OvCore/ResourceManagement/ShaderManager.h>
#include <OvRendering/Data/Frustum.h>
#include <OvRendering/Features/LightingRenderFeature.h>
#include <OvRendering/Resources/Loaders/ShaderLoader.h>
#include <OvRendering/Utils/Profiling.h>

namespace
{
	using namespace OvCore::Rendering;

	class SceneRenderPass : public OvRendering::Core::ARenderPass
	{
	public:
		SceneRenderPass(OvRendering::Core::CompositeRenderer& p_renderer, bool stencilWrite = false) :
			OvRendering::Core::ARenderPass(p_renderer),
			m_stencilWrite(stencilWrite)
		{
		}

	protected:
		void PrepareStencilBuffer(OvRendering::Data::PipelineState& p_pso)
		{
			// Only a renderer that asks for it writes the stencil buffer (the editor's scene view, for its grid)
			if (!m_stencilWrite)
			{
				return;
			}

			p_pso.stencilTest = true;
			p_pso.stencilWriteMask = 0xFF;
			p_pso.stencilFuncRef = 1;
			p_pso.stencilFuncMask = 0xFF;
			p_pso.stencilOpFail = baregl::types::EOperation::REPLACE;
			p_pso.depthOpFail = baregl::types::EOperation::REPLACE;
			p_pso.bothOpFail = baregl::types::EOperation::REPLACE;
			p_pso.colorWriting.mask = 0x00;
		}

	private:
		bool m_stencilWrite;
	};

	/**
	* Opaque drawables written to the depth buffer by the depth pre-pass
	*/
	bool IsDepthPrePassCandidate(const OvRendering::Entities::Drawable& p_drawable)
	{
		return p_drawable.stateMask.depthTest && p_drawable.stateMask.depthWriting;
	}

	/**
	* Optional pass (see Camera::SetDepthPrePass) writing the depth of opaque drawables before they get shaded,
	* so that the opaque pass only shades the visible fragments (no overdraw of expensive fragment shaders).
	* The same shader programs are used in both passes, so the depth values match exactly.
	*/
	class DepthPrePassRenderPass : public OvRendering::Core::ARenderPass
	{
	public:
		DepthPrePassRenderPass(OvRendering::Core::CompositeRenderer& p_renderer) :
			OvRendering::Core::ARenderPass(p_renderer)
		{
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("DepthPrePassRenderPass");

			if (!m_renderer.GetFrameDescriptor().camera->HasDepthPrePass())
			{
				return;
			}

			auto& engineBufferRenderFeature = m_renderer.GetFeature<EngineBufferRenderFeature>();
			const auto& filteringResult = m_renderer.GetDescriptor<FrameBuilder::FilteringResult>();

			// Lets shaders skip their shading once alpha testing is done (see ubo_DepthOnly)
			engineBufferRenderFeature.SetDepthOnly(true);

			FrameBuilder::ForEachOpaqueDraw(m_renderer, filteringResult.opaques, {}, [&](OvRendering::Entities::Drawable& p_drawable) {
				if (IsDepthPrePassCandidate(p_drawable))
				{
					p_drawable.stateMask.colorWriting = false;
					m_renderer.DrawEntity(p_pso, p_drawable);
				}
			});

			engineBufferRenderFeature.SetDepthOnly(false);
		}
	};

	class OpaqueRenderPass : public SceneRenderPass
	{
	public:
		OpaqueRenderPass(OvRendering::Core::CompositeRenderer& p_renderer, bool p_stencilWrite = false) :
			SceneRenderPass(p_renderer, p_stencilWrite)
		{
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("OpaqueRenderPass");

			PrepareStencilBuffer(p_pso);

			const auto& filteringResult = m_renderer.GetDescriptor<FrameBuilder::FilteringResult>();

			if (!m_renderer.GetFrameDescriptor().camera->HasDepthPrePass())
			{
				FrameBuilder::Draw(m_renderer, p_pso, filteringResult.opaques, {});
				return;
			}

			// Drawables already written by the depth pre-pass only need to shade the fragments matching
			// the depth buffer: no depth writes, so fragments shaders with discard don't prevent early depth testing.
			auto prePassedPso = p_pso;
			prePassedPso.depthFunc = baregl::types::EComparaisonAlgorithm::LESS_EQUAL;

			FrameBuilder::ForEachOpaqueDraw(m_renderer, filteringResult.opaques, {}, [&](OvRendering::Entities::Drawable& p_drawable) {
				if (IsDepthPrePassCandidate(p_drawable))
				{
					p_drawable.stateMask.depthWriting = false;
					m_renderer.DrawEntity(prePassedPso, p_drawable);
				}
				else
				{
					m_renderer.DrawEntity(p_pso, p_drawable);
				}
			});
		}
	};

	class TransparentRenderPass : public SceneRenderPass
	{
	public:
		TransparentRenderPass(OvRendering::Core::CompositeRenderer& p_renderer, bool p_stencilWrite = false) :
			SceneRenderPass(p_renderer, p_stencilWrite) {
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("TransparentRenderPass");

			PrepareStencilBuffer(p_pso);

			const auto& filteringResult = m_renderer.GetDescriptor<FrameBuilder::FilteringResult>();

			FrameBuilder::Draw(m_renderer, p_pso, filteringResult.transparents, {});
		}
	};

	class UIRenderPass : public SceneRenderPass
	{
	public:
		UIRenderPass(OvRendering::Core::CompositeRenderer& p_renderer, bool p_stencilWrite = false) :
			SceneRenderPass(p_renderer, p_stencilWrite) {
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("UIRenderPass");

			PrepareStencilBuffer(p_pso);

			const auto& filteringResult = m_renderer.GetDescriptor<FrameBuilder::FilteringResult>();

			FrameBuilder::Draw(m_renderer, p_pso, filteringResult.ui, {});
		}
	};

	/**
	* Copies the depth the opaque pass left into the scene's depth texture, which the transparent pass and the post
	* processing read (`_SceneDepth`)
	*/
	class SceneDepthRenderPass : public OvRendering::Core::ARenderPass
	{
	public:
		SceneDepthRenderPass(OvRendering::Core::CompositeRenderer& p_renderer) :
			OvRendering::Core::ARenderPass(p_renderer)
		{
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("SceneDepthRenderPass");

			static_cast<OvCore::Rendering::SceneRenderer&>(m_renderer).CopySceneDepth();
		}
	};

	/**
	* Resolves the multisampled scene into the frame's output, before the post processing reads it
	*/
	class MultisampleResolveRenderPass : public OvRendering::Core::ARenderPass
	{
	public:
		MultisampleResolveRenderPass(OvRendering::Core::CompositeRenderer& p_renderer) :
			OvRendering::Core::ARenderPass(p_renderer)
		{
		}

	protected:
		virtual void Draw(OvRendering::Data::PipelineState p_pso) override
		{
			ZoneScoped;
			TracyGpuZone("MultisampleResolveRenderPass");

			static_cast<OvCore::Rendering::SceneRenderer&>(m_renderer).ResolveMultisampling();
		}
	};

	constexpr std::string_view kSceneDepthPropertyName = "_SceneDepth";

	/**
	* Gives the scene's depth to the materials that read it (`uniform sampler2D _SceneDepth`)
	*/
	class SceneDepthRenderFeature : public OvRendering::Features::ARenderFeature
	{
	public:
		SceneDepthRenderFeature(OvRendering::Core::CompositeRenderer& p_renderer, OvRendering::Features::EFeatureExecutionPolicy p_executionPolicy) :
			OvRendering::Features::ARenderFeature(p_renderer, p_executionPolicy)
		{
		}

	protected:
		virtual void OnBeforeDraw(OvRendering::Data::PipelineState& p_pso, const OvRendering::Entities::Drawable& p_drawable) override
		{
			auto& material = p_drawable.material.value();

			if (!material.HasProperty(std::string{ kSceneDepthPropertyName }))
			{
				return;
			}

			if (auto depth = static_cast<OvCore::Rendering::SceneRenderer&>(m_renderer).GetSceneDepth())
			{
				material.SetProperty(std::string{ kSceneDepthPropertyName }, &depth.value(), true);
			}
		}
	};

	OvRendering::Features::LightingRenderFeature::LightSet FindActiveLights(const OvCore::SceneSystem::Scene& p_scene)
	{
		OvRendering::Features::LightingRenderFeature::LightSet lights;

		const auto& facs = p_scene.GetFastAccessComponents();

		for (auto light : facs.lights)
		{
			if (light->owner.IsActive())
			{
				lights.push_back(std::ref(light->GetData()));
			}
		}

		return lights;
	}

	std::vector<std::reference_wrapper<OvCore::ECS::Components::CReflectionProbe>> FindActiveReflectionProbes(const OvCore::SceneSystem::Scene& p_scene)
	{
		std::vector<std::reference_wrapper<OvCore::ECS::Components::CReflectionProbe>> probes;
		const auto& facs = p_scene.GetFastAccessComponents();
		for (auto probe : facs.reflectionProbes)
		{
			if (probe->owner.IsActive())
			{
				probes.push_back(*probe);
			}
		}
		return probes;
	}

	OvCore::Rendering::FogSettings FindFogSettings(const OvCore::SceneSystem::Scene& p_scene)
	{
		// The fog belongs to the scene's first active post process stack, as the post process effects do
		const auto& facs = p_scene.GetFastAccessComponents();
		for (auto postProcessStack : facs.postProcessStacks)
		{
			if (postProcessStack && postProcessStack->owner.IsActive())
			{
				return postProcessStack->GetFogSettings();
			}
		}

		return {};
	}

	OvCore::Rendering::WorldSettings FindWorldSettings(const OvCore::SceneSystem::Scene& p_scene)
	{
		// The world's weather and daylight belong to the scene's first active post process stack, as its fog does
		const auto& facs = p_scene.GetFastAccessComponents();
		for (auto postProcessStack : facs.postProcessStacks)
		{
			if (postProcessStack && postProcessStack->owner.IsActive())
			{
				return postProcessStack->GetWorldSettings();
			}
		}

		return {};
	}

	/**
	* Returns true if a material holds the texture, in any of its properties
	*/
	bool Wears(const OvRendering::Data::Material& p_material, OvRendering::Resources::Texture& p_texture)
	{
		return std::ranges::any_of(p_material.GetProperties() | std::views::values, [&p_texture](const auto& p_property) {
			const auto* asset = std::get_if<OvRendering::Resources::Texture*>(&p_property.value);
			const auto* texture = std::get_if<baregl::Texture*>(&p_property.value);
			return (asset && *asset == &p_texture) || (texture && *texture == &p_texture.GetTexture());
		});
	}

	/**
	* What a view drawn into a texture keeps of the scene: neither the interface drawn over a finished view, nor what
	* wears the texture
	*/
	std::function<bool(const OvRendering::Entities::Drawable&, const OvRendering::Data::Material&)> MakeTargetTextureFilter(
		OvRendering::Resources::Texture& p_texture
	)
	{
		// Each material is looked into once a frame
		return [&p_texture, kept = std::unordered_map<const OvRendering::Data::Material*, bool>{}](
			const OvRendering::Entities::Drawable&,
			const OvRendering::Data::Material& p_material
		) mutable {
			const auto [entry, isNew] = kept.try_emplace(&p_material, false);

			if (isNew)
			{
				entry->second = !p_material.IsUserInterface() && !Wears(p_material, p_texture);
			}

			return entry->second;
		};
	}
}

OvCore::Rendering::SceneRenderer::SceneRenderer(OvRendering::Context::Driver& p_driver, bool p_stencilWrite)
	: OvRendering::Core::CompositeRenderer(p_driver)
{
	using namespace OvRendering::Features;
	using namespace OvRendering::Settings;
	using enum OvRendering::Features::EFeatureExecutionPolicy;

	AddFeature<EngineBufferRenderFeature, ALWAYS>();
	AddFeature<LightingRenderFeature, ALWAYS>();
	AddFeature<SkinningRenderFeature, ALWAYS>();
	AddFeature<ParticleRenderFeature, ALWAYS>();

	AddFeature<ReflectionRenderFeature, WHITELIST_ONLY>()
		.Include<OpaqueRenderPass>()
		.Include<TransparentRenderPass>();

	AddFeature<ShadowRenderFeature, WHITELIST_ONLY>()
		.Include<OpaqueRenderPass>()
		.Include<TransparentRenderPass>()
		.Include<UIRenderPass>();

	// Only the passes after the copy read the scene's depth: during the opaque pass, it is the frame's own
	AddFeature<SceneDepthRenderFeature, WHITELIST_ONLY>()
		.Include<TransparentRenderPass>()
		.Include<UIRenderPass>();

	AddPass<ShadowRenderPass>("Shadows", ERenderPassOrder::Shadows);
	AddPass<ReflectionRenderPass>("ReflectionRenderPass", ERenderPassOrder::Reflections);
	AddPass<DepthPrePassRenderPass>("DepthPrePass", ERenderPassOrder::Opaque - 1);
	AddPass<OpaqueRenderPass>("Opaques", ERenderPassOrder::Opaque, p_stencilWrite);
	AddPass<SceneDepthRenderPass>("SceneDepth", ERenderPassOrder::Transparent - 1);
	AddPass<TransparentRenderPass>("Transparents", ERenderPassOrder::Transparent, p_stencilWrite);
	AddPass<MultisampleResolveRenderPass>("MultisampleResolve", ERenderPassOrder::PostProcessing - 1);
	AddPass<PostProcessRenderPass>("Post-Process", ERenderPassOrder::PostProcessing);
	AddPass<UIRenderPass>("UI", ERenderPassOrder::UI);
}

void OvCore::Rendering::SceneRenderer::BeginFrame(const OvRendering::Data::FrameDescriptor& p_frameDescriptor)
{
	ZoneScoped;

	OVASSERT(HasDescriptor<SceneDescriptor>(), "Cannot find SceneDescriptor attached to this renderer");

	auto& sceneDescriptor = GetDescriptor<SceneDescriptor>();
	const auto renderSize = OvMaths::FVector2{
		static_cast<float>(p_frameDescriptor.renderWidth),
		static_cast<float>(p_frameDescriptor.renderHeight)
	};

	const bool frustumLightCulling = p_frameDescriptor.camera.value().HasFrustumLightCulling();

	AddDescriptor<OvRendering::Features::LightingRenderFeature::LightingDescriptor>({
		FindActiveLights(sceneDescriptor.scene),
		frustumLightCulling ? sceneDescriptor.frustumOverride : std::nullopt
	});

	AddDescriptor<OvCore::Rendering::ReflectionRenderFeature::ReflectionDescriptor>({
		FindActiveReflectionProbes(sceneDescriptor.scene)
	});

	SetDescriptor(OvCore::Rendering::UIRenderingUtils::UIFrameResolver{
		renderSize,
		sceneDescriptor.renderUIInScreenSpace
	});

	m_resolveTarget = nullptr;
	m_sceneDepthValid = false;

	// Multisampled, the scene is drawn into a buffer of its own until it is resolved into the output
	if (m_samples > 1 && p_frameDescriptor.outputBuffer)
	{
		auto& output = p_frameDescriptor.outputBuffer.value();
		PrepareMultisampleBuffer(output);

		if (m_multisampleBuffer)
		{
			m_resolveTarget = &output;
			m_resolveStencil = output.GetAttachment<baregl::Renderbuffer>(baregl::types::EFramebufferAttachment::STENCIL).has_value();

			auto descriptor = p_frameDescriptor;
			descriptor.outputBuffer = *m_multisampleBuffer;
			OvRendering::Core::CompositeRenderer::BeginFrame(descriptor);
		}
		else
		{
			OvRendering::Core::CompositeRenderer::BeginFrame(p_frameDescriptor);
		}
	}
	else
	{
		OvRendering::Core::CompositeRenderer::BeginFrame(p_frameDescriptor);
	}

	GetFeature<EngineBufferRenderFeature>().SetFog(FindFogSettings(sceneDescriptor.scene));
	GetFeature<EngineBufferRenderFeature>().SetWorld(FindWorldSettings(sceneDescriptor.scene));

	// In the editor, the scene view draws with its own camera: the reports of the drawing follow the game's camera
	auto* mainCamera = sceneDescriptor.scene.FindMainCamera();
	const bool mainView = !mainCamera || &mainCamera->GetCamera() == &p_frameDescriptor.camera.value();

	AddDescriptor<FrameBuilder::ParsingResult>({
		FrameBuilder::Parse(FrameBuilder::ParsingInput{
			.scene = sceneDescriptor.scene,
			.renderSize = renderSize,
			.renderUIInScreenSpace = sceneDescriptor.renderUIInScreenSpace,
			.uiFrameResolver = &GetDescriptor<OvCore::Rendering::UIRenderingUtils::UIFrameResolver>(),
			.viewPosition = p_frameDescriptor.camera.value().GetPosition(),
			.mainView = mainView
		})
	});

	// Default filtering result using the main camera (used by most render passes).
	// Some other render passes can decide to filter the drawables themselves, using the
	// FrameBuilder::ParsingResult instead of the FrameBuilder::FilteringResult one.
	AddDescriptor<FrameBuilder::FilteringResult>({
		FrameBuilder::Filter(
			GetDescriptor<FrameBuilder::ParsingResult>(),
			FrameBuilder::FilteringInput{
				.camera = p_frameDescriptor.camera.value(),
				.frustumOverride = sceneDescriptor.frustumOverride,
				.overrideMaterial = sceneDescriptor.overrideMaterial,
				.fallbackMaterial = sceneDescriptor.fallbackMaterial,
				.requiredVisibilityFlags = EVisibilityFlags::GEOMETRY,
				.includeUI = sceneDescriptor.includeUI,
				.filter = sceneDescriptor.targetTexture ? MakeTargetTextureFilter(sceneDescriptor.targetTexture.value()) : nullptr
			}
		)
	});
}

void OvCore::Rendering::SceneRenderer::DrawModelWithSingleMaterial(OvRendering::Data::PipelineState p_pso, OvRendering::Resources::Model& p_model, OvRendering::Data::Material& p_material, const OvMaths::FMatrix4& p_modelMatrix)
{
	auto stateMask = p_material.GenerateStateMask();
	auto userMatrix = OvMaths::FMatrix4::Identity;

	auto engineDrawableDescriptor = EngineDrawableDescriptor{
		p_modelMatrix,
		userMatrix
	};

	for (auto mesh : p_model.GetMeshes())
	{
		OvRendering::Entities::Drawable element;
		element.mesh = *mesh;
		element.material = p_material;
		element.stateMask = stateMask;
		element.AddDescriptor(engineDrawableDescriptor);

		DrawEntity(p_pso, element);
	}
}

void OvCore::Rendering::SceneRenderer::SetMultisampling(uint8_t p_samples)
{
	// No more than the driver allows
	const uint8_t samples = std::min(p_samples, baregl::Renderbuffer::GetMaxSamples());
	m_samples = samples > 1 ? samples : 0;
}

uint8_t OvCore::Rendering::SceneRenderer::GetMultisampling() const
{
	return m_samples;
}

OvTools::Utils::OptRef<baregl::Texture> OvCore::Rendering::SceneRenderer::GetSceneDepth()
{
	if (m_sceneDepthValid && m_sceneDepthTexture)
	{
		return *m_sceneDepthTexture;
	}

	return std::nullopt;
}

void OvCore::Rendering::SceneRenderer::PrepareMultisampleBuffer(baregl::Framebuffer& p_output)
{
	using namespace baregl::types;

	const auto color = p_output.GetAttachment<baregl::Texture>(EFramebufferAttachment::COLOR);

	// An output without a colour texture is not one the scene is drawn into
	if (!color.has_value())
	{
		m_multisampleBuffer.reset();
		return;
	}

	const auto [width, height] = p_output.GetSize();
	const auto colorFormat = color.value().get().GetDesc().internalFormat;

	if (m_multisampleBuffer && (m_multisampleBufferSamples != m_samples || m_multisampleColorFormat != colorFormat))
	{
		m_multisampleBuffer.reset();
	}

	if (!m_multisampleBuffer)
	{
		m_multisampleBuffer = std::make_unique<baregl::Framebuffer>("SceneMultisample");

		const auto colorBuffer = std::make_shared<baregl::Renderbuffer>();
		colorBuffer->Allocate(width, height, colorFormat, m_samples);
		m_multisampleBuffer->Attach(colorBuffer, EFramebufferAttachment::COLOR);

		const auto depthBuffer = std::make_shared<baregl::Renderbuffer>();
		depthBuffer->Allocate(width, height, EInternalFormat::DEPTH24_STENCIL8, m_samples);
		m_multisampleBuffer->Attach(depthBuffer, EFramebufferAttachment::DEPTH);
		m_multisampleBuffer->Attach(depthBuffer, EFramebufferAttachment::STENCIL);

		m_multisampleBuffer->Validate();
		m_multisampleBufferSamples = m_samples;
		m_multisampleColorFormat = colorFormat;
	}
	else if (m_multisampleBuffer->GetSize() != std::pair<uint16_t, uint16_t>{ width, height })
	{
		m_multisampleBuffer->Resize(width, height);
	}
}

void OvCore::Rendering::SceneRenderer::CopySceneDepth()
{
	using namespace baregl::types;

	auto& source = m_frameDescriptor.outputBuffer.value();

	// A frame drawn without a depth buffer has no depth to give
	if (!source.GetAttachment<baregl::Renderbuffer>(EFramebufferAttachment::DEPTH).has_value())
	{
		return;
	}

	const auto [width, height] = source.GetSize();

	if (m_sceneDepthBuffer && !m_sceneDepthBuffer->IsValid())
	{
		return;
	}

	if (!m_sceneDepthBuffer)
	{
		m_sceneDepthBuffer = std::make_unique<baregl::Framebuffer>("SceneDepth");
		m_sceneDepthTexture = std::make_shared<baregl::Texture>(ETextureType::TEXTURE_2D, "SceneDepth/Depth");
		m_sceneDepthTexture->Allocate(baregl::data::TextureDesc{
			.width = width,
			.height = height,
			.minFilter = ETextureFilteringMode::NEAREST,
			.magFilter = ETextureFilteringMode::NEAREST,
			.horizontalWrap = ETextureWrapMode::CLAMP_TO_EDGE,
			.verticalWrap = ETextureWrapMode::CLAMP_TO_EDGE,
			.internalFormat = EInternalFormat::DEPTH24_STENCIL8,
			.useMipMaps = false,
			.mutableDesc = baregl::data::MutableTextureDesc{
				.format = EFormat::DEPTH_STENCIL,
				.type = EPixelDataType::UNSIGNED_INT_24_8
			}
		});
		// A framebuffer of a depth alone: the copy writes nothing else
		m_sceneDepthBuffer->Attach(m_sceneDepthTexture, EFramebufferAttachment::DEPTH);
		m_sceneDepthBuffer->Validate();
	}
	else if (m_sceneDepthBuffer->GetSize() != std::pair<uint16_t, uint16_t>{ width, height })
	{
		m_sceneDepthBuffer->Resize(width, height);
	}

	// A driver that refuses a framebuffer of a depth alone gives no depth to the shaders, and logs it once
	if (!m_sceneDepthBuffer->IsValid())
	{
		return;
	}

	// A multisampled depth is resolved by the copy, a sample per pixel
	source.BlitTo(*m_sceneDepthBuffer, false, true, false);
	m_sceneDepthValid = true;

	// The copy leaves the source bound for reading only: the passes after it draw into the frame's buffer again
	source.Bind();
}

void OvCore::Rendering::SceneRenderer::ResolveMultisampling()
{
	if (!m_resolveTarget)
	{
		return;
	}

	m_multisampleBuffer->BlitTo(*m_resolveTarget, true, true, m_resolveStencil);

	// The post processing, the UI and what follows draw into the output itself
	m_frameDescriptor.outputBuffer = *m_resolveTarget;
	m_resolveTarget = nullptr;
}
