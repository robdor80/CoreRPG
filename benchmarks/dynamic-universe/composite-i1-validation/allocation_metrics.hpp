#pragma once
#include "validation_profile.hpp"
#include <cstdlib>
#include <new>

#ifdef PROFILE_COMPOSITE
namespace {
void* allocate(std::size_t size, std::size_t alignment = 0) {
    void* memory = nullptr;
    if (alignment == 0) memory = std::malloc(size ? size : 1);
    else if (posix_memalign(&memory, alignment, size ? size : 1) != 0) memory = nullptr;
    if (!memory) throw std::bad_alloc{};
    for (auto* measured : {composite_profile::current, validation_profile::batch, validation_profile::index_phase}) {
        if (measured) {
            ++measured->allocations;
            measured->requested_bytes += size;
        }
    }
    return memory;
}
} // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t align) { return allocate(size, static_cast<std::size_t>(align)); }
void* operator new[](std::size_t size, std::align_val_t align) { return allocate(size, static_cast<std::size_t>(align)); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::align_val_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::align_val_t) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept { std::free(pointer); }
#endif
