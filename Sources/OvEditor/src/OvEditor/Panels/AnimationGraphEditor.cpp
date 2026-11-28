/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>

#include <imgui.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/CAnimator.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Helpers/GUIHelpers.h>
#include <OvCore/ResourceManagement/ModelManager.h>
#include <OvDebug/Logger.h>
#include <OvEditor/Core/EditorActions.h>
#include <OvEditor/Panels/AnimationGraphEditor.h>
#include <OvEditor/Panels/UnsavedChanges.h>
#include <OvTools/Utils/PathParser.h>
#include <OvUI/Styling/Style.h>
#include <OvUI/Widgets/AWidget.h>

using OvCore::Animation::EGraphParameterType;
using OvCore::Animation::GraphDefinition;
using OvCore::Animation::GraphDocument;
using OvMaths::FVector2;
namespace GraphCanvas = OvEditor::Utils::GraphCanvas;

namespace
{
	// The canvas' colours
	constexpr ImU32 kBackground = IM_COL32(26, 28, 32, 255);
	constexpr ImU32 kGrid = IM_COL32(255, 255, 255, 14);
	constexpr ImU32 kStateFill = IM_COL32(56, 60, 68, 255);
	constexpr ImU32 kAnyStateFill = IM_COL32(72, 58, 100, 255);
	constexpr ImU32 kCurrentFill = IM_COL32(40, 104, 62, 255);
	constexpr ImU32 kBorder = IM_COL32(112, 118, 128, 255);
	constexpr ImU32 kSelected = IM_COL32(255, 168, 56, 255);
	constexpr ImU32 kDefaultMark = IM_COL32(255, 136, 40, 255);
	constexpr ImU32 kArrow = IM_COL32(150, 156, 166, 255);
	constexpr ImU32 kActive = IM_COL32(96, 210, 128, 255);
	constexpr ImU32 kText = IM_COL32(232, 232, 232, 255);
	constexpr ImU32 kSubtext = IM_COL32(170, 174, 182, 255);
	constexpr ImVec4 kErrorColor = { 0.95f, 0.38f, 0.32f, 1.0f };
	constexpr ImVec4 kNoteColor = { 0.95f, 0.75f, 0.30f, 1.0f };
	constexpr ImVec4 kLiveColor = { 0.45f, 0.85f, 0.55f, 1.0f };

	constexpr float kHitDistance = 6.0f; // On the screen: how close to an arrow a click selects it
	constexpr const char* kContextPopup = "##GraphContext";

	ImVec2 ToImGui(const FVector2& p_vector)
	{
		return { p_vector.x, p_vector.y };
	}

	FVector2 ToVector(const ImVec2& p_vector)
	{
		return { p_vector.x, p_vector.y };
	}

	std::string SamePathForm(const std::string& p_path)
	{
		return OvTools::Utils::PathParser::MakeNonWindowsStyle(p_path);
	}

	const char* TypeName(EGraphParameterType p_type)
	{
		switch (p_type)
		{
		case EGraphParameterType::BOOL: return "Bool";
		case EGraphParameterType::TRIGGER: return "Trigger";
		default: return "Float";
		}
	}

	// The panel's content, drawn inside its window
	class Content : public OvUI::Widgets::AWidget
	{
	public:
		explicit Content(OvEditor::Panels::AnimationGraphEditor& p_editor) : m_editor(p_editor)
		{
		}

	protected:
		void _Draw_Impl() override
		{
			m_editor.DrawContent();
		}

	private:
		OvEditor::Panels::AnimationGraphEditor& m_editor;
	};

	// An arrow head at the end of a segment, on the screen
	void DrawArrowHead(ImDrawList& p_drawList, const ImVec2& p_from, const ImVec2& p_to, float p_size, ImU32 p_color)
	{
		const float dx = p_to.x - p_from.x;
		const float dy = p_to.y - p_from.y;
		const float length = std::sqrt(dx * dx + dy * dy);
		if (length <= 0.0f)
		{
			return;
		}

		const float ux = dx / length;
		const float uy = dy / length;
		const ImVec2 base = { p_to.x - ux * p_size, p_to.y - uy * p_size };
		p_drawList.AddTriangleFilled(
			p_to,
			{ base.x - uy * p_size * 0.55f, base.y + ux * p_size * 0.55f },
			{ base.x + uy * p_size * 0.55f, base.y - ux * p_size * 0.55f },
			p_color
		);
	}
}

OvEditor::Panels::AnimationGraphEditor::AnimationGraphEditor(
	const std::string& p_title,
	bool p_opened,
	const OvUI::Settings::PanelWindowSettings& p_windowSettings
) : PanelWindow(p_title, p_opened, p_windowSettings)
{
	// The canvas scrolls and zooms itself; floating, the panel leaves it room
	scrollable = false;
	minSize = { 720.0f, 440.0f };
	CreateWidget<Content>(*this);
}

void OvEditor::Panels::AnimationGraphEditor::OpenGraph(const std::string& p_path)
{
	if (m_loaded && SamePathForm(p_path) == SamePathForm(m_path))
	{
		Open();
		Focus();
		return;
	}

	ConfirmLeave(std::format("opening \"{}\"", std::filesystem::path(p_path).filename().string()), [this, p_path]
	{
		Load(p_path);
		Open();
		Focus();
	});
}

const std::string& OvEditor::Panels::AnimationGraphEditor::GetPath() const
{
	return m_path;
}

bool OvEditor::Panels::AnimationGraphEditor::IsDirty()
{
	FlushEdits(true);
	return m_loaded && m_history.IsDirty();
}

bool OvEditor::Panels::AnimationGraphEditor::Save()
{
	if (!m_loaded)
	{
		return false;
	}

	FlushEdits(true);

	const std::string realPath = EDITOR_EXEC(GetRealPath(m_path));
	std::ofstream file(realPath, std::ios::binary | std::ios::trunc);
	file << m_trackedText;
	if (!file)
	{
		OVLOG_ERROR(std::format("[ANIMATION GRAPH] \"{}\" cannot be written", realPath));
		return false;
	}

	file.close();
	m_history.MarkSaved();
	OVLOG_INFO(std::format("[ANIMATION GRAPH] \"{}\": Saved", realPath));
	ReloadAnimators();
	return true;
}

void OvEditor::Panels::AnimationGraphEditor::Undo()
{
	EDITOR_EXEC(DelayAction([this] { ApplyHistory(true); }, 0));
}

void OvEditor::Panels::AnimationGraphEditor::Redo()
{
	EDITOR_EXEC(DelayAction([this] { ApplyHistory(false); }, 0));
}

bool OvEditor::Panels::AnimationGraphEditor::HasFocus() const
{
	return IsOpened() && m_focused;
}

void OvEditor::Panels::AnimationGraphEditor::ConfirmLeave(const std::string& p_what, std::function<void()> p_action)
{
	if (!IsDirty())
	{
		p_action();
		return;
	}

	auto& prompt = EDITOR_PANEL(Panels::UnsavedChanges, "Unsaved Changes");
	if (prompt.IsAsking())
	{
		return;
	}

	const std::string subject = std::format("The animation graph \"{}\"", std::filesystem::path(m_path).filename().string());
	prompt.Ask(subject, p_what, [this, p_action](UnsavedChanges::EChoice p_choice)
	{
		switch (p_choice)
		{
		case UnsavedChanges::EChoice::SAVE:
			if (Save())
			{
				p_action();
			}
			break;

		case UnsavedChanges::EChoice::DONT_SAVE:
			p_action();
			break;

		case UnsavedChanges::EChoice::CANCEL:
			break;
		}
	});
}

