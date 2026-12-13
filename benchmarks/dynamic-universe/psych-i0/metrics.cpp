#include "metrics.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <malloc.h>
#include <new>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

// Linux/glibc, one process, one thread. In-band counters without a per-block
// prefix or a map. Usable payload is distinct from RSS, requested bytes and arena.
namespace {
long remaining = -1;
#ifndef LAB_SANITIZED
void* obtain(std::size_t size, std::size_t align = 0) {
    if (remaining == 0) {
        remaining = -1;
        throw std::bad_alloc{};
    }
    if (remaining > 0) --remaining;
    const auto count = size ? size : 1;
    void* ptr{};
    if (align) {
        if (posix_memalign(&ptr, align, count) != 0) throw std::bad_alloc{};
    } else ptr = std::malloc(count);
    if (!ptr) throw std::bad_alloc{};
    auto& a = lab::allocations;
    ++a.calls;
    a.requested += size;
    a.live_usable += malloc_usable_size(ptr);
    a.peak_usable = std::max(a.peak_usable, a.live_usable);
    return ptr;
}
void release(void* ptr) noexcept {
    if (!ptr) return;
    lab::allocations.live_usable -= malloc_usable_size(ptr);
    std::free(ptr);
}
#endif
}
#ifndef LAB_SANITIZED
void* operator new(std::size_t n) { return obtain(n); }
void* operator new[](std::size_t n) { return obtain(n); }
void* operator new(std::size_t n, std::align_val_t a) { return obtain(n, std::size_t(a)); }
void* operator new[](std::size_t n, std::align_val_t a) { return obtain(n, std::size_t(a)); }
void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, std::size_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t) noexcept { release(p); }
void operator delete(void* p, std::align_val_t) noexcept { release(p); }
void operator delete[](void* p, std::align_val_t) noexcept { release(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { release(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { release(p); }
#endif
namespace lab {
Counters allocations;
void fail_after(long count) { remaining = count; }
std::int64_t cpu_ns() {
    timespec t{};
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t)) std::abort();
    return t.tv_sec * 1'000'000'000LL + t.tv_nsec;
}
void emit(std::string_view phase, int sample, std::size_t units, std::int64_t ns,
          std::int64_t cpu, Counters a, Counters b) {
    // ru_maxrss may include the launcher before exec. Read the current
    // process image instead, outside both clocks. No heap allocation.
    char buf[8192];
    int fd = open("/proc/self/status", O_RDONLY);
    if (fd < 0) std::abort();
    auto size = read(fd, buf, sizeof(buf) - 1);
    if (size <= 0 || close(fd)) std::abort();
    buf[size] = 0;
    auto value = [&](const char* key) {
        auto pos = std::strstr(buf, key);
        if (!pos) std::abort();
        return std::strtol(pos + std::strlen(key), nullptr, 10);
    };
    const auto mem = mallinfo2();
    std::printf("%.*s,%d,%zu,%ld,%ld,%zu,%zu,%zu,%zu,%zu,%ld,%zu,%zu,%ld\n",
        int(phase.size()), phase.data(), sample, units, long(ns), long(cpu), b.calls - a.calls,
        b.requested - a.requested, a.live_usable, b.live_usable, b.peak_usable,
        value("VmHWM:"), mem.arena + mem.hblkhd, mem.fordblks, value("VmRSS:"));
}
}
