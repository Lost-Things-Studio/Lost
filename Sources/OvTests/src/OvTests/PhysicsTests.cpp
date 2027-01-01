/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <vector>

#include <doctest/doctest.h>

#include <OvMaths/FTransform.h>
#include <OvPhysics/Core/PhysicsEngine.h>
#include <OvPhysics/Entities/PhysicalBox.h>
#include <OvPhysics/Entities/Ragdoll.h>
#include <OvTests/TestUtils.h>

using OvMaths::FQuaternion;
using OvMaths::FVector3;
using OvPhysics::Core::PhysicsEngine;
using OvPhysics::Entities::PhysicalBox;
using OvPhysics::Entities::PhysicalObject;
using OvPhysics::Entities::PhysicsHit;
using OvPhysics::Settings::MassPart;
using OvPhysics::Settings::PhysicsSettings;
using OvPhysics::Settings::QuerySettings;

namespace
{
	PhysicsSettings MakeSettings()
	{
		PhysicsSettings settings;
		settings.layerNames[2] = "Enemy";
		settings.layerNames[3] = "Floor";
		return settings;
	}

	/**
	* A physics world and its bodies, the bodies destroyed before the engine
	*/
	struct World
	{
		PhysicsEngine engine;
		std::vector<std::unique_ptr<OvMaths::FTransform>> transforms;
		std::vector<std::unique_ptr<PhysicalBox>> bodies;

		explicit World(const PhysicsSettings& p_settings = MakeSettings()) : engine(p_settings) {}

		~World()
		{
			bodies.clear();
		}

		PhysicalBox& AddBox(const FVector3& p_position, const FVector3& p_halfExtents, uint16_t p_layer, bool p_static = true, bool p_trigger = false)
		{
			auto& transform = *transforms.emplace_back(std::make_unique<OvMaths::FTransform>(p_position));
			auto& body = *bodies.emplace_back(std::make_unique<PhysicalBox>(transform, p_halfExtents));
			body.SetStatic(p_static);
			body.SetTrigger(p_trigger);
			body.SetLayer(p_layer);
			return body;
		}

		void Step(float p_seconds)
		{
			for (float time = 0.0f; time < p_seconds; time += 1.0f / 60.0f)
				engine.Update(1.0f / 60.0f);
		}
	};

