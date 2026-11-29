/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <chrono>
#include <thread>

#include <tracy/Tracy.hpp>

#include <OvEditor/Core/Application.h>

OvEditor::Core::Application::Application(const std::filesystem::path& p_projectFolder) :
	m_context(p_projectFolder),
	m_editor(m_context)
{
}

OvEditor::Core::Application::~Application()
{
}

void OvEditor::Core::Application::Run()
{
	auto& clock = m_context.clock;

	while (IsRunning())
	{
		const auto frameStart = std::chrono::steady_clock::now();

		m_editor.PreUpdate();
		m_editor.Update(clock.GetDeltaTime());
		m_editor.PostUpdate();

		// A minimized editor shows nothing, and no buffer swap paces its loop: it waits the rest of a frame at 60
		// frames a second rather than keep a core busy
		if (m_context.window->IsMinimized() && IsRunning())
		{
			std::this_thread::sleep_until(frameStart + std::chrono::microseconds(16667));
		}

		clock.Update();
		FrameMark;
	}
}

bool OvEditor::Core::Application::IsRunning() const
{
	return !m_context.window->ShouldClose();
}
