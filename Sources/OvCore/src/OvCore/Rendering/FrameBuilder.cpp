/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <tracy/Tracy.hpp>

#include <OvCore/ECS/Components/CMaterialRenderer.h>
#include <OvCore/ECS/Components/CModelRenderer.h>
#include <OvCore/ECS/Components/CParticleSystem.h>
#include <OvCore/ECS/Components/CSkinnedMeshRenderer.h>
#include <OvCore/ECS/Components/CTerrain.h>
#include <OvCore/ECS/Components/CVegetation.h>
#include <OvCore/ECS/Components/UI/CCanvas.h>
#include <OvCore/ECS/Components/UI/CDrawing.h>
#include <OvCore/ECS/Components/UI/CImage.h>
#include <OvCore/ECS/Components/UI/CText.h>
#include <OvCore/Rendering/EngineDrawableDescriptor.h>
#include <OvCore/Rendering/FrameBuilder.h>
#include <OvCore/Rendering/InstancingDrawableDescriptor.h>
#include <OvCore/Rendering/ParticleDrawableDescriptor.h>
#include <OvCore/Rendering/ReflectionRenderFeature.h>
#include <OvCore/Rendering/SceneDrawableDescriptor.h>
#include <OvCore/Rendering/SkinningDrawableDescriptor.h>
#include <OvCore/Rendering/SkinningUtils.h>
#include <OvCore/Rendering/UIRenderingUtils.h>

namespace
{
	using namespace OvCore::Rendering;

	const std::string kSkinningFeatureName{ OvCore::Rendering::SkinningUtils::kFeatureName };
	const std::string kInstancingCapabilityName{ OvCore::Rendering::FrameBuilder::kInstancingCapabilityName };

	// Drawables an instanced draw can stand for: placed by their engine matrices alone (no skinning, no camera of
	// their own)
	bool CanBeInstanced(const OvRendering::Entities::Drawable& p_drawable)
	{
		OvTools::Utils::OptRef<const EngineDrawableDescriptor> engineDescriptor;

		return
			p_drawable.mesh.has_value() &&
			!p_drawable.HasDescriptor<SkinningDrawableDescriptor>() &&
			!p_drawable.HasDescriptor<ParticleDrawableDescriptor>() &&
			!p_drawable.HasDescriptor<InstancingDrawableDescriptor>() && // Instanced already (a vegetation layer)
			p_drawable.TryGetDescriptor<EngineDrawableDescriptor>(engineDescriptor) &&
			!engineDescriptor->viewMatrixOverride &&
			!engineDescriptor->projectionMatrixOverride;
	}

	// Materials whose drawables can be drawn several at once: their shader reads the instance matrices
	bool CanMaterialInstance(const OvRendering::Data::Material& p_material, bool p_blended = false)
	{
		return
			p_material.HasEngineCapability(kInstancingCapabilityName) &&
			p_material.GetGPUInstances() == 1 &&
			!p_material.IsUserInterface() &&
			p_material.IsBlendable() == p_blended;
	}

	EngineDrawableDescriptor CreateUIDrawableDescriptor(
		OvCore::ECS::Actor& p_owner,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver,
		const OvMaths::FMatrix4& p_uiProjectionMatrix,
		const OvMaths::FVector2& p_elementSize,
		bool& p_outDepthTested,
		std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement>& p_outElement,
		bool p_preserveAspect = false
	)
	{
		p_outDepthTested = false;
		p_outElement.reset();

		EngineDrawableDescriptor descriptor{
			.modelMatrix = p_owner.transform.GetFTransform().GetWorldMatrix(),
			.userMatrix = OvMaths::FMatrix4::Identity
		};

		OvCore::Rendering::UIRenderingUtils::ResolvedUIElement resolvedElement;
		if (p_uiFrameResolver.ResolveElement(
			p_owner,
			p_elementSize,
			resolvedElement
		))
		{
			if (
				p_preserveAspect &&
				p_elementSize.x > 0.0f &&
				p_elementSize.y > 0.0f &&
				resolvedElement.effectiveSize.x > 0.0f &&
				resolvedElement.effectiveSize.y > 0.0f
			)
			{
				const float fitScale = std::min(
					resolvedElement.effectiveSize.x / p_elementSize.x,
					resolvedElement.effectiveSize.y / p_elementSize.y
				);
				descriptor.modelMatrix = resolvedElement.frameMatrix * OvMaths::FMatrix4::Scaling({
					fitScale,
					fitScale,
					1.0f
				});
			}
			else
			{
				descriptor.modelMatrix = resolvedElement.modelMatrix;
			}

			if (resolvedElement.screenSpace)
			{
				descriptor.viewMatrixOverride = OvMaths::FMatrix4::Identity;
				descriptor.projectionMatrixOverride = p_uiProjectionMatrix;
			}

			// A world space canvas is part of the scene: what stands in front of it hides it. A screen space
			// canvas previewed in the world stays drawn over the scene
			p_outDepthTested =
				resolvedElement.canvas &&
				resolvedElement.canvas->GetRenderMode() == OvCore::ECS::Components::UI::CCanvas::ERenderMode::WORLD_SPACE;

			p_outElement = resolvedElement;
		}

		return descriptor;
	}