void OvEditor::Panels::AnimationGraphEditor::FollowRename(const std::string& p_previous, const std::string& p_new)
{
	// A graph deleted stays open: saving writes it again
	if (m_loaded && p_new != "?" && SamePathForm(m_path) == SamePathForm(p_previous))
	{
		FlushEdits(true);
		m_path = p_new;

		// The edits recorded name the file as it was: they go, the graph staying as unsaved as it was
		m_history.Clear(true);
	}
}

void OvEditor::Panels::AnimationGraphEditor::_Draw_Impl()
{
	// Hidden (closed, or a docked tab behind another), its content is not drawn: it has no focus
	m_focused = false;
	PanelWindow::_Draw_Impl();

	// An edit is recorded once the field, the slider or the box that makes it is let go
	FlushEdits(false);
}

void OvEditor::Panels::AnimationGraphEditor::Load(const std::string& p_path)
{
	const std::string realPath = EDITOR_EXEC(GetRealPath(p_path));
	std::ifstream file(realPath, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();

	m_path = p_path;
	m_layer = 0;
	m_selection = {};
	m_views.clear();
	m_framePending = true;
	m_drag = EDrag::NONE;
	m_touched = false;
	m_editLabel.clear();
	m_nameNote.clear();
	m_textEditId = 0;

	std::string error;
	const bool opened = file.good() || file.eof();
	m_loaded = opened && GraphDocument::Read(text.str(), m_document, error);
	if (!m_loaded)
	{
		m_document = {};
		m_trackedText.clear();
		m_history.Clear();
		m_error.reset();
		m_readNote = std::format("\"{}\" cannot be edited: {}", p_path, opened ? error : std::string("it cannot be read"));
		return;
	}

	// What the editor writes reads as the file did, unless the file had a mistake the editor's reading went past
	GraphDefinition definition;
	if (const auto fileError = GraphDefinition::Parse(text.str(), definition))
	{
		m_readNote = std::format("The file did not play: {}", *fileError);
	}
	else
	{
		m_readNote.reset();
	}

	m_trackedText = m_document.Write();
	m_history.Clear();
	Validate();
}

void OvEditor::Panels::AnimationGraphEditor::Touch(const std::string& p_label)
{
	m_touched = true;
	if (m_editLabel.empty())
	{
		m_editLabel = p_label;
	}
}

void OvEditor::Panels::AnimationGraphEditor::FlushEdits(bool p_whileHeld)
{
	if (!m_loaded || !m_touched || (!p_whileHeld && OvEditor::Core::EditorActions::IsEditHeld()))
	{
		return;
	}

	m_touched = false;
	std::string text = m_document.Write();
	if (text != m_trackedText)
	{
		const std::string name = std::filesystem::path(m_path).stem().string();
		m_history.Record({ std::format("{} of {}", m_editLabel.empty() ? "Edit" : m_editLabel, name), m_path, m_trackedText, text });
		m_trackedText = std::move(text);
		Validate();
	}
	m_editLabel.clear();
}

void OvEditor::Panels::AnimationGraphEditor::ApplyHistory(bool p_undo)
{
	FlushEdits(true);

	const auto* entry = p_undo ? m_history.GetUndoEntry() : m_history.GetRedoEntry();
	if (!m_loaded || !entry || entry->target != m_path)
	{
		return;
	}

	const std::string label = entry->label;
	const std::string text = p_undo ? entry->before : entry->after;

	std::string error;
	if (!GraphDocument::Read(text, m_document, error))
	{
		OVLOG_ERROR("The graph's edit cannot be put back: " + error);
		return;
	}

	p_undo ? m_history.StepBack() : m_history.StepForward();
	m_trackedText = text;
	m_textEditId = 0;
	Validate();

	// What was chosen may be gone
	m_layer = std::min(m_layer, m_document.layers.empty() ? size_t{ 0 } : m_document.layers.size() - 1);
	m_selection = {};
	OVLOG_INFO((p_undo ? "Undo: " : "Redo: ") + label);
}

void OvEditor::Panels::AnimationGraphEditor::Validate()
{
	GraphDefinition definition;
	m_error = GraphDefinition::Parse(m_trackedText, definition);
}

void OvEditor::Panels::AnimationGraphEditor::ReloadAnimators()
{
	if (auto* scene = EDITOR_CONTEXT(sceneManager).GetCurrentScene())
	{
		for (auto* actor : scene->GetActors())
		{
			if (auto* animator = actor->GetComponent<OvCore::ECS::Components::CAnimator>(); animator && SamePathForm(animator->GetGraphPath()) == SamePathForm(m_path))
			{
				animator->Reload();
			}
		}
	}
}

void OvEditor::Panels::AnimationGraphEditor::SelectLayer(size_t p_layer)
{
	if (p_layer != m_layer)
	{
		m_layer = p_layer;
		m_selection = {};
		m_drag = EDrag::NONE;
	}
}

void OvEditor::Panels::AnimationGraphEditor::DeleteSelection()
{
	if (m_layer >= m_document.layers.size())
	{
		return;
	}

	auto& layer = m_document.layers[m_layer];
	if (m_selection.kind == ESelection::STATE && m_selection.index < layer.states.size())
	{
		m_document.RemoveState(m_layer, m_selection.index);
		Touch("Delete a state");
	}
	else if (m_selection.kind == ESelection::TRANSITION && m_selection.index < layer.transitions.size())
	{
		layer.transitions.erase(layer.transitions.begin() + static_cast<std::ptrdiff_t>(m_selection.index));
		Touch("Delete a transition");
	}

	m_selection = {};
}

std::optional<OvEditor::Panels::AnimationGraphEditor::Live> OvEditor::Panels::AnimationGraphEditor::FindLive() const
{
	// The selected actor is looked for every frame: stopping the game reloads the scene, and its actors with it
	if (!m_loaded || EDITOR_EXEC(GetCurrentEditorMode()) == OvEditor::Core::EditorActions::EEditorMode::EDIT || !EDITOR_EXEC(IsAnyActorSelected()))
	{
		return std::nullopt;
	}

	const auto& actor = EDITOR_EXEC(GetSelectedActor());
	const auto* animator = actor.GetComponent<OvCore::ECS::Components::CAnimator>();
	if (!animator || SamePathForm(animator->GetGraphPath()) != SamePathForm(m_path) || !animator->GetGraph())
	{
		return std::nullopt;
	}

	Live live;
	live.graph = animator->GetGraph();
	live.actor = actor.GetName();

	if (m_layer < m_document.layers.size())
	{
		const auto& layers = live.graph->GetDefinition().layers;
		for (size_t l = 0; l < layers.size(); ++l)
		{
			if (layers[l].name == m_document.layers[m_layer].name)
			{
				live.layer = l;
			}
		}
	}

	return live;
}

const std::vector<std::string>& OvEditor::Panels::AnimationGraphEditor::GetClips()
{
	// The model is looked for once each time it changes: a model that is not there is said once
	if (m_clipsModel != m_document.model)
	{
		m_clipsModel = m_document.model;
		m_clips.clear();

		if (!m_clipsModel.empty())
		{
			if (auto* model = OVSERVICE(OvCore::ResourceManagement::ModelManager).GetResource(m_clipsModel))
			{
				for (const auto& animation : model->GetAnimations())
				{
					m_clips.push_back(animation.name);
				}
			}
		}
	}

	return m_clips;
}

GraphCanvas::Box OvEditor::Panels::AnimationGraphEditor::GetBox(size_t p_state) const
{
	const auto& state = m_document.layers[m_layer].states[p_state];
	return { state.position.value_or(GraphCanvas::GridPosition(p_state)) };
}

GraphCanvas::Box OvEditor::Panels::AnimationGraphEditor::GetAnyStateBox() const
{
	return { m_document.layers[m_layer].anyStatePosition.value_or(GraphCanvas::AnyStatePosition()) };
}

GraphCanvas::View& OvEditor::Panels::AnimationGraphEditor::GetView()
{
	// A layer's view not framed yet has no zoom: the canvas frames it as it shows it first
	if (m_views.size() < m_document.layers.size())
	{
		GraphCanvas::View unframed;
		unframed.zoom = 0.0f;
		m_views.resize(m_document.layers.size(), unframed);
	}
	return m_views[m_layer];
}

bool OvEditor::Panels::AnimationGraphEditor::EditText(const char* p_label, const std::string& p_current, std::string& p_result)
{
	// The text being typed is kept here, and given once the field is let go: a name half typed renames nothing
	const ImGuiID id = ImGui::GetID(p_label);
	std::array<char, 256> local{};
	char* buffer = m_textEditId == id ? m_textBuffer.data() : local.data();
	if (m_textEditId != id)
	{
		const size_t length = std::min(p_current.size(), local.size() - 1);
		std::memcpy(local.data(), p_current.data(), length);
	}

	ImGui::InputText(p_label, buffer, m_textBuffer.size());

	if (ImGui::IsItemActivated())
	{
		m_textEditId = id;
		m_textBuffer = local;
	}

	if (ImGui::IsItemDeactivated() && m_textEditId == id)
	{
		m_textEditId = 0;
		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			p_result = m_textBuffer.data();
			return p_result != p_current;
		}
	}

	return false;
}

