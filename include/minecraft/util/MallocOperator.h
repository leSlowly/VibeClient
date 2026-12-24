#pragma once

#include <code/code.h>
#include <cstdio>
#include <cstring>

#include <string>

void _delete(void* ptr) {
	code::Func<void, 0x0382ABB4, void*>()(ptr);
}

template<typename T>
T* _new(size_t size) {
    T* t = code::Func<T*, 0x0382AACC, size_t>()(sizeof(T) * size);
    memset(t, 0, sizeof(T) * size);
    return t;
}

// Wii U port: the plugin is loaded in every application, but the game's
// allocator only exists while Minecraft runs. Outside of it, use malloc.
//
// Plugin-side (malloc) blocks carry a 16-byte tag in front, so delete always
// frees a block with the allocator it came from, no matter when it is freed.
// Game-side blocks have no tag: CodeLib hands them to the game, which frees
// them with its own allocator.
#include <cstdlib>
#include <malloc.h>

#define CL_ALLOC_MAGIC 0x434C4D41u /* 'CLMA' */
#define CL_ALLOC_XOR   0x5A5AA5A5u

static inline void* cl_pluginAlloc(size_t size) {
    uint8_t* raw = (uint8_t*) memalign(16, size + 16);
    if (!raw) return nullptr;
    uint32_t* hdr = (uint32_t*) raw;
    hdr[0] = CL_ALLOC_MAGIC;
    hdr[1] = ((uint32_t) raw) ^ CL_ALLOC_XOR;
    hdr[2] = (uint32_t) size;
    hdr[3] = 0;
    memset(raw + 16, 0, size);
    return raw + 16;
}

static inline bool cl_isPluginBlock(void* ptr) {
    uint32_t* hdr = (uint32_t*) ((uint8_t*) ptr - 16);
    return hdr[0] == CL_ALLOC_MAGIC && hdr[1] == (((uint32_t) hdr) ^ CL_ALLOC_XOR);
}

static inline void cl_free(void* ptr) {
    if (!ptr) return;
    if (cl_isPluginBlock(ptr)) {
        uint32_t* hdr = (uint32_t*) ((uint8_t*) ptr - 16);
        hdr[0] = 0;
        free(hdr);
        return;
    }
    // Game block. Only free it while the game (and its heap) still exists.
    if (cl_port::g_inGame) _delete(ptr);
}

void* operator new(size_t size) {
    if (cl_port::g_inGame) return _new<char>(size);
    return cl_pluginAlloc(size ? size : 1);
}

void* operator new[](size_t size) {
    if (cl_port::g_inGame) return _new<char>(size);
    return cl_pluginAlloc(size ? size : 1);
}

void operator delete(void* ptr) _GLIBCXX_USE_NOEXCEPT {
    cl_free(ptr);
}

void operator delete[](void* ptr) _GLIBCXX_USE_NOEXCEPT {
    cl_free(ptr);
}

void operator delete(void* ptr, size_t) _GLIBCXX_USE_NOEXCEPT {
    operator delete(ptr);
}

void operator delete[](void* ptr, size_t) _GLIBCXX_USE_NOEXCEPT {
    operator delete[](ptr);
}

namespace mstd {
    // See StackOverflow replies to this answer for important commentary about inheriting from std::allocator before replicating this code.
    // https://stackoverflow.com/questions/826569/compelling-examples-of-custom-c-allocators
    template <typename T>
    class allocator : public std::allocator<T> {
    public:
        template<typename _Tp1>
        struct rebind {
            typedef allocator<_Tp1> other;
        };

        T* allocate(size_t n, const void* hint = nullptr) {
            return _new<T>(n);
        }

        void deallocate(T* p, size_t n) {
            return _delete(p);
        }

        allocator() throw(): std::allocator<T>() {  }
        allocator(const allocator &a) throw(): std::allocator<T>(a) { }
        template <class U>                    
        allocator(const allocator<U> &a) throw(): std::allocator<T>(a) { }
        ~allocator() throw() { }
    };

    typedef std::basic_string<char,    std::char_traits<char>,    allocator<char>>    xf_string;
    typedef std::basic_string<wchar_t, std::char_traits<wchar_t>, allocator<wchar_t>> xf_wstring;
}