	/**
	* Sets a material property only when its value changes, so that an unchanged clip uploads nothing
	*/
	void SetClipProperty(OvRendering::Data::Material& p_material, const std::string& p_name, const OvRendering::Data::MaterialPropertyType& p_value)
	{
		const auto property = p_material.GetProperty(p_name);
		if (!property.has_value())
		{
			return;
		}

		const auto& current = property.value().value;
		bool same = false;

		if (const auto* currentBool = std::get_if<bool>(&current); currentBool && std::holds_alternative<bool>(p_value))
		{
			same = *currentBool == std::get<bool>(p_value);
		}
		else if (const auto* currentMatrix = std::get_if<OvMaths::FMatrix4>(&current); currentMatrix && std::holds_alternative<OvMaths::FMatrix4>(p_value))
		{
			same = std::memcmp(currentMatrix->data, std::get<OvMaths::FMatrix4>(p_value).data, sizeof(currentMatrix->data)) == 0;
		}

		if (!same)
		{
			p_material.TrySetProperty(p_name, p_value);
		}
	}

	/**
	* Gives the drawable's material the clip it is drawn inside, if any. Returns false when the element lies entirely
	* outside it, and is not to be drawn
	*/
	bool ApplyUIClip(
		OvRendering::Data::Material& p_material,
		const OvCore::Rendering::UIRenderingUtils::UIClip* p_clip,
		const std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement>& p_element
	)
	{
		if (p_clip && (p_clip->empty || (p_element && OvCore::Rendering::UIRenderingUtils::IsOutsideUIClip(*p_clip, *p_element))))
		{
			return false;
		}

		SetClipProperty(p_material, "u_ClipEnabled", p_clip != nullptr);

		if (p_clip)
		{
			SetClipProperty(p_material, "u_ClipMatrix", p_clip->matrix);
		}

		return true;
	}

	/**
	* The scene's description of a user interface drawable. A lit one is drawn among the scene's transparent surfaces,
	* sorted by the distance to its canvas: the elements of a canvas keep the order of the hierarchy between them
	*/
	SceneDrawableDescriptor CreateUISceneDescriptor(
		OvCore::ECS::Actor& p_owner,
		int p_drawOrder,
		bool p_lit,
		const std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement>& p_element
	)
	{
		SceneDrawableDescriptor descriptor{
			.actor = p_owner,
			.visibilityFlags = EVisibilityFlags::GEOMETRY,
			.bounds = std::nullopt,
			.drawOrderOverride = p_drawOrder,
			.isUserInterface = true
		};

		if (p_lit)
		{
			descriptor.drawOrderOverride = std::nullopt;

			if (p_element && p_element->canvasActor)
			{
				descriptor.sortPosition = p_element->canvasActor->transform.GetWorldPosition();
			}
		}

		return descriptor;
	}

	void AppendImageDrawable(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::ECS::Components::UI::CImage& p_image,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver,
		const OvMaths::FMatrix4& p_uiProjectionMatrix,
		const OvCore::Rendering::UIRenderingUtils::UIClip* p_clip,
		int p_drawOrder
	)
	{
		auto& owner = p_image.owner;

		bool depthTested = false;
		std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement> element;

		auto engineDescriptor = CreateUIDrawableDescriptor(
			owner,
			p_uiFrameResolver,
			p_uiProjectionMatrix,
			p_image.GetIntrinsicSize(),
			depthTested,
			element,
			p_image.GetPreserveAspect()
		);

		// Without a lit material from the host, a lit image is drawn as any other
		bool lit = OvCore::Rendering::UIRenderingUtils::IsDrawnLit(p_image.IsLit(), element ? &element.value() : nullptr);
		OvRendering::Data::Material* material = lit ? p_image.GetLitMaterial() : nullptr;
		if (!material)
		{
			lit = false;
			material = p_image.GetMaterial();
		}

		if (!material) return;

		OvRendering::Entities::Drawable drawable{
			.mesh = p_image.GetMesh(),
			.material = *material,
			.stateMask = material->GenerateStateMask()
		};

		drawable.AddDescriptor<SceneDrawableDescriptor>(CreateUISceneDescriptor(owner, p_drawOrder, lit, element));
		drawable.AddDescriptor<EngineDrawableDescriptor>(std::move(engineDescriptor));

		if (!ApplyUIClip(*material, p_clip, element))
		{
			return;
		}

		drawable.stateMask.depthTest = drawable.stateMask.depthTest || depthTested;

		p_result.drawables.push_back(std::move(drawable));
	}

