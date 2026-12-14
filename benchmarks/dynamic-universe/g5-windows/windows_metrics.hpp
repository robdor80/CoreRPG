#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
// The temporal workload uses a member named far; Windows SDK has legacy macros.
#ifdef far
#undef far
#endif
#ifdef near
#undef near
#endif
#ifdef small
#undef small
#endif
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <vector>
#include <malloc.h>
namespace g5 {
inline void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
struct Memory { std::uint64_t rss, peak, private_kib; };
inline Memory memory() {
    PROCESS_MEMORY_COUNTERS_EX data{};
    data.cb = sizeof(data);
    check(GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&data), sizeof(data)) != 0, "GetProcessMemoryInfo");
    return {data.WorkingSetSize / 1024, data.PeakWorkingSetSize / 1024, data.PrivateUsage / 1024};
}
inline std::uint64_t thread_ns() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    check(GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user) != 0, "GetThreadTimes");
    const auto ticks = [](FILETIME t) {
        return (std::uint64_t{t.dwHighDateTime} << 32) | t.dwLowDateTime;
    };
    return (ticks(kernel) + ticks(user)) * 100;
}
struct File {
    HANDLE value;
    explicit File(DWORD access, DWORD mode) : value(INVALID_HANDLE_VALUE) {
        const auto* path = _wgetenv(L"CORERPG_G5_FILE");
        check(path && *path, "missing CORERPG_G5_FILE");
        value = CreateFileW(path, access, 0, nullptr, mode, FILE_ATTRIBUTE_NORMAL, nullptr);
        check(value != INVALID_HANDLE_VALUE, "CreateFileW");
    }
    File(const File&) = delete;
    ~File() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    void close() {
        const auto old = value;
        value = INVALID_HANDLE_VALUE;
        check(CloseHandle(old) != 0, "CloseHandle");
    }
};
inline void durable_write(const std::vector<std::uint8_t>& bytes) {
    check(bytes.size() <= 128ULL * 1024 * 1024, "archive measurement limit");
    File out(GENERIC_WRITE, CREATE_ALWAYS);
    DWORD written{};
    check(WriteFile(out.value, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr)
        && written == bytes.size(), "WriteFile");
    check(FlushFileBuffers(out.value) != 0, "FlushFileBuffers");
    out.close();
}
inline std::vector<std::uint8_t> durable_read() {
    File in(GENERIC_READ, OPEN_EXISTING);
    LARGE_INTEGER size{};
    check(GetFileSizeEx(in.value, &size) && size.QuadPart >= 0
        && size.QuadPart <= 128LL * 1024 * 1024, "GetFileSizeEx");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));
    DWORD read{};
    check(ReadFile(in.value, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr)
        && read == bytes.size(), "ReadFile");
    in.close();
    return bytes;
}
}
