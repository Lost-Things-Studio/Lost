/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

#include <OvCore/Animation/GraphDocument.h>
#include <OvCore/Helpers/AssetFormat.h>
#include <OvTools/Utils/Json.h>

namespace
{
	using OvCore::Animation::EGraphParameterType;
	using OvCore::Animation::GraphDocument;
	namespace Json = OvTools::Utils::Json;

	constexpr float kDefaultDuration = 0.25f;

	// Reading: a member of the wrong type reads as missing

	const std::string* StringAt(const Json::Value& p_object, std::string_view p_name)
	{
		const Json::Value* value = p_object.Find(p_name);
		return value ? value->AsString() : nullptr;
	}

	std::string StringOr(const Json::Value& p_object, std::string_view p_name, std::string p_default = {})
	{
		const std::string* text = StringAt(p_object, p_name);
		return text ? *text : std::move(p_default);
	}

	std::optional<float> NumberAt(const Json::Value& p_object, std::string_view p_name)
	{
		const Json::Value* value = p_object.Find(p_name);
		const double* number = value ? value->AsNumber() : nullptr;
		return number ? std::optional<float>(static_cast<float>(*number)) : std::nullopt;
	}

	std::optional<bool> BoolAt(const Json::Value& p_object, std::string_view p_name)
	{
		const Json::Value* value = p_object.Find(p_name);
		const bool* boolean = value ? value->AsBool() : nullptr;
		return boolean ? std::optional<bool>(*boolean) : std::nullopt;
	}

	const Json::Array& ArrayAt(const Json::Value& p_object, std::string_view p_name)
	{
		static const Json::Array none;
		const Json::Value* value = p_object.Find(p_name);
		const Json::Array* array = value ? value->AsArray() : nullptr;
		return array ? *array : none;
	}

	std::optional<OvMaths::FVector2> PositionOf(const Json::Value& p_value)
	{
		const Json::Array* array = p_value.AsArray();
		if (!array || array->size() != 2 || !(*array)[0].AsNumber() || !(*array)[1].AsNumber())
		{
			return std::nullopt;
		}

		return OvMaths::FVector2(static_cast<float>(*(*array)[0].AsNumber()), static_cast<float>(*(*array)[1].AsNumber()));
	}

	GraphDocument::State ReadState(const Json::Value& p_value)
	{
		GraphDocument::State state;
		state.name = StringOr(p_value, "name");

		if (const std::string* clip = StringAt(p_value, "clip"))
		{
			state.kind = GraphDocument::EStateKind::CLIP;
			state.clip = *clip;
		}
		else if (const Json::Value* blend = p_value.Find("blend"); blend && blend->IsObject())
		{
			state.kind = GraphDocument::EStateKind::BLEND;
			state.blendParameter = StringOr(*blend, "parameter");
			for (const auto& motion : ArrayAt(*blend, "motions"))
			{
				state.motions.push_back({ StringOr(motion, "clip"), NumberAt(motion, "position").value_or(0.0f) });
			}
		}

		state.speed = NumberAt(p_value, "speed").value_or(1.0f);
		state.speedParameter = StringOr(p_value, "speedParameter");
		state.loop = BoolAt(p_value, "loop").value_or(true);
		return state;
	}

	GraphDocument::Transition ReadTransition(const Json::Value& p_value)
	{
		GraphDocument::Transition transition;
		transition.from = StringOr(p_value, "from");
		transition.to = StringOr(p_value, "to");

		for (const auto& condition : ArrayAt(p_value, "conditions"))
		{
			transition.conditions.push_back({
				StringOr(condition, "parameter"),
				StringOr(condition, "op"),
				NumberAt(condition, "value"),
				BoolAt(condition, "value")
			});
		}

		transition.duration = NumberAt(p_value, "duration").value_or(kDefaultDuration);
		transition.exitTime = NumberAt(p_value, "exitTime");
		return transition;
	}

	// Writing

