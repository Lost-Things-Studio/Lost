/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <OvCore/Scripting/Lua/LuaAllocator.h>

namespace
{
	using OvCore::Scripting::LuaAllocator;

	/**
	* What Lua gives as the size of a block it has not yet
	*/
	constexpr size_t kNewTable = LUA_TTABLE;

	/**
	* A block, and the byte it was filled with
	*/
	struct Block
	{
		unsigned char* bytes = nullptr;
		size_t size = 0;
		unsigned char mark = 0;
	};

	unsigned char* Take(LuaAllocator& p_allocator, size_t p_size)
	{
		return static_cast<unsigned char*>(LuaAllocator::Reallocate(&p_allocator, nullptr, kNewTable, p_size));
	}

	bool IsWhole(const Block& p_block, size_t p_size)
	{
		return std::all_of(p_block.bytes, p_block.bytes + p_size, [&p_block](unsigned char p_byte) { return p_byte == p_block.mark; });
	}
}

TEST_SUITE("Lua allocator")
{
	TEST_CASE("blocks of every size keep what is written in them as others come, go and change size")
	{
		LuaAllocator allocator;
		std::mt19937 random(7);
		std::vector<Block> blocks;
		bool areWhole = true;
		bool areAligned = true;

		const auto drawSize = [&random]
		{
			// One in ten comes from the heap
			return std::uniform_int_distribution<size_t>(1, random() % 10 == 0 ? 4000 : LuaAllocator::kLargestPaged)(random);
		};

		for (int turn = 0; turn < 200'000; ++turn)
		{
			const auto action = blocks.empty() ? 0 : random() % 4;
			const size_t size = drawSize();

			if (action < 2 && blocks.size() < 20'000)
			{
				blocks.push_back({ Take(allocator, size), size, static_cast<unsigned char>(random()) });
			}
			else
			{
				std::swap(blocks[random() % blocks.size()], blocks.back());
				Block& block = blocks.back();
				areWhole = areWhole && IsWhole(block, block.size);

				if (action == 2)
				{
					block.bytes = static_cast<unsigned char*>(LuaAllocator::Reallocate(&allocator, block.bytes, block.size, size));
					areWhole = areWhole && IsWhole(block, std::min(block.size, size));
					block.size = size;
				}
				else
				{
					areWhole = areWhole && LuaAllocator::Reallocate(&allocator, block.bytes, block.size, 0) == nullptr;
					blocks.pop_back();
					continue;
				}
			}

			const Block& last = blocks.back();
			std::fill_n(last.bytes, last.size, last.mark);
			areAligned = areAligned && reinterpret_cast<uintptr_t>(last.bytes) % LuaAllocator::kStep == 0;
		}

		CHECK(areWhole);
		CHECK(areAligned);

		for (const Block& block : blocks)
		{
			areWhole = areWhole && IsWhole(block, block.size);
			LuaAllocator::Reallocate(&allocator, block.bytes, block.size, 0);
		}

		CHECK(areWhole);
	}

	TEST_CASE("the blocks given back are the first ones taken again, in the order of their addresses")
	{
		LuaAllocator allocator;

		for (const size_t size : { size_t{ 1 }, size_t{ 40 }, size_t{ 56 }, LuaAllocator::kLargestPaged })
		{
			// More than a page holds, whatever the size
			std::vector<unsigned char*> blocks(5000);
			std::generate(blocks.begin(), blocks.end(), [&] { return Take(allocator, size); });

			CHECK(std::set<unsigned char*>(blocks.begin(), blocks.end()).size() == blocks.size());

			// Given back from the last to the first, as the collector does, they come in the order of their addresses
			std::vector<unsigned char*> given;

			for (size_t block = 20; block >= 10; --block)
			{
				given.push_back(blocks[block]);
				LuaAllocator::Reallocate(&allocator, blocks[block], size, 0);
			}

			std::sort(given.begin(), given.end());

			// The page that blocks are taken from has free ones left: it comes first
			std::vector<unsigned char*> taken(5000);
			std::generate(taken.begin(), taken.end(), [&] { return Take(allocator, size); });

			const auto first = std::find(taken.begin(), taken.end(), given.front());
			REQUIRE(taken.end() - first >= static_cast<ptrdiff_t>(given.size()));
			CHECK(std::equal(given.begin(), given.end(), first));
		}
	}

	TEST_CASE("the blocks given back in one page after the other are all taken again")
	{
		LuaAllocator allocator;
		const size_t size = LuaAllocator::kLargestPaged;

		// A page holds 126 of them
		std::vector<unsigned char*> blocks(5000);
		std::generate(blocks.begin(), blocks.end(), [&] { return Take(allocator, size); });

		std::set<unsigned char*> given;

		for (size_t block = 0; block < 4000; block += 100)
		{
			given.insert(blocks[block]);
			LuaAllocator::Reallocate(&allocator, blocks[block], size, 0);
		}

		for (int block = 0; block < 200; ++block)
		{
			given.erase(Take(allocator, size));
		}

		CHECK(given.empty());
	}

	TEST_CASE("nothing comes of a size of 0, and a block that stays in its step stays where it is")
	{
		LuaAllocator allocator;

		CHECK(LuaAllocator::Reallocate(&allocator, nullptr, kNewTable, 0) == nullptr);

		unsigned char* block = Take(allocator, 33);
		CHECK(LuaAllocator::Reallocate(&allocator, block, 33, 48) == block);
		CHECK(LuaAllocator::Reallocate(&allocator, block, 48, 33) == block);
		CHECK(LuaAllocator::Reallocate(&allocator, block, 33, 49) != block);
	}

	TEST_CASE("a size that no memory can hold gives nothing, and leaves the block as it was")
	{
		LuaAllocator allocator;
		const size_t tooMuch = SIZE_MAX / 4;

		Block block{ Take(allocator, 100), 100, 42 };
		std::fill_n(block.bytes, block.size, block.mark);

		CHECK(LuaAllocator::Reallocate(&allocator, nullptr, kNewTable, tooMuch) == nullptr);
		CHECK(LuaAllocator::Reallocate(&allocator, block.bytes, block.size, tooMuch) == nullptr);
		CHECK(IsWhole(block, block.size));
		CHECK(Take(allocator, 100) != block.bytes);
	}

	TEST_CASE("a Lua state lives in it, through its collections and its end")
	{
		const auto allocator = std::make_unique<LuaAllocator>();

		for (int state = 0; state < 2; ++state)
		{
			sol::state lua(sol::default_at_panic, &LuaAllocator::Reallocate, allocator.get());
			lua.open_libraries(sol::lib::base, sol::lib::string, sol::lib::table);
			lua_gc(lua.lua_state(), LUA_GCGEN, 0, 0);

			const auto result = lua.safe_script(R"(
				local tKept, nSum = {}, 0

				for i = 1, 60000 do
					local tValue = { nIndex = i, tPlace = { i, i * 0.5, tostring(i) }, fGet = function() return i end }

					if i % 7 == 0 then
						tKept[#tKept + 1] = tValue
					end
				end

				collectgarbage()

				for i, tValue in ipairs(tKept) do
					assert(tValue.nIndex == i * 7 and tValue.fGet() == i * 7)
					assert(tValue.tPlace[2] == i * 3.5 and tValue.tPlace[3] == tostring(i * 7))
					nSum = nSum + tValue.nIndex
				end

				return nSum .. string.rep("x", 100000)
			)", sol::script_pass_on_error);

			REQUIRE(result.valid());
			CHECK(result.get<std::string>() == std::to_string(7 * 8571 * 8572 / 2) + std::string(100000, 'x'));
		}
	}
}