	/**
	* A column under the origin: an enemy box, a trigger, a wall, then a wide floor
	*/
	struct Column : World
	{
		PhysicalBox& enemy = AddBox({ 0.0f, -5.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 2);
		PhysicalBox& trigger = AddBox({ 0.0f, -10.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0, true, true);
		PhysicalBox& wall = AddBox({ 0.0f, -15.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0);
		PhysicalBox& floor = AddBox({ 0.0f, -20.0f, 0.0f }, { 2.0f, 0.5f, 2.0f }, 3);

		Column()
		{
			Step(1.0f / 60.0f);
		}
	};

	const FVector3 kDown = { 0.0f, -1.0f, 0.0f };

	void CheckHit(const PhysicsHit& p_hit, const PhysicalObject& p_object, float p_distance, const FVector3& p_normal)
	{
		CHECK(p_hit.object == &p_object);
		CHECK(p_hit.distance == doctest::Approx(p_distance).epsilon(0.001));
		CHECK(p_hit.normal.x == doctest::Approx(p_normal.x).epsilon(0.01));
		CHECK(p_hit.normal.y == doctest::Approx(p_normal.y).epsilon(0.01));
		CHECK(p_hit.normal.z == doctest::Approx(p_normal.z).epsilon(0.01));
	}

	bool Holds(const std::vector<PhysicalObject*>& p_objects, std::initializer_list<const PhysicalObject*> p_expected)
	{
		return p_objects.size() == p_expected.size() && std::all_of(p_expected.begin(), p_expected.end(), [&](const PhysicalObject* p_object)
		{
			return std::find(p_objects.begin(), p_objects.end(), p_object) != p_objects.end();
		});
	}
}

TEST_SUITE("Physics layers")
{
	TEST_CASE("layers are found by name and their pairs can be changed at run time")
	{
		World world;
		auto& engine = world.engine;

		CHECK(engine.FindLayer("Enemy") == 2);
		CHECK(engine.FindLayer("Floor") == 3);
		CHECK_FALSE(engine.FindLayer("Nope"));
		CHECK(engine.GetLayerName(15) == "Ragdoll");

		CHECK(engine.DoLayersCollide(2, 3));
		engine.SetLayersCollide(2, 3, false);
		CHECK_FALSE(engine.DoLayersCollide(2, 3));
		CHECK_FALSE(engine.DoLayersCollide(3, 2));
		engine.SetLayersCollide(3, 2, true);
		CHECK(engine.DoLayersCollide(2, 3));
	}

	TEST_CASE("the engine tells how long its last update took, and that one alone")
	{
		World world;
		CHECK(world.engine.GetUpdateDuration() == 0.0);

		world.AddBox({ 0.0f, -0.5f, 0.0f }, { 50.0f, 0.5f, 50.0f }, 0);

		for (int box = 0; box < 400; ++box)
		{
			world.AddBox({ (box % 20) * 1.5f - 15.0f, 0.5f, (box / 20) * 1.5f - 15.0f }, { 0.5f, 0.5f, 0.5f }, 0, false);
		}

		const auto start = std::chrono::steady_clock::now();
		world.engine.Update(4.0f / 60.0f);
		const double outside = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
		const double stepped = world.engine.GetUpdateDuration();

		CHECK(stepped > 0.0);
		CHECK(stepped <= outside);

		// Nothing is simulated in this one
		CHECK(world.engine.Update(0.0f) == 0.0f);
		CHECK(world.engine.GetUpdateDuration() > 0.0);
		CHECK(world.engine.GetUpdateDuration() < stepped);
	}

	TEST_CASE("bodies on layers that ignore each other go through")
	{
		auto settings = MakeSettings();
		settings.collisionMasks[1] = static_cast<uint16_t>(settings.collisionMasks[1] & ~(1u << 3));
		settings.collisionMasks[3] = static_cast<uint16_t>(settings.collisionMasks[3] & ~(1u << 1));
		World world(settings);

		world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& ghost = world.AddBox({ -2.0f, 2.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);
		auto& crate = world.AddBox({ 2.0f, 2.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 2, false);

		world.Step(2.0f);

		CHECK(ghost.GetTransform().GetWorldPosition().y < -1.0f);
		CHECK(crate.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
	}

	TEST_CASE("two bodies told to ignore each other go through, and meet everything else")
	{
		World world;
		auto& floor = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& shelf = world.AddBox({ 0.0f, 2.0f, 0.0f }, { 1.0f, 0.1f, 1.0f }, 3);
		auto& first = world.AddBox({ -0.5f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);
		auto& second = world.AddBox({ 0.5f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);

		int starts = 0;
		shelf.CollisionStartEvent += [&starts](PhysicalObject&) { ++starts; };

		first.SetIgnored(shelf, true);
		CHECK(first.IsIgnoring(shelf));
		CHECK(shelf.IsIgnoring(first));
		CHECK_FALSE(first.IsIgnoring(floor));
		CHECK_FALSE(second.IsIgnoring(shelf));

		world.Step(2.0f);
		CHECK(first.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		CHECK(second.GetTransform().GetWorldPosition().y == doctest::Approx(2.35f).epsilon(0.05));
		CHECK(starts == 1);

		// A query meets what another body goes through
		CHECK(Holds(world.engine.OverlapSphere({ 0.0f, 2.0f, 0.0f }, 0.1f), { &shelf }));
	}

	TEST_CASE("a pair at rest is told to ignore each other, then to collide again")
	{
		World world;
		world.AddBox({ 0.0f, -2.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& shelf = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 2.0f, 0.5f, 2.0f }, 3);
		auto& crate = world.AddBox({ 0.0f, 0.75f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);

		int stops = 0;
		crate.CollisionStopEvent += [&stops](PhysicalObject&) { ++stops; };

		world.Step(3.0f);
		REQUIRE(crate.IsSleeping());

		// By either of them, whatever the one that was told first
		shelf.SetIgnored(crate, true);
		world.Step(0.1f);
		CHECK(crate.GetTransform().GetWorldPosition().y < 0.74f);
		CHECK(stops == 1);

		// It is in the shelf by now, which pushes it out
		crate.SetIgnored(shelf, false);
		CHECK_FALSE(crate.IsIgnoring(shelf));
		CHECK_FALSE(shelf.IsIgnoring(crate));
		world.Step(2.0f);
		CHECK(crate.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
	}

	TEST_CASE("bodies that do not move from each other see the change at once")
	{
		World world;
		auto& shelf = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 2.0f, 0.5f, 2.0f }, 3);
		auto& crate = world.AddBox({ 0.0f, 0.6f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);
		crate.SetLinearFactor(FVector3::Zero);
		crate.SetAngularFactor(FVector3::Up);

		int starts = 0;
		int stops = 0;
		crate.CollisionStartEvent += [&starts](PhysicalObject&) { ++starts; };
		crate.CollisionStopEvent += [&stops](PhysicalObject&) { ++stops; };

		crate.SetIgnored(shelf, true);
		world.Step(0.1f);
		CHECK(starts == 0);

		crate.SetIgnored(shelf, false);
		world.Step(0.1f);
		CHECK(starts == 1);

		crate.SetIgnored(shelf, true);
		world.Step(0.1f);
		CHECK(stops == 1);
	}

	TEST_CASE("what a body ignores lasts while it changes, and goes with either of the two")
	{
		World world;
		auto& floor = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& crate = world.AddBox({ 0.0f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);
		world.AddBox({ 3.0f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 1, false);

		crate.SetIgnored(crate, true);
		CHECK_FALSE(crate.IsIgnoring(crate));

		// Each of these makes the body again
		crate.SetIgnored(floor, true);
		crate.SetSize({ 0.3f, 0.3f, 0.3f });
		crate.SetMass(5.0f);
		floor.SetLayer(2);
		world.Step(2.0f);
		CHECK(crate.GetTransform().GetWorldPosition().y < -1.0f);

		const PhysicalObject* const gone = world.bodies.back().get();
		crate.SetIgnored(*world.bodies.back(), true);
		CHECK(crate.IsIgnoring(*gone));
		world.bodies.pop_back();
		CHECK_FALSE(crate.IsIgnoring(*gone));
		CHECK(crate.IsIgnoring(floor));
		crate.SetIgnored(floor, false);
		CHECK_FALSE(crate.IsIgnoring(floor));
	}

	TEST_CASE("bodies at rest wake up when what they collide with changes")
	{
		// A body at rest sleeps: a change of layers must wake it, or it would stay up on what it now goes through
		World world;
		world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& crate = world.AddBox({ -2.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 2, false);
		auto& barrel = world.AddBox({ 2.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);

		world.Step(3.0f);
		REQUIRE(crate.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		REQUIRE(barrel.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));

		world.engine.SetLayersCollide(2, 3, false);
		world.Step(1.0f);
		CHECK(crate.GetTransform().GetWorldPosition().y < -1.0f);
		CHECK(barrel.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));

		barrel.SetLayer(2);
		world.Step(1.0f);
		CHECK(barrel.GetTransform().GetWorldPosition().y < -1.0f);
	}
}

TEST_SUITE("Physics queries")
{
	TEST_CASE("a ray meets the objects nearest first, each once, with point and normal")
	{
		Column column;
		const auto hits = column.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 30.0f);

		REQUIRE(hits.size() == 3);
		CheckHit(hits[0], column.enemy, 4.5f, { 0.0f, 1.0f, 0.0f });
		CheckHit(hits[1], column.wall, 14.5f, { 0.0f, 1.0f, 0.0f });
		CheckHit(hits[2], column.floor, 19.5f, { 0.0f, 1.0f, 0.0f });
		CHECK(hits[2].point.y == doctest::Approx(-19.5f));
	}

	TEST_CASE("triggers come in when asked, and the mask picks the layers")
	{
		Column column;

		const auto withTriggers = column.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 30.0f, { 0xFFFF, true });
		REQUIRE(withTriggers.size() == 4);
		CheckHit(withTriggers[1], column.trigger, 9.5f, { 0.0f, 1.0f, 0.0f });

		const auto floorOnly = column.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 30.0f, { 1u << 3, false });
		REQUIRE(floorOnly.size() == 1);
		CHECK(floorOnly[0].object == &column.floor);

		const auto defaultAndEnemy = column.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 30.0f, { (1u << 0) | (1u << 2), false });
		REQUIRE(defaultAndEnemy.size() == 2);
		CHECK(defaultAndEnemy[0].object == &column.enemy);
		CHECK(defaultAndEnemy[1].object == &column.wall);
	}

	TEST_CASE("a row of rays meets what a ray from each of its points would")
	{
		Column column;

		// From beside the column to its middle, through the edge of the enemy, whose half extent is 0.5
		const FVector3 origin{ -0.75f, 0.0f, 0.0f };
		const FVector3 step{ 0.25f, -2.0f, 0.1f };
		const auto settings = QuerySettings{ 0xFFFF, true };
		const auto row = column.engine.CastRow(origin, step, 6, { 0.0f, -2.0f, 0.0f }, 30.0f, settings);

		REQUIRE(row.size() == 6);

		size_t met = 0;
		for (size_t index = 0; index < row.size(); ++index)
		{
			const auto ray = column.engine.CastRay(origin + step * static_cast<float>(index), kDown, 30.0f, settings);

			CAPTURE(index);
			REQUIRE(row[index].has_value() == !ray.empty());

			if (row[index])
			{
				++met;
				CHECK(row[index]->object == ray.front().object);
				CHECK(row[index]->distance == ray.front().distance);
				CHECK(FVector3::Distance(row[index]->normal, ray.front().normal) == 0.0f);
				CHECK(FVector3::Distance(row[index]->point, ray.front().point) == 0.0f);
			}
		}

		CHECK(met == 6);
		CHECK(row[0]->object == &column.floor);
		CHECK(row[2]->object == &column.enemy);
	}

	TEST_CASE("a row of rays says which ones meet nothing, and takes the layers and the distance of its query")
	{
		Column column;

		// The second ray alone is over the floor, and the third past it
		const auto row = column.engine.CastRow({ -5.0f, -18.0f, 0.0f }, { 5.0f, 0.0f, 0.0f }, 3, kDown, 5.0f);
		REQUIRE(row.size() == 3);
		CHECK_FALSE(row[0].has_value());
		REQUIRE(row[1].has_value());
		CheckHit(*row[1], column.floor, 1.5f, { 0.0f, 1.0f, 0.0f });
		CHECK_FALSE(row[2].has_value());

		const auto floorOnly = column.engine.CastRow({ 0.0f, 0.0f, 0.0f }, { 0.1f, 0.0f, 0.0f }, 2, kDown, 30.0f, { 1u << 3, false });
		REQUIRE((floorOnly[0].has_value() && floorOnly[1].has_value()));
		CHECK(floorOnly[0]->object == &column.floor);
		CHECK(floorOnly[1]->object == &column.floor);

		CHECK_FALSE(column.engine.CastRow({ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 1, kDown, 3.0f)[0].has_value());
		CHECK(column.engine.CastRow({ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, kDown, 30.0f).empty());
	}

	TEST_CASE("a row of rays that cannot be cast meets nothing, for each of its rays")
	{
		Column column;
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const FVector3 zero{ 0.0f, 0.0f, 0.0f };

		for (const auto& row : {
			column.engine.CastRow(zero, zero, 2, zero, 30.0f),
			column.engine.CastRow(zero, zero, 2, kDown, -1.0f),
			column.engine.CastRow(zero, { nan, 0.0f, 0.0f }, 2, kDown, 30.0f),
			column.engine.CastRow({ 0.0f, nan, 0.0f }, zero, 2, kDown, 30.0f) })
		{
			REQUIRE(row.size() == 2);
			CHECK_FALSE(row[0].has_value());
			CHECK_FALSE(row[1].has_value());
		}
	}

	TEST_CASE("a ray that starts inside an object meets it at distance 0")
	{
		Column column;
		const auto hits = column.engine.CastRay({ 0.0f, -15.0f, 0.0f }, kDown, 10.0f);

		REQUIRE(hits.size() == 2);
		CHECK(hits[0].object == &column.wall);
		CHECK(hits[0].distance == doctest::Approx(0.0f));
		CHECK(hits[1].object == &column.floor);
		CHECK(hits[1].distance == doctest::Approx(4.5f));
	}

	TEST_CASE("a side face gives a side normal")
	{
		Column column;
		const auto hits = column.engine.CastRay({ -10.0f, -15.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, 20.0f);

		REQUIRE(hits.size() == 1);
		CheckHit(hits[0], column.wall, 9.5f, { -1.0f, 0.0f, 0.0f });
	}

	TEST_CASE("bad input gives no hit")
	{
		Column column;
		const float nan = std::numeric_limits<float>::quiet_NaN();
		auto& engine = column.engine;

		CHECK(engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 3.0f).empty());
		CHECK(engine.CastRay({ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 30.0f).empty());
		CHECK(engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 0.0f).empty());
		CHECK(engine.CastRay({ 0.0f, 0.0f, 0.0f }, { nan, -1.0f, 0.0f }, 30.0f).empty());
		CHECK(engine.CastSphere({ 0.0f, 0.0f, 0.0f }, 0.0f, kDown, 30.0f).empty());
		CHECK(engine.CastSphere({ 0.0f, 0.0f, 0.0f }, 0.25f, kDown, nan).empty());
		CHECK(engine.OverlapSphere({ 0.0f, -15.0f, 0.0f }, -1.0f).empty());

		// A point that is not finite, or a box with a side that is not, is no query
		CHECK(engine.CastRay({ nan, 0.0f, 0.0f }, kDown, 30.0f).empty());
		CHECK(engine.CastSphere({ 0.0f, nan, 0.0f }, 0.25f, kDown, 30.0f).empty());
		CHECK(engine.OverlapSphere({ 0.0f, -15.0f, nan }, 1.0f).empty());
		CHECK(engine.OverlapBox({ 0.0f, -15.0f, 0.0f }, { nan, 1.0f, 1.0f }, FQuaternion()).empty());
		CHECK(engine.OverlapBox({ 0.0f, -15.0f, 0.0f }, { 1.0f, nan, 1.0f }, FQuaternion()).empty());
		CHECK(engine.OverlapBox({ nan, -15.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, FQuaternion()).empty());
	}

	TEST_CASE("an infinite distance reaches far")
	{
		World world;
		auto& far = world.AddBox({ 0.0f, -500.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, 0);
		world.Step(1.0f / 60.0f);

		const float infinity = std::numeric_limits<float>::infinity();

		const auto ray = world.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, infinity);
		REQUIRE(ray.size() == 1);
		CHECK(ray[0].object == &far);
		CHECK(ray[0].distance == doctest::Approx(499.0f).epsilon(0.001));

		const auto sphere = world.engine.CastSphere({ 0.0f, 0.0f, 0.0f }, 0.5f, kDown, infinity);
		REQUIRE(sphere.size() == 1);
		CHECK(sphere[0].distance == doctest::Approx(498.5f).epsilon(0.001));
	}

	TEST_CASE("a sphere cast stops a radius short")
	{
		Column column;
		const auto hits = column.engine.CastSphere({ 0.0f, 0.0f, 0.0f }, 0.25f, kDown, 30.0f);

		REQUIRE(hits.size() == 3);
		CheckHit(hits[0], column.enemy, 4.25f, { 0.0f, 1.0f, 0.0f });
		CheckHit(hits[1], column.wall, 14.25f, { 0.0f, 1.0f, 0.0f });
		CheckHit(hits[2], column.floor, 19.25f, { 0.0f, 1.0f, 0.0f });

		const auto inside = column.engine.CastSphere({ 0.0f, -15.0f, 0.0f }, 0.25f, kDown, 10.0f);
		REQUIRE_FALSE(inside.empty());
		CHECK(inside[0].object == &column.wall);
		CHECK(inside[0].distance == doctest::Approx(0.0f));

		// Whichever way it goes, a sphere meets the box it starts in
		const auto outwards = column.engine.CastSphere({ 0.0f, -15.0f, 0.0f }, 0.25f, { 0.0f, 1.0f, 0.0f }, 3.0f);
		REQUIRE_FALSE(outwards.empty());
		CHECK(outwards[0].object == &column.wall);
		CHECK(outwards[0].distance == doctest::Approx(0.0f));
	}

	TEST_CASE("overlaps return the objects a shape overlaps, each once")
	{
		Column column;
		auto& engine = column.engine;
		const FVector3 wallCenter = { 0.0f, -15.0f, 0.0f };

		CHECK(Holds(engine.OverlapSphere(wallCenter, 0.6f), { &column.wall }));
		CHECK(Holds(engine.OverlapSphere(wallCenter, 6.0f), { &column.wall, &column.floor }));
		CHECK(Holds(engine.OverlapSphere(wallCenter, 6.0f, { 0xFFFF, true }), { &column.wall, &column.floor, &column.trigger }));

		const FQuaternion identity;
		CHECK(engine.OverlapBox({ 0.0f, -10.0f, 0.0f }, { 0.1f, 0.1f, 0.1f }, identity).empty());
		CHECK(Holds(engine.OverlapBox({ 0.0f, -10.0f, 0.0f }, { 0.1f, 0.1f, 0.1f }, identity, { 0xFFFF, true }), { &column.trigger }));

		CHECK(Holds(engine.OverlapBox({ 1.2f, -15.0f, 0.0f }, { 0.8f, 0.05f, 0.05f }, identity), { &column.wall }));
		CHECK(engine.OverlapBox({ 1.2f, -15.0f, 0.0f }, { 0.8f, 0.05f, 0.05f }, FQuaternion({ 0.0f, 90.0f, 0.0f })).empty());
	}

	TEST_CASE("the former Raycast is unchanged")
	{
		Column column;
		const auto hit = column.engine.Raycast({ 0.0f, 0.0f, 0.0f }, kDown, 30.0f);

		REQUIRE(hit);
		CHECK(hit->ResultObjects.size() == 4); // triggers included, as before
	}
}

TEST_SUITE("Physics debris")
{
	TEST_CASE("debris rests on static and kinematic bodies, and goes through dynamic bodies and other debris")
	{
		World world;
		world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& crate = world.AddBox({ 0.0f, 1.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0, false);
		auto& first = world.AddBox({ 0.0f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		auto& second = world.AddBox({ 0.0f, 4.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		auto& platform = world.AddBox({ 3.0f, 2.0f, 0.0f }, { 0.5f, 0.25f, 0.5f }, 0, false);
		auto& onPlatform = world.AddBox({ 3.0f, 3.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		platform.SetKinematic(true);
		first.SetDebris(true);
		second.SetDebris(true);
		onPlatform.SetDebris(true);

		CHECK(first.IsDebris());
		CHECK_FALSE(crate.IsDebris());

		world.Step(3.0f);

		// The crate stays where it was, untouched; both pieces fall through it and through each other to the floor
		CHECK(crate.GetTransform().GetWorldPosition().y == doctest::Approx(1.0f).epsilon(0.05));
		CHECK(first.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		CHECK(second.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		CHECK(onPlatform.GetTransform().GetWorldPosition().y == doctest::Approx(2.5f).epsilon(0.05));
	}

	TEST_CASE("debris raises no event and no query meets it, until it is an ordinary body again")
	{
		World world;
		auto& floor = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& trigger = world.AddBox({ 2.0f, 1.5f, 0.0f }, { 0.5f, 1.0f, 0.5f }, 0, true, true);
		auto& piece = world.AddBox({ 0.0f, 2.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		auto& through = world.AddBox({ 2.0f, 4.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		piece.SetDebris(true);
		through.SetDebris(true);

		int events = 0;
		for (PhysicalObject* object : { static_cast<PhysicalObject*>(&floor), static_cast<PhysicalObject*>(&piece), static_cast<PhysicalObject*>(&through) })
		{
			object->CollisionStartEvent += [&](PhysicalObject&) { ++events; };
			object->CollisionStayEvent += [&](PhysicalObject&) { ++events; };
		}
		trigger.TriggerStartEvent += [&](PhysicalObject&) { ++events; };

		world.Step(2.0f);

		CHECK(piece.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		CHECK(through.GetTransform().GetWorldPosition().y == doctest::Approx(0.75f).epsilon(0.05));
		CHECK(events == 0);

		// A ray straight down meets the floor under the piece, and an overlap around it finds the floor alone
		const auto hits = world.engine.CastRay({ 0.0f, 5.0f, 0.0f }, kDown, 10.0f);
		REQUIRE(hits.size() == 1);
		CHECK(hits[0].object == &floor);
		const auto overlaps = world.engine.OverlapSphere({ 0.0f, 0.75f, 0.0f }, 0.5f);
		CHECK(std::find(overlaps.begin(), overlaps.end(), &piece) == overlaps.end());

		// No longer debris, it is met again, and raises events again
		piece.SetDebris(false);
		CHECK_FALSE(piece.IsDebris());
		world.Step(0.5f);
		const auto again = world.engine.CastRay({ 0.0f, 5.0f, 0.0f }, kDown, 10.0f);
		REQUIRE(again.size() == 2);
		CHECK(again[0].object == &piece);
		CHECK(events > 0);
	}
}

namespace
{
	constexpr float kPushStep = 1.0f / 60.0f;

	/**
	* A plank alone, without gravity, turned aside: 1 x 0.4 x 0.2 m and 6 kg, its inertia about its own axes that of a full
	* box
	*/
	struct Plank : World
	{
		const float mass = 6.0f;
		const FVector3 size = { 1.0f, 0.4f, 0.2f };
		const FQuaternion rotation = FQuaternion({ 20.0f, 65.0f, -40.0f });
		const FVector3 inertia =
		{
			mass * (size.y * size.y + size.z * size.z) / 12.0f,
			mass * (size.x * size.x + size.z * size.z) / 12.0f,
			mass * (size.x * size.x + size.y * size.y) / 12.0f
		};
		PhysicalBox& body = AddBox({ 3.0f, 2.0f, -1.0f }, size * 0.5f, 0, false);

		Plank()
		{
			engine.SetGravity(FVector3::Zero);
			body.SetMass(mass);
			transforms[0]->SetLocalRotation(rotation);
			Step(kPushStep);
		}

		/**
		* A vector of the plank's own space, in world space
		*/
		FVector3 ToWorld(const FVector3& p_vector) const
		{
			return FQuaternion::RotatePoint(p_vector, rotation);
		}

		/**
		* The angular velocity an angular impulse gives the plank, both in world space
		*/
		FVector3 GetSpinFrom(const FVector3& p_impulse) const
		{
			const FVector3 local = FQuaternion::RotatePoint(p_impulse, FQuaternion::Inverse(rotation));
			return ToWorld({ local.x / inertia.x, local.y / inertia.y, local.z / inertia.z });
		}
	};

	void CheckVector(const FVector3& p_actual, const FVector3& p_expected, float p_tolerance = 0.001f)
	{
		CAPTURE(p_actual.x);
		CAPTURE(p_actual.y);
		CAPTURE(p_actual.z);
		CAPTURE(p_expected.x);
		CAPTURE(p_expected.y);
		CAPTURE(p_expected.z);
		CHECK(FVector3::Distance(p_actual, p_expected) <= p_tolerance);
	}
}

TEST_SUITE("Physics pushes")
{
	TEST_CASE("an impulse at a point moves a body as one at its center does, and turns it by its lever")
	{
		Plank plank;
		const FVector3 impulse = { 1.5f, -3.0f, 6.0f };
		const FVector3 center = plank.body.GetTransform().GetWorldPosition();

		SUBCASE("beside its center")
		{
			const FVector3 lever = { 0.3f, 0.1f, -0.2f };
			plank.body.AddImpulseAtPoint(impulse, center + lever);
			CheckVector(plank.body.GetLinearVelocity(), impulse / plank.mass);
			CheckVector(plank.body.GetAngularVelocity(), plank.GetSpinFrom(FVector3::Cross(lever, impulse)));
		}

		SUBCASE("in line with its center: it does not turn")
		{
			plank.body.AddImpulseAtPoint(impulse, center - impulse * 0.1f);
			CheckVector(plank.body.GetLinearVelocity(), impulse / plank.mass);
			CheckVector(plank.body.GetAngularVelocity(), FVector3::Zero);
		}
	}

	TEST_CASE("a force at a point counts over the next step alone, and can be cleared before it")
	{
		Plank plank;
		const FVector3 force = { 20.0f, 40.0f, -30.0f };
		const FVector3 lever = { -0.1f, 0.2f, 0.3f };
		const FVector3 point = plank.body.GetTransform().GetWorldPosition() + lever;

		plank.body.AddForceAtPoint(force, point);
		CheckVector(plank.body.GetLinearVelocity(), FVector3::Zero);
		plank.body.ClearForces();
		plank.Step(kPushStep);
		CheckVector(plank.body.GetLinearVelocity(), FVector3::Zero);
		CheckVector(plank.body.GetAngularVelocity(), FVector3::Zero);

		plank.body.AddForceAtPoint(force, point);
		plank.Step(kPushStep);
		CheckVector(plank.body.GetLinearVelocity(), force * kPushStep / plank.mass);
		CheckVector(plank.body.GetAngularVelocity(), plank.GetSpinFrom(FVector3::Cross(lever, force) * kPushStep), 0.01f);

		plank.Step(kPushStep);
		CheckVector(plank.body.GetLinearVelocity(), force * kPushStep / plank.mass);
	}

	TEST_CASE("a torque and an angular impulse turn a body where it is, as its mass is spread")
	{
		Plank plank;
		const FVector3 impulse = { 0.05f, -0.1f, 0.08f };

		SUBCASE("an angular impulse: at once")
		{
			plank.body.AddAngularImpulse(impulse);
			CheckVector(plank.body.GetAngularVelocity(), plank.GetSpinFrom(impulse));
		}

		SUBCASE("a torque: over the next step")
		{
			plank.body.AddTorque(impulse / kPushStep);
			CheckVector(plank.body.GetAngularVelocity(), FVector3::Zero);
			plank.Step(kPushStep);
			CheckVector(plank.body.GetAngularVelocity(), plank.GetSpinFrom(impulse), 0.01f);
		}

		CheckVector(plank.body.GetLinearVelocity(), FVector3::Zero);
	}

	TEST_CASE("the torque for an angular acceleration gives it, whatever way the body is turned and whatever axes it has")
	{
		Plank plank;
		const FVector3 spin = { 1.0f, -2.0f, 0.5f };

		SUBCASE("free")
		{
			plank.body.AddAngularImpulse(plank.body.GetTorqueFor(spin));
			CheckVector(plank.body.GetAngularVelocity(), spin);
		}

		SUBCASE("one axis locked: none is asked about it")
		{
			plank.body.SetAngularFactor({ 1.0f, 0.0f, 1.0f });
			const FVector3 torque = plank.body.GetTorqueFor(spin);
			CHECK(torque.y == doctest::Approx(0.0f));
			plank.body.AddAngularImpulse(torque);
			CheckVector(plank.body.GetAngularVelocity(), { spin.x, 0.0f, spin.z });
		}

		SUBCASE("every axis locked: none at all")
		{
			plank.body.SetAngularFactor(FVector3::Zero);
			CheckVector(plank.body.GetTorqueFor(spin), FVector3::Zero);
		}

		SUBCASE("kinematic: none at all")
		{
			plank.body.SetKinematic(true);
			CheckVector(plank.body.GetTorqueFor(spin), FVector3::Zero);
		}

		SUBCASE("static: none at all")
		{
			plank.body.SetStatic(true);
			CheckVector(plank.body.GetTorqueFor(spin), FVector3::Zero);
		}
	}

	TEST_CASE("a static body is moved by none of them")
	{
		Plank plank;
		plank.body.SetStatic(true);
		const FVector3 before = plank.body.GetTransform().GetWorldPosition();

		plank.body.AddForceAtPoint({ 0.0f, 900.0f, 0.0f }, FVector3::Zero);
		plank.body.AddImpulseAtPoint({ 0.0f, 90.0f, 0.0f }, FVector3::Zero);
		plank.body.AddTorque({ 90.0f, 0.0f, 0.0f });
		plank.body.AddAngularImpulse({ 9.0f, 0.0f, 0.0f });
		plank.Step(0.5f);
		CheckVector(plank.body.GetTransform().GetWorldPosition(), before);
	}
}

namespace
{
	const std::vector<MassPart> kHammer =
	{
		{ 4.0f, { 0.4f, 0.0f, 0.0f }, FVector3{ 0.05f, 0.15f, 0.06f } },
		{ 1.5f, { -0.05f, 0.0f, 0.0f }, FVector3{ 0.45f, 0.02f, 0.03f } },
		{ 0.5f, { -0.45f, -0.3f, 0.12f }, FVector3{ 0.02f, 0.02f, 0.02f } }
	};

	constexpr float kHammerMass = 6.0f;

	FVector3 GetCenterOf(const std::vector<MassPart>& p_parts)
	{
		FVector3 moment = FVector3::Zero;
		float mass = 0.0f;

		for (const MassPart& part : p_parts)
		{
			moment = moment + part.position * part.mass;
			mass += part.mass;
		}

		return moment / mass;
	}

	/**
	* The torque that gives parts an angular acceleration about their center, both in their own space: what each of them
	* takes to turn where it is, and to be moved around that center
	*/
	FVector3 GetTorqueOf(const std::vector<MassPart>& p_parts, const FVector3& p_acceleration)
	{
		const FVector3 center = GetCenterOf(p_parts);
		FVector3 torque = FVector3::Zero;

		for (const MassPart& part : p_parts)
		{
			const FVector3 squares = *part.halfExtents * *part.halfExtents;
			const FVector3 inertia = FVector3{ squares.y + squares.z, squares.x + squares.z, squares.x + squares.y } * (part.mass / 3.0f);
			const FVector3 arm = part.position - center;

			torque = torque + inertia * p_acceleration + FVector3::Cross(arm, FVector3::Cross(p_acceleration, arm)) * part.mass;
		}

		return torque;
	}

	/**
	* What a plank whose mass is in parts does when it is pushed, as those parts have it
	*/
	void CheckParts(Plank& p_plank, const std::vector<MassPart>& p_parts, float p_mass)
	{
		PhysicalBox& body = p_plank.body;
		const FVector3 center = body.GetTransform().GetWorldPosition() + p_plank.ToWorld(GetCenterOf(p_parts));

		CHECK(body.GetMass() == doctest::Approx(p_mass));
		CheckVector(body.GetCenterOfMass(), center, 0.00001f);

		for (const FVector3& axis : { FVector3{ 1.0f, 0.0f, 0.0f }, FVector3{ 0.0f, 1.0f, 0.0f }, FVector3{ 0.0f, 0.0f, 1.0f } })
		{
			CheckVector(body.GetTorqueFor(p_plank.ToWorld(axis)), p_plank.ToWorld(GetTorqueOf(p_parts, axis)));
		}

		const FVector3 impulse = { 1.5f, -3.0f, 6.0f };
		const FVector3 velocity = body.GetLinearVelocity();

		body.AddImpulseAtPoint(impulse, center);
		CheckVector(body.GetLinearVelocity() - velocity, impulse / p_mass);
		CheckVector(body.GetAngularVelocity(), FVector3::Zero);
	}
}

TEST_SUITE("Physics mass parts")
{
	TEST_CASE("a body weighs its parts, balances at their center, and is as hard to turn as they are far from it")
	{
		Plank plank;
		plank.body.SetMassParts(kHammer);
		CheckParts(plank, kHammer, kHammerMass);
	}

	TEST_CASE("parts take the place of those before, and none leaves the mass to the shape again")
	{
		Plank plank;
		const FVector3 spin = { 1.0f, -2.0f, 0.5f };
		const FVector3 even = plank.body.GetTorqueFor(spin);
		const std::vector<MassPart> tail = { { 6.0f, { -0.5f, 0.1f, 0.0f }, FVector3{ 0.1f, 0.1f, 0.1f } } };

		plank.body.SetMassParts(kHammer);
		plank.body.SetMassParts(tail);
		CheckParts(plank, tail, 6.0f);

		SUBCASE("by an empty list")
		{
			plank.body.SetMassParts({});
			CHECK(plank.body.GetMass() == doctest::Approx(6.0f));
		}

		SUBCASE("by a new mass")
		{
			plank.body.SetMass(plank.mass);
		}

		CheckVector(plank.body.GetCenterOfMass(), plank.body.GetTransform().GetWorldPosition(), 0.00001f);
		CheckVector(plank.body.GetTorqueFor(spin), even);
	}

	TEST_CASE("the points of a body go on as they went, and its forces count still")
	{
		Plank plank;
		const FVector3 velocity = { 2.0f, 1.0f, -0.5f };
		const FVector3 spin = { 1.0f, -3.0f, 2.0f };
		const FVector3 force = { 30.0f, -60.0f, 90.0f };

		plank.body.SetLinearVelocity(velocity);
		plank.body.SetAngularVelocity(spin);
		plank.body.AddForce(force);
		plank.body.SetMassParts(kHammer);

		const FVector3 arm = plank.body.GetCenterOfMass() - plank.body.GetTransform().GetWorldPosition();
		const FVector3 moved = velocity + FVector3::Cross(spin, arm);
		CheckVector(plank.body.GetLinearVelocity(), moved);
		CheckVector(plank.body.GetAngularVelocity(), spin);

		plank.Step(kPushStep);
		CheckVector(plank.body.GetLinearVelocity(), moved + force * kPushStep / kHammerMass);

		const FVector3 last = plank.body.GetLinearVelocity();
		const FVector3 lastSpin = plank.body.GetAngularVelocity();
		const FVector3 lastArm = plank.body.GetCenterOfMass() - plank.body.GetTransform().GetWorldPosition();
		plank.body.SetMassParts({});
		CheckVector(plank.body.GetLinearVelocity(), last - FVector3::Cross(lastSpin, lastArm));
	}

	TEST_CASE("the parts last as long as the body, whatever is changed about it")
	{
		Plank plank;

		SUBCASE("a body made again")
		{
			plank.body.SetMassParts(kHammer);
			plank.body.SetDebris(true);
			plank.body.SetDebris(false);
		}

		SUBCASE("given while static: once it moves")
		{
			plank.body.SetStatic(true);
			plank.body.SetMassParts(kHammer);
			CheckVector(plank.body.GetCenterOfMass(), plank.body.GetTransform().GetWorldPosition() + plank.ToWorld(GetCenterOf(kHammer)), 0.00001f);
			plank.body.SetStatic(false);
		}

		SUBCASE("given while kinematic: once the physics move it")
		{
			plank.body.SetKinematic(true);
			plank.body.SetMassParts(kHammer);
			plank.body.SetKinematic(false);
		}

		CheckParts(plank, kHammer, kHammerMass);
	}

	TEST_CASE("the parts follow the scale of the body, as its shape does")
	{
		Plank plank;
		std::vector<MassPart> scaled = kHammer;
		const FVector3 scale = { 2.0f, 0.5f, 3.0f };

		for (MassPart& part : scaled)
		{
			part.position = part.position * scale;
			part.halfExtents = *part.halfExtents * scale;
		}

		plank.body.SetMassParts(kHammer);
		plank.transforms[0]->SetLocalScale(scale);
		plank.Step(kPushStep);
		CheckParts(plank, scaled, kHammerMass);
	}

	TEST_CASE("a part without a size is as spread as over the shape, somewhere else")
	{
		Plank plank;
		const FVector3 spin = { 1.0f, -2.0f, 0.5f };
		const FVector3 even = plank.body.GetTorqueFor(spin);

		plank.body.SetMassParts({ { plank.mass, { 0.3f, -0.1f, 0.0f } } });
		CheckVector(plank.body.GetCenterOfMass(), plank.body.GetTransform().GetWorldPosition() + plank.ToWorld({ 0.3f, -0.1f, 0.0f }), 0.00001f);
		CheckVector(plank.body.GetTorqueFor(spin), even);
	}

	TEST_CASE("a body whose mass is on a line still opposes something to a turn about it")
	{
		Plank plank;
		plank.body.SetMassParts({ { 3.0f, { 0.5f, 0.0f, 0.0f }, FVector3::Zero }, { 3.0f, { -0.5f, 0.0f, 0.0f }, FVector3::Zero } });

		const FVector3 torque = plank.body.GetTorqueFor(plank.ToWorld({ 1.0f, 0.0f, 0.0f }));
		CHECK(FVector3::Length(torque) > 0.0f);
		CHECK(FVector3::Length(torque) < 0.001f);

		// It is 3750 times as hard to turn the other way: a few hundredths of the least are lost in the rounding of the whole
		plank.body.AddAngularImpulse(torque);
		CheckVector(plank.body.GetAngularVelocity(), plank.ToWorld({ 1.0f, 0.0f, 0.0f }), 0.05f);
	}

	TEST_CASE("a plank over an edge stays or falls by where its mass is, and wakes up when that changes")
	{
		World world;
		world.AddBox({ -1.0f, 0.0f, 0.0f }, { 1.0f, 0.5f, 1.0f }, 0);
		PhysicalBox& plank = world.AddBox({ 0.1f, 0.55f, 0.0f }, { 0.5f, 0.05f, 0.1f }, 0, false);

		plank.SetMassParts({ { 5.0f, { -0.4f, 0.0f, 0.0f }, FVector3{ 0.1f, 0.05f, 0.1f } } });
		world.Step(2.0f);
		CHECK(plank.GetTransform().GetWorldPosition().y == doctest::Approx(0.55f).epsilon(0.01));
		CHECK(plank.IsSleeping());

		plank.SetMassParts({ { 5.0f, { 0.4f, 0.0f, 0.0f }, FVector3{ 0.1f, 0.05f, 0.1f } } });
		CHECK_FALSE(plank.IsSleeping());
		world.Step(1.0f);
		CHECK(plank.GetTransform().GetWorldPosition().y < 0.0f);
	}
}

TEST_SUITE("Physics sleep")
{
	/**
	* A wide floor and a crate resting on it, asleep
	*/
	struct Rest : World
	{
		PhysicalBox& floor = AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		PhysicalBox& crate = AddBox({ 0.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);

		Rest()
		{
			Step(3.0f);
		}

		float Height() const { return crate.GetTransform().GetWorldPosition().y; }
	};

	TEST_CASE("a body at rest falls asleep, and a force, an impulse or a velocity wakes it")
	{
		Rest rest;
		CHECK(rest.crate.IsSleeping());
		CHECK(rest.crate.IsAtRest());
		CHECK_FALSE(rest.floor.IsSleeping()); // static: at rest, never asleep
		CHECK(rest.floor.IsAtRest());
		CHECK(rest.Height() == doctest::Approx(0.75f).epsilon(0.05));

		// Nothing given, it stays asleep: a zero velocity is no reason to wake
		rest.crate.SetLinearVelocity(FVector3::Zero);
		CHECK(rest.crate.IsSleeping());

		rest.crate.AddImpulse({ 0.0f, 5.0f, 0.0f });
		CHECK_FALSE(rest.crate.IsSleeping());
		rest.Step(0.2f);
		CHECK(rest.Height() > 1.0f);

		rest.Step(3.0f);
		REQUIRE(rest.crate.IsSleeping());
		rest.crate.AddForce({ 0.0f, 400.0f, 0.0f });
		CHECK_FALSE(rest.crate.IsSleeping());
		rest.Step(0.2f);
		CHECK(rest.Height() > 0.8f);

		rest.Step(3.0f);
		REQUIRE(rest.crate.IsSleeping());
		rest.crate.SetLinearVelocity({ 0.0f, 4.0f, 0.0f });
		CHECK_FALSE(rest.crate.IsSleeping());
		rest.Step(0.2f);
		CHECK(rest.Height() > 1.0f);

		rest.Step(3.0f);
		REQUIRE(rest.crate.IsSleeping());
		rest.crate.SetAngularVelocity({ 0.0f, 6.0f, 0.0f });
		CHECK_FALSE(rest.crate.IsSleeping());
	}

	TEST_CASE("a push at a point, a torque and an angular impulse wake a sleeping body, and none of nothing does")
	{
		Rest rest;
		const FVector3 corner = { 0.25f, 1.0f, 0.25f };
		const std::vector<std::function<void(const FVector3&)>> pushes =
		{
			[&](const FVector3& p_push) { rest.crate.AddForceAtPoint(p_push, corner); },
			[&](const FVector3& p_push) { rest.crate.AddImpulseAtPoint(p_push, corner); },
			[&](const FVector3& p_push) { rest.crate.AddTorque(p_push); },
			[&](const FVector3& p_push) { rest.crate.AddAngularImpulse(p_push); }
		};

		for (const auto& push : pushes)
		{
			REQUIRE(rest.crate.IsSleeping());
			push(FVector3::Zero);
			CHECK(rest.crate.IsSleeping());
			push({ 0.0f, 0.1f, 0.0f });
			CHECK_FALSE(rest.crate.IsSleeping());
			rest.Step(3.0f);
		}
	}

	TEST_CASE("a sleeping body wakes when what it rests on is removed, moved, made a trigger or goes through it")
	{
		SUBCASE("removed")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.floor.SetEnabled(false);
			rest.Step(1.0f);
			CHECK(rest.Height() < -1.0f);
		}

		SUBCASE("moved down")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.transforms[0]->SetLocalPosition({ 0.0f, -2.0f, 0.0f });
			rest.Step(2.0f);
			CHECK(rest.Height() == doctest::Approx(-1.25f).epsilon(0.05));
		}

		SUBCASE("made a trigger")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.floor.SetTrigger(true);
			rest.Step(1.0f);
			CHECK(rest.Height() < -1.0f);
		}

		SUBCASE("put on a layer the crate goes through")
		{
			Rest rest;
			rest.engine.SetLayersCollide(0, 4, false);
			rest.Step(3.0f); // the change of layers woke it: it sleeps again
			REQUIRE(rest.crate.IsSleeping());
			rest.floor.SetLayer(4);
			rest.Step(1.0f);
			CHECK(rest.Height() < -1.0f);
		}

		SUBCASE("a kinematic platform moved down")
		{
			World world;
			auto& platform = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 1.0f, 0.25f, 1.0f }, 0, false);
			auto& crate = world.AddBox({ 0.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
			world.AddBox({ 0.0f, -3.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
			platform.SetKinematic(true);
			world.Step(3.0f);
			REQUIRE(crate.IsSleeping());

			world.transforms[0]->SetLocalPosition({ 0.0f, -1.0f, 0.0f });
			world.Step(2.0f);
			CHECK(crate.GetTransform().GetWorldPosition().y == doctest::Approx(-0.5f).epsilon(0.05));
		}
	}

	TEST_CASE("a sleeping body wakes when it is moved, when a body appears where it rests, and when gravity changes")
	{
		SUBCASE("moved up into the air")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.transforms[1]->SetLocalPosition({ 0.0f, 3.0f, 0.0f });
			rest.Step(2.0f);
			CHECK(rest.Height() == doctest::Approx(0.75f).epsilon(0.05));
			CHECK_FALSE(rest.Height() == doctest::Approx(3.0f).epsilon(0.05));
		}

		SUBCASE("a static body appears where it rests")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.AddBox({ 0.0f, 0.75f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0);
			CHECK_FALSE(rest.crate.IsSleeping());
		}

		SUBCASE("gravity turned upward")
		{
			Rest rest;
			REQUIRE(rest.crate.IsSleeping());
			rest.engine.SetGravity({ 0.0f, 9.81f, 0.0f });
			CHECK_FALSE(rest.crate.IsSleeping());
			rest.Step(1.0f);
			CHECK(rest.Height() > 3.0f);
		}
	}

	TEST_CASE("bodies at rest that touch keep their contact and trigger events, and stop once one leaves")
	{
		World world;
		auto& floor = world.AddBox({ 0.0f, 0.0f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		auto& trigger = world.AddBox({ 2.0f, 1.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0, true, true);
		auto& crate = world.AddBox({ 0.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);
		auto& inside = world.AddBox({ 2.0f, 1.0f, 0.0f }, { 0.25f, 0.25f, 0.25f }, 0, false);

		int stays = 0, stops = 0, triggerStays = 0, triggerStops = 0;
		floor.CollisionStayEvent += [&](PhysicalObject&) { ++stays; };
		floor.CollisionStopEvent += [&](PhysicalObject&) { ++stops; };
		trigger.TriggerStayEvent += [&](PhysicalObject& p_other) { if (&p_other == &inside) ++triggerStays; };
		trigger.TriggerStopEvent += [&](PhysicalObject& p_other) { if (&p_other == &inside) ++triggerStops; };

		world.Step(3.0f);
		REQUIRE(crate.IsSleeping());
		REQUIRE(inside.IsSleeping());
		CHECK(stops == 0);
		CHECK(triggerStops == 0);

		// Asleep, they still touch: a stay every update, as when they were awake
		const int staysBefore = stays;
		const int triggerStaysBefore = triggerStays;
		world.Step(1.0f);
		CHECK(stays >= staysBefore + 2 * 55); // the crate and the one in the trigger, sixty updates
		CHECK(triggerStays >= triggerStaysBefore + 55);
		CHECK(stops == 0);
		CHECK(triggerStops == 0);

		// Moved out of the trigger, the body stops touching it
		world.transforms[3]->SetLocalPosition({ -3.0f, 1.0f, 0.0f });
		world.Step(2.0f);
		CHECK(triggerStops == 1);
	}
}

namespace
{
#ifdef NDEBUG
	constexpr bool kPhysicsAsserts = false;
#else
	// Jolt's own assertions stop a debug build as soon as a step leaves a contact out
	constexpr bool kPhysicsAsserts = true;
#endif

	/**
	* Dynamic boxes a metre wide in rows, columns and layers, the lowest layer standing at height 0
	* @param p_world
	* @param p_side (the boxes in a row, and the rows in a layer)
	* @param p_layers
	* @param p_spacing (from the centre of a box to the next one's, in metres)
	*/
	void AddHeap(World& p_world, int p_side, int p_layers, float p_spacing)
	{
		for (int index = 0; index < p_side * p_side * p_layers; ++index)
		{
			const float x = static_cast<float>(index % p_side);
			const float y = static_cast<float>(index / (p_side * p_side));
			const float z = static_cast<float>(index / p_side % p_side);
			p_world.AddBox({ x * p_spacing, y * p_spacing + 0.5f, z * p_spacing }, { 0.5f, 0.5f, 0.5f }, 0, false);
		}
	}
}

namespace
{
	/**
	* How deep a crate 30 cm wide goes in a wall that it is pushed into, at the most, from places all along the way it goes
	* in a step
	*/
	float GetDeepest(const PhysicsSettings& p_settings, float p_speed, PhysicalObject::ECollisionDetectionMode p_mode)
	{
		constexpr float kHalf = 0.15f;
		constexpr float kStep = 1.0f / 60.0f;
		constexpr int kPlaces = 20;
		float deepest = 0.0f;

		for (int place = 0; place < kPlaces; ++place)
		{
			World world(p_settings);
			const float away = 0.5f + p_speed * kStep * static_cast<float>(place) / kPlaces;
			world.AddBox({ 0.0f, 0.0f, -1.0f }, { 4.0f, 4.0f, 1.0f }, 0);
			auto& crate = world.AddBox({ 0.0f, 0.0f, away + kHalf }, { kHalf, kHalf, kHalf }, 0, false);
			crate.SetCollisionDetectionMode(p_mode);

			for (int step = 0; step < 60; ++step)
			{
				crate.SetLinearVelocity({ 0.0f, 0.0f, -p_speed });
				world.engine.Update(kStep);
				deepest = std::max(deepest, kHalf - world.transforms.back()->GetWorldPosition().z);
			}
		}

		return deepest;
	}
}

TEST_SUITE("Physics sweep")
{
	using enum PhysicalObject::ECollisionDetectionMode;

	TEST_CASE("a body slower than the threshold goes in a wall by a part of a step, and by less once it is swept")
	{
		PhysicsSettings settings = MakeSettings();
		settings.gravity = {};
		CHECK(GetDeepest(settings, 3.4f, CONTINUOUS) > 0.03f);

		settings.sweepThreshold = 0.02f;
		settings.sweepPenetration = 0.02f;
		for (const float speed : { 0.5f, 1.6f, 3.4f, 6.5f, 30.0f })
		{
			CAPTURE(speed);
			CHECK(GetDeepest(settings, speed, CONTINUOUS) < 0.004f);
		}
	}

	TEST_CASE("a body that does not ask for it is not swept")
	{
		PhysicsSettings settings = MakeSettings();
		settings.gravity = {};
		settings.sweepThreshold = 0.0f;
		settings.sweepPenetration = 0.0f;
		CHECK(GetDeepest(settings, 3.4f, DISCRETE) > 0.03f);
	}
}

TEST_SUITE("Physics engine")
{
	TEST_CASE("an engine created after another is gone gets the new bodies")
	{
		// The first engine must stop listening for new bodies when it is destroyed: the box made afterwards would
		// otherwise reach it in freed memory (which AddressSanitizer reports)
		{
			World first;
			first.AddBox({ 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, 0);
		}

		World second;
		auto& box = second.AddBox({ 0.0f, -5.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, 0);
		second.Step(1.0f / 60.0f);

		const auto hits = second.engine.CastRay({ 0.0f, 0.0f, 0.0f }, kDown, 10.0f);
		REQUIRE(hits.size() == 1);
		CHECK(hits[0].object == &box);
	}

	TEST_CASE("an update gives the time it simulated: whole steps, none short of a step, ten at most")
	{
		constexpr float kStep = 1.0f / 60.0f;
		World world;
		auto& box = world.AddBox({ 0.0f, 10.0f, 0.0f }, { 0.5f, 0.5f, 0.5f }, 0, false);
		box.SetLinearVelocity({ 6.0f, 0.0f, 0.0f });
		float simulated = 0.0f;

		const auto update = [&](float p_steps)
		{
			const float time = world.engine.Update(p_steps * kStep);
			simulated += time;
			return time / kStep;
		};

		// Half a step makes none; three quarters more make one, a quarter left for the next
		CHECK(update(0.5f) == 0.0f);
		CHECK(update(0.75f) == doctest::Approx(1.0f));

		// Two and a half more make two, three quarters left
		CHECK(update(2.5f) == doctest::Approx(2.0f));

		// Twelve and a half more gather thirteen: ten are simulated, the other three dropped, a quarter left
		CHECK(update(12.5f) == doctest::Approx(10.0f));
		CHECK(update(0.5f) == 0.0f);
		CHECK(update(0.5f) == doctest::Approx(1.0f));

		// The box, on no gravity along X and without damping, went as far as the time given says
		CHECK(simulated == doctest::Approx(14.0f * kStep));
		CHECK(box.GetTransform().GetWorldPosition().x == doctest::Approx(6.0f * simulated).epsilon(1e-4));
	}

	TEST_CASE("a step that leaves contacts out says so, once" * doctest::skip(kPhysicsAsserts))
	{
		// Boxes that all touch their neighbours, some 27,000 contacts
		World world;
		AddHeap(world, 24, 16, 0.99f);

		OvTests::LogCapture logs;
		world.Step(0.1f);
		CHECK(logs.Count(OvDebug::ELogLevel::LOG_ERROR) == 1);
	}
}

namespace
{
	/**
	* Two capsules standing one on the other in the air, the upper one joined to the lower one, the root
	*/
	struct Puppet : World
	{
		std::unique_ptr<OvPhysics::Entities::Ragdoll> ragdoll;

		/**
		* @param p_range (what changes the joint's range, if anything)
		* @param p_settings
		* @param p_linearVelocity
		*/
		explicit Puppet(
			const std::function<void(OvPhysics::Settings::RagdollPartSettings&)>& p_range = nullptr,
			const PhysicsSettings& p_settings = MakeSettings(),
			const FVector3& p_linearVelocity = FVector3::Zero
		) : World(p_settings)
		{
			OvPhysics::Settings::RagdollPartSettings root;
			root.position = { 0.0f, 10.0f, 0.0f };
			root.capsuleEnd = { 0.0f, 0.4f, 0.0f };
			root.radius = 0.08f;
			root.mass = 5.0f;

			OvPhysics::Settings::RagdollPartSettings upper = root;
			upper.parent = 0;
			upper.position = { 0.0f, 10.4f, 0.0f };
			upper.radius = 0.06f;
			upper.swingLimit = std::numbers::pi_v<float> / 3.0f;
			upper.twistLimit = std::numbers::pi_v<float> / 6.0f;

			if (p_range)
			{
				p_range(upper);
			}

			ragdoll = engine.CreateRagdoll({ root, upper }, p_linearVelocity);
		}

		~Puppet()
		{
			ragdoll.reset();
		}

		/**
		* The angle, in degrees, between the upper part's rotation over the root and the given one
		*/
		float JointError(const FQuaternion& p_rotation) const
		{
			const FQuaternion local = FQuaternion::Inverse(ragdoll->GetPartRotation(0)) * ragdoll->GetPartRotation(1);
			const FQuaternion difference = FQuaternion::Normalize(FQuaternion::Inverse(p_rotation) * local);
			return 2.0f * std::acos(std::min(std::abs(difference.w), 1.0f)) * 180.0f / std::numbers::pi_v<float>;
		}
	};

	FQuaternion AboutX(float p_degrees)
	{
		const float half = p_degrees * std::numbers::pi_v<float> / 360.0f;
		return { std::sin(half), 0.0f, 0.0f, std::cos(half) };
	}

	FQuaternion AboutZ(float p_degrees)
	{
		const float half = p_degrees * std::numbers::pi_v<float> / 360.0f;
		return { 0.0f, 0.0f, std::sin(half), std::cos(half) };
	}

	/**
	* The range of a knee: from straight, where the puppet stands, to 140 degrees about X, and next to nothing to the sides
	*/
	void BendAsKnee(OvPhysics::Settings::RagdollPartSettings& p_part)
	{
		p_part.restRotation = AboutX(70.0f);
		p_part.swingAxis = FVector3{ 1.0f, 0.0f, 0.0f };
		p_part.swingLimit = 70.0f * std::numbers::pi_v<float> / 180.0f;
		p_part.swingAcrossLimit = 3.0f * std::numbers::pi_v<float> / 180.0f;
	}

	bool IsFinite(const FVector3& p_vector)
	{
		return std::isfinite(p_vector.x) && std::isfinite(p_vector.y) && std::isfinite(p_vector.z);
	}
}

TEST_SUITE("Passive ragdolls")
{
	TEST_CASE("a crowd of them is simulated, whatever a step takes of the memory set aside for it")
	{
		constexpr size_t kParts = 16;
		constexpr size_t kRagdolls = 200;

		// Bodies of as many parts as a person's, one hanging from the other
		std::vector<OvPhysics::Settings::RagdollPartSettings> parts(kParts);
		PhysicsEngine engine(MakeSettings());
		std::vector<std::unique_ptr<OvPhysics::Entities::Ragdoll>> ragdolls;

		for (size_t index = 0; index < kRagdolls; ++index)
		{
			for (size_t part = 0; part < kParts; ++part)
			{
				parts[part].parent = static_cast<int>(part) - 1;
				parts[part].position = { static_cast<float>(index), 0.3f * static_cast<float>(part), 0.0f };
				parts[part].capsuleEnd = { 0.0f, 0.3f, 0.0f };
				parts[part].radius = 0.08f;
				parts[part].mass = 5.0f;
			}

			ragdolls.push_back(engine.CreateRagdoll(parts, FVector3::Zero));
			REQUIRE(ragdolls.back());
		}

		engine.Update(0.1f);

		const auto fell = [](const auto& p_ragdoll) { return p_ragdoll->GetPartPosition(0).y < -0.01f; };
		CHECK(std::count_if(ragdolls.begin(), ragdolls.end(), fell) == static_cast<std::ptrdiff_t>(kRagdolls));
	}

	TEST_CASE("the masses are evened out along the limbs, or kept as they are given")
	{
		// A light part on a heavy one, their middles 0.4 m apart
		const auto GetShareAbove = [](bool p_keepMasses)
		{
			World world;
			std::vector<OvPhysics::Settings::RagdollPartSettings> parts(2);

			for (int index = 0; index < 2; ++index)
			{
				auto& part = parts[index];
				part.parent = index - 1;
				part.position = { 0.0f, 10.0f + 0.4f * index, 0.0f };
				part.capsuleEnd = { 0.0f, 0.4f, 0.0f };
				part.mass = index == 0 ? 19.0f : 1.0f;
			}

			const auto ragdoll = world.engine.CreateRagdoll(parts, FVector3::Zero, p_keepMasses);
			REQUIRE(ragdoll);
			CHECK(ragdoll->GetMass() == doctest::Approx(20.0f).epsilon(0.01));

			return (ragdoll->GetCenterOfMass().y - 10.2f) / 0.4f;
		};

		CHECK(GetShareAbove(true) == doctest::Approx(0.05f).epsilon(0.01));
		CHECK(GetShareAbove(false) == doctest::Approx(0.8f / 1.8f).epsilon(0.01));
	}

	TEST_CASE("a part comes out of the ground it landed in, however short it is and whichever way it stands")
	{
		constexpr float kRadius = 0.1f;

		// The length of the part, over its radius: a ball, hardly longer, which is made one, and long
		for (const float length : { 2.0f, 2.5f, 3.0f, 6.0f })
		{
			for (const float tilt : { 0.0f, 10.0f, 90.0f })
			{
				World world;
				world.AddBox({ 0.0f, -0.5f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);

				// In the ground by most of its radius, as after a hard fall
				const float half = length < 2.6f ? 0.0f : (length * 0.5f - 1.0f) * kRadius;
				const float stands = kRadius + half * std::cos(tilt * std::numbers::pi_v<float> / 180.0f);
				OvPhysics::Settings::RagdollPartSettings part;
				part.radius = kRadius;
				part.mass = 5.0f;
				part.capsuleStart = { 0.0f, -length * kRadius * 0.5f, 0.0f };
				part.capsuleEnd = part.capsuleStart * -1.0f;
				part.position = { 0.0f, stands - 0.07f, 0.0f };
				part.rotation = FQuaternion{ FVector3{ tilt, 0.0f, 0.0f } };

				const auto ragdoll = world.engine.CreateRagdoll({ part }, FVector3::Zero);
				REQUIRE(ragdoll);

				// Before it has had the time to fall over
				float highest = 0.0f;
				for (int step = 0; step < 15; ++step)
				{
					world.Step(1.0f / 60.0f);
					highest = std::max(highest, ragdoll->GetPartPosition(0).y);
				}

				INFO("length ", length, " radii, tilted by ", tilt);
				CHECK(highest > stands - 0.03f);
			}
		}
	}

	TEST_CASE("a part wider than its capsule is a slab, along its axis for its width")
	{
		constexpr float kRadius = 0.05f;
		constexpr float kLength = 0.4f;
		constexpr float kWidth = 0.3f;

		// A part that starts at some height, its capsule along X, across a slope or not: how high it goes before it has had the
		// time to fall over, then a second later how far it is and how high it lies
		struct Outcome { float highest; float gone; float lies; };
		const auto Lay = [](float p_width, const FVector3& p_axis, float p_height, float p_slope)
		{
			World world;
			world.AddBox({ 0.0f, -0.5f, 0.0f }, { 20.0f, 0.5f, 20.0f }, 3);
			world.engine.SetGravity(FQuaternion{ FVector3{ p_slope, 0.0f, 0.0f } } * FVector3{ 0.0f, -9.81f, 0.0f });

			OvPhysics::Settings::RagdollPartSettings part;
			part.radius = kRadius;
			part.width = p_width;
			part.widthAxis = p_axis;
			part.mass = 5.0f;
			part.capsuleStart = { -kLength * 0.5f, 0.0f, 0.0f };
			part.capsuleEnd = { kLength * 0.5f, 0.0f, 0.0f };
			part.position = { 0.0f, p_height, 0.0f };

			const auto ragdoll = world.engine.CreateRagdoll({ part }, FVector3::Zero);
			REQUIRE(ragdoll);

			float highest = 0.0f;
			for (int step = 0; step < 75; ++step)
			{
				world.Step(1.0f / 60.0f);
				highest = step < 15 ? std::max(highest, ragdoll->GetPartPosition(0).y) : highest;
			}

			const FVector3 end = ragdoll->GetPartPosition(0);
			return Outcome{ highest, FVector3::Length({ end.x, 0.0f, end.z }), end.y };
		};

		const FVector3 up{ 0.0f, 1.0f, 0.0f };
		const FVector3 ahead{ 0.0f, 0.0f, 1.0f };

		// On its edge, in the ground by 7 cm, it comes out of it, its axis squared with the capsule: its capsule would be over it
		for (const FVector3& axis : { up, FVector3{ 1.0f, 1.0f, 0.0f } })
		{
			const float highest = Lay(kWidth, axis, kWidth * 0.5f - 0.07f, 0.0f).highest;
			CHECK(highest > kWidth * 0.5f - 0.03f);
			CHECK(highest < kWidth * 0.5f + 0.001f);
		}

		// It lies flat as low as its capsule
		CHECK(std::abs(Lay(kWidth, ahead, kRadius, 0.0f).lies - kRadius) < 0.001f);

		// Across a slope of 15 degrees, a capsule rolls down, and a slab stays
		CHECK(Lay(0.0f, ahead, kRadius, 15.0f).gone > 0.5f);
		CHECK(Lay(kWidth, ahead, kRadius, 15.0f).gone < 0.02f);

		// One that is no wider than its capsule is a capsule
		CHECK(Lay(kRadius * 2.0f, ahead, kRadius, 15.0f).gone > 0.5f);
	}
}

TEST_SUITE("Driven ragdolls")
{
	TEST_CASE("a driven ragdoll's root follows a moving target without trailing behind, its joints holding the pose")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		CHECK_FALSE(puppet.ragdoll->IsDriven());
		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) == 0.0f);

		puppet.ragdoll->SetDriven(true);
		CHECK(puppet.ragdoll->IsDriven());

		float time = 0.0f;
		for (int step = 0; step < 120; ++step)
		{
			puppet.ragdoll->SetRootTarget({ 2.0f * time, 10.0f, 0.0f }, FQuaternion::Identity);
			puppet.Step(1.0f / 60.0f);
			time += 1.0f / 60.0f;
		}

		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) < 0.01f);
		CHECK(puppet.ragdoll->GetPartPosition(0).x == doctest::Approx(2.0f * time).epsilon(0.01));
		CHECK(puppet.ragdoll->GetPartPosition(0).y == doctest::Approx(10.0f).epsilon(0.002));
		CHECK(puppet.ragdoll->GetPartLinearVelocity(0).x == doctest::Approx(2.0f).epsilon(0.05));

		// The upper part stands on the root as it was made, an inverted pendulum held up by its motors
		CHECK(puppet.JointError(FQuaternion::Identity) < 3.0f);
		CHECK(puppet.ragdoll->GetPartPosition(1).y == doctest::Approx(10.4f).epsilon(0.002));
	}

	TEST_CASE("a driven ragdoll that starts on the move goes on at its speed from its first target")
	{
		constexpr float kStep = 1.0f / 60.0f;
		const FVector3 velocity = { 5.0f, 0.0f, 0.0f };

		// How far it is from where its target goes, at most, in the two steps of its first frame at 30 frames a second
		const auto GetFurthest = [&](const FVector3& p_targetVelocity)
		{
			Puppet puppet(nullptr, MakeSettings(), velocity);
			REQUIRE(puppet.ragdoll);
			puppet.ragdoll->SetDriven(true, p_targetVelocity);
			puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);

			float furthest = 0.0f;
			for (int step = 1; step <= 2; ++step)
			{
				puppet.Step(kStep);
				furthest = std::max(furthest, std::abs(puppet.ragdoll->GetPartPosition(0).x - velocity.x * kStep * static_cast<float>(step)));
			}

			return furthest;
		};

		const float told = GetFurthest(velocity);
		const float still = GetFurthest(FVector3::Zero);
		CAPTURE(told);
		CAPTURE(still);

		// Held to a target that does not move, it is braked at once
		CHECK(told < 0.005f);
		CHECK(still > 0.1f);
	}

	TEST_CASE("a joint turns its part to its target, the closer the stronger, and a limp one falls over")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		const FQuaternion target = AboutZ(40.0f);
		puppet.ragdoll->SetPartTarget(1, target);

		const auto Hold = [&](float p_seconds)
		{
			for (float time = 0.0f; time < p_seconds; time += 1.0f / 60.0f)
			{
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.Step(1.0f / 60.0f);
			}
		};

		Hold(1.0f);
		const float stiff = puppet.JointError(target);
		CHECK(stiff < 3.0f);

		puppet.ragdoll->SetPartStrength(1, 0.2f);
		Hold(1.0f);
		const float soft = puppet.JointError(target);
		CHECK(soft > stiff);

		// Limp, the upper part falls to its joint's limit, 60 degrees from the root, past the target
		puppet.ragdoll->SetPartStrength(1, 0.0f);
		Hold(2.0f);
		CHECK(puppet.JointError(target) > 10.0f);
		CHECK(puppet.JointError(FQuaternion::Identity) > 50.0f);

		puppet.ragdoll->SetPartStrength(1, 1.0f);
		Hold(1.5f);
		CHECK(puppet.JointError(target) < 3.0f);
	}

	TEST_CASE("a joint made for what it carries gives way less to a shove, and brings the part back")
	{
		// A short, light part under a long, heavy one, as a lower back under a chest. The furthest its joint turns under
		// a shove, and where it is left
		const auto Shove = [](float p_load)
		{
			World world;
			const float heights[] = { 10.0f, 10.3f, 10.4f, 10.9f };
			const float masses[] = { 10.0f, 1.0f, 20.0f };
			std::vector<OvPhysics::Settings::RagdollPartSettings> parts(3);

			for (int index = 0; index < 3; ++index)
			{
				auto& part = parts[index];
				part.parent = index - 1;
				part.position = { 0.0f, heights[index], 0.0f };
				part.capsuleEnd = { 0.0f, heights[index + 1] - heights[index], 0.0f };
				part.radius = 0.05f;
				part.mass = masses[index];
				part.swingLimit = std::numbers::pi_v<float> / 2.0f;
				part.twistLimit = std::numbers::pi_v<float> / 2.0f;
			}

			const auto ragdoll = world.engine.CreateRagdoll(parts, FVector3::Zero);
			REQUIRE(ragdoll);
			ragdoll->SetJointLoad(p_load);
			ragdoll->SetDriven(true);
			float most = 0.0f, left = 0.0f;

			for (int step = 0; step < 120; ++step)
			{
				if (step == 30)
				{
					ragdoll->AddImpulse(2, { 20.0f, 0.0f, 0.0f });
				}

				ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				ragdoll->SetPartTarget(1, FQuaternion::Identity);
				ragdoll->SetPartTarget(2, FQuaternion::Identity);
				world.Step(1.0f / 60.0f);

				const FQuaternion local = FQuaternion::Inverse(ragdoll->GetPartRotation(0)) * ragdoll->GetPartRotation(1);
				left = 2.0f * std::acos(std::min(std::abs(local.w), 1.0f)) * 180.0f / std::numbers::pi_v<float>;
				most = std::max(most, left);
			}

			return std::make_pair(most, left);
		};

		const auto [alone, aloneLeft] = Shove(1.0f);
		const auto [loaded, loadedLeft] = Shove(50.0f);
		CAPTURE(alone);
		CAPTURE(aloneLeft);
		CHECK(loaded < 0.5f * alone);
		CHECK(loadedLeft < 1.0f);
	}

	TEST_CASE("a joint with a range bends about its axis, from one end of the range to the other, and no further")
	{
		constexpr float kDegrees = std::numbers::pi_v<float> / 180.0f;

		struct Reach
		{
			float bent = 0.0f;
			float back = 0.0f;
			float aside = 0.0f;
			float left = 0.0f;
		};

		// How far a knee's limp upper part goes each way as an impulse throws it, and where it is left, in degrees from
		// the root
		const auto Throw = [](const FVector3& p_impulse)
		{
			Puppet puppet(BendAsKnee);
			REQUIRE(puppet.ragdoll);
			puppet.ragdoll->SetDriven(true);
			puppet.ragdoll->SetPartStrength(1, 0.0f);
			puppet.ragdoll->AddImpulse(1, p_impulse);
			Reach reach;

			for (int step = 0; step < 120; ++step)
			{
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.Step(1.0f / 60.0f);

				const FVector3 up = FQuaternion::Inverse(puppet.ragdoll->GetPartRotation(0)) * puppet.ragdoll->GetPartRotation(1) * FVector3::Up;
				const float bend = std::atan2(up.z, up.y) / kDegrees;
				reach.left = bend;
				reach.bent = std::max(reach.bent, bend);
				reach.back = std::min(reach.back, bend);
				reach.aside = std::max(reach.aside, std::abs(std::asin(std::clamp(up.x, -1.0f, 1.0f)) / kDegrees));
			}

			return reach;
		};

		const Reach forward = Throw({ 0.0f, 0.0f, 8.0f });
		CAPTURE(forward.bent);
		CAPTURE(forward.back);

		// It hangs from the end of its range. A joint past its limit is brought back at the next step
		CHECK(forward.left == doctest::Approx(140.0f).epsilon(0.01));
		CHECK(forward.bent < 150.0f);
		CHECK(forward.back > -3.0f);

		const Reach backward = Throw({ 0.0f, 0.0f, -8.0f });
		CAPTURE(backward.back);
		CHECK(backward.back > -5.0f);

		const Reach sideways = Throw({ 8.0f, 0.0f, 0.0f });
		CAPTURE(sideways.aside);
		CHECK(sideways.aside < 8.0f);

		// Without a range, the same throw takes it to the end of its cone, whichever way
		Puppet free;
		REQUIRE(free.ragdoll);
		free.ragdoll->SetDriven(true);
		free.ragdoll->SetPartStrength(1, 0.0f);
		free.ragdoll->AddImpulse(1, { 8.0f, 0.0f, 0.0f });
		free.Step(0.5f);
		CHECK(free.JointError(FQuaternion::Identity) > 40.0f);
	}

	TEST_CASE("a light part thrown hard from a body that is held stays within the range of its joint")
	{
		for (const float side : { 1.0f, -1.0f })
		{
			Puppet puppet([](OvPhysics::Settings::RagdollPartSettings& p_part)
			{
				BendAsKnee(p_part);
				p_part.mass = 0.5f;
			});
			REQUIRE(puppet.ragdoll);
			puppet.ragdoll->SetDriven(true);
			puppet.ragdoll->SetPartStrength(1, 0.0f);
			puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
			puppet.ragdoll->AddImpulse(1, { side * 10.0f, 0.0f, 0.0f });
			float aside = 0.0f;

			for (int step = 0; step < 30; ++step)
			{
				puppet.Step(1.0f / 60.0f);

				const FVector3 up = FQuaternion::Inverse(puppet.ragdoll->GetPartRotation(0)) * puppet.ragdoll->GetPartRotation(1) * FVector3::Up;
				aside = std::max(aside, std::abs(std::asin(std::clamp(up.x, -1.0f, 1.0f))) * 180.0f / std::numbers::pi_v<float>);
			}

			// A knee bends by 3 degrees to a side
			CAPTURE(side);
			CHECK(aside < 5.0f);
		}
	}

	TEST_CASE("a driven joint reaches the targets in its range, and stops at its end for those out of it")
	{
		Puppet puppet(BendAsKnee);
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		// The target is given at every step: between two, it goes on at the speed it had
		const auto Bend = [&](float p_degrees)
		{
			for (int step = 0; step < 90; ++step)
			{
				puppet.ragdoll->SetPartTarget(1, AboutX(p_degrees));
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.Step(1.0f / 60.0f);
			}
		};

		for (const float bend : { 20.0f, 70.0f, 120.0f, 0.0f })
		{
			CAPTURE(bend);
			Bend(bend);
			CHECK(puppet.JointError(AboutX(bend)) < 3.0f);
		}

		// Asked to bend backwards, it stays straight
		Bend(-40.0f);
		CHECK(puppet.JointError(FQuaternion::Identity) < 3.0f);
	}

	TEST_CASE("a root let go falls with the ragdoll, and is pulled back once held again")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);
		puppet.ragdoll->SetRootStrength(0.0f);
		CHECK(puppet.ragdoll->GetRootStrength() == 0.0f);

		const auto Hold = [&](float p_seconds)
		{
			for (float time = 0.0f; time < p_seconds; time += 1.0f / 60.0f)
			{
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.Step(1.0f / 60.0f);
			}
		};

		Hold(0.5f);
		CHECK(puppet.ragdoll->GetPartPosition(0).y < 9.0f);
		CHECK(puppet.ragdoll->GetRootOffset().y < -1.0f);

		puppet.ragdoll->SetRootStrength(1.0f);
		Hold(1.5f);
		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) < 0.02f);

		// No longer driven, it hangs loose again and falls
		puppet.ragdoll->SetDriven(false);
		CHECK_FALSE(puppet.ragdoll->IsDriven());
		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) == 0.0f);
		puppet.Step(0.5f);
		CHECK(puppet.ragdoll->GetPartPosition(0).y < 9.0f);
	}

	TEST_CASE("a part put on another layer collides as that layer does, and no other part with it")
	{
		// The ragdoll's layer goes through the floor, the floor's own does not
		PhysicsSettings settings = MakeSettings();
		settings.collisionMasks[3] &= static_cast<uint16_t>(~(1u << settings.ragdollLayer));

		Puppet puppet(nullptr, settings);
		REQUIRE(puppet.ragdoll);
		puppet.AddBox({ 0.0f, 8.5f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 3);
		CHECK(puppet.ragdoll->GetPartLayer(0) == settings.ragdollLayer);

		// The upper part alone is stopped by the floor, at 9 m: the root hangs under it
		puppet.ragdoll->SetPartLayer(1, 3);
		CHECK(puppet.ragdoll->GetPartLayer(0) == settings.ragdollLayer);
		CHECK(puppet.ragdoll->GetPartLayer(1) == 3);
		puppet.Step(3.0f);
		CHECK(puppet.ragdoll->GetPartPosition(1).y > 8.9f);
		CHECK(puppet.ragdoll->GetPartPosition(0).y < 8.9f);

		// Asleep on the floor, it falls once it goes through it
		puppet.Step(5.0f);
		puppet.ragdoll->SetPartLayer(1, settings.ragdollLayer);
		puppet.Step(1.0f);
		CHECK(puppet.ragdoll->GetPartPosition(1).y < 8.0f);

		// A layer that is not one is the last one
		puppet.ragdoll->SetPartLayer(0, 99);
		CHECK(puppet.ragdoll->GetPartLayer(0) == PhysicsSettings::kLayerCount - 1);
	}

	TEST_CASE("a joint left a share of its range stays within it, and has the whole of it back")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);
		puppet.ragdoll->SetPartStrength(1, 0.0f);

		// Limp, the upper part leans over as far as it may: 60 degrees with the whole range
		const auto Lean = [&puppet](float p_share)
		{
			puppet.ragdoll->SetPartRange(1, p_share);
			puppet.ragdoll->AddImpulse(1, { 0.5f, 0.0f, 0.0f });

			for (int step = 0; step < 120; ++step)
			{
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.Step(1.0f / 60.0f);
			}

			return puppet.JointError(FQuaternion::Identity);
		};

		CHECK(puppet.ragdoll->GetPartRange(1) == 1.0f);
		CHECK(Lean(1.0f) == doctest::Approx(60.0f).epsilon(0.05));
		CHECK(Lean(0.5f) == doctest::Approx(30.0f).epsilon(0.05));
		CHECK(puppet.ragdoll->GetPartRange(1) == 0.5f);
		CHECK(Lean(1.0f) == doctest::Approx(60.0f).epsilon(0.05));

		// Out of 0 to 1, it is clamped, and one that is no number is the whole range. The root has no joint
		puppet.ragdoll->SetPartRange(1, -1.0f);
		CHECK(puppet.ragdoll->GetPartRange(1) == 0.0f);
		puppet.ragdoll->SetPartRange(1, std::numeric_limits<float>::quiet_NaN());
		CHECK(puppet.ragdoll->GetPartRange(1) == 1.0f);
		puppet.ragdoll->SetPartRange(0, 0.5f);
		CHECK(puppet.ragdoll->GetPartRange(0) == 1.0f);
	}

	TEST_CASE("a joint solved more finely gives less as a heavy part falls on a light one")
	{
		// A heavy part that comes down on the light one it carries below, leaning, as a trunk on a forearm. The furthest
		// their joint turns, whose range ends at 10 degrees
		const auto Fall = [](uint32_t p_velocity, uint32_t p_position)
		{
			World world;
			world.AddBox({ 0.0f, -0.5f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 0);
			const FQuaternion lean = AboutZ(30.0f);
			std::vector<OvPhysics::Settings::RagdollPartSettings> parts(2);
			parts[0].position = { 0.0f, 1.0f, 0.0f };
			parts[0].rotation = lean;
			parts[0].capsuleEnd = { 0.0f, 0.4f, 0.0f };
			parts[0].radius = 0.1f;
			parts[0].mass = 30.0f;
			parts[1] = parts[0];
			parts[1].parent = 0;
			parts[1].capsuleEnd = { 0.0f, -0.3f, 0.0f };
			parts[1].radius = 0.04f;
			parts[1].mass = 1.0f;
			parts[1].swingLimit = 10.0f * std::numbers::pi_v<float> / 180.0f;

			const auto ragdoll = world.engine.CreateRagdoll(parts, { 0.0f, -6.0f, 0.0f }, true);
			REQUIRE(ragdoll);
			ragdoll->SetDriven(true);
			ragdoll->SetRootStrength(0.0f);
			ragdoll->SetPartStrength(1, 0.0f);
			ragdoll->SetIterations(p_velocity, p_position);
			float most = 0.0f;

			for (int step = 0; step < 60; ++step)
			{
				world.Step(1.0f / 60.0f);
				const FQuaternion local = FQuaternion::Inverse(ragdoll->GetPartRotation(0)) * ragdoll->GetPartRotation(1);
				most = std::max(most, 2.0f * std::acos(std::min(std::abs(local.w), 1.0f)) * 180.0f / std::numbers::pi_v<float>);
			}

			return most;
		};

		const float asDriven = Fall(0, 0);
		const float finely = Fall(100, 60);
		CAPTURE(asDriven);
		CAPTURE(finely);
		CHECK(asDriven > 15.0f);
		CHECK(finely < asDriven - 3.0f);
		CHECK(Fall(30, 8) == asDriven);
	}

	TEST_CASE("a target that jumps is taken as still, not as a speed")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
		puppet.Step(1.0f / 60.0f);

		const FVector3 far = { 100.0f, 10.0f, 0.0f };
		puppet.ragdoll->SetRootTarget(far, FQuaternion::Identity);
		puppet.Step(1.0f / 60.0f);

		// Where the target stands now: the root's place less its offset from it
		const FVector3 target = puppet.ragdoll->GetPartPosition(0) - puppet.ragdoll->GetRootOffset();
		CHECK(target.x == doctest::Approx(far.x).epsilon(0.0001));
		CHECK(target.y == doctest::Approx(far.y).epsilon(0.0001));
	}

	TEST_CASE("strengths are clamped, a value that is not a number counts as none, and bad targets are ignored")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		const float nan = std::numeric_limits<float>::quiet_NaN();

		puppet.ragdoll->SetPartStrength(1, 3.0f);
		CHECK(puppet.ragdoll->GetPartStrength(1) == 1.0f);
		puppet.ragdoll->SetPartStrength(1, -2.0f);
		CHECK(puppet.ragdoll->GetPartStrength(1) == 0.0f);
		puppet.ragdoll->SetPartStrength(1, nan);
		CHECK(puppet.ragdoll->GetPartStrength(1) == 0.0f);
		puppet.ragdoll->SetPartStrength(1, 0.5f);
		CHECK(puppet.ragdoll->GetPartStrength(1) == 0.5f);
		CHECK(puppet.ragdoll->GetPartStrength(7) == 0.0f);
		puppet.ragdoll->SetPartStrength(7, 1.0f); // No such part: nothing happens

		puppet.ragdoll->SetRootStrength(nan);
		CHECK(puppet.ragdoll->GetRootStrength() == 0.0f);
		puppet.ragdoll->SetJointLoad(nan);
		CHECK(puppet.ragdoll->GetJointLoad() == 1.0f);
		puppet.ragdoll->SetJointLoad(0.5f);
		CHECK(puppet.ragdoll->GetJointLoad() == 1.0f);
		puppet.ragdoll->SetRootStrength(4.0f);
		CHECK(puppet.ragdoll->GetRootStrength() == 1.0f);

		puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
		puppet.ragdoll->SetRootTarget({ nan, 10.0f, 0.0f }, FQuaternion::Identity);
		puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, { nan, 0.0f, 0.0f, 1.0f });
		puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f });
		puppet.ragdoll->SetPartTarget(1, { nan, 0.0f, 0.0f, 1.0f });
		puppet.ragdoll->SetPartTarget(1, { 0.0f, 0.0f, 0.0f, 0.0f });
		puppet.ragdoll->SetPartTarget(0, AboutZ(90.0f)); // The root has no joint
		puppet.Step(1.0f);

		for (size_t part = 0; part < puppet.ragdoll->GetPartCount(); ++part)
		{
			CHECK(IsFinite(puppet.ragdoll->GetPartPosition(part)));
			CHECK(IsFinite(puppet.ragdoll->GetPartLinearVelocity(part)));
			CHECK(IsFinite(puppet.ragdoll->GetPartAngularVelocity(part)));
		}

		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) < 0.02f);
		CHECK(puppet.JointError(FQuaternion::Identity) < 5.0f);
	}

	TEST_CASE("targets taken between two steps are met at their own time, and the parts are read at it")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		// Frames drawn at 90 per second, between the steps: each sets the targets for its own time, which the
		// simulation is behind of by the time gathered toward its next step
		constexpr float frame = 1.0f / 90.0f;
		float time = 0.0f;

		// The upper part swings to and fro, 30 degrees each way, a step behind it would trail by some 3 degrees
		const auto swing = [](float p_time) { return AboutZ(30.0f * std::sin(6.0f * p_time)); };
		float worstRoot = 0.0f;
		float worstJoint = 0.0f;

		for (int index = 0; index < 180; ++index)
		{
			puppet.engine.Update(frame);
			time += frame;

			const float ahead = puppet.engine.GetTimeSinceStep();
			CHECK(ahead >= 0.0f);
			CHECK(ahead < 1.0f / 60.0f);

			if (index >= 60)
			{
				// Where the frame shows the parts, against where the previous frame's targets have moved on to
				const FVector3 root = puppet.ragdoll->GetPartPosition(0, ahead);
				worstRoot = std::max(worstRoot, std::abs(root.x - 2.0f * time));

				const FQuaternion local = FQuaternion::Inverse(puppet.ragdoll->GetPartRotation(0, ahead)) * puppet.ragdoll->GetPartRotation(1, ahead);
				const FQuaternion difference = FQuaternion::Normalize(FQuaternion::Inverse(swing(time)) * local);
				worstJoint = std::max(worstJoint, 2.0f * std::acos(std::min(std::abs(difference.w), 1.0f)) * 180.0f / std::numbers::pi_v<float>);
			}

			puppet.ragdoll->SetRootTarget({ 2.0f * time, 10.0f, 0.0f }, FQuaternion::Identity, ahead);
			puppet.ragdoll->SetPartTarget(1, swing(time), ahead);
		}

		// A step behind, the root would trail by 2 m/s over up to a step: some 3 centimetres
		CHECK(worstRoot < 0.002f);
		CHECK(worstJoint < 1.0f);
	}

	TEST_CASE("a part that goes fast to the end of its range is not read past it between two steps")
	{
		constexpr float step = 1.0f / 60.0f;

		// The end of the range, and the way to turn past it: about the axis the part swings about, then about the one it twists
		// about
		const std::vector<std::pair<float, std::function<FQuaternion(float)>>> ways =
		{
			{ 60.0f, AboutX },
			{ 30.0f, [](float p_degrees)
				{
					const float half = p_degrees * std::numbers::pi_v<float> / 360.0f;
					return FQuaternion{ 0.0f, std::sin(half), 0.0f, std::cos(half) };
				} }
		};

		for (const auto& [end, turn] : ways)
		{
			CAPTURE(end);
			Puppet puppet;
			REQUIRE(puppet.ragdoll);
			puppet.ragdoll->SetDriven(true);
			puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);

			// How far the upper part is turned over the root, a while past the last step
			const auto GetTurned = [&](float p_time)
			{
				const FQuaternion local = FQuaternion::Inverse(puppet.ragdoll->GetPartRotation(0, p_time)) * puppet.ragdoll->GetPartRotation(1, p_time);
				return 2.0f * std::acos(std::min(std::abs(local.w), 1.0f)) * 180.0f / std::numbers::pi_v<float>;
			};

			float furthest = 0.0f;

			for (int index = 0; index < 30; ++index)
			{
				// 480 degrees a second, to well past the end
				puppet.ragdoll->SetPartTarget(1, turn(std::min(index * 8.0f, end + 40.0f)));
				const float before = GetTurned(0.0f);
				puppet.Step(step);

				// Read before the last step, it is between the last two
				CHECK(GetTurned(-step) == doctest::Approx(before).epsilon(0.01));
				CHECK(GetTurned(-0.5f * step) == doctest::Approx(0.5f * (before + GetTurned(0.0f))).epsilon(0.01));

				// How far it would be by the next step, at the speed it goes at
				const FVector3 speed = puppet.ragdoll->GetPartAngularVelocity(1) - puppet.ragdoll->GetPartAngularVelocity(0);
				const float turned = GetTurned(0.0f);
				const float further = turned + FVector3::Length(speed) * step * 180.0f / std::numbers::pi_v<float>;
				furthest = std::max(furthest, further);

				for (const float share : { 0.25f, 0.5f, 1.0f })
				{
					CHECK(GetTurned(step * share) < std::max(end, turned) + 0.2f);
				}

				// Within its range, it is read where it goes
				if (further < end - 1.0f)
				{
					CHECK(GetTurned(step) == doctest::Approx(further).epsilon(0.05));
				}
			}

			// It got to the end, fast enough to be read past it
			CHECK(GetTurned(0.0f) > end - 1.0f);
			CHECK(furthest > end + 5.0f);

			// One that is past its range already is read from where it is, and no further past
			const float turned = GetTurned(0.0f);
			puppet.ragdoll->SetPartRange(1, 0.5f);
			CHECK(GetTurned(0.0001f) == doctest::Approx(turned).epsilon(0.01));
			CHECK(GetTurned(step) < turned + 0.2f);
		}
	}

	TEST_CASE("a driven ragdoll let go as it goes along is drawn as going along, and so is one held again")
	{
		constexpr float frame = 1.0f / 90.0f;
		constexpr float speed = 3.0f;

		PhysicsSettings settings = MakeSettings();
		settings.gravity = FVector3::Zero;
		Puppet puppet(nullptr, settings);
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);

		float gone = 0.0f;
		float drawn = 0.0f;

		// A second to gather speed, one let go, one held again
		for (int index = 0; index < 270; ++index)
		{
			const bool held = index < 90 || index >= 180;

			puppet.ragdoll->SetRootStrength(held ? 1.0f : 0.0f);
			puppet.engine.Update(frame);

			// Its target goes ahead, and with it while it is let go
			const float ahead = speed * puppet.engine.GetTimeSinceStep();
			gone = held ? gone + speed * frame : puppet.ragdoll->GetPartPosition(0).x + ahead;
			puppet.ragdoll->SetRootTarget({ gone, 10.0f, 0.0f }, FQuaternion::Identity, puppet.engine.GetTimeSinceStep());

			const float shown = puppet.ragdoll->GetPartPosition(0, puppet.ragdoll->GetDrawnTime(puppet.engine.GetTimeSinceStep())).x;

			if (index > 45)
			{
				CAPTURE(index);
				CHECK((shown - drawn) / frame == doctest::Approx(speed).epsilon(0.2));
			}

			drawn = shown;
		}
	}

	TEST_CASE("a driven ragdoll let go is drawn between its last two steps, where the ground has stopped it")
	{
		constexpr float step = 1.0f / 60.0f;
		constexpr float frame = 1.0f / 90.0f;

		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.AddBox({ 0.0f, 7.5f, 0.0f }, { 5.0f, 0.5f, 5.0f }, 0);
		puppet.ragdoll->SetDriven(true);
		puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
		puppet.Step(step);

		// Held, it is drawn at the frame's time
		CHECK(puppet.ragdoll->GetDrawnTime(0.01f) == doctest::Approx(0.01f));

		puppet.ragdoll->SetRootStrength(0.0f);
		float before = puppet.ragdoll->GetPartPosition(0).y;
		float drawn = before;
		float fastest = 0.0f;
		float lowest = drawn;
		float lowestStep = drawn;

		for (int index = 0; index < 120; ++index)
		{
			const float last = puppet.ragdoll->GetPartPosition(0).y;
			const float expected = puppet.engine.GetTimeSinceStep() + frame;
			puppet.engine.Update(frame);

			const float ahead = puppet.engine.GetTimeSinceStep();
			const float time = puppet.ragdoll->GetDrawnTime(ahead);
			const float now = puppet.ragdoll->GetPartPosition(0).y;
			const float shown = puppet.ragdoll->GetPartPosition(0, time).y;

			// The time gathered goes back when a step is made
			before = ahead < expected - 0.5f * step ? last : before;
			fastest = std::min(fastest, puppet.ragdoll->GetPartLinearVelocity(0).y);
			lowest = std::min(lowest, shown);
			lowestStep = std::min(lowestStep, now);

			// From one time to the other it never goes back up as it falls
			if (now > 8.6f)
			{
				CHECK(shown <= drawn + 0.0001f);
			}

			drawn = shown;

			if (index >= 20)
			{
				CHECK(time == doctest::Approx(ahead - step).epsilon(0.001));
				CHECK(shown == doctest::Approx(before + (now - before) * ahead / step).epsilon(0.0001));
			}
		}

		// Read ahead at the speed it hit the ground at, it would be 8 cm in it
		CHECK(fastest < -5.0f);
		CHECK(lowest > lowestStep - 0.001f);

		// Held again, it is soon drawn at the frame's time again
		puppet.ragdoll->SetRootStrength(1.0f);
		puppet.Step(0.5f);
		CHECK(puppet.ragdoll->GetDrawnTime(0.01f) == doctest::Approx(0.01f));
	}

	TEST_CASE("a part read ahead of the last step moves on as it moves, within a step or so")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.Step(0.5f);

		// Falling free: read a little ahead, the root has moved on with its velocity
		const FVector3 position = puppet.ragdoll->GetPartPosition(0);
		const FVector3 velocity = puppet.ragdoll->GetPartLinearVelocity(0);
		REQUIRE(velocity.y < -1.0f);

		const FVector3 ahead = puppet.ragdoll->GetPartPosition(0, 0.01f);
		CHECK(ahead.y == doctest::Approx(position.y + velocity.y * 0.01f).epsilon(0.0001));

		// Not a number, or behind the step, it is read at the step; far ahead, no further than a few steps
		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK(FVector3::Length(puppet.ragdoll->GetPartPosition(0, nan) - position) == 0.0f);
		CHECK(FVector3::Length(puppet.ragdoll->GetPartPosition(0, -1.0f) - position) == 0.0f);
		CHECK(puppet.ragdoll->GetPartPosition(0, 100.0f).y == doctest::Approx(position.y + velocity.y * 0.1f).epsilon(0.0001));

		const FQuaternion rotation = puppet.ragdoll->GetPartRotation(1, nan);
		CHECK(std::isfinite(rotation.x));
		CHECK(std::isfinite(rotation.w));
		CHECK(FVector3::Length(puppet.ragdoll->GetPartPosition(9, 0.01f)) == 0.0f);

		// Targets set ahead by what is not a number are taken as set at the step
		puppet.ragdoll->SetDriven(true);
		puppet.ragdoll->SetRootTarget(position, FQuaternion::Identity, nan);
		puppet.ragdoll->SetPartTarget(1, FQuaternion::Identity, nan);
		puppet.Step(1.0f);
		CHECK(IsFinite(puppet.ragdoll->GetPartPosition(1)));
		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) < 0.02f);
	}

	TEST_CASE("the centre of mass weighs the parts, and the mass adds them up")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);

		CHECK(puppet.ragdoll->GetMass() == doctest::Approx(10.0f).epsilon(0.01));

		// Two equal capsules, each with its centre 0.2 metres above its joint
		const FVector3 center = puppet.ragdoll->GetCenterOfMass();
		CHECK(center.x == doctest::Approx(0.0f).epsilon(0.001));
		CHECK(center.y == doctest::Approx(10.4f).epsilon(0.001));
		CHECK(FVector3::Length(puppet.ragdoll->GetPartLinearVelocity(9)) == 0.0f);
		CHECK(FVector3::Length(puppet.ragdoll->GetPartAngularVelocity(9)) == 0.0f);
	}
}

TEST_SUITE("Ragdoll loads")
{
	using OvPhysics::Settings::RagdollLoad;

	TEST_CASE("a part weighs what it carries, where it carries it, until it carries it no more")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		const FVector3 bare = puppet.ragdoll->GetCenterOfMass();

		const auto IsAt = [&](const FVector3& p_center) { return FVector3::Distance(puppet.ragdoll->GetCenterOfMass(), p_center) < 0.0005f; };

		// Two masses, of 6 and 4 kg, on a part at 10.4 m
		puppet.ragdoll->SetPartLoads(1, { { 6.0f, { 0.5f, 0.0f, 0.0f } }, { 4.0f, { 0.0f, 0.1f, 0.3f } } });
		CHECK(puppet.ragdoll->GetMass() == doctest::Approx(20.0f).epsilon(0.001));
		CHECK(IsAt((bare * 10.0f + FVector3{ 0.5f, 10.4f, 0.0f } * 6.0f + FVector3{ 0.0f, 10.5f, 0.3f } * 4.0f) / 20.0f));

		// The part itself stays where it is
		CHECK(FVector3::Distance(puppet.ragdoll->GetPartPosition(1), { 0.0f, 10.4f, 0.0f }) < 0.0001f);

		// Others take their place
		puppet.ragdoll->SetPartLoads(1, { { 10.0f, { 0.0f, 0.0f, -0.4f } } });
		CHECK(puppet.ragdoll->GetMass() == doctest::Approx(20.0f).epsilon(0.001));
		CHECK(IsAt((bare * 10.0f + FVector3{ 0.0f, 10.4f, -0.4f } * 10.0f) / 20.0f));

		puppet.ragdoll->SetPartLoads(1, {});
		CHECK(puppet.ragdoll->GetMass() == doctest::Approx(10.0f).epsilon(0.001));
		CHECK(IsAt(bare));
	}

	TEST_CASE("a load that weighs nothing or is nowhere is left out, and a part that is not there carries none")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float infinity = std::numeric_limits<float>::infinity();

		puppet.ragdoll->SetPartLoads(0, { { 0.0f, FVector3::One }, { -3.0f, FVector3::One }, { nan, FVector3::One }, { infinity, FVector3::One }, { 5.0f, { nan, 0.0f, 0.0f } }, { 5.0f, { 0.0f, infinity, 0.0f } } });
		puppet.ragdoll->SetPartLoads(9, { { 5.0f, FVector3::Zero } });
		CHECK(puppet.ragdoll->GetMass() == doctest::Approx(10.0f).epsilon(0.001));

		puppet.Step(0.5f);
		CHECK(IsFinite(puppet.ragdoll->GetPartPosition(1)));
	}

	/**
	* A light part hung from a held root, and left to swing about their joint with the given loads
	* Returns the time it takes to come back where it goes the same way, in seconds
	*/
	float MeasureSwing(const std::vector<RagdollLoad>& p_loads)
	{
		World world;
		std::vector<OvPhysics::Settings::RagdollPartSettings> parts(2);

		parts[0].position = { 0.0f, 10.0f, 0.0f };
		parts[0].capsuleEnd = { 0.0f, 0.4f, 0.0f };
		parts[0].mass = 100.0f;
		parts[1].parent = 0;
		parts[1].position = { 0.0f, 10.0f, 0.0f };
		parts[1].capsuleEnd = { 0.0f, -0.4f, 0.0f };
		parts[1].mass = 0.1f;
		parts[1].swingLimit = std::numbers::pi_v<float> / 3.0f;

		const auto ragdoll = world.engine.CreateRagdoll(parts, FVector3::Zero, true);
		REQUIRE(ragdoll);
		ragdoll->SetDriven(true);
		ragdoll->SetPartStrength(1, 0.0f);
		ragdoll->SetPartLoads(1, p_loads);
		ragdoll->AddImpulse(1, { 1.0f, 0.0f, 0.0f });

		// Between the first two times it goes through the middle the way it was sent
		std::vector<float> through;
		float before = 1.0f;
		for (float time = 0.0f; time < 10.0f && through.size() < 2; time += 1.0f / 60.0f)
		{
			ragdoll->SetRootTarget(parts[0].position, FQuaternion::Identity);
			world.Step(1.0f / 60.0f);

			const float turn = ragdoll->GetPartRotation(1).z;
			if (before < 0.0f && turn >= 0.0f)
			{
				through.push_back(time - turn / (turn - before) / 60.0f);
			}

			before = turn;
		}

		REQUIRE(through.size() == 2);
		return through[1] - through[0];
	}

	TEST_CASE("a part is as much harder to turn as what it carries is far from its joint: it swings as a pendulum of such masses")
	{
		const float gravity = 9.81f;

		const auto GetPendulum = [&](const std::vector<RagdollLoad>& p_loads)
		{
			float inertia = 0.0f;
			float moment = 0.0f;
			for (const auto& load : p_loads)
			{
				inertia += load.mass * FVector3::Dot(load.position, load.position);
				moment -= load.mass * load.position.y;
			}

			return 2.0f * std::numbers::pi_v<float> * std::sqrt(inertia / (gravity * moment));
		};

		// The same mass with the same centre, close to it, along the part and across it
		const std::vector<RagdollLoad> close{ { 20.0f, { 0.0f, -0.4f, 0.0f } } };
		const std::vector<RagdollLoad> along{ { 10.0f, { 0.0f, -1.0f, 0.0f } }, { 10.0f, { 0.0f, 0.2f, 0.0f } } };
		const std::vector<RagdollLoad> across{ { 10.0f, { 0.6f, -0.4f, 0.0f } }, { 10.0f, { -0.6f, -0.4f, 0.0f } } };

		for (const auto& loads : { close, along, across })
		{
			CHECK(MeasureSwing(loads) == doctest::Approx(GetPendulum(loads)).epsilon(0.02));
		}
	}

	TEST_CASE("a part that spins goes on as it went once it carries something, no point of it faster")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->AddImpulse(1, { 3.0f, 0.0f, 8.0f });
		puppet.Step(0.1f);

		const FVector3 turning = puppet.ragdoll->GetPartAngularVelocity(1);
		const FVector3 ahead = puppet.ragdoll->GetPartPosition(1, 0.05f);
		REQUIRE(FVector3::Length(turning) > 1.0f);

		puppet.ragdoll->SetPartLoads(1, { { 15.0f, { 0.4f, 0.3f, 0.0f } } });
		CHECK(FVector3::Distance(puppet.ragdoll->GetPartAngularVelocity(1), turning) < 0.001f);
		CHECK(FVector3::Distance(puppet.ragdoll->GetPartPosition(1, 0.05f), ahead) < 0.0005f);
	}