	std::string Quote(std::string_view p_text)
	{
		std::string out = "\"";
		for (const char character : p_text)
		{
			switch (character)
			{
			case '"': out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\b': out += "\\b"; break;
			case '\f': out += "\\f"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (static_cast<unsigned char>(character) < 0x20)
				{
					out += std::format("\\u{:04x}", static_cast<unsigned int>(static_cast<unsigned char>(character)));
				}
				else
				{
					out += character;
				}
			}
		}
		return out + "\"";
	}

	// The shortest text a float reads back from: 0.15, not the double it widens to
	std::string Number(float p_value)
	{
		if (!std::isfinite(p_value) || p_value == 0.0f)
		{
			return "0";
		}

		char buffer[32];
		const auto result = std::to_chars(buffer, buffer + sizeof(buffer), p_value);
		return std::string(buffer, result.ptr);
	}

	std::string Bool(bool p_value)
	{
		return p_value ? "true" : "false";
	}

	std::string TypeName(EGraphParameterType p_type)
	{
		switch (p_type)
		{
		case EGraphParameterType::BOOL: return "bool";
		case EGraphParameterType::TRIGGER: return "trigger";
		default: return "float";
		}
	}

	std::string WriteParameter(const GraphDocument::Parameter& p_parameter)
	{
		std::string out = std::format("{{ \"name\": {}, \"type\": {}", Quote(p_parameter.name), Quote(TypeName(p_parameter.type)));
		if (p_parameter.type == EGraphParameterType::FLOAT)
		{
			out += ", \"default\": " + Number(p_parameter.defaultValue);
		}
		else if (p_parameter.type == EGraphParameterType::BOOL)
		{
			out += ", \"default\": " + Bool(p_parameter.defaultValue != 0.0f);
		}
		return out + " }";
	}

	// A state on a line, a blend's clips each on a line of their own
	std::string WriteState(const GraphDocument::State& p_state, const std::string& p_indent)
	{
		std::string out = "{ \"name\": " + Quote(p_state.name);

		if (p_state.kind == GraphDocument::EStateKind::CLIP)
		{
			out += ", \"clip\": " + Quote(p_state.clip);
		}
		else if (p_state.kind == GraphDocument::EStateKind::BLEND)
		{
			out += ", \"blend\": { \"parameter\": " + Quote(p_state.blendParameter) + ", \"motions\": [";
			if (p_state.motions.empty())
			{
				out += "] }";
			}
			else
			{
				for (size_t i = 0; i < p_state.motions.size(); ++i)
				{
					const auto& motion = p_state.motions[i];
					out += std::format("\n{}\t{{ \"clip\": {}, \"position\": {} }}{}", p_indent, Quote(motion.clip), Number(motion.position), i + 1 < p_state.motions.size() ? "," : "");
				}
				out += "\n" + p_indent + "] }";
			}
		}

		if (p_state.speed != 1.0f)
		{
			out += ", \"speed\": " + Number(p_state.speed);
		}

		if (!p_state.speedParameter.empty())
		{
			out += ", \"speedParameter\": " + Quote(p_state.speedParameter);
		}

		if (!p_state.loop)
		{
			out += ", \"loop\": false";
		}

		return out + " }";
	}

	std::string WriteCondition(const GraphDocument::Condition& p_condition)
	{
		std::string out = "{ \"parameter\": " + Quote(p_condition.parameter);
		if (!p_condition.op.empty())
		{
			out += ", \"op\": " + Quote(p_condition.op);
		}

		if (p_condition.number)
		{
			out += ", \"value\": " + Number(*p_condition.number);
		}
		else if (p_condition.boolean)
		{
			out += ", \"value\": " + Bool(*p_condition.boolean);
		}
		return out + " }";
	}

	std::string WriteTransition(const GraphDocument::Transition& p_transition)
	{
		std::string out = std::format("{{ \"from\": {}, \"to\": {}", Quote(p_transition.from), Quote(p_transition.to));

		if (!p_transition.conditions.empty())
		{
			out += ", \"conditions\": [ ";
			for (size_t i = 0; i < p_transition.conditions.size(); ++i)
			{
				out += (i > 0 ? ", " : "") + WriteCondition(p_transition.conditions[i]);
			}
			out += " ]";
		}

		if (p_transition.exitTime)
		{
			out += ", \"exitTime\": " + Number(*p_transition.exitTime);
		}

		if (p_transition.duration != kDefaultDuration)
		{
			out += ", \"duration\": " + Number(p_transition.duration);
		}

		return out + " }";
	}

