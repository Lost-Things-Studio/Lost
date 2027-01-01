/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <OvCore/Scripting/Lua/LuaAllocator.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

namespace
{
	constexpr size_t kStep = OvCore::Scripting::LuaAllocator::kStep;

	/**
	* The size of a page, and what it is aligned to: the page of a block is found from its address
	*/
	constexpr size_t kPageSize = 64 * 1024;

	/**
	* How much memory is asked for at once
	*/
	constexpr size_t kChunkSize = 16 * kPageSize;

	/**
	* How many blocks a word of the map of a page tells of, and how many words the smallest blocks need
	*/
	constexpr size_t kWordBits = 64;
	constexpr size_t kWords = kPageSize / kStep / kWordBits;

	bool IsPaged(size_t p_size)
	{
		return p_size <= OvCore::Scripting::LuaAllocator::kLargestPaged;
	}

	/**
	* The pool of the blocks of a size, from 1 byte up
	*/
	size_t GetPool(size_t p_size)
	{
		return (p_size - 1) / kStep;
	}

	/**
	* The size of the blocks of a pool
	*/
	size_t GetBlockSize(size_t p_pool)
	{
		return (p_pool + 1) * kStep;
	}
}

/**
* What a page starts with, before its blocks, which are all of one size
*/
struct OvCore::Scripting::LuaAllocator::Page
{
	Page* next = nullptr;                   // The next page of its pool that has free blocks
	Page* previousChunk = nullptr;          // For the first page of a chunk: that of the chunk before it
	bool isListed = true;                   // Whether its pool has it, as the current one or among the others
	size_t firstWord = 0;                   // No word of the map before this one has a free block
	std::array<uint64_t, kWords> free = {}; // A bit for each block, set while it is free

	/**
	* How far from its start its blocks are
	*/
	static constexpr size_t GetBlocksStart()
	{
		return (sizeof(Page) + kStep - 1) / kStep * kStep;
	}
};

OvCore::Scripting::LuaAllocator::~LuaAllocator()
{
	while (m_lastChunk)
	{
		Page* previous = m_lastChunk->previousChunk;
		::operator delete(m_lastChunk, std::align_val_t{ kPageSize });
		m_lastChunk = previous;
	}
}

void* OvCore::Scripting::LuaAllocator::Reallocate(void* p_allocator, void* p_block, size_t p_oldSize, size_t p_newSize) noexcept
{
	auto& allocator = *static_cast<LuaAllocator*>(p_allocator);

	if (!p_block)
	{
		return p_newSize > 0 ? allocator.Take(p_newSize) : nullptr;
	}

	if (p_newSize == 0)
	{
		allocator.Give(p_block, p_oldSize);
		return nullptr;
	}

	const bool wasPaged = IsPaged(p_oldSize);
	const bool isPaged = IsPaged(p_newSize);

	if (wasPaged && isPaged && GetPool(p_oldSize) == GetPool(p_newSize))
	{
		return p_block;
	}

	if (!wasPaged && !isPaged)
	{
		return std::realloc(p_block, p_newSize);
	}

	void* block = allocator.Take(p_newSize);

	if (block)
	{
		std::memcpy(block, p_block, std::min(p_oldSize, p_newSize));
		allocator.Give(p_block, p_oldSize);
	}

	return block;
}

void* OvCore::Scripting::LuaAllocator::Take(size_t p_size) noexcept
{
	if (!IsPaged(p_size))
	{
		return std::malloc(p_size);
	}

	const size_t poolIndex = GetPool(p_size);
	const size_t blockSize = GetBlockSize(poolIndex);
	Page* page = FindPage(m_pools[poolIndex], blockSize);

	if (!page)
	{
		return nullptr;
	}

	uint64_t& word = page->free[page->firstWord];
	const size_t block = page->firstWord * kWordBits + static_cast<size_t>(std::countr_zero(word));
	word &= word - 1;

	return reinterpret_cast<std::byte*>(page) + Page::GetBlocksStart() + block * blockSize;
}

void OvCore::Scripting::LuaAllocator::Give(void* p_block, size_t p_size) noexcept
{
	if (!IsPaged(p_size))
	{
		std::free(p_block);
		return;
	}

	const size_t poolIndex = GetPool(p_size);
	const auto address = reinterpret_cast<uintptr_t>(p_block);
	const auto offset = static_cast<uint32_t>(address % kPageSize);
	auto& page = *reinterpret_cast<Page*>(address - offset);

	const size_t block = (offset - static_cast<uint32_t>(Page::GetBlocksStart())) / static_cast<uint32_t>(GetBlockSize(poolIndex));
	const size_t word = block / kWordBits;

	page.free[word] |= uint64_t{ 1 } << (block % kWordBits);
	page.firstWord = std::min(page.firstWord, word);

	if (!page.isListed)
	{
		Pool& pool = m_pools[poolIndex];
		page.isListed = true;
		page.next = pool.others;
		pool.others = &page;
	}
}

OvCore::Scripting::LuaAllocator::Page* OvCore::Scripting::LuaAllocator::FindPage(Pool& p_pool, size_t p_blockSize) noexcept
{
	while (Page* page = p_pool.current)
	{
		while (page->firstWord < kWords && page->free[page->firstWord] == 0)
		{
			++page->firstWord;
		}

		if (page->firstWord < kWords)
		{
			return page;
		}

		page->isListed = false;
		p_pool.current = p_pool.others;
		p_pool.others = p_pool.current ? p_pool.current->next : nullptr;
	}

	p_pool.current = MakePage(p_blockSize);

	return p_pool.current;
}

OvCore::Scripting::LuaAllocator::Page* OvCore::Scripting::LuaAllocator::MakePage(size_t p_blockSize) noexcept
{
	const bool needsChunk = m_nextPage == m_chunkEnd;

	if (needsChunk)
	{
		auto* chunk = static_cast<std::byte*>(::operator new(kChunkSize, std::align_val_t{ kPageSize }, std::nothrow));

		if (!chunk)
		{
			return nullptr;
		}

		m_nextPage = chunk;
		m_chunkEnd = chunk + kChunkSize;
	}

	auto* page = new (m_nextPage) Page;
	m_nextPage += kPageSize;

	if (needsChunk)
	{
		page->previousChunk = m_lastChunk;
		m_lastChunk = page;
	}

	const size_t blocks = (kPageSize - Page::GetBlocksStart()) / p_blockSize;

	for (size_t block = 0; block < blocks; ++block)
	{
		page->free[block / kWordBits] |= uint64_t{ 1 } << (block % kWordBits);
	}

	return page;
}
