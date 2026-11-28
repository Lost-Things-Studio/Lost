/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <OvCore/Animation/AnimationGraph.h>
#include <OvMaths/FVector2.h>

namespace OvCore::Animation
{
	/**
	* An animation graph as the graph editor edits it (see Docs/Animation.md): the file's content, by names as the file
	* gives them, and where the editor draws each state.
	* It reads any JSON shaped like a graph, even one the engine refuses (a transition to a state that is gone, a name
	* given twice), so that an edit in progress can be undone, saved and read back. GraphDefinition::Parse on the text
	* it writes says what is wrong
	*/
	struct GraphDocument
	{
		/**
		* The name a transition from any state gives as its "from"
		*/
		static constexpr std::string_view kAnyState = "*";

		struct Parameter
		{
			std::string name;
			EGraphParameterType type = EGraphParameterType::FLOAT;
			float defaultValue = 0.0f; // 0 or 1 for a boolean
		};

		struct Motion
		{
			std::string clip;
			float position = 0.0f;
		};

		enum class EStateKind : uint8_t
		{
			EMPTY,
			CLIP,
			BLEND
		};

		struct State
		{
			std::string name;
			EStateKind kind = EStateKind::EMPTY;
			std::string clip; // A clip state's clip
			std::string blendParameter; // A blend's parameter
			std::vector<Motion> motions; // A blend's clips, in the file's order
			float speed = 1.0f;
			std::string speedParameter; // Empty: none
			bool loop = true;
			std::optional<OvMaths::FVector2> position; // Where the editor draws it; none: the editor places it
		};

		struct Condition
		{
			std::string parameter;
			std::string op; // ">", ">=", "<", "<=", "==" or "!=", empty when the file gives none
			std::optional<float> number; // The value, a number
			std::optional<bool> boolean; // The value, true or false
		};

		struct Transition
		{
			std::string from; // A state's name, or kAnyState
			std::string to;
			std::vector<Condition> conditions;
			float duration = 0.25f; // Seconds
			std::optional<float> exitTime; // In the state's normalized time
		};

		struct Layer
		{
			std::string name;
			float weight = 1.0f;
			std::string mask; // A bone; empty: every bone
			std::string defaultState; // Empty: the first state
			std::vector<State> states;
			std::vector<Transition> transitions;
			std::optional<OvMaths::FVector2> anyStatePosition; // Where the editor draws "Any State"
		};

		std::vector<Parameter> parameters;
		std::vector<Layer> layers;
		std::string model; // The model the editor lists the clips of, as an asset path; empty: none

		/**
		* Reads a graph file. False, with why, for text that is not JSON, a root that is not an object, or a version newer
		* than this engine reads; anything else is read as it is, members of the wrong type left at their defaults
		* @param p_text
		* @param p_document
		* @param p_error
		*/
		static bool Read(std::string_view p_text, GraphDocument& p_document, std::string& p_error);

		/**
		* Writes the graph file: the layout of Docs/Animation.md (a parameter, a state, a transition, a blend's clip per
		* line), the values that are their defaults left out, numbers as short as they read back the same, the version and
		* the editor's member always there. The same document gives the same text
		*/
		std::string Write() const;

		/**
		* The index of a state of a layer, if there is one of this name
		* @param p_layer
		* @param p_name
		*/
		std::optional<size_t> FindState(size_t p_layer, std::string_view p_name) const;

		/**
		* The index of a parameter, if there is one of this name
		* @param p_name
		*/
		std::optional<size_t> FindParameter(std::string_view p_name) const;

		/**
		* A name no state of the layer has: p_base, else p_base followed by a number
		* @param p_layer
		* @param p_base
		*/
		std::string MakeStateName(size_t p_layer, std::string_view p_base) const;

		/**
		* A name no parameter has: p_base, else p_base followed by a number
		* @param p_base
		*/
		std::string MakeParameterName(std::string_view p_base) const;

		/**
		* A name no layer has: p_base, else p_base followed by a number
		* @param p_base
		*/
		std::string MakeLayerName(std::string_view p_base) const;

		/**
		* Renames a state, and the transitions and the default that name it. False, changing nothing, for an empty name
		* or one another state of the layer has
		* @param p_layer
		* @param p_state
		* @param p_name
		*/
		bool RenameState(size_t p_layer, size_t p_state, const std::string& p_name);

		/**
		* Renames a parameter, and the conditions, blends and speeds that name it. False, changing nothing, for an empty
		* name or one another parameter has
		* @param p_parameter
		* @param p_name
		*/
		bool RenameParameter(size_t p_parameter, const std::string& p_name);

		/**
		* Renames a layer. False, changing nothing, for an empty name or one another layer has
		* @param p_layer
		* @param p_name
		*/
		bool RenameLayer(size_t p_layer, const std::string& p_name);

		/**
		* Removes a state, with the transitions from and to it. The layer's default goes back to the first state when it
		* was this one
		* @param p_layer
		* @param p_state
		*/
		void RemoveState(size_t p_layer, size_t p_state);

		/**
		* Removes a parameter, with the conditions on it; a blend or a speed that named it names nothing
		* @param p_parameter
		*/
		void RemoveParameter(size_t p_parameter);

		/**
		* Changes a parameter's type. Its default and the conditions on it take the type's form: a trigger has neither
		* default nor comparison, a boolean is compared with "== true", a number with "> 0"
		* @param p_parameter
		* @param p_type
		*/
		void SetParameterType(size_t p_parameter, EGraphParameterType p_type);

		/**
		* Moves a transition of a layer one place earlier (-1) or later (1): the first that holds is taken. False when it
		* cannot move that way
		* @param p_layer
		* @param p_transition
		* @param p_offset
		*/
		bool MoveTransition(size_t p_layer, size_t p_transition, int p_offset);

		/**
		* Adds a layer with one empty state, and returns its index
		*/
		size_t AddLayer();

		/**
		* Adds an empty state to a layer, under a name no state has, and returns its index
		* @param p_layer
		* @param p_position
		*/
		size_t AddState(size_t p_layer, std::optional<OvMaths::FVector2> p_position = std::nullopt);

		/**
		* Adds a transition between two states (p_from may be kAnyState), taken once the state has played through (exit
		* time 1) until conditions are given, and returns its index
		* @param p_layer
		* @param p_from
		* @param p_to
		*/
		size_t AddTransition(size_t p_layer, const std::string& p_from, const std::string& p_to);

		/**
		* Adds a parameter of a type, under a name no parameter has, and returns its index
		* @param p_type
		*/
		size_t AddParameter(EGraphParameterType p_type);

		/**
		* A condition on a parameter, in the form of its type (see SetParameterType)
		* @param p_parameter
		*/
		Condition MakeCondition(const std::string& p_parameter) const;
	};
}