	// Where the editor draws the states: whole units, so that a position reads back as it was written
	std::string WritePosition(const OvMaths::FVector2& p_position)
	{
		return std::format("[ {}, {} ]", std::lround(p_position.x), std::lround(p_position.y));
	}

	template<typename Items, typename Name>
	std::string MakeName(const Items& p_items, std::string_view p_base, Name p_name)
	{
		const auto taken = [&](const std::string& p_candidate)
		{
			return std::any_of(p_items.begin(), p_items.end(), [&](const auto& p_item) { return p_name(p_item) == p_candidate; });
		};

		std::string candidate(p_base);
		for (int number = 2; taken(candidate); ++number)
		{
			candidate = std::format("{} {}", p_base, number);
		}
		return candidate;
	}
}

bool OvCore::Animation::GraphDocument::Read(std::string_view p_text, GraphDocument& p_document, std::string& p_error)
{
	p_document = {};

	std::string parseError;
	const auto root = Json::Parse(p_text, parseError, 32);
	if (!root)
	{
		p_error = parseError;
		return false;
	}

	if (!root->IsObject())
	{
		p_error = "a graph is a JSON object";
		return false;
	}

	if (const auto version = NumberAt(*root, "version"); version && *version > static_cast<float>(Helpers::AssetFormat::kAnimationGraphVersion))
	{
		p_error = std::format("version: {:g} is newer than this engine reads (version {} at most)", *version, Helpers::AssetFormat::kAnimationGraphVersion);
		return false;
	}

	for (const auto& value : ArrayAt(*root, "parameters"))
	{
		Parameter parameter;
		parameter.name = StringOr(value, "name");

		const std::string type = StringOr(value, "type");
		parameter.type = type == "bool" ? EGraphParameterType::BOOL : type == "trigger" ? EGraphParameterType::TRIGGER : EGraphParameterType::FLOAT;

		if (const auto number = NumberAt(value, "default"))
		{
			parameter.defaultValue = *number;
		}
		else if (const auto boolean = BoolAt(value, "default"))
		{
			parameter.defaultValue = *boolean ? 1.0f : 0.0f;
		}

		p_document.parameters.push_back(std::move(parameter));
	}

	for (const auto& value : ArrayAt(*root, "layers"))
	{
		Layer layer;
		layer.name = StringOr(value, "name");
		layer.weight = NumberAt(value, "weight").value_or(1.0f);
		layer.mask = StringOr(value, "mask");
		layer.defaultState = StringOr(value, "default");

		for (const auto& state : ArrayAt(value, "states"))
		{
			layer.states.push_back(ReadState(state));
		}

		for (const auto& transition : ArrayAt(value, "transitions"))
		{
			layer.transitions.push_back(ReadTransition(transition));
		}

		p_document.layers.push_back(std::move(layer));
	}

	// The editor's own member: the model the clips come from, and where each layer's states are drawn
	if (const Json::Value* editor = root->Find("editor"); editor && editor->IsObject())
	{
		p_document.model = StringOr(*editor, "model");

		if (const Json::Value* layers = editor->Find("layers"); layers && layers->IsObject())
		{
			for (const auto& [layerName, positions] : *layers->AsObject())
			{
				const auto layer = std::find_if(p_document.layers.begin(), p_document.layers.end(), [&](const Layer& p_layer) { return p_layer.name == layerName; });
				const Json::Object* members = positions.AsObject();
				if (layer == p_document.layers.end() || !members)
				{
					continue;
				}

				for (const auto& [stateName, position] : *members)
				{
					if (stateName == kAnyState)
					{
						layer->anyStatePosition = PositionOf(position);
					}
					else if (auto state = std::find_if(layer->states.begin(), layer->states.end(), [&](const State& p_state) { return p_state.name == stateName; }); state != layer->states.end())
					{
						state->position = PositionOf(position);
					}
				}
			}
		}
	}

	return true;
}

