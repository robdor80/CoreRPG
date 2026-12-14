#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#include "../dynamic-universe/g5-windows/windows_metrics.hpp"
#include <io.h>
#else
#include <malloc.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace psychology_bench {
#ifdef _WIN32
struct Memory { std::uint64_t rss, peak, private_kib; };
inline Memory memory() {
    PROCESS_MEMORY_COUNTERS_EX data{};
    data.cb = sizeof(data);
    g5::check(GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&data), sizeof(data)) != 0, "GetProcessMemoryInfo");
    return {data.WorkingSetSize / 1024, data.PeakWorkingSetSize / 1024, data.PrivateUsage / 1024};
}
// No Windows equivalent to glibc's in-use allocator bytes.
inline std::int64_t retained() { return -1; }
inline std::uint64_t cpu_ns() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    g5::check(GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user) != 0,
              "GetProcessTimes");
    const auto ticks = [](FILETIME t) {
        return (std::uint64_t{t.dwHighDateTime} << 32) | t.dwLowDateTime;
    };
    return (ticks(kernel) + ticks(user)) * 100;
}
#else
struct Memory { std::uint64_t rss, peak; };
inline Memory memory() {
    rusage data{};
    std::ifstream in("/proc/self/statm");
    std::uint64_t pages{}, resident{};
    const auto page_size = sysconf(_SC_PAGESIZE);
    if (!(in >> pages >> resident) || getrusage(RUSAGE_SELF, &data) != 0 || page_size <= 0)
        throw std::runtime_error("reading Linux process memory");
    return {resident * static_cast<std::uint64_t>(page_size) / 1024,
            static_cast<std::uint64_t>(data.ru_maxrss)};
}
inline std::uint64_t retained() {
    const auto m = mallinfo2();
    return m.uordblks + m.hblkhd;
}
inline std::uint64_t cpu_ns() {
    return std::clock() * 1000000000ULL / CLOCKS_PER_SEC;
}
#endif

inline std::FILE* persistence_file() {
#ifdef _WIN32
    // The runner provides a unique path on the volume explicitly chosen for the bank.
    const auto* path = _wgetenv(L"CORERPG_G5_PERSISTENCE");
    g5::check(path && *path, "missing CORERPG_G5_PERSISTENCE");
    return _wfopen(path, L"w+b");
#else
    return std::tmpfile();
#endif
}

inline bool durable_flush(std::FILE* file) {
#ifdef _WIN32
    const auto fd = _fileno(file);
    if (fd < 0)
        return false;
    const auto handle = _get_osfhandle(fd);
    if (handle == -1)
        return false;
    if (!FlushFileBuffers(reinterpret_cast<HANDLE>(handle)))
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
                                "FlushFileBuffers");
    return true;
#else
    return fsync(fileno(file)) == 0;
#endif
}
}