	void AppendDrawingDrawable(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::ECS::Components::UI::CDrawing& p_drawing,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver,
		const OvMaths::FMatrix4& p_uiProjectionMatrix,
		const OvCore::Rendering::UIRenderingUtils::UIClip* p_clip,
		int p_drawOrder
	)
	{
		auto& owner = p_drawing.owner;

		// The shapes are in the element's space at the size it is drawn: built at that size, they are not stretched
		OvCore::Rendering::UIRenderingUtils::ResolvedUIElement resolvedElement;
		if (!p_uiFrameResolver.ResolveElement(owner, resolvedElement))
		{
			return;
		}

		const auto size = resolvedElement.effectiveSize;
		auto* mesh = p_drawing.GetMesh(size);
		auto* material = p_drawing.GetMaterial();
		if (!mesh || !material) return;

		bool depthTested = false;
		std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement> element;

		auto engineDescriptor = CreateUIDrawableDescriptor(
			owner,
			p_uiFrameResolver,
			p_uiProjectionMatrix,
			size,
			depthTested,
			element
		);

		OvRendering::Entities::Drawable drawable{
			.mesh = *mesh,
			.material = *material,
			.stateMask = material->GenerateStateMask()
		};

		// Never lit: a drawing is drawn by the UI pass, over the lit elements of a world space canvas
		drawable.AddDescriptor<SceneDrawableDescriptor>(CreateUISceneDescriptor(owner, p_drawOrder, false, element));
		drawable.AddDescriptor<EngineDrawableDescriptor>(std::move(engineDescriptor));

		if (!ApplyUIClip(*material, p_clip, element))
		{
			return;
		}

		drawable.stateMask.depthTest = drawable.stateMask.depthTest || depthTested;

		p_result.drawables.push_back(std::move(drawable));
	}

	void AppendTextDrawable(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::ECS::Components::UI::CText& p_text,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver,
		const OvMaths::FMatrix4& p_uiProjectionMatrix,
		const OvCore::Rendering::UIRenderingUtils::UIClip* p_clip,
		int p_drawOrder
	)
	{
		auto& owner = p_text.owner;

		const auto baseTextSize = p_text.GetSize();
		OvCore::Rendering::UIRenderingUtils::ResolvedUIElement resolvedElement;
		const bool hasResolvedElement = p_uiFrameResolver.ResolveElement(
			owner,
			baseTextSize,
			resolvedElement
		);
		const OvMaths::FVector2 textLayoutSize = hasResolvedElement ?
			OvMaths::FVector2{
				resolvedElement.widthDriven ? resolvedElement.effectiveSize.x : 0.0f,
				resolvedElement.heightDriven ? resolvedElement.effectiveSize.y : 0.0f
			} :
			owner.transform.GetUISize();

		auto* mesh = p_text.GetMesh(textLayoutSize);
		if (!mesh) return;
		const auto renderedTextSize = p_text.GetSize(textLayoutSize);

		bool depthTested = false;
		std::optional<OvCore::Rendering::UIRenderingUtils::ResolvedUIElement> element;

		auto engineDescriptor = CreateUIDrawableDescriptor(
			owner,
			p_uiFrameResolver,
			p_uiProjectionMatrix,
			renderedTextSize,
			depthTested,
			element
		);

		// Without a lit material from the host, a lit text is drawn as any other
		bool lit = OvCore::Rendering::UIRenderingUtils::IsDrawnLit(p_text.IsLit(), element ? &element.value() : nullptr);
		OvRendering::Data::Material* material = lit ? p_text.GetLitMaterial() : nullptr;
		if (!material)
		{
			lit = false;
			material = p_text.GetMaterial();
		}

		if (!material) return;

		OvRendering::Entities::Drawable drawable{
			.mesh = *mesh,
			.material = *material,
			.stateMask = material->GenerateStateMask()
		};

		drawable.AddDescriptor<SceneDrawableDescriptor>(CreateUISceneDescriptor(owner, p_drawOrder, lit, element));
		drawable.AddDescriptor<EngineDrawableDescriptor>(std::move(engineDescriptor));

		if (!ApplyUIClip(*material, p_clip, element))
		{
			return;
		}

		drawable.stateMask.depthTest = drawable.stateMask.depthTest || depthTested;

		p_result.drawables.push_back(std::move(drawable));
	}

	void AppendHierarchyUIDrawables(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::ECS::Actor& p_actor,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver,
		const OvCore::ECS::Components::UI::CCanvas* p_canvas,
		const OvMaths::FMatrix4& p_uiProjectionMatrix,
		const OvCore::Rendering::UIRenderingUtils::UIClip* p_clip,
		int& p_drawOrder
	)
	{
		if (!p_actor.IsActive())
		{
			return;
		}

		// A canvas has a space of its own: a clip from around it does not apply inside
		if (auto* canvas = p_actor.GetComponent<OvCore::ECS::Components::UI::CCanvas>())
		{
			p_canvas = canvas;
			p_clip = nullptr;
		}

		if (p_canvas)
		{
			if (auto* image = p_actor.GetComponent<OvCore::ECS::Components::UI::CImage>())
			{
				AppendImageDrawable(
					p_result,
					*image,
					p_uiFrameResolver,
					p_uiProjectionMatrix,
					p_clip,
					p_drawOrder++
				);
			}

			// Its drawing over its image, under its text
			if (auto* drawing = p_actor.GetComponent<OvCore::ECS::Components::UI::CDrawing>())
			{
				AppendDrawingDrawable(
					p_result,
					*drawing,
					p_uiFrameResolver,
					p_uiProjectionMatrix,
					p_clip,
					p_drawOrder++
				);
			}

			if (auto* text = p_actor.GetComponent<OvCore::ECS::Components::UI::CText>())
			{
				AppendTextDrawable(
					p_result,
					*text,
					p_uiFrameResolver,
					p_uiProjectionMatrix,
					p_clip,
					p_drawOrder++
				);
			}
		}

		// An element that clips its children passes them its rectangle, crossed with the clip it is inside
		std::optional<OvCore::Rendering::UIRenderingUtils::UIClip> childrenClip;

		if (p_canvas && p_actor.transform.GetUIClipChildren() && p_actor.transform.HasActiveUIData())
		{
			OvCore::Rendering::UIRenderingUtils::ResolvedUIElement element;

			if (p_uiFrameResolver.ResolveElement(p_actor, p_uiFrameResolver.GetElementSize(p_actor), element))
			{
				childrenClip = OvCore::Rendering::UIRenderingUtils::CreateUIClip(element, p_clip);

				// Nothing of them can show
				if (childrenClip->empty)
				{
					return;
				}
			}
		}

		for (auto* child : p_actor.GetChildren())
		{
			if (child)
			{
				AppendHierarchyUIDrawables(
					p_result,
					*child,
					p_uiFrameResolver,
					p_canvas,
					p_uiProjectionMatrix,
					childrenClip ? &childrenClip.value() : p_clip,
					p_drawOrder
				);
			}
		}
	}