std::string OvCore::Animation::GraphDocument::Write() const
{
	std::string out = std::format("{{\n\t\"version\": {},\n\t\"parameters\": [", Helpers::AssetFormat::kAnimationGraphVersion);

	for (size_t i = 0; i < parameters.size(); ++i)
	{
		out += std::format("\n\t\t{}{}", WriteParameter(parameters[i]), i + 1 < parameters.size() ? "," : "");
	}
	out += parameters.empty() ? "],\n" : "\n\t],\n";

	out += "\t\"layers\": [";
	for (size_t l = 0; l < layers.size(); ++l)
	{
		const auto& layer = layers[l];
		out += "\n\t\t{\n\t\t\t\"name\": " + Quote(layer.name) + ",\n";

		if (layer.weight != 1.0f)
		{
			out += "\t\t\t\"weight\": " + Number(layer.weight) + ",\n";
		}

		if (!layer.mask.empty())
		{
			out += "\t\t\t\"mask\": " + Quote(layer.mask) + ",\n";
		}

		if (!layer.defaultState.empty())
		{
			out += "\t\t\t\"default\": " + Quote(layer.defaultState) + ",\n";
		}

		out += "\t\t\t\"states\": [";
		for (size_t s = 0; s < layer.states.size(); ++s)
		{
			out += "\n\t\t\t\t" + WriteState(layer.states[s], "\t\t\t\t") + (s + 1 < layer.states.size() ? "," : "");
		}
		out += layer.states.empty() ? "]" : "\n\t\t\t]";

		if (!layer.transitions.empty())
		{
			out += ",\n\t\t\t\"transitions\": [";
			for (size_t t = 0; t < layer.transitions.size(); ++t)
			{
				out += "\n\t\t\t\t" + WriteTransition(layer.transitions[t]) + (t + 1 < layer.transitions.size() ? "," : "");
			}
			out += "\n\t\t\t]";
		}

		out += std::string("\n\t\t}") + (l + 1 < layers.size() ? "," : "");
	}
	out += layers.empty() ? "],\n" : "\n\t],\n";

	// The editor's member: the clips' model, and each layer's positions, "Any State" first, then the states in order
	out += "\t\"editor\": {";
	std::vector<std::string> editor;
	if (!model.empty())
	{
		editor.push_back("\n\t\t\"model\": " + Quote(model));
	}

	std::vector<std::string> layerPositions;
	for (const auto& layer : layers)
	{
		std::vector<std::string> positions;
		if (layer.anyStatePosition)
		{
			positions.push_back(Quote(kAnyState) + ": " + WritePosition(*layer.anyStatePosition));
		}

		for (const auto& state : layer.states)
		{
			if (state.position)
			{
				positions.push_back(Quote(state.name) + ": " + WritePosition(*state.position));
			}
		}

		if (!positions.empty())
		{
			std::string line = "\n\t\t\t" + Quote(layer.name) + ": { ";
			for (size_t i = 0; i < positions.size(); ++i)
			{
				line += (i > 0 ? ", " : "") + positions[i];
			}
			layerPositions.push_back(line + " }");
		}
	}

	if (!layerPositions.empty())
	{
		std::string block = "\n\t\t\"layers\": {";
		for (size_t i = 0; i < layerPositions.size(); ++i)
		{
			block += layerPositions[i] + (i + 1 < layerPositions.size() ? "," : "");
		}
		editor.push_back(block + "\n\t\t}");
	}

	for (size_t i = 0; i < editor.size(); ++i)
	{
		out += editor[i] + (i + 1 < editor.size() ? "," : "");
	}
	out += editor.empty() ? "}\n" : "\n\t}\n";

	return out + "}\n";
}

std::optional<size_t> OvCore::Animation::GraphDocument::FindState(size_t p_layer, std::string_view p_name) const
{
	if (p_layer >= layers.size())
	{
		return std::nullopt;
	}

	const auto& states = layers[p_layer].states;
	const auto found = std::find_if(states.begin(), states.end(), [&](const State& p_state) { return p_state.name == p_name; });
	return found != states.end() ? std::optional<size_t>(static_cast<size_t>(found - states.begin())) : std::nullopt;
}