	TEST_CASE("a joint is made for what its part carries: it brings it to a new target as fast as the bare part")
	{
		// What is left of 20 degrees after two steps
		const auto GetLeft = [](const std::vector<RagdollLoad>& p_loads)
		{
			Puppet puppet;
			REQUIRE(puppet.ragdoll);
			puppet.ragdoll->SetDriven(true);
			puppet.ragdoll->SetPartLoads(1, p_loads);

			// A root that the part does not turn as it goes
			puppet.ragdoll->SetPartLoads(0, { { 500.0f, { -1.0f, 0.4f, -1.0f } }, { 500.0f, { 1.0f, 0.4f, 1.0f } } });

			for (int step = 0; step < 2; ++step)
			{
				puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
				puppet.ragdoll->SetPartTarget(1, AboutX(20.0f));
				puppet.Step(1.0f / 60.0f);
			}

			return puppet.JointError(AboutX(20.0f));
		};

		const float bare = GetLeft({});
		CHECK(bare < 10.0f);
		CHECK(GetLeft({ { 15.0f, { 0.0f, 0.4f, 0.0f } } }) < bare * 1.1f);
	}

	TEST_CASE("a driven body holds what it carries, and its parts stay together")
	{
		Puppet puppet;
		REQUIRE(puppet.ragdoll);
		puppet.ragdoll->SetDriven(true);
		puppet.ragdoll->SetPartLoads(1, { { 20.0f, { 0.0f, 0.2f, 0.25f } } });
		puppet.ragdoll->SetPartLoads(0, { { 5.0f, { 0.2f, 0.0f, 0.0f } } });

		for (int step = 0; step < 120; ++step)
		{
			puppet.ragdoll->SetRootTarget({ 0.0f, 10.0f, 0.0f }, FQuaternion::Identity);
			puppet.ragdoll->SetPartTarget(1, FQuaternion::Identity);
			puppet.Step(1.0f / 60.0f);
		}

		CHECK(puppet.JointError(FQuaternion::Identity) < 1.0f);
		CHECK(FVector3::Length(puppet.ragdoll->GetRootOffset()) < 0.005f);

		const FVector3 joint = puppet.ragdoll->GetPartPosition(0) + puppet.ragdoll->GetPartRotation(0) * FVector3{ 0.0f, 0.4f, 0.0f };
		CHECK(FVector3::Distance(puppet.ragdoll->GetPartPosition(1), joint) < 0.003f);
	}
}
