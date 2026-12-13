#include "memory.h"
#include <iostream>
#include <cstring>
#include <cstdio>

std::uint32_t memory_t::find_process_id(const std::string& process_name)
{
    std::uint32_t local_process_id = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snapshot == INVALID_HANDLE_VALUE)
    {
        return local_process_id;
    }

    PROCESSENTRY32W process_entry{};
    process_entry.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(snapshot, &process_entry))
    {
        std::wstring w_process_name(process_name.begin(), process_name.end());
        do
        {
            if (!lstrcmpiW(w_process_name.c_str(), process_entry.szExeFile))
            {
                local_process_id = process_entry.th32ProcessID;
                process_id = local_process_id;
                break;
            }
        } while (Process32NextW(snapshot, &process_entry));
    }

    CloseHandle(snapshot);
    return local_process_id;
}

std::uint64_t memory_t::find_module_address(const std::string& module_name)
{
    std::uint64_t module_address = 0;

    if (!process_handle)
    {
        return module_address;
    }

    DWORD pID = GetProcessId(process_handle);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pID);

    if (snapshot == INVALID_HANDLE_VALUE)
    {
        return module_address;
    }

    MODULEENTRY32 module_entry{};
    module_entry.dwSize = sizeof(MODULEENTRY32);

    if (Module32First(snapshot, &module_entry))
    {
        do
        {
            if (!_stricmp(module_name.c_str(), module_entry.szModule))
            {
                module_address = reinterpret_cast<uint64_t>(module_entry.modBaseAddr);
                base_address = module_address;
                break;
            }
        } while (Module32Next(snapshot, &module_entry));
    }

    CloseHandle(snapshot);
    return module_address;
}

