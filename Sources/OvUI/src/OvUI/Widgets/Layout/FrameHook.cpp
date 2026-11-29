/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <utility>

#include "OvUI/Widgets/Layout/FrameHook.h"

OvUI::Widgets::Layout::FrameHook::FrameHook(std::function<void()> p_callback) : callback(std::move(p_callback))
{
}

void OvUI::Widgets::Layout::FrameHook::_Draw_Impl()
{
	if (callback)
	{
		callback();
	}
}
