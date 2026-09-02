//
// Created by tfdel on 06/08/2026.
//
#pragma once

#ifndef OXYGEN_ARENAALLOC_HPP
#define OXYGEN_ARENAALLOC_HPP

#include <iostream>
#include <cstdlib>

class ArenaAlloc {
public:
    explicit inline ArenaAlloc(size_t bytes) : _bytes(bytes) {
        _buffer = static_cast<std::byte *>(malloc(_bytes));
        _offset = _buffer;
    }

    ArenaAlloc(const ArenaAlloc& other) = delete;
    ArenaAlloc& operator=(const ArenaAlloc& other) = delete;


    template<typename T>
    inline T* alloc() {
        if (_offset + sizeof(T) > _buffer + _bytes) {
            std::cerr << "Arena allocator out of memory\n";
            exit(EXIT_FAILURE);
        }
        void * offset = _offset;
        _offset += sizeof(T);
        return new(offset) T();
    }

    inline ~ArenaAlloc() {
        free(_buffer);
    }

private:
    size_t _bytes;
    std::byte* _buffer;
    std::byte* _offset;
};



// class ArenaAlloc {
// public:
//     inline explicit ArenaAlloc(size_t bytes)
//         : m_size(bytes)
//     {
//         m_buffer = static_cast<std::byte*>(malloc(m_size));
//         m_offset = m_buffer;
//     }
//
//     template <typename T>
//     inline T* alloc()
//     {
//         void* offset = m_offset;
//         m_offset += sizeof(T);
//         return static_cast<T*>(offset);
//     }
//
//     inline ArenaAlloc(const ArenaAlloc& other) = delete;
//
//     inline ArenaAlloc operator=(const ArenaAlloc& other) = delete;
//
//     inline ~ArenaAlloc()
//     {
//         free(m_buffer);
//     }
//
// private:
//     size_t m_size;
//     std::byte* m_buffer;
//     std::byte* m_offset;
// };

#endif //OXYGEN_ARENAALLOC_HPP