	void AppendHierarchyUIDrawables(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::SceneSystem::Scene& p_scene,
		const OvCore::Rendering::UIRenderingUtils::UIFrameResolver& p_uiFrameResolver
	)
	{
		int drawOrder = 0;
		const auto uiProjectionMatrix = p_uiFrameResolver.CreateProjectionMatrix();

		for (auto* actor : p_scene.GetActors())
		{
			if (actor && !actor->HasParent())
			{
				AppendHierarchyUIDrawables(
					p_result,
					*actor,
					p_uiFrameResolver,
					nullptr,
					uiProjectionMatrix,
					nullptr,
					drawOrder
				);
			}
		}
	}

	// A particle system is one drawable per mesh (a quad for billboards), with an instance per particle the shader
	// places from the system's buffer. Only the geometry pass draws it: it casts no shadow and no reflection
	void AppendParticleDrawables(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::SceneSystem::Scene& p_scene
	)
	{
		for (auto* particleSystem : p_scene.GetFastAccessComponents().particleSystems)
		{
			auto& owner = particleSystem->owner;
			if (!owner.IsActive()) continue;

			const auto range = particleSystem->GetEmitter().GetDrawRange();
			if (range.count == 0) continue;

			auto* material = particleSystem->ResolveMaterial();
			if (!material) continue;

			const auto bounds = particleSystem->GetWorldBounds();

			const auto append = [&](OvRendering::Resources::IMesh& p_mesh) {
				OvRendering::Entities::Drawable drawable{
					.mesh = p_mesh,
					.material = *material,
					.stateMask = material->GenerateStateMask(),
				};

				drawable.gpuInstancesOverride = range.count;

				drawable.AddDescriptor<SceneDrawableDescriptor>({
					.actor = owner,
					.visibilityFlags = EVisibilityFlags::GEOMETRY,
					.bounds = bounds,
					.boundsInWorld = true
				});

				// The particles are in the world already: the shader places each one, the model matrix is not used
				drawable.AddDescriptor<EngineDrawableDescriptor>({
					OvMaths::FMatrix4::Identity,
					OvMaths::FMatrix4::Identity
				});

				drawable.AddDescriptor<ParticleDrawableDescriptor>({ particleSystem });

				p_result.drawables.push_back(std::move(drawable));
			};

			if (auto* model = particleSystem->GetModel())
			{
				for (auto* mesh : model->GetMeshes())
				{
					append(*mesh);
				}
			}
			else
			{
				append(particleSystem->GetQuad());
			}
		}
	}
}

namespace
{
	// A terrain is one drawable per chunk, at the level of detail its distance to the camera chooses, the same in
	// every pass of the frame. Its chunks are in the actor's space, so the frustum test goes through its transform
	void AppendTerrainDrawables(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::SceneSystem::Scene& p_scene,
		const std::optional<OvMaths::FVector3>& p_viewPosition,
		bool p_mainView
	)
	{
		std::vector<OvCore::ECS::Components::CTerrain::ChunkDraw> chunks;

		for (auto* terrain : p_scene.GetFastAccessComponents().terrains)
		{
			auto& owner = terrain->owner;
			if (!owner.IsActive()) continue;

			auto* material = terrain->ResolveMaterial();
			if (!material) continue;

			chunks.clear();
			terrain->PrepareDraw(p_viewPosition, p_mainView, chunks);

			for (const auto& chunk : chunks)
			{
				OvRendering::Entities::Drawable drawable{
					.mesh = *chunk.mesh,
					.material = *material,
					.stateMask = material->GenerateStateMask(),
				};

				drawable.AddDescriptor<SceneDrawableDescriptor>({
					.actor = owner,
					.visibilityFlags = EVisibilityFlags::ALL,
					.bounds = chunk.bounds
				});

				drawable.AddDescriptor<EngineDrawableDescriptor>({
					owner.transform.GetWorldMatrix(),
					OvMaths::FMatrix4::Identity
				});

				p_result.drawables.push_back(std::move(drawable));
			}
		}
	}
}