std::optional<size_t> OvCore::Animation::GraphDocument::FindParameter(std::string_view p_name) const
{
	const auto found = std::find_if(parameters.begin(), parameters.end(), [&](const Parameter& p_parameter) { return p_parameter.name == p_name; });
	return found != parameters.end() ? std::optional<size_t>(static_cast<size_t>(found - parameters.begin())) : std::nullopt;
}

std::string OvCore::Animation::GraphDocument::MakeStateName(size_t p_layer, std::string_view p_base) const
{
	static const std::vector<State> none;
	return MakeName(p_layer < layers.size() ? layers[p_layer].states : none, p_base, [](const State& p_state) { return p_state.name; });
}

std::string OvCore::Animation::GraphDocument::MakeParameterName(std::string_view p_base) const
{
	return MakeName(parameters, p_base, [](const Parameter& p_parameter) { return p_parameter.name; });
}

std::string OvCore::Animation::GraphDocument::MakeLayerName(std::string_view p_base) const
{
	return MakeName(layers, p_base, [](const Layer& p_layer) { return p_layer.name; });
}

bool OvCore::Animation::GraphDocument::RenameState(size_t p_layer, size_t p_state, const std::string& p_name)
{
	if (p_layer >= layers.size() || p_state >= layers[p_layer].states.size() || p_name.empty())
	{
		return false;
	}

	auto& layer = layers[p_layer];
	const std::string previous = layer.states[p_state].name;
	if (previous == p_name)
	{
		return true;
	}

	if (FindState(p_layer, p_name))
	{
		return false;
	}

	layer.states[p_state].name = p_name;
	for (auto& transition : layer.transitions)
	{
		if (transition.from == previous)
		{
			transition.from = p_name;
		}

		if (transition.to == previous)
		{
			transition.to = p_name;
		}
	}

	if (layer.defaultState == previous)
	{
		layer.defaultState = p_name;
	}

	return true;
}

bool OvCore::Animation::GraphDocument::RenameParameter(size_t p_parameter, const std::string& p_name)
{
	if (p_parameter >= parameters.size() || p_name.empty())
	{
		return false;
	}

	const std::string previous = parameters[p_parameter].name;
	if (previous == p_name)
	{
		return true;
	}

	if (FindParameter(p_name))
	{
		return false;
	}

	parameters[p_parameter].name = p_name;
	for (auto& layer : layers)
	{
		for (auto& state : layer.states)
		{
			if (state.blendParameter == previous)
			{
				state.blendParameter = p_name;
			}

			if (state.speedParameter == previous)
			{
				state.speedParameter = p_name;
			}
		}

		for (auto& transition : layer.transitions)
		{
			for (auto& condition : transition.conditions)
			{
				if (condition.parameter == previous)
				{
					condition.parameter = p_name;
				}
			}
		}
	}

	return true;
}

bool OvCore::Animation::GraphDocument::RenameLayer(size_t p_layer, const std::string& p_name)
{
	if (p_layer >= layers.size() || p_name.empty())
	{
		return false;
	}

	if (layers[p_layer].name == p_name)
	{
		return true;
	}

	if (std::any_of(layers.begin(), layers.end(), [&](const Layer& p_other) { return p_other.name == p_name; }))
	{
		return false;
	}

	layers[p_layer].name = p_name;
	return true;
}

void OvCore::Animation::GraphDocument::RemoveState(size_t p_layer, size_t p_state)
{
	if (p_layer >= layers.size() || p_state >= layers[p_layer].states.size())
	{
		return;
	}

	auto& layer = layers[p_layer];
	const std::string name = layer.states[p_state].name;
	layer.states.erase(layer.states.begin() + static_cast<std::ptrdiff_t>(p_state));
	std::erase_if(layer.transitions, [&](const Transition& p_transition) { return p_transition.from == name || p_transition.to == name; });

	if (layer.defaultState == name)
	{
		layer.defaultState.clear();
	}
}

