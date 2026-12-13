#pragma once
#ifndef WIN32_NO_STATUS
#define WIN32_NO_STATUS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS 0x00000000L
#endif
#include <TlHelp32.h>
#include <vector>
#include <string>
#include <memory>
#include <cstddef>
#include <atomic>

extern "C" intptr_t
Luck_ReadVirtualMemory
(
    HANDLE ProcessHandle,
    PVOID BaseAddress,
    PVOID Buffer,
    ULONG NumberOfBytesToRead,
    PULONG NumberOfBytesRead
);

extern "C" intptr_t
Luck_WriteVirtualMemory
(
    HANDLE Processhandle,
    PVOID BaseAddress,
    PVOID Buffer,
    ULONG NumberOfBytesToWrite,
    PULONG NumberOfBytesWritten
);

namespace memjournal
{
    void set_tag(const char* tag);
    void record(std::uint64_t address, std::uint64_t module_base, const void* data, std::size_t size);
    std::size_t dump(const char* path);
    std::size_t count();
}

class memory_t final
{
public:
    memory_t() = default;
    ~memory_t() = default;
    std::uint32_t find_process_id(const std::string& process_name);
    std::uint64_t find_module_address(const std::string& module_name);

    bool attach_to_process(const std::string& process_name);
    bool attach_to_pid(std::uint32_t pid);
    void release_attachment();

    std::string read_string(std::uint64_t address);
    void write_string(std::uint64_t address, const std::string& value);

    void read_buffer(std::uint64_t address, void* buffer, std::size_t size);
    void write_buffer(std::uint64_t address, const void* buffer, std::size_t size);

    template <typename T>
    T read(std::uint64_t address);

    template <typename T>
    void write(std::uint64_t address, T value);

    std::uint32_t get_process_id();
    std::uint64_t get_module_address();
    HANDLE get_process_handle();

    std::atomic<bool> attached{ false };

private:
    std::uint32_t process_id{};
    std::uint64_t base_address{};
    HANDLE process_handle{};
};

template <typename T>
T memory_t::read(uint64_t address)
{
    T buffer{};

    if (!attached.load(std::memory_order_relaxed) || !process_handle)
        return buffer;

    (void)Luck_ReadVirtualMemory(process_handle, reinterpret_cast<void*>(address), &buffer, sizeof(T), nullptr);

    return buffer;
}
template <typename T>
void memory_t::write(uint64_t address, T value)
{
    if (!attached.load(std::memory_order_relaxed) || !process_handle)
        return;

    (void)Luck_WriteVirtualMemory(process_handle, reinterpret_cast<void*>(address), &value, sizeof(T), nullptr);
    memjournal::record(address, base_address, &value, sizeof(T));
}

inline std::unique_ptr<memory_t> memory = std::make_unique<memory_t>();