namespace
{
	// A vegetation is one instanced draw per chunk, layer and mesh of the layer's model, its instances prepared once
	// in the world: culled by the frustum with the chunk's bounds, by distance when the vegetation prepares its draws
	void AppendVegetationDrawables(
		OvCore::Rendering::FrameBuilder::ParsingResult& p_result,
		OvCore::SceneSystem::Scene& p_scene,
		const std::optional<OvMaths::FVector3>& p_viewPosition,
		bool p_mainView
	)
	{
		std::vector<OvCore::ECS::Components::CVegetation::LayerDraw> draws;

		for (auto* vegetation : p_scene.GetFastAccessComponents().vegetations)
		{
			auto& owner = vegetation->owner;
			if (!owner.IsActive()) continue;

			draws.clear();
			vegetation->PrepareDraw(p_viewPosition, p_mainView, draws);

			for (const auto& draw : draws)
			{
				for (auto* mesh : draw.model->GetMeshes())
				{
					OvRendering::Entities::Drawable drawable{
						.mesh = *mesh,
						.material = *draw.material,
						.stateMask = draw.material->GenerateStateMask(),
					};

					drawable.AddDescriptor<SceneDrawableDescriptor>({
						.actor = owner,
						.visibilityFlags = draw.castShadows ? EVisibilityFlags::GEOMETRY | EVisibilityFlags::SHADOW : EVisibilityFlags::GEOMETRY,
						.bounds = draw.bounds,
						.boundsInWorld = true
					});

					// Each instance carries its own matrices in the world
					drawable.AddDescriptor<EngineDrawableDescriptor>({
						OvMaths::FMatrix4::Identity,
						OvMaths::FMatrix4::Identity
					});

					drawable.AddDescriptor<OvCore::Rendering::InstancingDrawableDescriptor>({
						.instances = nullptr,
						.count = draw.count,
						.prepared = draw.instances
					});
					drawable.gpuInstancesOverride = draw.count;

					p_result.drawables.push_back(std::move(drawable));
				}
			}
		}
	}
}

OvCore::Rendering::FrameBuilder::ParsingResult OvCore::Rendering::FrameBuilder::Parse(const ParsingInput& p_input)
{
	ZoneScoped;

	using namespace OvCore::ECS::Components;

	// Containers for the parsed drawables.
	ParsingResult result;

	auto& scene = p_input.scene;
	const auto& modelRenderers = scene.GetFastAccessComponents().modelRenderers;

	OvCore::Rendering::UIRenderingUtils::UIFrameResolver fallbackUIFrameResolver{
		p_input.renderSize,
		p_input.renderUIInScreenSpace
	};
	const auto& uiFrameResolver = p_input.uiFrameResolver ?
		*p_input.uiFrameResolver :
		fallbackUIFrameResolver;

	// At least one drawable per model renderer
	result.drawables.reserve(modelRenderers.size());

	for (const auto modelRenderer : modelRenderers)
	{
		auto& owner = modelRenderer->owner;
		if (!owner.IsActive()) continue;
		const auto model = modelRenderer->GetModel();
		if (!model) continue;

		// Out of reach, in every pass at once: drawn, cast into shadows and reflections, picked
		if (const float maxDistance = modelRenderer->GetMaxDrawDistance(); maxDistance > 0.0f && p_input.viewPosition &&
			OvMaths::FVector3::Distance(owner.transform.GetWorldPosition(), p_input.viewPosition.value()) > maxDistance)
		{
			continue;
		}

		const auto materialRenderer = modelRenderer->owner.GetComponent<CMaterialRenderer>();
		if (!materialRenderer) continue;
		const auto* skinnedRenderer = owner.GetComponent<CSkinnedMeshRenderer>();
		const bool hasSkinning = SkinningUtils::IsSkinningActive(skinnedRenderer);

		const auto& transform = owner.transform.GetFTransform();
		const auto& materials = materialRenderer->GetMaterials();

		// The level of detail for this view, the same in every pass of the frame, drawn with the renderer's materials
		const auto* drawnModel = modelRenderer->SelectLod(p_input.viewPosition, p_input.mainView);

		for (auto& mesh : drawnModel->GetMeshes())
		{
			OvTools::Utils::OptRef<OvRendering::Data::Material> material;

			if (mesh->GetMaterialIndex() < kMaxMaterialCount)
			{
				material = materials.at(mesh->GetMaterialIndex());
			}

			OvRendering::Entities::Drawable drawable{
				.mesh = *mesh,
				.material = material,
				.stateMask = material.has_value() ? material->GenerateStateMask() : OvRendering::Data::StateMask{},
			};

			auto bounds = [&]() -> std::optional<OvRendering::Geometry::BoundingSphere> {
				using enum CModelRenderer::EFrustumBehaviour;
				switch (modelRenderer->GetFrustumBehaviour())
				{
				case MESH_BOUNDS: return mesh->GetBoundingSphere();
				case DEPRECATED_MODEL_BOUNDS: return drawnModel->GetBoundingSphere();
				case CUSTOM_BOUNDS: return modelRenderer->GetCustomBoundingSphere();
				default: return std::nullopt;
				}
				return std::nullopt;
			}();

			drawable.AddDescriptor<SceneDrawableDescriptor>({
				.actor = modelRenderer->owner,
				.visibilityFlags = materialRenderer->GetVisibilityFlags(),
				.bounds = bounds,
				.skinnedMeshRenderer = skinnedRenderer
			});

			drawable.AddDescriptor<EngineDrawableDescriptor>({
				transform.GetWorldMatrix(),
				materialRenderer->GetUserMatrix()
			});

			if (hasSkinning && mesh->HasSkinningData())
			{
				SkinningUtils::ApplyDescriptor(drawable, *skinnedRenderer);
			}

			result.drawables.push_back(std::move(drawable));
		}
	}

	AppendTerrainDrawables(result, scene, p_input.viewPosition, p_input.mainView);
	AppendVegetationDrawables(result, scene, p_input.viewPosition, p_input.mainView);
	AppendParticleDrawables(result, scene);
	AppendHierarchyUIDrawables(result, scene, uiFrameResolver);

	return result;
}