bool memory_t::attach_to_process(const std::string& process_name)
{
    std::uint32_t pID = find_process_id(process_name);
    if (pID == 0) return false;

    if (process_handle && process_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(process_handle);
        process_handle = nullptr;
    }

    DWORD desired_access =
        PROCESS_QUERY_INFORMATION |
        PROCESS_VM_READ |
        PROCESS_VM_WRITE |
        PROCESS_VM_OPERATION;

    HANDLE process = OpenProcess(desired_access, false, pID);
    if (!process || process == INVALID_HANDLE_VALUE)
    {
        process = OpenProcess(PROCESS_ALL_ACCESS, false, pID);
    }

    if (!process || process == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    process_handle = process;
    process_id = pID;
    attached.store(true, std::memory_order_release);
    return true;
}

bool memory_t::attach_to_pid(std::uint32_t pID)
{
    if (pID == 0) return false;

    if (process_handle && process_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(process_handle);
        process_handle = nullptr;
    }

    DWORD desired_access =
        PROCESS_QUERY_INFORMATION |
        PROCESS_VM_READ |
        PROCESS_VM_WRITE |
        PROCESS_VM_OPERATION;

    HANDLE process = OpenProcess(desired_access, false, pID);
    if (!process || process == INVALID_HANDLE_VALUE)
    {
        process = OpenProcess(PROCESS_ALL_ACCESS, false, pID);
    }

    if (!process || process == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    process_handle = process;
    process_id = pID;
    attached.store(true, std::memory_order_release);
    return true;
}

void memory_t::release_attachment()
{
    attached.store(false, std::memory_order_release);

    if (process_handle && process_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(process_handle);
    }
    process_handle = nullptr;
    process_id = 0;
    base_address = 0;
}

std::string memory_t::read_string(std::uint64_t address)
{
    if (!address || !attached.load(std::memory_order_relaxed) || !process_handle)
    {
        return "Unknown";
    }

    std::int32_t string_length = read<std::int32_t>(address + 0x10);

    if (string_length < 0 || string_length == 0 || string_length > 255)
    {
        return "Unknown";
    }

    std::uint64_t string_address = (string_length >= 16) ? read<std::uint64_t>(address) : address;
    if (string_length >= 16 && (!string_address || string_address > 0x7FFFFFFFFFFF))
    {
        return "Unknown";
    }

    std::vector<char> buffer(string_length + 1, 0);
    (void)Luck_ReadVirtualMemory(process_handle, reinterpret_cast<void*>(string_address), buffer.data(), buffer.size(), nullptr);

    return std::string(buffer.data(), string_length);
}

void memory_t::write_string(std::uint64_t address, const std::string& value)
{
    if (value.empty())
    {
        return;
    }

    std::int32_t current_length = read<std::int32_t>(address + 0x10);
    std::int32_t new_length = static_cast<std::int32_t>(value.length());

    if (new_length >= 16)
    {
        if (current_length < 16)
        {
            return;
        }

        std::uint64_t heap_ptr = read<std::uint64_t>(address);
        if (heap_ptr == 0 || heap_ptr > 0x7FFFFFFFFFFF) return;

        std::int32_t capacity = read<std::int32_t>(address + 0x18);
        if (new_length > capacity) return;

        write<std::int32_t>(address + 0x10, new_length);
        write_buffer(heap_ptr, value.c_str(), new_length);
    }
    else
    {
        write<std::int32_t>(address + 0x10, new_length);
        std::vector<char> sso(new_length + 1, 0);
        std::memcpy(sso.data(), value.c_str(), new_length);
        write_buffer(address, sso.data(), sso.size());
    }
}

void memory_t::read_buffer(std::uint64_t address, void* buffer, std::size_t size)
{
    if (!attached.load(std::memory_order_relaxed) || !process_handle)
    {
        if (buffer && size) std::memset(buffer, 0, size);
        return;
    }
    (void)Luck_ReadVirtualMemory(process_handle, reinterpret_cast<void*>(address), buffer, static_cast<ULONG>(size), nullptr);
}

void memory_t::write_buffer(std::uint64_t address, const void* buffer, std::size_t size)
{
    if (!attached.load(std::memory_order_relaxed) || !process_handle)
        return;
    (void)Luck_WriteVirtualMemory(process_handle, reinterpret_cast<void*>(address), const_cast<void*>(buffer), static_cast<ULONG>(size), nullptr);
    memjournal::record(address, base_address, buffer, size);
}

namespace memjournal
{
    namespace
    {
        constexpr std::size_t k_capacity = 8192;

        struct record_t
        {
            std::uint64_t address;
            std::uint64_t module_base;
            std::uint64_t value;
            std::uint32_t size;
            std::uint32_t thread_id;
            std::uint32_t tag;
            std::uint64_t tick_ms;
        };

        record_t g_records[k_capacity];
        volatile LONG g_index = 0;
        SRWLOCK g_lock = SRWLOCK_INIT;

        thread_local const char* g_tag = "unknown";
        char g_tag_names[32][32] = { 0 };
        volatile LONG g_tag_count = 0;

        std::uint32_t intern_tag()
        {
            const char* name = g_tag ? g_tag : "unknown";
            for (int i = 0; i < g_tag_count; i++)
            {
                if (std::strcmp(g_tag_names[i], name) == 0)
                    return static_cast<std::uint32_t>(i);
            }

            const LONG slot = InterlockedIncrement(&g_tag_count) - 1;
            if (slot < 0 || slot >= 32)
                return 31;

            _snprintf_s(g_tag_names[slot], sizeof(g_tag_names[slot]), _TRUNCATE, "%s", name);
            return static_cast<std::uint32_t>(slot);
        }

        std::uint64_t now_ms()
        {
            FILETIME ft{};
            GetSystemTimeAsFileTime(&ft);
            ULARGE_INTEGER v{};
            v.LowPart = ft.dwLowDateTime;
            v.HighPart = ft.dwHighDateTime;
            return v.QuadPart / 10000ULL;
        }
    }

    void set_tag(const char* tag)
    {
        g_tag = tag;
        (void)intern_tag();
    }

    void record(std::uint64_t address, std::uint64_t module_base, const void* data, std::size_t size)
    {
        if (!TryAcquireSRWLockExclusive(&g_lock))
            return;

        std::uint64_t value = 0;
        if (data && size)
            std::memcpy(&value, data, size < sizeof(value) ? size : sizeof(value));

        const LONG slot = InterlockedIncrement(&g_index) - 1;
        record_t& r = g_records[slot % static_cast<LONG>(k_capacity)];
        r.address = address;
        r.module_base = module_base;
        r.value = value;
        r.size = static_cast<std::uint32_t>(size);
        r.thread_id = GetCurrentThreadId();
        r.tag = intern_tag();
        r.tick_ms = now_ms();

        ReleaseSRWLockExclusive(&g_lock);
    }

    std::size_t count()
    {
        const LONG n = g_index;
        return static_cast<std::size_t>(n < static_cast<LONG>(k_capacity) ? n : static_cast<LONG>(k_capacity));
    }

    std::size_t dump(const char* path)
    {
        if (!path)
            return 0;

        const HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ,
            nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return 0;

        char header[512];
        const int hn = _snprintf_s(header, sizeof(header), _TRUNCATE,
            "=== vladgay.cc write journal ===\r\nrecords: %zu (most recent last)\r\n"
            "tag legend: 0..n = feature that issued the write\r\n\r\n", count());
        DWORD written = 0;
        WriteFile(h, header, static_cast<DWORD>(hn > 0 ? hn : 0), &written, nullptr);

        const LONG total = g_index;
        const LONG start = total > static_cast<LONG>(k_capacity) ? total - static_cast<LONG>(k_capacity) : 0;

        for (LONG i = start; i < total; i++)
        {
            const record_t& r = g_records[i % static_cast<LONG>(k_capacity)];
            const std::uint64_t rel = r.module_base && r.address >= r.module_base
                ? r.address - r.module_base
                : 0;

            char line[256];
            const int n = _snprintf_s(line, sizeof(line), _TRUNCATE,
                "tag=%-12s tid=%-6lu addr=0x%p base+0x%-8llX size=%-2u value=0x%llX\r\n",
                r.tag < 32 ? g_tag_names[r.tag] : "?",
                r.thread_id,
                reinterpret_cast<void*>(r.address),
                static_cast<unsigned long long>(rel),
                r.size,
                static_cast<unsigned long long>(r.value));

            if (n > 0)
                WriteFile(h, line, static_cast<DWORD>(n), &written, nullptr);
        }

        FlushFileBuffers(h);
        CloseHandle(h);
        return count();
    }
}

std::uint32_t memory_t::get_process_id()
{
    return process_id;
}

std::uint64_t memory_t::get_module_address()
{
    return base_address;
}

HANDLE memory_t::get_process_handle()
{
    return process_handle;
}
