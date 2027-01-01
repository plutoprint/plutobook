/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_HEAPSTRING_H
#define PLUTOBOOK_HEAPSTRING_H

#include <string_view>
#include <ostream>
#include <cstring>
#include <memory>
#include <cstddef>

namespace plutobook {

class HeapString {
public:
    HeapString() = default;

    const char* data() const { return m_value.data(); }
    size_t size() const { return m_value.size(); }

    const char* begin() const { return m_value.data(); }
    const char* end() const { return m_value.data() + m_value.size(); }

    const char& at(size_t index) const { return m_value.at(index); }
    const char& operator[](size_t index) const { return m_value.operator[](index); }

    const char& front() const { return m_value.front(); }
    const char& back() const { return m_value.back(); }

    bool empty() const { return m_value.empty(); }

    HeapString substring(size_t offset) const { return m_value.substr(offset); }
    HeapString substring(size_t offset, size_t count) const { return m_value.substr(offset, count); }

    std::string_view value() const { return m_value; }
    operator std::string_view() const { return m_value; }

private:
    HeapString(std::string_view value) : m_value(value) {}
    std::string_view m_value;
    friend class Heap;
};

inline std::ostream& operator<<(std::ostream& o, const HeapString& in) { return o << in.value(); }

inline bool operator==(const HeapString& a, const HeapString& b) { return a.value() == b.value(); }
inline bool operator==(const HeapString& a, std::string_view b) { return a.value() == b; }
inline bool operator==(std::string_view a, const HeapString& b) { return a == b.value(); }

inline bool operator<(const HeapString& a, const HeapString& b) { return a.value() < b.value(); }
inline bool operator<(const HeapString& a, std::string_view b) { return a.value() < b; }
inline bool operator<(std::string_view a, const HeapString& b) { return a < b.value(); }

class Heap final {
public:
    explicit Heap(size_t blockSize) : m_blockSize(blockSize) {}
    ~Heap();

    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    void* allocate(size_t size, size_t alignment = alignof(std::max_align_t));

    HeapString createString(std::string_view value);
    HeapString concatenateString(std::string_view a, std::string_view b);

private:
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

    static void* operator new(size_t size, Heap* heap) { return heap->allocate(size); }
    static void* operator new[](size_t size, Heap* heap) { return heap->allocate(size); }

    static void operator delete(void* data, Heap* heap) {}
    static void operator delete[](void* data, Heap* heap) {}

    static void operator delete(void* data) {}
    static void operator delete[](void* data) {}

private:
    HeapMember(const HeapMember&) = delete;
    HeapMember& operator=(const HeapMember&) = delete;
};

} // namespace plutobook

#endif // PLUTOBOOK_HEAPSTRING_H