OvCore::Rendering::FrameBuilder::FilteringResult OvCore::Rendering::FrameBuilder::Filter(
	const ParsingResult& p_parsingResult,
	const FilteringInput& p_input
)
{
	ZoneScoped;

	FilteringResult result;

	// Most drawables are opaque
	result.opaques.reserve(p_parsingResult.drawables.size());

	const auto& camera = p_input.camera;
	const auto& frustumOverride = p_input.frustumOverride;

	// Determine if we should use frustum culling
	OvTools::Utils::OptRef<const OvRendering::Data::Frustum> frustum;
	if (camera.HasFrustumGeometryCulling())
	{
		frustum = frustumOverride ? frustumOverride : camera.GetFrustum();
	}

	// Process each drawable
	for (const auto& drawable : p_parsingResult.drawables)
	{
		const auto& desc = drawable.GetDescriptor<SceneDrawableDescriptor>();

		// Skip drawables that do not satisfy the required visibility flags
		if (!SatisfiesVisibility(desc.visibilityFlags, p_input.requiredVisibilityFlags))
		{
			continue;
		}

		if (desc.isUserInterface && !p_input.includeUI)
		{
			continue;
		}

		const auto targetMaterial =
			p_input.overrideMaterial.has_value() ?
			p_input.overrideMaterial.value() :
			(drawable.material.has_value() ? drawable.material.value() : p_input.fallbackMaterial);

		// Skip if material is invalid
		if (!targetMaterial || !targetMaterial->IsValid()) continue;

		// Filter drawables based on the type (UI, opaque, transparent)
		// Except for the fallback material, which is always included.
		if (!p_input.fallbackMaterial || &p_input.fallbackMaterial.value() != &targetMaterial.value())
		{
			const bool isUI = targetMaterial->IsUserInterface();
			if (isUI && !p_input.includeUI) continue;
			if (!isUI && !targetMaterial->IsBlendable() && !p_input.includeOpaque) continue;
			if (!isUI && targetMaterial->IsBlendable() && !p_input.includeTransparent) continue;
		}

		// Skip drawables rejected by the custom filter
		if (p_input.filter && !p_input.filter(drawable, targetMaterial.value()))
		{
			continue;
		}

		// Perform frustum culling if enabled
		if (frustum && desc.bounds.has_value())
		{
			ZoneScopedN("Frustum Culling");

			if (!IsInFrustum(drawable, frustum.value()))
			{
				continue; // Skip this drawable as it's outside the frustum
			}
		}

		// A model with a skinned mesh renderer some pass draws is visible, whether its bones move it this frame or not:
		// one set to update only when visible goes on being worked out, and its spring bones go on swinging
		if (desc.skinnedMeshRenderer)
		{
			desc.skinnedMeshRenderer->NotifyDrawn();
		}

		// Calculate distance to camera for sorting
		const float distanceToCamera = OvMaths::FVector3::Distance(
			desc.sortPosition.has_value() ? desc.sortPosition.value() : desc.actor.transform.GetWorldPosition(),
			camera.GetPosition()
		);

		auto& material = targetMaterial.value();

		auto insert = [&](auto& p_filteredDrawables) {
			using DrawOrderKey = typename std::remove_reference_t<decltype(p_filteredDrawables)>::value_type::first_type;

			p_filteredDrawables.emplace_back(
				DrawOrderKey{
					.order = desc.drawOrderOverride.value_or(material.GetDrawOrder()),
					.materialKey = reinterpret_cast<uintptr_t>(&material),
					.distance = distanceToCamera
				},
				FilteredDrawable{
					.drawable = drawable,
					.material = material
				}
			);
		};

		// Categorize drawable based on their type.
		// Sorting happens once all the drawables are gathered.
		if (material.IsUserInterface())
		{
			insert(result.ui);
		}
		else if (material.IsBlendable())
		{
			insert(result.transparents);
		}
		else
		{
			insert(result.opaques);
		}
	}

	const auto sortByDrawOrder = [](auto& p_filteredDrawables) {
		std::stable_sort(p_filteredDrawables.begin(), p_filteredDrawables.end(), [](const auto& p_lhs, const auto& p_rhs) {
			return p_lhs.first < p_rhs.first;
		});
	};

	sortByDrawOrder(result.opaques);
	sortByDrawOrder(result.transparents);
	sortByDrawOrder(result.ui);

	return result;
}