bool OvEditor::Panels::AnimationGraphEditor::DrawClip(const char* p_label, std::string& p_clip)
{
	const auto& clips = GetClips();

	// Without a model, the clip's name is typed
	if (clips.empty())
	{
		std::string typed;
		if (EditText(p_label, p_clip, typed))
		{
			p_clip = typed;
			return true;
		}
		return false;
	}

	bool changed = false;
	const bool known = std::find(clips.begin(), clips.end(), p_clip) != clips.end();
	const std::string preview = known || p_clip.empty() ? p_clip : p_clip + " (not in the model)";
	if (ImGui::BeginCombo(p_label, preview.c_str()))
	{
		for (const auto& clip : clips)
		{
			if (ImGui::Selectable(clip.c_str(), clip == p_clip))
			{
				p_clip = clip;
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

void OvEditor::Panels::AnimationGraphEditor::DrawContent()
{
	m_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	if (!m_loaded)
	{
		ImGui::TextDisabled("Open an animation graph: double-click a .loanim file in the Asset Browser, or use Create > Animation Graph.");
		if (m_readNote)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
			ImGui::TextWrapped("%s", m_readNote->c_str());
			ImGui::PopStyleColor();
		}
		return;
	}

	if (m_document.layers.empty())
	{
		// A graph has a layer: the canvas shows one
		m_document.AddLayer();
		Touch("Add a layer");
	}

	m_layer = std::min(m_layer, m_document.layers.size() - 1);
	const auto live = FindLive();

	DrawHeader(live);

	const float propertiesWidth = 340.0f * OVUI_SCALE;
	const ImVec2 available = ImGui::GetContentRegionAvail();
	const float canvasWidth = std::max(available.x - propertiesWidth - ImGui::GetStyle().ItemSpacing.x, 120.0f);

	if (ImGui::BeginChild("##GraphCanvas", { canvasWidth, 0.0f }, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
	{
		DrawCanvas(live);
	}
	ImGui::EndChild();

	ImGui::SameLine();

	if (ImGui::BeginChild("##GraphProperties", { 0.0f, 0.0f }, ImGuiChildFlags_Borders))
	{
		// The fields leave their labels room
		ImGui::PushItemWidth(-130.0f * OVUI_SCALE);
		DrawProperties(live);
		ImGui::PopItemWidth();
	}
	ImGui::EndChild();
}

void OvEditor::Panels::AnimationGraphEditor::DrawHeader(const std::optional<Live>& p_live)
{
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.25f, 1.0f));
	if (ImGui::Button("Save"))
	{
		Save();
	}
	ImGui::PopStyleColor();

	ImGui::SameLine();
	if (ImGui::Button("Reload"))
	{
		// From the file, as an edit: it can be undone
		const std::string realPath = EDITOR_EXEC(GetRealPath(m_path));
		std::ifstream file(realPath, std::ios::binary);
		std::stringstream text;
		text << file.rdbuf();

		GraphDocument document;
		std::string error;
		if (file && GraphDocument::Read(text.str(), document, error))
		{
			m_document = std::move(document);
			m_selection = {};
			Touch("Reload");
		}
		else
		{
			OVLOG_ERROR(std::format("\"{}\" cannot be read: {}", realPath, error.empty() ? std::string("no file") : error));
		}
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(!m_history.CanUndo());
	if (ImGui::Button("Undo"))
	{
		Undo();
	}
	if (m_history.CanUndo() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
	{
		ImGui::SetTooltip("Undo %s (Ctrl+Z)", m_history.GetUndoLabel().c_str());
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(!m_history.CanRedo());
	if (ImGui::Button("Redo"))
	{
		Redo();
	}
	if (m_history.CanRedo() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
	{
		ImGui::SetTooltip("Redo %s (Ctrl+Y)", m_history.GetRedoLabel().c_str());
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::Text("%s%s", m_path.c_str(), m_history.IsDirty() ? " *" : "");

	// The model whose clips the states pick from
	ImGui::SetNextItemWidth(260.0f * OVUI_SCALE);
	std::string model;
	if (EditText("Clips from##Model", m_document.model, model))
	{
		m_document.model = model;
		Touch("Set the clips' model");
	}
	ImGui::SameLine();
	if (ImGui::Button("Pick..."))
	{
		OvCore::Helpers::GUIHelpers::OpenAssetPicker(OvTools::Utils::PathParser::EFileType::MODEL, [this](std::string p_path)
		{
			m_document.model = p_path;
			Touch("Set the clips' model");
		});
	}

	if (!m_document.model.empty() && GetClips().empty())
	{
		ImGui::SameLine();
		ImGui::TextDisabled("(no clip in this model)");
	}

	if (p_live)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kLiveColor);
		ImGui::Text("Following \"%s\" while the game plays", p_live->actor.c_str());
		ImGui::PopStyleColor();
	}

	if (m_error)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
		ImGui::TextWrapped("Does not play: %s", m_error->c_str());
		ImGui::PopStyleColor();
	}
	else if (m_readNote)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kNoteColor);
		ImGui::TextWrapped("%s", m_readNote->c_str());
		ImGui::PopStyleColor();
	}
}

void OvEditor::Panels::AnimationGraphEditor::DrawCanvas(const std::optional<Live>& p_live)
{
	auto& layer = m_document.layers[m_layer];
	auto& view = GetView();
	auto& io = ImGui::GetIO();

	const ImVec2 position = ImGui::GetCursorScreenPos();
	const ImVec2 size = { std::max(ImGui::GetContentRegionAvail().x, 50.0f), std::max(ImGui::GetContentRegionAvail().y, 50.0f) };
	view.origin = ToVector(position);

	// A graph opened, or a layer shown for the first time: all of it in view
	if (m_framePending || view.zoom <= 0.0f)
	{
		FVector2 min = GraphCanvas::AnyStatePosition();
		FVector2 max = min;
		const auto extend = [&](const GraphCanvas::Box& p_box)
		{
			min.x = std::min(min.x, p_box.center.x - p_box.halfSize.x);
			min.y = std::min(min.y, p_box.center.y - p_box.halfSize.y);
			max.x = std::max(max.x, p_box.center.x + p_box.halfSize.x);
			max.y = std::max(max.y, p_box.center.y + p_box.halfSize.y);
		};
		extend(GetAnyStateBox());
		for (size_t s = 0; s < layer.states.size(); ++s)
		{
			extend(GetBox(s));
		}
		view = GraphCanvas::Frame(view, ToVector(size), min, max);
		m_framePending = false;
	}

	ImDrawList& drawList = *ImGui::GetWindowDrawList();
	drawList.AddRectFilled(position, { position.x + size.x, position.y + size.y }, kBackground);

	// The grid, every 40 units
	const float step = 40.0f * view.zoom;
	if (step >= 8.0f)
	{
		const float startX = position.x - std::fmod(view.offset.x * view.zoom, step);
		const float startY = position.y - std::fmod(view.offset.y * view.zoom, step);
		for (float x = startX; x < position.x + size.x; x += step)
		{
			drawList.AddLine({ x, position.y }, { x, position.y + size.y }, kGrid);
		}
		for (float y = startY; y < position.y + size.y; y += step)
		{
			drawList.AddLine({ position.x, y }, { position.x + size.x, y }, kGrid);
		}
	}

	ImGui::InvisibleButton("##Canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
	const bool hovered = ImGui::IsItemHovered();
	if (hovered)
	{
		ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
	}

	const FVector2 mouse = ToVector(io.MousePos);
	const FVector2 mouseGraph = GraphCanvas::ToGraph(view, mouse);

	// What the mouse is over: a state (the last drawn is on top), "Any State", else an arrow
	Selection hoveredItem;
	for (size_t s = layer.states.size(); s-- > 0;)
	{
		if (GraphCanvas::Contains(GetBox(s), mouseGraph))
		{
			hoveredItem = { ESelection::STATE, s };
			break;
		}
	}

	if (hoveredItem.kind == ESelection::NONE && GraphCanvas::Contains(GetAnyStateBox(), mouseGraph))
	{
		hoveredItem = { ESelection::ANY_STATE, 0 };
	}

	const auto boxOf = [&](const std::string& p_name) -> std::optional<GraphCanvas::Box>
	{
		if (p_name == GraphDocument::kAnyState)
		{
			return GetAnyStateBox();
		}

		const auto index = m_document.FindState(m_layer, p_name);
		return index ? std::optional<GraphCanvas::Box>(GetBox(*index)) : std::nullopt;
	};

	const auto isReciprocal = [&](const GraphDocument::Transition& p_transition)
	{
		return p_transition.from != GraphDocument::kAnyState && std::any_of(layer.transitions.begin(), layer.transitions.end(), [&](const GraphDocument::Transition& p_other)
		{
			return p_other.from == p_transition.to && p_other.to == p_transition.from;
		});
	};

	if (hoveredItem.kind == ESelection::NONE)
	{
		float closest = kHitDistance;
		for (size_t t = 0; t < layer.transitions.size(); ++t)
		{
			const auto& transition = layer.transitions[t];
			const auto from = boxOf(transition.from);
			const auto to = boxOf(transition.to);
			if (!from || !to)
			{
				continue;
			}

			float distance = 0.0f;
			if (transition.from == transition.to)
			{
				const FVector2 center = GraphCanvas::ToScreen(view, GraphCanvas::LoopCenter(*from));
				const float dx = mouse.x - center.x;
				const float dy = mouse.y - center.y;
				distance = std::abs(std::sqrt(dx * dx + dy * dy) - GraphCanvas::kLoopRadius * view.zoom);
			}
			else
			{
				const auto arrow = GraphCanvas::MakeArrow(*from, *to, isReciprocal(transition));
				distance = GraphCanvas::DistanceToSegment(mouse, { GraphCanvas::ToScreen(view, arrow.start), GraphCanvas::ToScreen(view, arrow.end) });
			}

			if (distance <= closest)
			{
				closest = distance;
				hoveredItem = { ESelection::TRANSITION, t };
			}
		}
	}

	// Zoom about the mouse
	if (hovered && io.MouseWheel != 0.0f)
	{
		view = GraphCanvas::ZoomAt(view, mouse, std::pow(1.1f, io.MouseWheel));
	}

	// A press starts a gesture: pan (Alt, the middle button, or the empty canvas), move a box, or link two states (Ctrl)
	if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		const bool onBox = hoveredItem.kind == ESelection::STATE || hoveredItem.kind == ESelection::ANY_STATE;
		if (io.KeyAlt)
		{
			m_drag = EDrag::PAN;
		}
		else if (onBox && io.KeyCtrl)
		{
			m_drag = EDrag::LINK;
			m_dragTarget = hoveredItem;
		}
		else if (onBox)
		{
			m_selection = hoveredItem;
			m_drag = EDrag::MOVE;
			m_dragTarget = hoveredItem;
			const auto box = hoveredItem.kind == ESelection::STATE ? GetBox(hoveredItem.index) : GetAnyStateBox();
			m_dragGrab = FVector2(box.center.x - mouseGraph.x, box.center.y - mouseGraph.y);
		}
		else
		{
			m_selection = hoveredItem;
			m_drag = hoveredItem.kind == ESelection::NONE ? EDrag::PAN : EDrag::NONE;
		}
	}

	if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
	{
		m_drag = EDrag::PAN;
	}

	const bool held = ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Middle);
	if (m_drag == EDrag::PAN && held)
	{
		view.offset = FVector2(view.offset.x - io.MouseDelta.x / view.zoom, view.offset.y - io.MouseDelta.y / view.zoom);
	}
	else if (m_drag == EDrag::MOVE && held && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
	{
		// Past ImGui's drag threshold only: a click chooses a state, and never moves it
		const FVector2 center(mouseGraph.x + m_dragGrab.x, mouseGraph.y + m_dragGrab.y);
		if (m_dragTarget.kind == ESelection::ANY_STATE)
		{
			layer.anyStatePosition = center;
		}
		else if (m_dragTarget.index < layer.states.size())
		{
			layer.states[m_dragTarget.index].position = center;
		}
		Touch("Move a state");
	}

	if (m_drag != EDrag::NONE && !held)
	{
		// A link ends on the state let go over: the transition starts there
		if (m_drag == EDrag::LINK && hoveredItem.kind == ESelection::STATE)
		{
			const std::string from = m_dragTarget.kind == ESelection::ANY_STATE ? std::string(GraphDocument::kAnyState) : layer.states[m_dragTarget.index].name;
			const size_t transition = m_document.AddTransition(m_layer, from, layer.states[hoveredItem.index].name);
			m_selection = { ESelection::TRANSITION, transition };
			Touch("Add a transition");
		}
		m_drag = EDrag::NONE;
	}

	if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
	{
		m_contextTarget = hoveredItem;
		m_contextPoint = mouseGraph;
		if (hoveredItem.kind != ESelection::NONE)
		{
			m_selection = hoveredItem;
		}
		ImGui::OpenPopup(kContextPopup);
	}

	if (ImGui::IsWindowFocused() && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Delete))
	{
		DeleteSelection();
	}

	if (hovered && !io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F, false))
	{
		m_framePending = true;
	}

	// What the game plays, when it plays this graph
	std::optional<std::string> currentState;
	std::optional<float> progress;
	std::optional<std::pair<std::string, std::string>> activeTransition;
	if (p_live && p_live->layer)
	{
		const auto& definition = p_live->graph->GetDefinition().layers[*p_live->layer];
		currentState = definition.states[p_live->graph->GetState(*p_live->layer)].name;
		progress = p_live->graph->GetTransitionProgress(*p_live->layer);
		if (const auto active = p_live->graph->GetActiveTransition(*p_live->layer))
		{
			const auto& transition = definition.transitions[*active];
			activeTransition.emplace(transition.from ? definition.states[*transition.from].name : std::string(GraphDocument::kAnyState), definition.states[transition.to].name);
		}
	}

	drawList.PushClipRect(position, { position.x + size.x, position.y + size.y }, true);

	// The arrows under the boxes
	const float thickness = std::clamp(2.0f * view.zoom, 1.0f, 3.0f);
	bool activeShown = false;
	for (size_t t = 0; t < layer.transitions.size(); ++t)
	{
		const auto& transition = layer.transitions[t];
		const auto from = boxOf(transition.from);
		const auto to = boxOf(transition.to);
		if (!from || !to)
		{
			continue;
		}

		const bool selected = m_selection.kind == ESelection::TRANSITION && m_selection.index == t;
		const bool active = !activeShown && activeTransition && activeTransition->first == transition.from && activeTransition->second == transition.to;
		activeShown |= active;
		const ImU32 color = selected ? kSelected : active ? kActive : kArrow;
		const float width = selected || active ? thickness * 1.6f : thickness;

		if (transition.from == transition.to)
		{
			const ImVec2 center = ToImGui(GraphCanvas::ToScreen(view, GraphCanvas::LoopCenter(*from)));
			const float radius = GraphCanvas::kLoopRadius * view.zoom;
			drawList.AddCircle(center, radius, color, 0, width);
			DrawArrowHead(drawList, { center.x + radius, center.y - radius }, { center.x + radius * 0.2f, center.y + radius }, 9.0f * std::max(view.zoom, 0.6f), color);
		}
		else
		{
			const auto arrow = GraphCanvas::MakeArrow(*from, *to, isReciprocal(transition));
			const ImVec2 start = ToImGui(GraphCanvas::ToScreen(view, arrow.start));
			const ImVec2 end = ToImGui(GraphCanvas::ToScreen(view, arrow.end));
			drawList.AddLine(start, end, color, width);
			DrawArrowHead(drawList, start, end, 10.0f * std::max(view.zoom, 0.6f), color);
		}
	}

	// The boxes
	const float fontSize = ImGui::GetFontSize() * view.zoom;
	const auto drawBox = [&](const GraphCanvas::Box& p_box, const std::string& p_title, const std::string& p_subtitle, ImU32 p_fill, bool p_selected, bool p_default, std::optional<float> p_progress)
	{
		const ImVec2 min = ToImGui(GraphCanvas::ToScreen(view, { p_box.center.x - p_box.halfSize.x, p_box.center.y - p_box.halfSize.y }));
		const ImVec2 max = ToImGui(GraphCanvas::ToScreen(view, { p_box.center.x + p_box.halfSize.x, p_box.center.y + p_box.halfSize.y }));
		const float rounding = 6.0f * view.zoom;

		drawList.AddRectFilled(min, max, p_fill, rounding);
		drawList.AddRect(min, max, p_selected ? kSelected : kBorder, rounding, 0, p_selected ? 2.5f : 1.0f);

		if (p_default)
		{
			// The layer starts here
			drawList.AddRectFilled(min, { min.x + 5.0f * view.zoom, max.y }, kDefaultMark, rounding, ImDrawFlags_RoundCornersLeft);
		}

		if (p_progress)
		{
			const float barHeight = std::max(3.0f * view.zoom, 2.0f);
			drawList.AddRectFilled({ min.x, max.y - barHeight }, { min.x + (max.x - min.x) * *p_progress, max.y }, kActive);
		}

		const ImVec4 clip = { min.x + 4.0f, min.y, max.x - 4.0f, max.y };
		const float padding = 8.0f * view.zoom;
		drawList.AddText(ImGui::GetFont(), fontSize, { min.x + padding, min.y + 5.0f * view.zoom }, kText, p_title.c_str(), nullptr, 0.0f, &clip);
		if (view.zoom >= 0.6f && !p_subtitle.empty())
		{
			drawList.AddText(ImGui::GetFont(), fontSize * 0.85f, { min.x + padding, min.y + 5.0f * view.zoom + fontSize }, kSubtext, p_subtitle.c_str(), nullptr, 0.0f, &clip);
		}
	};

	drawBox(GetAnyStateBox(), "Any State", "tested first", kAnyStateFill, m_selection.kind == ESelection::ANY_STATE, false, std::nullopt);

	const std::string& defaultState = layer.defaultState.empty() && !layer.states.empty() ? layer.states.front().name : layer.defaultState;
	for (size_t s = 0; s < layer.states.size(); ++s)
	{
		const auto& state = layer.states[s];
		std::string subtitle;
		switch (state.kind)
		{
		case GraphDocument::EStateKind::CLIP: subtitle = state.clip; break;
		case GraphDocument::EStateKind::BLEND: subtitle = std::format("blend along {} ({})", state.blendParameter, state.motions.size()); break;
		default: subtitle = "empty"; break;
		}

		const bool current = currentState && *currentState == state.name;
		drawBox(GetBox(s), state.name, subtitle, current ? kCurrentFill : kStateFill, m_selection.kind == ESelection::STATE && m_selection.index == s, state.name == defaultState, current ? progress : std::nullopt);
	}

	// The link being drawn, from its state to the mouse
	if (m_drag == EDrag::LINK)
	{
		const auto box = m_dragTarget.kind == ESelection::ANY_STATE ? GetAnyStateBox() : GetBox(m_dragTarget.index);
		const ImVec2 start = ToImGui(GraphCanvas::ToScreen(view, GraphCanvas::BorderPoint(box, mouseGraph)));
		drawList.AddLine(start, io.MousePos, kSelected, thickness);
		DrawArrowHead(drawList, start, io.MousePos, 10.0f * std::max(view.zoom, 0.6f), kSelected);
	}

	drawList.PopClipRect();

	DrawContextMenu();
}

void OvEditor::Panels::AnimationGraphEditor::DrawContextMenu()
{
	if (!ImGui::BeginPopup(kContextPopup))
	{
		return;
	}

	auto& layer = m_document.layers[m_layer];

	const auto transitionMenu = [&](const std::string& p_from)
	{
		if (ImGui::BeginMenu("Add Transition To"))
		{
			for (const auto& state : layer.states)
			{
				if (ImGui::MenuItem(state.name.c_str()))
				{
					m_selection = { ESelection::TRANSITION, m_document.AddTransition(m_layer, p_from, state.name) };
					Touch("Add a transition");
				}
			}
			ImGui::EndMenu();
		}
	};

	switch (m_contextTarget.kind)
	{
	case ESelection::NONE:
		if (ImGui::MenuItem("Add State Here"))
		{
			m_selection = { ESelection::STATE, m_document.AddState(m_layer, m_contextPoint) };
			Touch("Add a state");
		}
		if (ImGui::MenuItem("Frame the Graph"))
		{
			m_framePending = true;
		}
		break;

	case ESelection::STATE:
		if (m_contextTarget.index < layer.states.size())
		{
			const std::string name = layer.states[m_contextTarget.index].name;
			const bool isDefault = layer.defaultState == name || (layer.defaultState.empty() && m_contextTarget.index == 0);
			if (ImGui::MenuItem("Set as Default", nullptr, false, !isDefault))
			{
				layer.defaultState = name;
				Touch("Set the default state");
			}
			transitionMenu(name);
			ImGui::Separator();
			if (ImGui::MenuItem("Delete State"))
			{
				m_selection = m_contextTarget;
				DeleteSelection();
			}
		}
		break;

	case ESelection::ANY_STATE:
		transitionMenu(std::string(GraphDocument::kAnyState));
		break;

	case ESelection::TRANSITION:
		if (ImGui::MenuItem("Delete Transition"))
		{
			m_selection = m_contextTarget;
			DeleteSelection();
		}
		break;
	}

	ImGui::EndPopup();
}

void OvEditor::Panels::AnimationGraphEditor::DrawProperties(const std::optional<Live>& p_live)
{
	// The layers, as tabs
	if (ImGui::BeginTabBar("##Layers", ImGuiTabBarFlags_FittingPolicyScroll))
	{
		for (size_t l = 0; l < m_document.layers.size(); ++l)
		{
			const std::string label = std::format("{}###Layer{}", m_document.layers[l].name.empty() ? "(unnamed)" : m_document.layers[l].name, l);
			if (ImGui::BeginTabItem(label.c_str()))
			{
				if (l != m_layer)
				{
					SelectLayer(l);
				}
				ImGui::EndTabItem();
			}
		}

		if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing | ImGuiTabItemFlags_NoTooltip))
		{
			m_document.AddLayer();
			Touch("Add a layer");
		}
		ImGui::EndTabBar();
	}

	if (m_layer >= m_document.layers.size())
	{
		return;
	}

	if (ImGui::CollapsingHeader("Layer", ImGuiTreeNodeFlags_DefaultOpen))
	{
		DrawLayer();
	}

	if (ImGui::CollapsingHeader("Parameters", ImGuiTreeNodeFlags_DefaultOpen))
	{
		DrawParameters(p_live);
	}

	const auto& layer = m_document.layers[m_layer];
	switch (m_selection.kind)
	{
	case ESelection::STATE:
		if (m_selection.index < layer.states.size() && ImGui::CollapsingHeader("State", ImGuiTreeNodeFlags_DefaultOpen))
		{
			DrawState(m_selection.index);
		}
		break;

	case ESelection::ANY_STATE:
		if (ImGui::CollapsingHeader("Any State", ImGuiTreeNodeFlags_DefaultOpen))
		{
			DrawAnyState();
		}
		break;

	case ESelection::TRANSITION:
		if (m_selection.index < layer.transitions.size() && ImGui::CollapsingHeader("Transition", ImGuiTreeNodeFlags_DefaultOpen))
		{
			DrawTransition(m_selection.index);
		}
		break;

	default:
		ImGui::Spacing();
		ImGui::TextWrapped("Click a state or an arrow to edit it. Right-click the canvas to add a state; Ctrl+drag from a state to another to add a transition. The wheel zooms; Alt+drag or the middle button moves the view; F frames the graph.");
		break;
	}
}

