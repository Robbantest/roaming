#pragma once

// Freestanding C++20 core primitives for wasm32 and native test builds.

#ifdef __wasm__
using int8_t   = signed char;
using uint8_t  = unsigned char;
using int16_t  = short;
using uint16_t = unsigned short;
using int32_t  = int;
using uint32_t = unsigned int;
using int64_t  = long long;
using uint64_t = unsigned long long;
using size_t   = __SIZE_TYPE__;
using ptrdiff_t = __PTRDIFF_TYPE__;

extern "C" {
void* memcpy(void* dst, const void* src, __SIZE_TYPE__ n);
void* memset(void* dst, int v, __SIZE_TYPE__ n);
void* memmove(void* dst, const void* src, __SIZE_TYPE__ n);
}
#define GAME_EXPORT extern "C" __attribute__((visibility("default")))
#else
#include <cstdint>
#include <cstddef>
#include <cstring>
#define GAME_EXPORT extern "C"
#endif

namespace ra {

struct Arena {
    uint8_t* base = nullptr;
    size_t capacity = 0;
    size_t offset = 0;

    void init(uint8_t* mem, size_t cap) {
        base = mem;
        capacity = cap;
        offset = 0;
    }

    void reset() {
        offset = 0;
    }

    void* allocBytes(size_t bytes, size_t align = 16) {
        size_t mask = align - 1;
        size_t aligned = (offset + mask) & ~mask;
        if (aligned + bytes > capacity) {
            return nullptr;
        }
        void* ptr = base + aligned;
        offset = aligned + bytes;
        return ptr;
    }

    template <typename T>
    T* alloc(size_t count = 1, size_t align = alignof(T)) {
        if (align < 4) align = 4;
        void* p = allocBytes(sizeof(T) * count, align);
        if (!p) return nullptr;
        return static_cast<T*>(p);
    }

    template <typename T>
    T* allocZero(size_t count = 1, size_t align = alignof(T)) {
        T* p = alloc<T>(count, align);
        if (p) memset(p, 0, sizeof(T) * count);
        return p;
    }
};

template <typename T>
struct Slice {
    T* data = nullptr;
    uint32_t count = 0;

    T& operator[](uint32_t i) { return data[i]; }
    const T& operator[](uint32_t i) const { return data[i]; }
};

template <typename T>
struct DynArray {
    T* data = nullptr;
    uint32_t count = 0;
    uint32_t capacity = 0;

    void init(Arena& arena, uint32_t cap) {
        data = arena.alloc<T>(cap, alignof(T) > 4 ? alignof(T) : 4);
        count = 0;
        capacity = data ? cap : 0;
    }

    void clear() { count = 0; }

    bool push(const T& v) {
        if (count >= capacity) return false;
        data[count++] = v;
        return true;
    }

    T* pushEmpty() {
        if (count >= capacity) return nullptr;
        return &data[count++];
    }

    T& operator[](uint32_t i) { return data[i]; }
    const T& operator[](uint32_t i) const { return data[i]; }
};

// Growable arena-backed buffer (specifically useful for unlimited bag slots).
template <typename T>
struct GrowArray {
    T* data = nullptr;
    uint32_t count = 0;
    uint32_t capacity = 0;

    void init(Arena& arena, uint32_t initialCap) {
        data = arena.alloc<T>(initialCap, alignof(T) > 4 ? alignof(T) : 4);
        count = 0;
        capacity = data ? initialCap : 0;
    }

    void clear() { count = 0; }

    bool push(Arena& arena, const T& v) {
        if (count >= capacity) {
            uint32_t newCap = capacity ? capacity * 2 : 64;
            T* next = arena.alloc<T>(newCap, alignof(T) > 4 ? alignof(T) : 4);
            if (!next) return false;
            if (data && count > 0) {
                memcpy(next, data, sizeof(T) * count);
            }
            data = next;
            capacity = newCap;
        }
        data[count++] = v;
        return true;
    }

    T& operator[](uint32_t i) { return data[i]; }
    const T& operator[](uint32_t i) const { return data[i]; }
};

inline uint32_t cstrLen(const char* s) {
    if (!s) return 0;
    uint32_t n = 0;
    while (s[n]) ++n;
    return n;
}

inline void copyStr(char* dst, uint32_t dstCap, const char* src) {
    if (!dst || dstCap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    uint32_t i = 0;
    while (i + 1 < dstCap && src[i]) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

} // namespace ra