bool OvCore::Rendering::FrameBuilder::IsInFrustum(
	const OvRendering::Entities::Drawable& p_drawable,
	const OvRendering::Data::Frustum& p_frustum
)
{
	const auto& desc = p_drawable.GetDescriptor<SceneDrawableDescriptor>();

	if (!desc.bounds.has_value())
	{
		return true;
	}

	auto cullingBounds = desc.bounds.value();

	if (desc.boundsInWorld)
	{
		return p_frustum.SphereInFrustum(cullingBounds.position.x, cullingBounds.position.y, cullingBounds.position.z, cullingBounds.radius);
	}

	OvTools::Utils::OptRef<const SkinningDrawableDescriptor> skinningDescriptor;
	if (p_drawable.TryGetDescriptor<SkinningDrawableDescriptor>(skinningDescriptor))
	{
		if (skinningDescriptor->unbounded)
		{
			return true;
		}

		cullingBounds.radius *= skinningDescriptor->boundsScale;
	}

	return p_frustum.BoundingSphereInFrustum(cullingBounds, desc.actor.transform.GetFTransform());
}

OvRendering::Entities::Drawable OvCore::Rendering::FrameBuilder::Prepare(
	const FilteredDrawable& p_filteredDrawable,
	const PreparationInput& p_input
)
{
	auto& material = p_filteredDrawable.material.get();

	// If a pass is requested and the material doesn't have it, use the pass fallback material (if any).
	auto& targetMaterial =
		p_input.pass && p_input.passFallbackMaterial && !material.HasPass(p_input.pass.value()) ?
		p_input.passFallbackMaterial.value() :
		material;

	// Copy the parsed drawable to avoid modifying the original one.
	const auto& parsedDrawable = p_filteredDrawable.drawable.get();
	auto drawable = parsedDrawable;
	drawable.material = targetMaterial;
	drawable.stateMask = targetMaterial.GenerateStateMask();
	drawable.pass = p_input.pass;

	// A UI element on a world space canvas is depth-tested against the scene, though its material, made for the
	// screen, is not (see CreateUIDrawableDescriptor): it keeps that when drawn with its own material
	if (
		&targetMaterial == &material &&
		parsedDrawable.stateMask.depthTest &&
		parsedDrawable.HasDescriptor<SceneDrawableDescriptor>() &&
		parsedDrawable.GetDescriptor<SceneDrawableDescriptor>().isUserInterface
	)
	{
		drawable.stateMask.depthTest = true;
	}

	// Skinning is only applied if both the resolved and target materials support it.
	if (
		drawable.HasDescriptor<SkinningDrawableDescriptor>() &&
		material.SupportsFeature(kSkinningFeatureName) &&
		targetMaterial.SupportsFeature(kSkinningFeatureName)
	)
	{
		drawable.featureSetOverride = SkinningUtils::BuildFeatureSet(&targetMaterial.GetFeatures());
	}
	else
	{
		drawable.featureSetOverride = std::nullopt;
	}

	if (p_input.customPreparation)
	{
		p_input.customPreparation(drawable);
	}

	return drawable;
}

void OvCore::Rendering::FrameBuilder::ForEachOpaqueDraw(
	OvRendering::Core::CompositeRenderer& p_renderer,
	const FilteredDrawableMap<EOrderingMode::FRONT_TO_BACK, true>& p_filteredDrawables,
	const PreparationInput& p_input,
	const std::function<void(OvRendering::Entities::Drawable&)>& p_submit
)
{
	ZoneScoped;

	const auto reflectionFeature = p_renderer.HasFeature<ReflectionRenderFeature>() ?
		&p_renderer.GetFeature<ReflectionRenderFeature>() :
		nullptr;

	struct Group
	{
		const OvRendering::Resources::IMesh* mesh = nullptr; // nullptr: drawn alone
		const OvCore::ECS::Components::CReflectionProbe* probe = nullptr;
		std::vector<size_t> members;
	};

	std::vector<Group> groups;
	std::vector<const EngineDrawableDescriptor*> instances;

	const auto drawAlone = [&](size_t p_index) {
		auto drawable = Prepare(p_filteredDrawables[p_index].second, p_input);
		p_submit(drawable);
	};

	// Opaque drawables are sorted by draw order then material: each run sharing both is gathered by mesh
	for (size_t runStart = 0; runStart < p_filteredDrawables.size();)
	{
		const auto& runKey = p_filteredDrawables[runStart].first;
		size_t runEnd = runStart + 1;

		while (runEnd < p_filteredDrawables.size() &&
			p_filteredDrawables[runEnd].first.order == runKey.order &&
			p_filteredDrawables[runEnd].first.materialKey == runKey.materialKey)
		{
			++runEnd;
		}

		// The material actually bound (a pass may fall back to another material) decides
		auto first = Prepare(p_filteredDrawables[runStart].second, p_input);

		if (runEnd - runStart == 1 || !first.material || !CanMaterialInstance(first.material.value()))
		{
			p_submit(first);

			for (size_t index = runStart + 1; index < runEnd; ++index)
			{
				drawAlone(index);
			}

			runStart = runEnd;
			continue;
		}

		groups.clear();

		for (size_t index = runStart; index < runEnd; ++index)
		{
			const auto& filteredDrawable = p_filteredDrawables[index].second;
			const auto& drawable = filteredDrawable.drawable.get();

			if (!CanBeInstanced(drawable))
			{
				groups.push_back({ .members = { index } });
				continue;
			}

			const auto mesh = &drawable.mesh.value();
			const auto probe = reflectionFeature ? reflectionFeature->FindProbe(drawable, filteredDrawable.material.get()) : std::nullopt;
			const auto probePtr = probe ? &probe.value() : nullptr;

			auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& p_group) {
				return p_group.mesh == mesh && p_group.probe == probePtr;
			});

			if (group == groups.end())
			{
				groups.push_back({ .mesh = mesh, .probe = probePtr });
				group = std::prev(groups.end());
			}

			group->members.push_back(index);
		}

		for (const auto& group : groups)
		{
			if (group.members.size() == 1)
			{
				drawAlone(group.members.front());
				continue;
			}

			for (size_t chunkStart = 0; chunkStart < group.members.size(); chunkStart += kMaxInstancesPerDraw)
			{
				const size_t chunkEnd = std::min<size_t>(chunkStart + kMaxInstancesPerDraw, group.members.size());

				instances.clear();

				for (size_t member = chunkStart; member < chunkEnd; ++member)
				{
					const auto& drawable = p_filteredDrawables[group.members[member]].second.drawable.get();
					instances.push_back(&drawable.GetDescriptor<EngineDrawableDescriptor>());
				}

				auto drawable = Prepare(p_filteredDrawables[group.members[chunkStart]].second, p_input);

				if (instances.size() > 1)
				{
					drawable.AddDescriptor<InstancingDrawableDescriptor>({
						.instances = instances.data(),
						.count = static_cast<uint32_t>(instances.size())
					});
					drawable.gpuInstancesOverride = static_cast<uint32_t>(instances.size());
				}

				p_submit(drawable);
			}
		}

		runStart = runEnd;
	}
}

