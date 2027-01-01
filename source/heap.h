/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_HEAP_H
#define PLUTOBOOK_HEAP_H

#include "heapstring.h"
#include "refptr.h"

#include <memory>
#include <new>
#include <utility>
#include <type_traits>
#include <cstddef>

namespace plutobook {

class HeapMember;

template<typename T>
concept IsRefCounted = requires(const T& object) {
    object.ref();
    object.deref();
};

class Heap final {
public:
    explicit Heap(size_t blockSize) : m_blockSize(blockSize) {}
    ~Heap();

    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    void* allocate(size_t size, size_t alignment = alignof(std::max_align_t));

    template<typename T, typename... Args>
    T* create(Args&&... args);

    template<typename T, typename... Args>
    std::unique_ptr<T> createUnique(Args&&... args);

    template<typename T, typename... Args>
    RefPtr<T> createRef(Args&&... args);

    template<typename T>
    T* createArray(size_t count);

    HeapString createString(std::string_view value);
    HeapString concatenateString(std::string_view a, std::string_view b);

private:
    template<typename T, typename... Args>
    T* construct(Args&&... args);

    void addBlock(size_t size);

    struct alignas(std::max_align_t) Block {
        Block* next;
    };

    static constexpr size_t kMaxBlockSize = 1024 * 1024;

    Block* m_blocks = nullptr;
    void* m_data = nullptr;
    size_t m_available = 0;
    size_t m_blockSize;
};

inline Heap::~Heap()
{
    while(m_blocks) {
        auto next = m_blocks->next;
        operator delete(m_blocks);
        m_blocks = next;
    }
}

inline void* Heap::allocate(size_t size, size_t alignment)
{
    if(std::align(alignment, size, m_data, m_available) == nullptr)
        addBlock(size);
    auto data = m_data;
    m_data = static_cast<char*>(m_data) + size;
    m_available -= size;
    return data;
}

template<typename T, typename... Args>
T* Heap::construct(Args&&... args)
{
    static_assert(std::is_base_of_v<HeapMember, T>);
    static_assert(alignof(T) <= alignof(std::max_align_t));
    auto data = allocate(sizeof(T), alignof(T));
    return ::new (data) T(std::forward<Args>(args)...);
}

template<typename T, typename... Args>
T* Heap::create(Args&&... args)
{
    static_assert(!IsRefCounted<T>, "use createRef<T>() for ref counted types");
    return construct<T>(std::forward<Args>(args)...);
}

template<typename T, typename... Args>
std::unique_ptr<T> Heap::createUnique(Args&&... args)
{
    static_assert(!IsRefCounted<T>, "use createRef<T>() for ref counted types");
    return std::unique_ptr<T>(construct<T>(std::forward<Args>(args)...));
}

template<typename T, typename... Args>
RefPtr<T> Heap::createRef(Args&&... args)
{
    static_assert(IsRefCounted<T>, "use create<T>() for non ref counted types");
    return adoptPtr(construct<T>(std::forward<Args>(args)...));
}

template<typename T>
T* Heap::createArray(size_t count)
{
    static_assert(std::is_trivially_destructible_v<T>);
    auto data = static_cast<T*>(allocate(sizeof(T) * count, alignof(T)));
    std::uninitialized_default_construct_n(data, count);
    return data;
}

inline void Heap::addBlock(size_t size)
{
    auto blockSize = m_blockSize;
    if(blockSize < size)
        blockSize = size;
    if(m_blockSize < kMaxBlockSize) {
        m_blockSize *= 2;
    }

    auto block = static_cast<Block*>(operator new(sizeof(Block) + blockSize));
    block->next = m_blocks;
    m_blocks = block;
    m_data = block + 1;
    m_available = blockSize;
}

inline HeapString Heap::createString(std::string_view value)
{
    auto content = static_cast<char*>(allocate(value.size(), alignof(char)));
    if(!value.empty()) std::memcpy(content, value.data(), value.size());
    return HeapString({content, value.size()});
}

inline HeapString Heap::concatenateString(std::string_view a, std::string_view b)
{
    auto content = static_cast<char*>(allocate(a.size() + b.size(), alignof(char)));
    if(!a.empty()) std::memcpy(content, a.data(), a.size());
    if(!b.empty()) std::memcpy(content + a.size(), b.data(), b.size());
    return HeapString({content, a.size() + b.size()});
}

class HeapMember {
public:
    HeapMember() = default;

    HeapMember(const HeapMember&) = delete;
    HeapMember& operator=(const HeapMember&) = delete;

    static void* operator new(size_t size, Heap* heap) = delete;
    static void* operator new[](size_t size, Heap* heap) = delete;

    static void operator delete(void* data, Heap* heap) {}
    static void operator delete[](void* data, Heap* heap) {}

    static void operator delete(void* data) {}
    static void operator delete[](void* data) {}
};

} // namespace plutobook

#endif // PLUTOBOOK_HEAP_H
