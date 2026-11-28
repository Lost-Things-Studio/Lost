/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include <OvCore/Animation/GraphDocument.h>
#include <OvTests/TestUtils.h>

using OvCore::Animation::EGraphParameterType;
using OvCore::Animation::GraphDefinition;
using OvCore::Animation::GraphDocument;

namespace
{
	// The example of Docs/Animation.md
	constexpr const char* kDocumented = R"({
		"version": 1,
		"parameters": [
			{ "name": "Speed", "type": "float", "default": 0 },
			{ "name": "Grounded", "type": "bool", "default": true },
			{ "name": "Attack", "type": "trigger" }
		],
		"layers": [
			{
				"name": "Base",
				"states": [
					{ "name": "Locomotion", "blend": { "parameter": "Speed", "motions": [
						{ "clip": "Idle", "position": 0 },
						{ "clip": "Walk", "position": 1.5 },
						{ "clip": "Run", "position": 5 }
					] } },
					{ "name": "Fall", "clip": "Fall" },
					{ "name": "Land", "clip": "Land", "loop": false }
				],
				"transitions": [
					{ "from": "Locomotion", "to": "Fall", "conditions": [ { "parameter": "Grounded", "value": false } ], "duration": 0.15 },
					{ "from": "Fall", "to": "Land", "conditions": [ { "parameter": "Grounded" } ], "duration": 0.05 },
					{ "from": "Land", "to": "Locomotion", "exitTime": 0.8, "duration": 0.2 }
				]
			},
			{
				"name": "UpperBody",
				"mask": "spine_02",
				"states": [
					{ "name": "Rest" },
					{ "name": "Slash", "clip": "Slash", "loop": false, "speed": 1.2 }
				],
				"transitions": [
					{ "from": "*", "to": "Slash", "conditions": [ { "parameter": "Attack" } ], "duration": 0.1 },
					{ "from": "Slash", "to": "Rest", "exitTime": 1, "duration": 0.25 }
				]
			}
		]
	})";

	std::string ReadFile(const std::filesystem::path& p_path)
	{
		std::ifstream file(p_path, std::ios::binary);
		std::stringstream text;
		text << file.rdbuf();
		return text.str();
	}

	GraphDocument Read(std::string_view p_text)
	{
		GraphDocument document;
		std::string error;
		REQUIRE_MESSAGE(GraphDocument::Read(p_text, document, error), error);
		return document;
	}

	GraphDefinition Parse(std::string_view p_text)
	{
		GraphDefinition definition;
		const auto error = GraphDefinition::Parse(p_text, definition);
		REQUIRE_MESSAGE(!error, error.value_or(""));
		return definition;
	}

	std::string Refusal(std::string_view p_text)
	{
		GraphDefinition definition;
		return GraphDefinition::Parse(p_text, definition).value_or("");
	}

	// What the engine plays: two graphs that read the same, field by field
	void CheckSame(const GraphDefinition& p_left, const GraphDefinition& p_right)
	{
		REQUIRE(p_left.parameters.size() == p_right.parameters.size());
		for (size_t i = 0; i < p_left.parameters.size(); ++i)
		{
			CHECK(p_left.parameters[i].name == p_right.parameters[i].name);
			CHECK(p_left.parameters[i].type == p_right.parameters[i].type);
			CHECK(p_left.parameters[i].defaultValue == p_right.parameters[i].defaultValue);
		}

		CHECK(p_left.clips == p_right.clips);

		REQUIRE(p_left.layers.size() == p_right.layers.size());
		for (size_t l = 0; l < p_left.layers.size(); ++l)
		{
			const auto& left = p_left.layers[l];
			const auto& right = p_right.layers[l];
			CHECK(left.name == right.name);
			CHECK(left.weight == right.weight);
			CHECK(left.mask == right.mask);
			CHECK(left.defaultState == right.defaultState);

			REQUIRE(left.states.size() == right.states.size());
			for (size_t s = 0; s < left.states.size(); ++s)
			{
				const auto& a = left.states[s];
				const auto& b = right.states[s];
				CHECK(a.name == b.name);
				CHECK(a.blendParameter == b.blendParameter);
				CHECK(a.speed == b.speed);
				CHECK(a.speedParameter == b.speedParameter);
				CHECK(a.loop == b.loop);
				REQUIRE(a.motions.size() == b.motions.size());
				for (size_t m = 0; m < a.motions.size(); ++m)
				{
					CHECK(a.motions[m].clip == b.motions[m].clip);
					CHECK(a.motions[m].position == b.motions[m].position);
				}
			}

			REQUIRE(left.transitions.size() == right.transitions.size());
			for (size_t t = 0; t < left.transitions.size(); ++t)
			{
				const auto& a = left.transitions[t];
				const auto& b = right.transitions[t];
				CHECK(a.from == b.from);
				CHECK(a.to == b.to);
				CHECK(a.duration == b.duration);
				CHECK(a.exitTime == b.exitTime);
				REQUIRE(a.conditions.size() == b.conditions.size());
				for (size_t c = 0; c < a.conditions.size(); ++c)
				{
					CHECK(a.conditions[c].parameter == b.conditions[c].parameter);
					CHECK(a.conditions[c].op == b.conditions[c].op);
					CHECK(a.conditions[c].value == b.conditions[c].value);
				}
			}
		}
	}

	GraphDocument Small()
	{
		return Read(R"({
			"parameters": [ { "name": "Speed", "type": "float", "default": 0 }, { "name": "Go", "type": "trigger" } ],
			"layers": [ {
				"name": "Base",
				"default": "Idle",
				"states": [
					{ "name": "Idle", "clip": "idle", "speedParameter": "Speed" },
					{ "name": "Move", "blend": { "parameter": "Speed", "motions": [ { "clip": "walk", "position": 1 } ] } },
					{ "name": "Jump", "clip": "jump", "loop": false }
				],
				"transitions": [
					{ "from": "Idle", "to": "Move", "conditions": [ { "parameter": "Speed", "op": ">", "value": 0.5 } ] },
					{ "from": "Move", "to": "Idle", "conditions": [ { "parameter": "Speed", "op": "<=", "value": 0.5 } ] },
					{ "from": "*", "to": "Jump", "conditions": [ { "parameter": "Go" } ], "duration": 0.1 },
					{ "from": "Jump", "to": "Idle", "exitTime": 1 }
				]
			} ]
		})");
	}
}