void OvCore::Animation::GraphDocument::RemoveParameter(size_t p_parameter)
{
	if (p_parameter >= parameters.size())
	{
		return;
	}

	const std::string name = parameters[p_parameter].name;
	parameters.erase(parameters.begin() + static_cast<std::ptrdiff_t>(p_parameter));

	for (auto& layer : layers)
	{
		for (auto& state : layer.states)
		{
			if (state.blendParameter == name)
			{
				state.blendParameter.clear();
			}

			if (state.speedParameter == name)
			{
				state.speedParameter.clear();
			}
		}

		for (auto& transition : layer.transitions)
		{
			std::erase_if(transition.conditions, [&](const Condition& p_condition) { return p_condition.parameter == name; });
		}
	}
}

void OvCore::Animation::GraphDocument::SetParameterType(size_t p_parameter, EGraphParameterType p_type)
{
	if (p_parameter >= parameters.size())
	{
		return;
	}

	auto& parameter = parameters[p_parameter];
	parameter.type = p_type;
	if (p_type == EGraphParameterType::TRIGGER)
	{
		parameter.defaultValue = 0.0f;
	}
	else if (p_type == EGraphParameterType::BOOL)
	{
		parameter.defaultValue = parameter.defaultValue != 0.0f ? 1.0f : 0.0f;
	}

	for (auto& layer : layers)
	{
		for (auto& transition : layer.transitions)
		{
			for (auto& condition : transition.conditions)
			{
				if (condition.parameter == parameter.name)
				{
					condition = MakeCondition(parameter.name);
				}
			}
		}
	}
}

bool OvCore::Animation::GraphDocument::MoveTransition(size_t p_layer, size_t p_transition, int p_offset)
{
	if (p_layer >= layers.size())
	{
		return false;
	}

	auto& transitions = layers[p_layer].transitions;
	const auto target = static_cast<std::ptrdiff_t>(p_transition) + p_offset;
	if (p_transition >= transitions.size() || target < 0 || target >= static_cast<std::ptrdiff_t>(transitions.size()))
	{
		return false;
	}

	std::swap(transitions[p_transition], transitions[static_cast<size_t>(target)]);
	return true;
}

size_t OvCore::Animation::GraphDocument::AddLayer()
{
	Layer layer;
	layer.name = MakeLayerName("Layer");
	layer.states.emplace_back().name = "Idle";
	layers.push_back(std::move(layer));
	return layers.size() - 1;
}

size_t OvCore::Animation::GraphDocument::AddState(size_t p_layer, std::optional<OvMaths::FVector2> p_position)
{
	State state;
	state.name = MakeStateName(p_layer, "State");
	state.position = p_position;
	layers[p_layer].states.push_back(std::move(state));
	return layers[p_layer].states.size() - 1;
}

size_t OvCore::Animation::GraphDocument::AddTransition(size_t p_layer, const std::string& p_from, const std::string& p_to)
{
	Transition transition;
	transition.from = p_from;
	transition.to = p_to;
	transition.exitTime = 1.0f;
	layers[p_layer].transitions.push_back(std::move(transition));
	return layers[p_layer].transitions.size() - 1;
}

size_t OvCore::Animation::GraphDocument::AddParameter(EGraphParameterType p_type)
{
	const std::string_view base = p_type == EGraphParameterType::BOOL ? "Bool" : p_type == EGraphParameterType::TRIGGER ? "Trigger" : "Float";
	parameters.push_back({ MakeParameterName(base), p_type, 0.0f });
	return parameters.size() - 1;
}

OvCore::Animation::GraphDocument::Condition OvCore::Animation::GraphDocument::MakeCondition(const std::string& p_parameter) const
{
	Condition condition;
	condition.parameter = p_parameter;

	if (const auto index = FindParameter(p_parameter))
	{
		switch (parameters[*index].type)
		{
		case EGraphParameterType::FLOAT:
			condition.op = ">";
			condition.number = 0.0f;
			break;

		case EGraphParameterType::BOOL:
			condition.boolean = true;
			break;

		case EGraphParameterType::TRIGGER:
			break;
		}
	}

	return condition;
}