void OvEditor::Panels::AnimationGraphEditor::DrawLayer()
{
	auto& layer = m_document.layers[m_layer];
	ImGui::PushID("Layer");

	std::string name;
	if (EditText("Name", layer.name, name))
	{
		if (m_document.RenameLayer(m_layer, name))
		{
			Touch("Rename a layer");
			m_nameNote.clear();
		}
		else
		{
			m_nameNote = std::format("A layer is named \"{}\" already", name);
		}
	}

	if (ImGui::SliderFloat("Weight", &layer.weight, 0.0f, 1.0f))
	{
		Touch("Change a layer's weight");
	}

	std::string mask;
	if (EditText("Mask (bone)", layer.mask, mask))
	{
		layer.mask = mask;
		Touch("Change a layer's mask");
	}
	ImGui::SetItemTooltip("The bone the layer moves, with the bones under it; empty: every bone");

	ImGui::BeginDisabled(m_document.layers.size() <= 1);
	if (ImGui::Button("Delete Layer"))
	{
		m_document.layers.erase(m_document.layers.begin() + static_cast<std::ptrdiff_t>(m_layer));
		if (m_layer < m_views.size())
		{
			m_views.erase(m_views.begin() + static_cast<std::ptrdiff_t>(m_layer));
		}
		m_layer = m_layer > 0 ? m_layer - 1 : 0;
		m_selection = {};
		Touch("Delete a layer");
	}
	ImGui::EndDisabled();

	if (!m_nameNote.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
		ImGui::TextWrapped("%s", m_nameNote.c_str());
		ImGui::PopStyleColor();
	}

	ImGui::PopID();
}

