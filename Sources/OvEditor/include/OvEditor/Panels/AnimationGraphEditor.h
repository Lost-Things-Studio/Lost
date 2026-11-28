/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <OvCore/Animation/GraphDocument.h>
#include <OvEditor/Utils/GraphCanvas.h>
#include <OvTools/Utils/StateHistory.h>
#include <OvUI/Panels/PanelWindow.h>

namespace OvCore::Animation { class AnimationGraph; }

namespace OvEditor::Panels
{
	/**
	* Edits an animation graph (.loanim, .ovanim) on a canvas: its states in boxes, its transitions in arrows, and what
	* is chosen in the properties beside them (see Docs/Animation.md#the-graph-editor). Its edits are its own, undone with
	* Ctrl+Z while it has the focus. While the game plays, it follows the selected actor's animator when that plays the
	* graph open
	*/
	class AnimationGraphEditor : public OvUI::Panels::PanelWindow
	{
	public:
		/**
		* Constructor
		* @param p_title
		* @param p_opened
		* @param p_windowSettings
		*/
		AnimationGraphEditor(const std::string& p_title, bool p_opened, const OvUI::Settings::PanelWindowSettings& p_windowSettings);

		/**
		* Opens a graph by its asset path, once the unsaved changes of the graph open are saved or let go
		* @param p_path
		*/
		void OpenGraph(const std::string& p_path);

		/**
		* The asset path of the graph open, or an empty string
		*/
		const std::string& GetPath() const;

		/**
		* True if the graph open has changes not saved
		*/
		bool IsDirty();

		/**
		* Writes the graph open to its file, and reloads the animators of the scene that play it. False when it cannot be
		* written
		*/
		bool Save();

		/**
		* Undoes the last edit, once the frame is over
		*/
		void Undo();

		/**
		* Redoes the last edit undone, once the frame is over
		*/
		void Redo();

		/**
		* True while the panel, or a part of it, has the focus: Ctrl+Z is then its own
		*/
		bool HasFocus() const;

		/**
		* Runs an action once the graph's unsaved changes are saved or let go (the question "Unsaved Changes"), or at once
		* when there are none. Cancelled, the action does not run
		* @param p_what (what the action does, as "closing the editor")
		* @param p_action
		*/
		void ConfirmLeave(const std::string& p_what, std::function<void()> p_action);

		/**
		* Follows the graph open to its new path when the asset browser renames or moves it
		* @param p_previous
		* @param p_new
		*/
		void FollowRename(const std::string& p_previous, const std::string& p_new);

		/**
		* Draws the panel's content, inside its window: the widget the panel holds calls it
		*/
		void DrawContent();

	protected:
		void _Draw_Impl() override;

	private:
		enum class ESelection { NONE, STATE, ANY_STATE, TRANSITION };

		struct Selection
		{
			ESelection kind = ESelection::NONE;
			size_t index = 0;
		};

		enum class EDrag { NONE, PAN, MOVE, LINK };

		// What the selected actor's animator plays, while the game runs and it plays this graph
		struct Live
		{
			const OvCore::Animation::AnimationGraph* graph = nullptr;
			std::string actor;
			std::optional<size_t> layer; // The runtime's layer of the layer shown
		};

		void Load(const std::string& p_path);
		void Touch(const std::string& p_label);
		void FlushEdits(bool p_whileHeld);
		void ApplyHistory(bool p_undo);
		void Validate();
		void ReloadAnimators();
		void SelectLayer(size_t p_layer);
		void DeleteSelection();
		std::optional<Live> FindLive() const;
		const std::vector<std::string>& GetClips();

		void DrawHeader(const std::optional<Live>& p_live);
		void DrawCanvas(const std::optional<Live>& p_live);
		void DrawContextMenu();
		void DrawProperties(const std::optional<Live>& p_live);
		void DrawLayer();
		void DrawParameters(const std::optional<Live>& p_live);
		void DrawState(size_t p_state);
		void DrawAnyState();
		void DrawTransition(size_t p_transition);
		bool DrawClip(const char* p_label, std::string& p_clip);
		bool EditText(const char* p_label, const std::string& p_current, std::string& p_result);

		OvEditor::Utils::GraphCanvas::Box GetBox(size_t p_state) const;
		OvEditor::Utils::GraphCanvas::Box GetAnyStateBox() const;
		OvEditor::Utils::GraphCanvas::View& GetView();

	private:
		std::string m_path;
		bool m_loaded = false;
		OvCore::Animation::GraphDocument m_document;
		std::string m_trackedText;
		OvTools::Utils::StateHistory<std::string> m_history;
		std::optional<std::string> m_error; // What the engine says of the graph as it stands
		std::optional<std::string> m_readNote; // What was wrong in the file as it was read
		std::string m_nameNote; // A name refused

		size_t m_layer = 0;
		Selection m_selection;
		std::vector<OvEditor::Utils::GraphCanvas::View> m_views;
		bool m_framePending = true;

		EDrag m_drag = EDrag::NONE;
		Selection m_dragTarget;
		OvMaths::FVector2 m_dragGrab;
		Selection m_contextTarget;
		OvMaths::FVector2 m_contextPoint;

		bool m_touched = false;
		std::string m_editLabel;
		bool m_focused = false;

		unsigned int m_textEditId = 0;
		std::array<char, 256> m_textBuffer{};

		std::string m_clipsModel;
		std::vector<std::string> m_clips;
	};
}