TEST_SUITE("Animation graph document")
{
	TEST_CASE("each graph is written back to what the engine reads, and written the same again")
	{
		const auto checks = OvTests::FindEngineResources().parent_path().parent_path() / "Tests" / "GameChecks" / "Assets";
		const std::vector<std::pair<std::string, std::string>> graphs = {
			{ "documented", kDocumented },
			{ "Mannequin", ReadFile(checks / "Animations" / "Mannequin.loanim") },
			{ "UnknownClip", ReadFile(checks / "Animations" / "UnknownClip.loanim") },
			{ "Legacy", ReadFile(checks / "Legacy" / "Legacy.ovanim") }
		};

		for (const auto& [name, text] : graphs)
		{
			CAPTURE(name);
			REQUIRE_FALSE(text.empty());
			const std::string written = Read(text).Write();
			CheckSame(Parse(text), Parse(written));
			CHECK(Read(written).Write() == written);
		}
	}

	TEST_CASE("a graph is written in the documented layout, short, its defaults left out")
	{
		const std::string written = Read(kDocumented).Write();

		// Line by line as in Docs/Animation.md
		CHECK(written.starts_with("{\n\t\"version\": 1,\n\t\"parameters\": [\n\t\t{ \"name\": \"Speed\", \"type\": \"float\", \"default\": 0 },\n"));
		CHECK(written.find("\t\t\t\t{ \"name\": \"Locomotion\", \"blend\": { \"parameter\": \"Speed\", \"motions\": [\n\t\t\t\t\t{ \"clip\": \"Idle\", \"position\": 0 },\n") != std::string::npos);
		CHECK(written.find("{ \"name\": \"Slash\", \"clip\": \"Slash\", \"speed\": 1.2, \"loop\": false }") != std::string::npos);
		CHECK(written.find("{ \"from\": \"Locomotion\", \"to\": \"Fall\", \"conditions\": [ { \"parameter\": \"Grounded\", \"value\": false } ], \"duration\": 0.15 }") != std::string::npos);

		// The numbers as short as they read back the same; a duration of 0.25, a weight and a speed of 1, a state that
		// loops are the defaults
		CHECK(written.find("0.15000") == std::string::npos);
		CHECK(written.find("{ \"from\": \"Slash\", \"to\": \"Rest\", \"exitTime\": 1 }") != std::string::npos);
		CHECK(written.find("\"weight\"") == std::string::npos);
		CHECK(written.find("\"loop\": true") == std::string::npos);
		CHECK(written.ends_with("\t\"editor\": {}\n}\n"));
	}

	TEST_CASE("the editor's member keeps where the states are drawn and the clips' model")
	{
		GraphDocument document = Read(kDocumented);
		document.model = "Models/Hero.fbx";
		document.layers[0].states[1].position = OvMaths::FVector2(240.4f, -60.6f);
		document.layers[0].anyStatePosition = OvMaths::FVector2(0.0f, -120.0f);
		document.layers[1].states[0].position = OvMaths::FVector2(10.0f, 20.0f);

		const std::string written = document.Write();
		CHECK(written.find("\t\"editor\": {\n\t\t\"model\": \"Models/Hero.fbx\",\n\t\t\"layers\": {\n\t\t\t\"Base\": { \"*\": [ 0, -120 ], \"Fall\": [ 240, -61 ] },\n\t\t\t\"UpperBody\": { \"Rest\": [ 10, 20 ] }\n\t\t}\n\t}\n}\n") != std::string::npos);

		// The engine leaves the member alone
		CheckSame(Parse(kDocumented), Parse(written));

		const GraphDocument read = Read(written);
		CHECK(read.model == "Models/Hero.fbx");
		REQUIRE(read.layers[0].states[1].position.has_value());
		CHECK(read.layers[0].states[1].position->x == 240.0f);
		CHECK(read.layers[0].states[1].position->y == -61.0f);
		CHECK_FALSE(read.layers[0].states[0].position.has_value());
		REQUIRE(read.layers[0].anyStatePosition.has_value());
		CHECK(read.layers[0].anyStatePosition->y == -120.0f);
		CHECK(read.Write() == written);
	}

	TEST_CASE("a graph the engine refuses is read as it is, and the engine says what is wrong")
	{
		const GraphDocument document = Read(R"({
			"layers": [ {
				"name": "Base",
				"weight": "heavy",
				"states": [ { "name": "Idle" }, { "name": "Idle" } ],
				"transitions": [ { "from": "Idle", "to": "Gone", "exitTime": 1 } ]
			} ]
		})");

		REQUIRE(document.layers.size() == 1);
		CHECK(document.layers[0].weight == 1.0f);
		CHECK(document.layers[0].states.size() == 2);
		CHECK(document.layers[0].transitions[0].to == "Gone");
		CHECK(Refusal(document.Write()) == "layers[0].states[1].name: a state 'Idle' is already in this layer");

		GraphDocument fixed = document;
		fixed.RenameState(0, 1, "Run");
		CHECK(Refusal(fixed.Write()) == "layers[0].transitions[0].to: no state 'Gone' in this layer");

		GraphDocument refused;
		std::string error;
		CHECK_FALSE(GraphDocument::Read("{ \"layers\": [", refused, error));
		CHECK_FALSE(error.empty());
		CHECK_FALSE(GraphDocument::Read("[]", refused, error));
		CHECK(error == "a graph is a JSON object");
		CHECK_FALSE(GraphDocument::Read("{ \"version\": 2, \"layers\": [] }", refused, error));
		CHECK(error == "version: 2 is newer than this engine reads (version 1 at most)");
	}

	TEST_CASE("renaming a state, a parameter or a layer carries the name everywhere it is used")
	{
		GraphDocument document = Small();

		REQUIRE(document.RenameState(0, 0, "Rest"));
		const auto& layer = document.layers[0];
		CHECK(layer.defaultState == "Rest");
		CHECK(layer.transitions[0].from == "Rest");
		CHECK(layer.transitions[1].to == "Rest");
		CHECK(layer.transitions[3].to == "Rest");
		CHECK_FALSE(document.RenameState(0, 0, "Move"));
		CHECK_FALSE(document.RenameState(0, 0, ""));
		CHECK(document.layers[0].states[0].name == "Rest");

		REQUIRE(document.RenameParameter(0, "Velocity"));
		CHECK(layer.states[0].speedParameter == "Velocity");
		CHECK(layer.states[1].blendParameter == "Velocity");
		CHECK(layer.transitions[0].conditions[0].parameter == "Velocity");
		CHECK_FALSE(document.RenameParameter(0, "Go"));

		REQUIRE(document.RenameLayer(0, "Legs"));
		CHECK(document.layers[0].name == "Legs");
		CHECK(Refusal(document.Write()).empty());
	}

	TEST_CASE("removing a state takes its transitions, removing a parameter its conditions")
	{
		GraphDocument document = Small();

		document.RemoveState(0, 0);
		const auto& layer = document.layers[0];
		CHECK(layer.states.size() == 2);
		REQUIRE(layer.transitions.size() == 1);
		CHECK(layer.transitions[0].to == "Jump");
		CHECK(layer.defaultState.empty());

		document = Small();
		document.RemoveParameter(0);
		CHECK(document.parameters.size() == 1);
		CHECK(document.layers[0].states[0].speedParameter.empty());
		CHECK(document.layers[0].states[1].blendParameter.empty());
		CHECK(document.layers[0].transitions[0].conditions.empty());
		CHECK(document.layers[0].transitions[2].conditions.size() == 1);

		// A blend without a parameter, a transition without condition: the engine says so
		CHECK(Refusal(document.Write()) == "layers[0].states[1].blend.parameter: must be a name");
	}

	TEST_CASE("a parameter's type gives its conditions their form")
	{
		GraphDocument document = Small();

		document.SetParameterType(1, EGraphParameterType::BOOL);
		const auto& condition = document.layers[0].transitions[2].conditions[0];
		CHECK(condition.op.empty());
		CHECK(condition.boolean == true);
		CHECK_FALSE(condition.number.has_value());
		CHECK(Refusal(document.Write()).empty());

		document.SetParameterType(1, EGraphParameterType::FLOAT);
		CHECK(document.layers[0].transitions[2].conditions[0].op == ">");
		CHECK(document.layers[0].transitions[2].conditions[0].number == 0.0f);
		CHECK(Refusal(document.Write()).empty());

		document.parameters[1].defaultValue = 3.0f;
		document.SetParameterType(1, EGraphParameterType::TRIGGER);
		CHECK(document.parameters[1].defaultValue == 0.0f);
		CHECK(document.layers[0].transitions[2].conditions[0].op.empty());
		CHECK(Refusal(document.Write()).empty());
	}

	TEST_CASE("what the editor adds is named apart and reads, and transitions move in their order")
	{
		GraphDocument document = Small();

		const size_t state = document.AddState(0, OvMaths::FVector2(10.0f, 10.0f));
		CHECK(document.layers[0].states[state].name == "State");
		CHECK(document.layers[0].states[document.AddState(0)].name == "State 2");

		const size_t transition = document.AddTransition(0, "State", "State 2");
		CHECK(document.layers[0].transitions[transition].exitTime == 1.0f);

		CHECK(document.parameters[document.AddParameter(EGraphParameterType::TRIGGER)].name == "Trigger");
		CHECK(document.parameters[document.AddParameter(EGraphParameterType::TRIGGER)].name == "Trigger 2");

		const size_t layer = document.AddLayer();
		CHECK(document.layers[layer].name == "Layer");
		CHECK(document.layers[layer].states.size() == 1);
		CHECK(Refusal(document.Write()).empty());

		// The first transition that holds is taken: the order is the graph's
		REQUIRE(document.MoveTransition(0, 3, -1));
		CHECK(document.layers[0].transitions[2].from == "Jump");
		CHECK(document.layers[0].transitions[3].from == "*");
		CHECK_FALSE(document.MoveTransition(0, 0, -1));
		CHECK_FALSE(document.MoveTransition(0, 4, 1));
		CHECK(Refusal(document.Write()).empty());
	}
}