void OvCore::Rendering::FrameBuilder::ForEachTransparentDraw(
	OvRendering::Core::CompositeRenderer& p_renderer,
	const FilteredDrawableMap<EOrderingMode::BACK_TO_FRONT>& p_filteredDrawables,
	const PreparationInput& p_input,
	const std::function<void(OvRendering::Entities::Drawable&)>& p_submit
)
{
	ZoneScoped;

	const auto reflectionFeature = p_renderer.HasFeature<ReflectionRenderFeature>() ?
		&p_renderer.GetFeature<ReflectionRenderFeature>() :
		nullptr;

	const auto findProbe = [&](const FilteredDrawable& p_filteredDrawable) -> const OvCore::ECS::Components::CReflectionProbe* {
		if (!reflectionFeature) return nullptr;

		const auto probe = reflectionFeature->FindProbe(p_filteredDrawable.drawable.get(), p_filteredDrawable.material.get());
		return probe ? &probe.value() : nullptr;
	};

	std::vector<const EngineDrawableDescriptor*> instances;

	for (size_t runStart = 0; runStart < p_filteredDrawables.size();)
	{
		const auto& [firstKey, firstFiltered] = p_filteredDrawables[runStart];
		const auto& firstDrawable = firstFiltered.drawable.get();

		// The material actually bound (a pass may fall back to another material) decides
		auto first = Prepare(firstFiltered, p_input);

		if (!first.material || !CanMaterialInstance(first.material.value(), true) || !CanBeInstanced(firstDrawable))
		{
			p_submit(first);
			++runStart;
			continue;
		}

		const auto mesh = &firstDrawable.mesh.value();
		const auto probe = findProbe(firstFiltered);
		size_t runEnd = runStart + 1;

		while (
			runEnd < p_filteredDrawables.size() &&
			runEnd - runStart < kMaxInstancesPerDraw &&
			p_filteredDrawables[runEnd].first.order == firstKey.order &&
			p_filteredDrawables[runEnd].first.materialKey == firstKey.materialKey &&
			CanBeInstanced(p_filteredDrawables[runEnd].second.drawable.get()) &&
			&p_filteredDrawables[runEnd].second.drawable.get().mesh.value() == mesh &&
			findProbe(p_filteredDrawables[runEnd].second) == probe)
		{
			++runEnd;
		}

		if (runEnd - runStart > 1)
		{
			instances.clear();

			for (size_t index = runStart; index < runEnd; ++index)
			{
				instances.push_back(&p_filteredDrawables[index].second.drawable.get().GetDescriptor<EngineDrawableDescriptor>());
			}

			first.AddDescriptor<InstancingDrawableDescriptor>({
				.instances = instances.data(),
				.count = static_cast<uint32_t>(instances.size())
			});
			first.gpuInstancesOverride = static_cast<uint32_t>(instances.size());
		}

		p_submit(first);
		runStart = runEnd;
	}
}

void OvCore::Rendering::FrameBuilder::Draw(
	OvRendering::Core::CompositeRenderer& p_renderer,
	OvRendering::Data::PipelineState p_pso,
	const FilteringResult& p_filteringResult,
	const PreparationInput& p_input
)
{
	Draw(p_renderer, p_pso, p_filteringResult.opaques, p_input);
	Draw(p_renderer, p_pso, p_filteringResult.transparents, p_input);
	Draw(p_renderer, p_pso, p_filteringResult.ui, p_input);
}