void OvEditor::Panels::AnimationGraphEditor::DrawParameters(const std::optional<Live>& p_live)
{
	std::optional<size_t> removed;

	for (size_t p = 0; p < m_document.parameters.size(); ++p)
	{
		auto& parameter = m_document.parameters[p];
		ImGui::PushID(static_cast<int>(p));

		ImGui::SetNextItemWidth(110.0f * OVUI_SCALE);
		std::string name;
		if (EditText("##Name", parameter.name, name))
		{
			if (m_document.RenameParameter(p, name))
			{
				Touch("Rename a parameter");
				m_nameNote.clear();
			}
			else
			{
				m_nameNote = std::format("A parameter is named \"{}\" already", name);
			}
		}

		ImGui::SameLine();
		ImGui::SetNextItemWidth(75.0f * OVUI_SCALE);
		if (ImGui::BeginCombo("##Type", TypeName(parameter.type)))
		{
			for (const auto type : { EGraphParameterType::FLOAT, EGraphParameterType::BOOL, EGraphParameterType::TRIGGER })
			{
				if (ImGui::Selectable(TypeName(type), type == parameter.type) && type != parameter.type)
				{
					m_document.SetParameterType(p, type);
					Touch("Change a parameter's type");
				}
			}
			ImGui::EndCombo();
		}

		ImGui::SameLine();
		ImGui::SetNextItemWidth(60.0f * OVUI_SCALE);
		if (parameter.type == EGraphParameterType::FLOAT)
		{
			if (ImGui::DragFloat("##Default", &parameter.defaultValue, 0.05f))
			{
				Touch("Change a parameter's default");
			}
		}
		else if (parameter.type == EGraphParameterType::BOOL)
		{
			bool value = parameter.defaultValue != 0.0f;
			if (ImGui::Checkbox("##Default", &value))
			{
				parameter.defaultValue = value ? 1.0f : 0.0f;
				Touch("Change a parameter's default");
			}
		}
		else
		{
			ImGui::TextDisabled("trigger");
		}

		// While the game plays: the value now
		if (p_live)
		{
			if (const auto index = p_live->graph->GetDefinition().FindParameter(parameter.name))
			{
				ImGui::SameLine();
				ImGui::TextColored(kLiveColor, "%g", p_live->graph->GetValue(*index));
			}
		}

		ImGui::SameLine();
		if (ImGui::SmallButton("x"))
		{
			removed = p;
		}
		ImGui::SetItemTooltip("Delete the parameter, and the conditions on it");

		ImGui::PopID();
	}

	if (removed)
	{
		m_document.RemoveParameter(*removed);
		Touch("Delete a parameter");
	}

	if (ImGui::Button("Add Parameter"))
	{
		ImGui::OpenPopup("##AddParameter");
	}

	if (ImGui::BeginPopup("##AddParameter"))
	{
		for (const auto type : { EGraphParameterType::FLOAT, EGraphParameterType::BOOL, EGraphParameterType::TRIGGER })
		{
			if (ImGui::MenuItem(TypeName(type)))
			{
				m_document.AddParameter(type);
				Touch("Add a parameter");
			}
		}
		ImGui::EndPopup();
	}
}

