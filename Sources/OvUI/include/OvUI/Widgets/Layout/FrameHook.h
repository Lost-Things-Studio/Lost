/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <functional>

#include "OvUI/Widgets/AWidget.h"

namespace OvUI::Widgets::Layout
{
	/**
	* A widget that draws nothing and calls a function each time it is drawn, where it stands among the other widgets:
	* a panel keeps the widgets around it up to date, at the moment they are drawn
	*/
	class FrameHook : public AWidget
	{
	public:
		/**
		* Constructor
		* @param p_callback
		*/
		explicit FrameHook(std::function<void()> p_callback = {});

	protected:
		void _Draw_Impl() override;

	public:
		std::function<void()> callback;
	};
}
