/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>

#include <OvCore/Helpers/InputHelpers.h>
#include <OvCore/Input/GameInput.h>
#include <tracy/Tracy.hpp>

#include <OvDebug/Logger.h>
#include <OvGame/Core/Game.h>
#include <OvTools/Utils/PathParser.h>
#include <OvUI/Widgets/Texts/Text.h>

#ifdef _DEBUG
#include <OvRendering/Features/FrameInfoRenderFeature.h>
#endif

OvGame::Core::Game::Game(Context & p_context) :
	m_context(p_context),
	m_cameraTextureRenderer(*p_context.driver),
	m_sceneRenderer(*p_context.driver),
	m_fpsCounter(*p_context.window)
	#ifdef _DEBUG
	,
	m_driverInfo(*m_context.driver, *m_context.window),
	m_frameInfo(*m_context.window)
	#endif
{
	// The project's multisampling draws the scene with its samples per pixel, resolved before the post processing
	const bool multisampling = m_context.projectSettings.GetOrDefault<bool>("multisampling", false);
	const int samples = std::clamp(m_context.projectSettings.GetOrDefault<int>("samples", 4), 0, 255);
	m_sceneRenderer.SetMultisampling(multisampling ? static_cast<uint8_t>(samples) : 0);

	m_context.uiManager->SetCanvas(m_canvas);
	m_canvas.AddPanel(m_fpsCounter);
	#ifdef _DEBUG
	m_canvas.AddPanel(m_driverInfo);
	m_canvas.AddPanel(m_frameInfo);
	m_sceneRenderer.AddFeature<
		OvRendering::Features::FrameInfoRenderFeature,
		OvRendering::Features::EFeatureExecutionPolicy::ALWAYS
	>();
	#endif

	const std::string startupScenePath = OvTools::Utils::PathParser::MakeNonWindowsStyle(m_context.startScene);

	// A scene that cannot be loaded leaves an empty one, so that the run ends cleanly and says why
	if (startupScenePath.empty())
	{
		OVLOG_ERROR("The project has no start scene: set start_scene, or pass --scene");
		m_startSceneLoaded = false;
		m_context.sceneManager.LoadEmptyScene();
	}
	else if (!m_context.sceneManager.LoadScene(startupScenePath))
	{
		OVLOG_ERROR("The start scene \"" + startupScenePath + "\" cannot be loaded");
		m_startSceneLoaded = false;
		m_context.sceneManager.LoadEmptyScene();
	}

	m_context.sceneManager.GetCurrentScene()->Play();
}

OvGame::Core::Game::~Game()
{
	// The scripts hear the game end (Events.AddQuit) while their scene is still there
	m_context.scriptEngine->NotifyQuit();
	m_context.sceneManager.UnloadCurrentScene();
}

void OvGame::Core::Game::PreUpdate()
{
	ZoneScoped;

	m_context.device->PollEvents();
	m_context.inputManager->UpdateGamepads();
	OvCore::Helpers::InputHelpers::BeginFrame();
	m_context.inputActions->Update(OvCore::Input::GameInputSource{});
}

void RenderCurrentScene(
	OvCore::Rendering::CameraTextureRenderer& p_cameraTextureRenderer,
	OvCore::Rendering::SceneRenderer& p_renderer,
	const OvGame::Core::Context& p_context
)
{
	ZoneScoped;

	if (auto currentScene = p_context.sceneManager.GetCurrentScene())
	{
		p_cameraTextureRenderer.Render(*currentScene, p_renderer.GetMultisampling());

		if (auto camera = currentScene->FindMainCamera())
		{
			auto [windowWidth, windowHeight] = p_context.window->GetSize();

			p_renderer.AddDescriptor<OvCore::Rendering::SceneRenderer::SceneDescriptor>({
				*currentScene,
			});

			OvRendering::Data::FrameDescriptor frameDescriptor;
			frameDescriptor.renderWidth = windowWidth;
			frameDescriptor.renderHeight = windowHeight;
			frameDescriptor.camera = camera->GetCamera();
			frameDescriptor.outputBuffer = *p_context.framebuffer;

			p_renderer.BeginFrame(frameDescriptor);
			p_renderer.DrawFrame();
			p_renderer.EndFrame();
		}
		else
		{
			// No camera sees the scene: the frame is the clear colour, not what the framebuffer held before
			p_context.framebuffer->Bind();
			p_renderer.Clear(true, true, true);
			p_context.framebuffer->Unbind();
		}
	}
	else
	{
		p_context.framebuffer->Bind();
		p_renderer.Clear(true, true, true);
		p_context.framebuffer->Unbind();
	}
}

void OvGame::Core::Game::Update(float p_deltaTime)
{
	// A minimized window has nothing to draw into (0x0 on Windows): the game goes on, unseen
	const auto [windowWidth, windowHeight] = m_context.window->GetSize();
	const bool drawable = !m_context.window->IsMinimized() && windowWidth > 0 && windowHeight > 0;

	if (auto currentScene = m_context.sceneManager.GetCurrentScene())
	{
		{
			ZoneScopedN("Physics Update");

			// The fixed update is given the time the physics simulated, whole steps, not the frame's
			if (const float simulatedTime = m_context.physicsEngine->Update(p_deltaTime); simulatedTime > 0.0f)
				currentScene->FixedUpdate(simulatedTime);

			// The rest of the frame sees the interpolated bodies between their last two steps
			m_context.physicsEngine->Interpolate();
		}

		{
			ZoneScopedN("Scene Update");
			currentScene->Update(p_deltaTime);
			currentScene->LateUpdate(p_deltaTime);
		}

		{
			ZoneScopedN("Audio Update");
			m_context.audioEngine->Update(m_context.clock.GetDeltaTimeUnscaled());
		}

		m_frameDrawn = drawable;

		if (drawable)
		{
			RenderCurrentScene(m_cameraTextureRenderer, m_sceneRenderer, m_context);
			m_context.framebuffer->BlitToBackBuffer(windowWidth, windowHeight);
		}

		{
			// The actors destroyed this frame freed, as the editor does each frame: a game that builds and drops actors
			// as the player goes (a world streamed in tiles) would otherwise keep every one of them, drawn
			ZoneScopedN("Scene garbage collection");
			currentScene->CollectGarbages();
		}
	}

	m_context.sceneManager.Update();

	if  (m_context.inputManager->IsKeyPressed(OvWindowing::Inputs::EKey::KEY_F12))
		m_showDebugInformation = !m_showDebugInformation;

	if (m_showDebugInformation)
	{
		m_fpsCounter.Update(p_deltaTime);
		#ifdef _DEBUG
		auto& frameInfoRenderFeature = m_sceneRenderer.GetFeature<OvRendering::Features::FrameInfoRenderFeature>();
		auto& frameInfo = frameInfoRenderFeature.GetFrameInfo();
		m_frameInfo.Update(frameInfo);
        m_driverInfo.Update();
		#endif

		if (drawable)
			m_context.uiManager->Render();
	}
}

void OvGame::Core::Game::PostUpdate()
{
	ZoneScoped;

	m_context.window->SwapBuffers();
	m_context.inputManager->ClearEvents();
	m_context.driver->OnFrameCompleted();
	m_context.driver->OnFramePresented();
}

bool OvGame::Core::Game::HasStartSceneLoaded() const
{
	return m_startSceneLoaded;
}

bool OvGame::Core::Game::IsFrameDrawn() const
{
	return m_frameDrawn;
}
