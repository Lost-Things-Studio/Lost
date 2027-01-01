/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <cstddef>

namespace OvCore::Scripting
{
	/**
	* The memory of a Lua state. Scripts make thousands of small values a frame, vectors above all, and the garbage
	* collector gives them back thousands at a time. Between two collections they go through more memory than a core has
	* close to it, so where the blocks lie counts as much as what it takes to find one: each size has its own pages, and a
	* new block is always the first free one of a page. The larger blocks come from the heap.
	* The pages grow in number as the scripts need, and go with the allocator: it has to outlive its state. Like a state,
	* it is for one thread at a time
	*/
	class LuaAllocator
	{
	public:
		/**
		* The step between the sizes of blocks that have pages, and what every block is aligned to
		*/
		static constexpr size_t kStep = 16;

		/**
		* The size of the largest blocks that have pages
		*/
		static constexpr size_t kLargestPaged = 512;

		LuaAllocator() = default;
		LuaAllocator(const LuaAllocator&) = delete;
		LuaAllocator& operator=(const LuaAllocator&) = delete;

		/**
		* Gives the pages back
		*/
		~LuaAllocator();

		/**
		* Makes, resizes or gives back a block, as a lua_Alloc does. Returns nothing for a size of 0, and when the memory
		* is out
		* @param p_allocator the LuaAllocator
		* @param p_block nothing for a new block
		* @param p_oldSize for a new block, what it is for: not a size
		* @param p_newSize 0 to give the block back
		*/
		static void* Reallocate(void* p_allocator, void* p_block, size_t p_oldSize, size_t p_newSize) noexcept;

	private:
		struct Page;

		/**
		* The pages of a size
		*/
		struct Pool
		{
			Page* current = nullptr; // Where its blocks are taken
			Page* others = nullptr;  // The other ones that have free blocks, each with the next one
		};

		void* Take(size_t p_size) noexcept;
		void Give(void* p_block, size_t p_size) noexcept;
		Page* FindPage(Pool& p_pool, size_t p_blockSize) noexcept;
		Page* MakePage(size_t p_blockSize) noexcept;

	private:
		std::array<Pool, kLargestPaged / kStep> m_pools{};
		Page* m_lastChunk = nullptr;
		std::byte* m_nextPage = nullptr;
		std::byte* m_chunkEnd = nullptr;
	};
}