void OvEditor::Panels::AnimationGraphEditor::DrawState(size_t p_state)
{
	auto& layer = m_document.layers[m_layer];
	auto& state = layer.states[p_state];
	ImGui::PushID("State");

	std::string name;
	if (EditText("Name", state.name, name))
	{
		if (m_document.RenameState(m_layer, p_state, name))
		{
			Touch("Rename a state");
			m_nameNote.clear();
		}
		else
		{
			m_nameNote = std::format("A state is named \"{}\" already in this layer", name);
		}
	}

	if (!m_nameNote.empty())
	{
		ImGui::PushStyleColor(ImGuiCol_Text, kErrorColor);
		ImGui::TextWrapped("%s", m_nameNote.c_str());
		ImGui::PopStyleColor();
	}

	// What it plays: nothing, a clip, or a blend of clips along a parameter
	static constexpr const char* kKinds[] = { "Empty", "Clip", "Blend" };
	int kind = static_cast<int>(state.kind);
	if (ImGui::Combo("Plays", &kind, kKinds, 3) && kind != static_cast<int>(state.kind))
	{
		const auto& clips = GetClips();
		const auto newKind = static_cast<GraphDocument::EStateKind>(kind);
		if (newKind == GraphDocument::EStateKind::CLIP && state.clip.empty())
		{
			state.clip = !state.motions.empty() ? state.motions.front().clip : clips.empty() ? std::string{} : clips.front();
		}
		else if (newKind == GraphDocument::EStateKind::BLEND && state.motions.empty())
		{
			state.motions.push_back({ state.clip, 0.0f });
			const auto parameter = std::find_if(m_document.parameters.begin(), m_document.parameters.end(), [](const auto& p_parameter) { return p_parameter.type == EGraphParameterType::FLOAT; });
			if (parameter != m_document.parameters.end() && state.blendParameter.empty())
			{
				state.blendParameter = parameter->name;
			}
		}
		state.kind = newKind;
		Touch("Change what a state plays");
	}

	const auto floatParameterCombo = [&](const char* p_label, std::string& p_parameter, bool p_allowNone)
	{
		bool changed = false;
		if (ImGui::BeginCombo(p_label, p_parameter.empty() ? "(none)" : p_parameter.c_str()))
		{
			if (p_allowNone && ImGui::Selectable("(none)", p_parameter.empty()))
			{
				p_parameter.clear();
				changed = true;
			}

			for (const auto& parameter : m_document.parameters)
			{
				if (parameter.type == EGraphParameterType::FLOAT && ImGui::Selectable(parameter.name.c_str(), parameter.name == p_parameter))
				{
					p_parameter = parameter.name;
					changed = true;
				}
			}
			ImGui::EndCombo();
		}
		return changed;
	};

	if (state.kind == GraphDocument::EStateKind::CLIP)
	{
		if (DrawClip("Clip", state.clip))
		{
			Touch("Change a state's clip");
		}
	}
	else if (state.kind == GraphDocument::EStateKind::BLEND)
	{
		if (floatParameterCombo("Along", state.blendParameter, false))
		{
			Touch("Change a blend's parameter");
		}

		std::optional<size_t> removed;
		for (size_t m = 0; m < state.motions.size(); ++m)
		{
			auto& motion = state.motions[m];
			ImGui::PushID(static_cast<int>(m));
			ImGui::SetNextItemWidth(150.0f * OVUI_SCALE);
			if (DrawClip("##Clip", motion.clip))
			{
				Touch("Change a blend's clip");
			}
			ImGui::SameLine();
			ImGui::SetNextItemWidth(70.0f * OVUI_SCALE);
			if (ImGui::DragFloat("##Position", &motion.position, 0.05f))
			{
				Touch("Move a blend's clip");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("x"))
			{
				removed = m;
			}
			ImGui::PopID();
		}

		if (removed)
		{
			state.motions.erase(state.motions.begin() + static_cast<std::ptrdiff_t>(*removed));
			Touch("Remove a blend's clip");
		}

		if (ImGui::Button("Add Clip to the Blend"))
		{
			const float position = state.motions.empty() ? 0.0f : state.motions.back().position + 1.0f;
			state.motions.push_back({ GetClips().empty() ? std::string{} : GetClips().front(), position });
			Touch("Add a clip to a blend");
		}
	}

	if (ImGui::DragFloat("Speed", &state.speed, 0.01f, -100.0f, 100.0f))
	{
		Touch("Change a state's speed");
	}

	if (floatParameterCombo("Speed Parameter", state.speedParameter, true))
	{
		Touch("Change a state's speed parameter");
	}
	ImGui::SetItemTooltip("A parameter the speed is multiplied by");

	if (ImGui::Checkbox("Loop", &state.loop))
	{
		Touch("Change a state's loop");
	}

	const bool isDefault = layer.defaultState == state.name || (layer.defaultState.empty() && p_state == 0);
	ImGui::BeginDisabled(isDefault);
	if (ImGui::Button("Set as Default"))
	{
		layer.defaultState = state.name;
		Touch("Set the default state");
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (ImGui::Button("Delete State"))
	{
		DeleteSelection();
	}

	// Its transitions, in the order they are tested
	ImGui::SeparatorText("Transitions from this state");
	const std::string stateName = state.name;
	for (size_t t = 0; t < layer.transitions.size(); ++t)
	{
		if (layer.transitions[t].from == stateName)
		{
			const std::string label = std::format("to {}##{}", layer.transitions[t].to, t);
			if (ImGui::Selectable(label.c_str()))
			{
				m_selection = { ESelection::TRANSITION, t };
			}
		}
	}

	ImGui::PopID();
}

void OvEditor::Panels::AnimationGraphEditor::DrawAnyState()
{
	auto& layer = m_document.layers[m_layer];
	ImGui::TextWrapped("The transitions from any state are tested first, from whatever state the layer is in, in their order.");

	for (size_t t = 0; t < layer.transitions.size(); ++t)
	{
		if (layer.transitions[t].from == GraphDocument::kAnyState)
		{
			const std::string label = std::format("to {}##{}", layer.transitions[t].to, t);
			if (ImGui::Selectable(label.c_str()))
			{
				m_selection = { ESelection::TRANSITION, t };
			}
		}
	}
}

void OvEditor::Panels::AnimationGraphEditor::DrawTransition(size_t p_transition)
{
	auto& layer = m_document.layers[m_layer];
	auto& transition = layer.transitions[p_transition];
	ImGui::PushID("Transition");

	ImGui::Text("From %s to %s", transition.from == GraphDocument::kAnyState ? "any state" : transition.from.c_str(), transition.to.c_str());

	// The conditions, each in the form of its parameter's type
	ImGui::SeparatorText("Conditions (all hold)");
	std::optional<size_t> removed;
	for (size_t c = 0; c < transition.conditions.size(); ++c)
	{
		auto& condition = transition.conditions[c];
		ImGui::PushID(static_cast<int>(c));

		ImGui::SetNextItemWidth(110.0f * OVUI_SCALE);
		if (ImGui::BeginCombo("##Parameter", condition.parameter.c_str()))
		{
			for (const auto& parameter : m_document.parameters)
			{
				if (ImGui::Selectable(parameter.name.c_str(), parameter.name == condition.parameter) && parameter.name != condition.parameter)
				{
					condition = m_document.MakeCondition(parameter.name);
					Touch("Change a condition");
				}
			}
			ImGui::EndCombo();
		}

		const auto parameter = m_document.FindParameter(condition.parameter);
		const auto type = parameter ? std::optional(m_document.parameters[*parameter].type) : std::nullopt;

		ImGui::SameLine();
		if (type == EGraphParameterType::FLOAT)
		{
			static constexpr const char* kOperators[] = { ">", ">=", "<", "<=", "==", "!=" };
			ImGui::SetNextItemWidth(50.0f * OVUI_SCALE);
			if (ImGui::BeginCombo("##Op", condition.op.c_str()))
			{
				for (const char* op : kOperators)
				{
					if (ImGui::Selectable(op, condition.op == op))
					{
						condition.op = op;
						Touch("Change a condition");
					}
				}
				ImGui::EndCombo();
			}

			ImGui::SameLine();
			ImGui::SetNextItemWidth(70.0f * OVUI_SCALE);
			float value = condition.number.value_or(0.0f);
			if (ImGui::DragFloat("##Value", &value, 0.05f))
			{
				condition.number = value;
				condition.boolean.reset();
				Touch("Change a condition");
			}
		}
		else if (type == EGraphParameterType::BOOL)
		{
			// "!=" stays when given; a new condition compares with "=="
			bool notEqual = condition.op == "!=";
			ImGui::SetNextItemWidth(50.0f * OVUI_SCALE);
			if (ImGui::BeginCombo("##Op", notEqual ? "!=" : "=="))
			{
				if (ImGui::Selectable("==", !notEqual))
				{
					condition.op.clear();
					Touch("Change a condition");
				}
				if (ImGui::Selectable("!=", notEqual))
				{
					condition.op = "!=";
					Touch("Change a condition");
				}
				ImGui::EndCombo();
			}

			ImGui::SameLine();
			bool value = condition.boolean.value_or(true);
			if (ImGui::Checkbox("##Value", &value))
			{
				condition.boolean = value;
				condition.number.reset();
				Touch("Change a condition");
			}
		}
		else if (type == EGraphParameterType::TRIGGER)
		{
			ImGui::TextDisabled("is triggered");
		}
		else
		{
			ImGui::TextColored(kErrorColor, "no such parameter");
		}

		ImGui::SameLine();
		if (ImGui::SmallButton("x"))
		{
			removed = c;
		}

		ImGui::PopID();
	}

	if (removed)
	{
		transition.conditions.erase(transition.conditions.begin() + static_cast<std::ptrdiff_t>(*removed));
		Touch("Remove a condition");
	}

	ImGui::BeginDisabled(m_document.parameters.empty());
	if (ImGui::Button("Add Condition"))
	{
		transition.conditions.push_back(m_document.MakeCondition(m_document.parameters.front().name));
		Touch("Add a condition");
	}
	ImGui::EndDisabled();

	ImGui::SeparatorText("Timing");

	if (ImGui::DragFloat("Duration (s)", &transition.duration, 0.01f, 0.0f, 60.0f))
	{
		Touch("Change a transition's duration");
	}
	ImGui::SetItemTooltip("How long the fade from one state to the other takes");

	bool hasExitTime = transition.exitTime.has_value();
	if (ImGui::Checkbox("Exit Time", &hasExitTime))
	{
		transition.exitTime = hasExitTime ? std::optional<float>(1.0f) : std::nullopt;
		Touch("Change a transition's exit time");
	}
	ImGui::SetItemTooltip("Taken once the state has played this far (1: once through), and its conditions hold");

	if (transition.exitTime)
	{
		ImGui::SameLine();
		ImGui::SetNextItemWidth(90.0f * OVUI_SCALE);
		if (ImGui::DragFloat("##ExitTime", &*transition.exitTime, 0.01f, 0.0f, 1000.0f))
		{
			Touch("Change a transition's exit time");
		}
	}

	ImGui::SeparatorText("Order");
	ImGui::TextWrapped("The first transition that holds is taken.");
	if (ImGui::Button("Move Up") && m_document.MoveTransition(m_layer, p_transition, -1))
	{
		m_selection.index = p_transition - 1;
		Touch("Move a transition");
	}
	ImGui::SameLine();
	if (ImGui::Button("Move Down") && m_document.MoveTransition(m_layer, p_transition, 1))
	{
		m_selection.index = p_transition + 1;
		Touch("Move a transition");
	}
	ImGui::SameLine();
	if (ImGui::Button("Delete Transition"))
	{
		DeleteSelection();
	}

	ImGui::PopID();
}
