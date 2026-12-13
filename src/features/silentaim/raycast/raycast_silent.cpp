#include "raycast_silent.h"

#define NOMINMAX
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <vector>
#include <string>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <unordered_set>
#include <utility>
#include <Shlwapi.h>
#include <game/game.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>

#pragma comment(lib, "Shlwapi.lib")

#ifndef ProcessControlFlowGuardPolicy
#define ProcessControlFlowGuardPolicy 7
#endif
#ifndef ProcessDynamicCodePolicy
#define ProcessDynamicCodePolicy 8
#endif

namespace
{
	// read at call time so auto-offset sync lands on the values actually used
	inline std::uintptr_t desc_rva() { return Offsets::Raycast::RaycastBoundDesc; }
	inline std::uintptr_t bound_fn_offset() { return Offsets::Raycast::RaycastBoundFn; }

	static int g_remote_cfg_state = -1;   // -1 unknown, 0 off, 1 on
	static int g_remote_acg_state = -1;   // -1 unknown, 0 off, 1 on
	static bool g_verbose = true;

#pragma pack(push, 4)
	struct raycast_state_t
	{
		std::uint32_t active = 0;
		std::uint32_t reserved = 0;
		float target_x = 0.f;
		float target_y = 0.f;
		float target_z = 0.f;
		float scale = 1.15f;
		std::uint64_t calls = 0;
		float cam_x = 0.f;
		float cam_y = 0.f;
		float cam_z = 0.f;
	};
#pragma pack(pop)

	static_assert(offsetof(raycast_state_t, active) == 0x00, "active");
	static_assert(offsetof(raycast_state_t, target_x) == 0x08, "target");
	static_assert(offsetof(raycast_state_t, calls) == 0x18, "calls");
	static_assert(offsetof(raycast_state_t, cam_x) == 0x20, "cam");

	struct hook_t
	{
		std::uintptr_t thunk = 0;
		std::uintptr_t state = 0;
		std::uintptr_t originalFunction = 0;
		std::uintptr_t slot = 0;
		std::uintptr_t module_base = 0;
		std::size_t thunk_size = 0;
		bool thunk_owned = false;
		bool installed = false;
		bool active = false;
		std::vector<std::uint8_t> original_bytes;   // module-cave bytes, restored on Remove
	};

	hook_t g_hook{};
	bool g_wallbang = false;
	float g_pending_scale = 1.15f;
	auto g_lastFail = std::chrono::steady_clock::time_point{};

	bool addr_ok(std::uintptr_t a)
	{
		return a >= 0x10000ull && a < 0x00007FFFFFFFFFFFull;
	}

	bool w_mem(std::uintptr_t a, const void* d, std::size_t s)
	{
		if (!addr_ok(a) || !d || !s || !memory->get_process_handle())
		{
			return false;
		}
		memory->write_buffer(a, d, s);
		return true;
	}

	bool r_mem(std::uintptr_t a, void* d, std::size_t s)
	{
		if (!addr_ok(a) || !d || !s || !memory->get_process_handle())
		{
			return false;
		}
		memory->read_buffer(a, d, s);
		return true;
	}

	std::size_t page_sz()
	{
		static std::size_t p = 0;
		if (!p)
		{
			SYSTEM_INFO i{};
			GetSystemInfo(&i);
			p = (std::size_t)i.dwPageSize;
			if (!p) p = 0x1000u;
		}
		return p;
	}

	DWORD query_protect(std::uintptr_t a)
	{
		MEMORY_BASIC_INFORMATION mbi{};
		if (!VirtualQueryEx(memory->get_process_handle(),
			reinterpret_cast<void*>(a), &mbi, sizeof(mbi)))
		{
			return 0;
		}
		return mbi.Protect;
	}

	bool is_executable_protect(DWORD p)
	{
		DWORD x = p & 0xFF;
		return x == PAGE_EXECUTE || x == PAGE_EXECUTE_READ ||
			x == PAGE_EXECUTE_READWRITE || x == PAGE_EXECUTE_WRITECOPY;
	}

	void write_hook_log(const std::string& line)
	{
		wchar_t path[MAX_PATH * 2] = { 0 };
		if (!GetModuleFileNameW(nullptr, path, MAX_PATH * 2))
		{
			return;
		}

		wchar_t* slash = wcsrchr(path, L'\\');
		if (!slash)
		{
			return;
		}
		*(slash + 1) = L'\0';

		std::wstring file(path);
		file += L"raycast-hook.log";

		std::ofstream out(file, std::ios::app);
		if (out)
		{
			out << line << "\n";
		}
	}

#define RCLOG(fmt, ...)                                                \
	do                                                                 \
	{                                                                  \
		if (g_verbose)                                                 \
		{                                                              \
			char _rcbuf[512]{};                                        \
			snprintf(_rcbuf, sizeof(_rcbuf), fmt, __VA_ARGS__);        \
			write_hook_log(_rcbuf);                                    \
		}                                                              \
	} while (0)

	using GetPolicyFn = BOOL(WINAPI*)(HANDLE, DWORD, PVOID, SIZE_T);

	GetPolicyFn get_mitigation_policy()
	{
		static GetPolicyFn fn = []() -> GetPolicyFn
		{
			HMODULE k = GetModuleHandleW(L"kernel32.dll");
			if (!k)
			{
				k = GetModuleHandleW(L"kernelbase.dll");
			}
			return k ? reinterpret_cast<GetPolicyFn>(
				GetProcAddress(k, "GetProcessMitigationPolicy")) : nullptr;
		}();
		return fn;
	}

	int query_remote_cfg_state()
	{
		if (g_remote_cfg_state != -1)
		{
			return g_remote_cfg_state;
		}

		GetPolicyFn p = get_mitigation_policy();
		if (!p)
		{
			g_remote_cfg_state = 1;
			return 1;
		}

		DWORD policy = 0;
		if (!p(memory->get_process_handle(),
			ProcessControlFlowGuardPolicy, &policy, sizeof(policy)))
		{
			g_remote_cfg_state = 1;
			return 1;
		}

		g_remote_cfg_state = (policy & 1u) ? 1 : 0;
		RCLOG("cfg-probe: remote process CFG %s (policy=0x%08lX)",
			g_remote_cfg_state ? "ENABLED" : "DISABLED",
			(unsigned long)policy);
		return g_remote_cfg_state;
	}

	int query_remote_acg_state()
	{
		if (g_remote_acg_state != -1)
		{
			return g_remote_acg_state;
		}

		GetPolicyFn p = get_mitigation_policy();
		if (!p)
		{
			g_remote_acg_state = 0;
			return 0;
		}

		DWORD policy = 0;
		if (!p(memory->get_process_handle(),
			ProcessDynamicCodePolicy, &policy, sizeof(policy)))
		{
			g_remote_acg_state = 0;
			return 0;
		}

		g_remote_acg_state = (policy & 1u) ? 1 : 0;
		RCLOG("acg-probe: remote ProhibitDynamicCode %s (policy=0x%08lX)",
			g_remote_acg_state ? "ENABLED (module caves only)" : "disabled",
			(unsigned long)policy);
		return g_remote_acg_state;
	}

	void refuse(const char* reason)
	{
		static std::unordered_set<std::string> seen;
		if (!seen.insert(reason).second)
		{
			return;
		}
		write_hook_log(std::string("install refused: ") + reason);
	}

	void note(const char* what, std::uintptr_t a, std::uintptr_t b, DWORD prot)
	{
		static std::unordered_set<std::string> seen;
		char buf[256]{};
		snprintf(buf, sizeof(buf), "%s: slot=0x%llX fn=0x%llX protect=0x%lX",
			what,
			(unsigned long long)a,
			(unsigned long long)b,
			(unsigned long)prot);
		if (!seen.insert(buf).second)
		{
			return;
		}
		write_hook_log(buf);
	}

	std::size_t module_image_size(std::uintptr_t base)
	{
		IMAGE_DOS_HEADER dos{};
		if (!r_mem(base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE)
		{
			return 0;
		}

		IMAGE_NT_HEADERS64 nt{};
		if (!r_mem(base + static_cast<std::uintptr_t>(dos.e_lfanew), &nt, sizeof(nt)) ||
			nt.Signature != IMAGE_NT_SIGNATURE)
		{
			return 0;
		}

		return static_cast<std::size_t>(nt.OptionalHeader.SizeOfImage);
	}

	bool in_image(std::size_t image, std::uintptr_t rva, std::size_t size)
	{
		if (!image || !size)
		{
			return false;
		}

		const std::uintptr_t end = rva + size;
		return end > rva && end <= image;
	}

	bool protect_remote(std::uintptr_t address, std::size_t size, DWORD protection,
		DWORD* old_protect = nullptr)
	{
		if (!addr_ok(address) || !size || !memory->get_process_handle())
		{
			return false;
		}

		std::uintptr_t page_mask = ~((std::uintptr_t)page_sz() - 1);
		std::uintptr_t base = address & page_mask;
		std::uintptr_t end =
			(address + size + page_sz() - 1) & page_mask;
		std::size_t span = (std::size_t)(end - base);

		using NtProtectFn = LONG(WINAPI*)(HANDLE, PVOID*, PSIZE_T, ULONG, PULONG);
		static NtProtectFn nt_protect = nullptr;
		if (!nt_protect)
		{
			HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
			if (ntdll)
			{
				nt_protect = (NtProtectFn)GetProcAddress(ntdll, "NtProtectVirtualMemory");
			}
		}

		auto try_one = [&](DWORD req) -> bool
		{
			DWORD old = 0;
			if (VirtualProtectEx(memory->get_process_handle(),
				(void*)base, span, req, &old))
			{
				if (old_protect)
				{
					*old_protect = old;
				}
				return true;
			}

			if (!nt_protect)
			{
				return false;
			}

			PVOID  nt_base = (void*)base;
			SIZE_T nt_size = span;
			ULONG  nt_old = 0;
			LONG st = nt_protect(
				memory->get_process_handle(), &nt_base, &nt_size, req, &nt_old);
			if (st >= 0)
			{
				if (old_protect)
				{
					*old_protect = (DWORD)nt_old;
				}
				return true;
			}

			return false;
		};

		if (try_one(protection))
		{
			return true;
		}

		if (protection == PAGE_EXECUTE_READWRITE &&
			try_one(PAGE_EXECUTE_WRITECOPY))
		{
			return true;
		}

		if (protection == PAGE_READWRITE && try_one(PAGE_WRITECOPY))
		{
			return true;
		}

		return false;
	}

	bool write_protected(std::uintptr_t address, const void* data, std::size_t size)
	{
		if (!addr_ok(address) || !data || !size)
		{
			return false;
		}

		DWORD old = 0;
		bool changed =
			protect_remote(address, size, PAGE_EXECUTE_READWRITE, &old);
		bool wrote = w_mem(address, data, size);
		if (changed)
		{
			protect_remote(address, size, old, nullptr);
		}
		return wrote;
	}

	bool mark_cfg(std::uintptr_t t)
	{
		auto resolve = []() -> FARPROC
		{
			const char* mods[] = {
				"kernelbase.dll", "kernel32.dll",
				"api-ms-win-core-memory-l1-1-3.dll"
			};
			for (auto* m : mods)
			{
				HMODULE h = GetModuleHandleA(m);
				if (!h)
				{
					h = LoadLibraryA(m);
				}

				if (!h)
				{
					continue;
				}

				FARPROC p = GetProcAddress(h, "SetProcessValidCallTargets");
				if (p)
				{
					return p;
				}
			}
			return nullptr;
		};

		FARPROC proc = resolve();
		if (!proc)
		{
			return false;
		}

		struct CfgInfo {
			ULONG_PTR Offset;
			ULONG_PTR Flags;   // pointer-sized on x64; ULONG here corrupts the call
		} info{};
		info.Offset = t & (page_sz() - 1);
		info.Flags = 1; // CFG_CALL_TARGET_VALID

		using Fn = BOOL(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, PVOID);
		SetLastError(0);
		BOOL ok = ((Fn)proc)(
			memory->get_process_handle(),
			(void*)(t & ~((std::uintptr_t)page_sz() - 1)),
			page_sz(), 1, &info);
		if (!ok)
		{
			RCLOG("mark_cfg: FAILED at 0x%llX err=%lu",
				(unsigned long long)t, (unsigned long)GetLastError());
		}
		return ok != 0;
	}

	void append_u64(std::vector<std::uint8_t>& c, std::uint64_t v)
	{
		const auto* b = (const std::uint8_t*)&v;
		c.insert(c.end(), b, b + 8);
	}

	void append_u32(std::vector<std::uint8_t>& c, std::uint32_t v)
	{
		const auto* b = (const std::uint8_t*)&v;
		c.insert(c.end(), b, b + 4);
	}

	void patch_rel32(std::vector<std::uint8_t>& c, std::size_t o, std::size_t t)
	{
		std::int32_t v = (std::int32_t)((std::ptrdiff_t)t - (std::ptrdiff_t)(o + 4));
		std::memcpy(c.data() + o, &v, 4);
	}

	std::vector<std::uint8_t> make_hook_thunk(std::uintptr_t state, std::uintptr_t orig)
	{
		std::vector<std::uint8_t> c;
		c.reserve(384);
		std::vector<std::size_t> inactive;

		auto je_inactive = [&]
		{
			c.insert(c.end(), { 0x0F, 0x84 });
			inactive.push_back(c.size());
			c.insert(c.end(), { 0, 0, 0, 0 });
		};
		auto jbe_inactive = [&]
		{
			c.insert(c.end(), { 0x0F, 0x86 });
			inactive.push_back(c.size());
			c.insert(c.end(), { 0, 0, 0, 0 });
		};

		// caller may reach this slot by call or by tail jmp, so never trust
		// the incoming rsp alignment: build our own aligned frame
		c.insert(c.end(), { 0x55 });                                  // push rbp
		c.insert(c.end(), { 0x48, 0x8B, 0xEC });                      // mov rbp, rsp
		c.insert(c.end(), { 0x48, 0x83, 0xE4, 0xF0 });                // and rsp, -16
		c.insert(c.end(), { 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00 }); // sub rsp, 0x80

		c.insert(c.end(), { 0x49, 0xBA });
		append_u64(c, state);
		c.insert(c.end(), { 0x41, 0x83, 0x3A, 0x00 });
		je_inactive();
		c.insert(c.end(), { 0x4D, 0x85, 0xC0 }); je_inactive();
		c.insert(c.end(), { 0x4D, 0x85, 0xC9 }); je_inactive();

		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x42, 0x08 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x00 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x40 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x4A, 0x0C });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x48, 0x04 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x4C, 0x24, 0x44 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x52, 0x10 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x50, 0x08 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x54, 0x24, 0x48 });

		c.insert(c.end(), { 0x0F, 0x28, 0xD8 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xDB });
		c.insert(c.end(), { 0x0F, 0x28, 0xE1 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xE4 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xDC });
		c.insert(c.end(), { 0x0F, 0x28, 0xE2 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xE4 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xDC });
		c.insert(c.end(), { 0xF3, 0x0F, 0x51, 0xDB });
		c.insert(c.end(), { 0x0F, 0x57, 0xED });
		c.insert(c.end(), { 0x0F, 0x2E, 0xDD });
		jbe_inactive();

		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x21 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xE4 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x69, 0x04 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xED });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xE5 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x69, 0x08 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xED });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xE5 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x51, 0xE4 });
		c.insert(c.end(), { 0x0F, 0x57, 0xED });
		c.insert(c.end(), { 0x0F, 0x2E, 0xE5 });
		jbe_inactive();

		c.insert(c.end(), { 0x41, 0x8B, 0x42, 0x04 });
		c.insert(c.end(), { 0xA8, 0x01 });
		c.insert(c.end(), { 0x0F, 0x85 });
		const std::size_t wallbang_jmp = c.size();
		c.insert(c.end(), { 0, 0, 0, 0 });

		const std::size_t dir_only_off = c.size();
		c.insert(c.end(), { 0x0F, 0x28, 0xEC });
		c.insert(c.end(), { 0xF3, 0x0F, 0x5E, 0xEB });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xC5 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xCD });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xD5 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x11, 0x01 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x11, 0x49, 0x04 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x11, 0x51, 0x08 });
		c.insert(c.end(), { 0x49, 0xFF, 0x42, 0x18 });
		c.push_back(0xE9);
		const std::size_t to_call = c.size();
		c.insert(c.end(), { 0, 0, 0, 0 });

		const std::size_t wallbang_off = c.size();
		patch_rel32(c, wallbang_jmp, wallbang_off);

		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x20 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x62, 0x20 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xE4 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x68, 0x04 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x6A, 0x24 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xED });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xE5 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x68, 0x08 });
		c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x5C, 0x6A, 0x28 });
		c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xED });
		c.insert(c.end(), { 0xF3, 0x0F, 0x58, 0xE5 });
		c.insert(c.end(), { 0xB8, 0x00, 0x00, 0x10, 0x41 });
		c.insert(c.end(), { 0x66, 0x0F, 0x6E, 0xE8 });
		c.insert(c.end(), { 0x0F, 0x2F, 0xE5 });
		c.insert(c.end(), { 0x0F, 0x82 });
		const std::size_t cam_jb = c.size();
		c.insert(c.end(), { 0, 0, 0, 0 });
		patch_rel32(c, cam_jb, dir_only_off);

c.insert(c.end(), { 0xF3, 0x0F, 0x5E, 0xC3 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x5E, 0xCB });
					c.insert(c.end(), { 0xF3, 0x0F, 0x5E, 0xD3 });

					c.insert(c.end(), { 0x0F, 0x28, 0xE0 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x59, 0x62, 0x14 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x6A, 0x08 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x5C, 0xEC });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x6C, 0x24, 0x50 });

					c.insert(c.end(), { 0x0F, 0x28, 0xE1 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x59, 0x62, 0x14 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x6A, 0x0C });
					c.insert(c.end(), { 0xF3, 0x0F, 0x5C, 0xEC });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x6C, 0x24, 0x54 });

					c.insert(c.end(), { 0x0F, 0x28, 0xE2 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x59, 0x62, 0x14 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x10, 0x6A, 0x10 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x5C, 0xEC });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x6C, 0x24, 0x58 });

					c.insert(c.end(), { 0xB8, 0x00, 0x00, 0x20, 0x41 });
					c.insert(c.end(), { 0x66, 0x0F, 0x6E, 0xE8 });
					c.insert(c.end(), { 0xF3, 0x41, 0x0F, 0x59, 0x6A, 0x14 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xC5 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xCD });
					c.insert(c.end(), { 0xF3, 0x0F, 0x59, 0xD5 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x40 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x4C, 0x24, 0x44 });
					c.insert(c.end(), { 0xF3, 0x0F, 0x11, 0x54, 0x24, 0x48 });

					c.insert(c.end(), { 0x4C, 0x8D, 0x44, 0x24, 0x50 });
		c.insert(c.end(), { 0x4C, 0x8D, 0x4C, 0x24, 0x40 });
		c.insert(c.end(), { 0x49, 0xFF, 0x42, 0x18 });

		const std::size_t call_off = c.size();
		patch_rel32(c, to_call, call_off);
		const std::size_t inactive_off = c.size();
		for (auto o : inactive) patch_rel32(c, o, inactive_off);

		// the engine's slot may be reached by call or tail jmp, so the incoming
		// stack args sit at [rbp+0x30..0x48]; forward them into the callee's
		// shadow space, then call through with our own aligned frame
		for (int i = 0; i < 4; ++i)
		{
			c.insert(c.end(), { 0x48, 0x8B, 0x45, (std::uint8_t)(0x30 + i * 8) });
			c.insert(c.end(), { 0x48, 0x89, 0x44, 0x24, (std::uint8_t)(0x20 + i * 8) });
		}

		c.insert(c.end(), { 0x48, 0xB8 });
		append_u64(c, orig);
		c.insert(c.end(), { 0xFF, 0xD0 });

		// restore the caller's frame exactly as it was at entry
		c.insert(c.end(), { 0x48, 0x8B, 0xE5 }); // mov rsp, rbp
		c.push_back(0x5D);                       // pop rbp
		c.push_back(0xC3);                       // ret
		return c;
	}

	bool region_is_padding(std::uintptr_t a, std::size_t n)
	{
		std::vector<std::uint8_t> buf(n);
		if (!r_mem(a, buf.data(), n))
		{
			return false;
		}

		for (auto b : buf)
		{
			if (b != 0xCC && b != 0x00 && b != 0x90)
			{
				return false;
			}
		}
		return true;
	}

	bool in_ignore_list(const std::vector<std::uintptr_t>& list, std::uintptr_t a)
	{
		for (auto v : list)
		{
			if (v == a)
			{
				return true;
			}
		}
		return false;
	}

	std::uintptr_t find_cave_in_module(std::uintptr_t module_base, std::size_t need,
		const std::vector<std::uintptr_t>& ignore_list)
	{
		if (!addr_ok(module_base) || !need)
		{
			return 0;
		}

		IMAGE_DOS_HEADER dos{};
		if (!r_mem(module_base, &dos, sizeof(dos)) ||
			dos.e_magic != IMAGE_DOS_SIGNATURE)
		{
			return 0;
		}

		IMAGE_NT_HEADERS64 nt{};
		const std::uintptr_t nt_addr =
			module_base + static_cast<std::uintptr_t>(dos.e_lfanew);
		if (!r_mem(nt_addr, &nt, sizeof(nt)) ||
			nt.Signature != IMAGE_NT_SIGNATURE)
		{
			return 0;
		}

		const std::uintptr_t section_base =
			nt_addr + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +
			nt.FileHeader.SizeOfOptionalHeader;

		for (WORD i = 0; i < nt.FileHeader.NumberOfSections; ++i)
		{
			IMAGE_SECTION_HEADER section{};
			if (!r_mem(section_base +
				static_cast<std::uintptr_t>(i) * sizeof(section),
				&section, sizeof(section)))
			{
				break;
			}

			if ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0)
			{
				continue;
			}

			// real code boundary from the PE headers; no arbitrary skip
			const std::uintptr_t section_off = section.VirtualAddress;
			std::size_t section_size = section.Misc.VirtualSize
				? section.Misc.VirtualSize
				: section.SizeOfRawData;
			if (!section_off || section_size < need)
			{
				continue;
			}

			const std::uintptr_t scan_start = module_base + section_off;
			const std::size_t scan_size = section_size;

			std::vector<std::uint8_t> buf(scan_size);
			if (!r_mem(scan_start, buf.data(), buf.size()))
			{
				continue;
			}

			std::size_t run_start = 0;
			std::size_t run_len = 0;
			for (std::size_t j = 0; j < buf.size(); ++j)
			{
				const std::uint8_t b = buf[j];
				if (b != 0x00 && b != 0xCC && b != 0x90)
				{
					run_len = 0;
					run_start = j + 1;
					continue;
				}
				++run_len;
				if (run_len < need)
				{
					continue;
				}

				std::uintptr_t cand = scan_start + run_start;
				const std::uintptr_t aligned =
					(cand + 0x0F) & ~static_cast<std::uintptr_t>(0x0F);
				const std::size_t loss =
					static_cast<std::size_t>(aligned - cand);
				if (run_len < need + loss)
				{
					continue;
				}

				const bool skip =
					in_ignore_list(ignore_list, aligned) ||
					(g_hook.thunk && aligned == g_hook.thunk);
				if (skip)
				{
					const std::size_t past = (aligned - scan_start) + need;
					if (past > j)
					{
						j = past - 1;
					}
					run_len = 0;
					run_start = j + 1;
					continue;
				}

				RCLOG("cave-scan: section 0x%llX -> candidate 0x%llX run=%llu",
					(unsigned long long)section_off,
					(unsigned long long)aligned,
					(unsigned long long)run_len);
				return aligned;
			}
		}
		return 0;
	}

	struct RemoteModule
	{
		std::wstring name;
		std::uintptr_t base;
	};

	std::vector<RemoteModule> enumerate_remote_modules(
		const std::vector<std::wstring>& exclude)
	{
		std::vector<RemoteModule> out;

		HANDLE snap = CreateToolhelp32Snapshot(
			TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
			memory->get_process_id());
		if (snap == INVALID_HANDLE_VALUE)
		{
			return out;
		}

		MODULEENTRY32W me{};
		me.dwSize = sizeof(me);
		if (Module32FirstW(snap, &me))
		{
			do
			{
				if (_wcsicmp(me.szModule, L"RobloxPlayerBeta.exe") == 0)
				{
					continue;
				}

				bool ex = false;
				for (auto& x : exclude)
				{
					if (_wcsicmp(me.szModule, x.c_str()) == 0)
					{
						ex = true;
						break;
					}
				}
				if (ex)
				{
					continue;
				}

				out.push_back({ me.szModule, (std::uintptr_t)me.modBaseAddr });
			} while (Module32NextW(snap, &me));
		}

		CloseHandle(snap);

		static const wchar_t* k_ms_preferred[] = {
			L"kernelbase.dll", L"kernel32.dll", L"ntdll.dll",
			L"combase.dll",    L"ole32.dll",    L"oleaut32.dll",
			L"gdi32.dll",      L"gdi32full.dll",
			L"shell32.dll",    L"shcore.dll",
			L"advapi32.dll",   L"rpcrt4.dll",
			L"sechost.dll",    L"bcrypt.dll",   L"bcryptprimitives.dll",
			L"crypt32.dll",    L"cryptbase.dll",
			L"dxgi.dll",       L"d3d11.dll",
			L"imm32.dll",       L"oleacc.dll",
		};

		auto tier = [](const std::wstring& n) -> int
		{
			for (auto* p : k_ms_preferred)
			{
				if (_wcsicmp(n.c_str(), p) == 0)
				{
					return 0;
				}
			}
			if (StrStrIW(n.c_str(), L"roblox") != nullptr)
			{
				return 2;
			}
			if (StrStrIW(n.c_str(), L"hyperion") != nullptr)
			{
				return 3;
			}
			return 1;
		};

		std::sort(out.begin(), out.end(),
			[&](const RemoteModule& a, const RemoteModule& b)
			{
				return tier(a.name) < tier(b.name);
			});

		return out;
	}

	std::uintptr_t find_exec_cave(std::size_t need,
		const std::vector<std::uintptr_t>& ignore_list)
	{
		static const wchar_t* pref[] = {
			L"winsta.dll",
			L"win32u.dll",
			L"uxtheme.dll",
			L"dwmapi.dll",
			L"msctf.dll",
			L"TextInputFramework.dll",
			L"CoreMessaging.dll",
			L"user32.dll",
		};

		std::vector<std::wstring> tried_names;

		for (std::size_t mi = 0; mi < sizeof(pref) / sizeof(pref[0]); ++mi)
		{
			std::string ascii;
			for (const wchar_t* p = pref[mi]; *p; ++p)
			{
				ascii.push_back((char)*p);
			}
			const std::uintptr_t mod = memory->find_module_address(ascii);
			tried_names.push_back(pref[mi]);
			if (!mod)
			{
				continue;
			}

			const std::uintptr_t cave =
				find_cave_in_module(mod, need, ignore_list);
			if (!cave)
			{
				continue;
			}

			return cave;
		}

		// every other loaded module, MS-signed tiers first
		const std::vector<RemoteModule> modules =
			enumerate_remote_modules(tried_names);
		for (const RemoteModule& m : modules)
		{
			const std::uintptr_t cave =
				find_cave_in_module(m.base, need, ignore_list);
			if (!cave)
			{
				continue;
			}

			if (g_verbose)
			{
				char name[128]{};
				WideCharToMultiByte(CP_UTF8, 0, m.name.c_str(), -1,
					name, sizeof(name), nullptr, nullptr);
				RCLOG("cave-scan: module %s -> candidate 0x%llX",
					name, (unsigned long long)cave);
			}
			return cave;
		}

		MEMORY_BASIC_INFORMATION mbi{};
		std::uintptr_t addr = 0;
		std::uintptr_t fallback_rwx = 0;

		while (VirtualQueryEx(memory->get_process_handle(),
			reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)))
		{
			const auto base = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
			const auto size = static_cast<std::size_t>(mbi.RegionSize);
			addr = base + size;
			if (addr < base)
			{
				break;
			}

			if (mbi.State != MEM_COMMIT)
			{
				continue;
			}

			if (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))
			{
				continue;
			}

			if (!is_executable_protect(mbi.Protect))
			{
				continue;
			}

			if (size < need)
			{
				continue;
			}

			if (g_hook.thunk && base <= g_hook.thunk && g_hook.thunk < addr)
			{
				continue;
			}

			for (std::size_t off = 0; off + need <= size; off += 0x10)
			{
				const std::uintptr_t cand = base + off;
				if (in_ignore_list(ignore_list, cand))
				{
					continue;
				}

				if (region_is_padding(cand, need))
				{
					return cand;
				}
			}

			if (!fallback_rwx && mbi.Type == MEM_PRIVATE &&
				(mbi.Protect & 0xFF) == PAGE_EXECUTE_READWRITE &&
				size >= need + 0x40)
			{
				const std::uintptr_t cand = base + size - need;
				if (!in_ignore_list(ignore_list, cand))
				{
					fallback_rwx = cand;
				}
			}
		}

		return fallback_rwx;
	}

	std::uintptr_t alloc_exec_page()
	{
		const std::uintptr_t p = (std::uintptr_t)VirtualAllocEx(
			memory->get_process_handle(), nullptr, page_sz(),
			MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		if (!p)
		{
			return 0;
		}

		const DWORD prot = query_protect(p);
		if (!is_executable_protect(prot))
		{
			VirtualFreeEx(memory->get_process_handle(), (void*)p, 0, MEM_RELEASE);
			return 0;
		}
		return p;
	}

	void free_remote(std::uintptr_t p)
	{
		if (p && memory->get_process_handle())
		{
			VirtualFreeEx(memory->get_process_handle(), (void*)p, 0, MEM_RELEASE);
		}
	}

	bool try_install_at(std::uintptr_t cand, const std::vector<std::uint8_t>& bytes,
		const char* origin, std::vector<std::uint8_t>* out_original)
	{
		const DWORD pre_prot = query_protect(cand);
		if (!pre_prot || (pre_prot & (PAGE_NOACCESS | PAGE_GUARD)))
		{
			RCLOG("try-install[%s]: candidate 0x%llX pre-prot=0x%lX -> reject",
				origin, (unsigned long long)cand, (unsigned long)pre_prot);
			return false;
		}

		// WCOPY pages accept writes then silently drop them when the private
		// copy is reclaimed; readback verify passes and execution dies later
		if ((pre_prot & 0xFF) == PAGE_EXECUTE_WRITECOPY)
		{
			RCLOG("try-install[%s]: rejecting WCOPY page 0x%llX (unreliable)",
				origin, (unsigned long long)cand);
			return false;
		}

		RCLOG("try-install[%s]: candidate 0x%llX (pre-prot=0x%lX)",
			origin, (unsigned long long)cand, (unsigned long)pre_prot);

		std::vector<std::uint8_t> original(bytes.size());
		if (!r_mem(cand, original.data(), original.size()))
		{
			RCLOG("try-install[%s]: snapshot read failed at 0x%llX",
				origin, (unsigned long long)cand);
			return false;
		}

		DWORD old_prot = 0;
		if (!protect_remote(cand, bytes.size(), PAGE_EXECUTE_READWRITE, &old_prot))
		{
			RCLOG("try-install[%s]: protect RWX failed at 0x%llX err=%lu",
				origin, (unsigned long long)cand, (unsigned long)GetLastError());
			return false;
		}

		bool ok = w_mem(cand, bytes.data(), bytes.size());

		if (ok)
		{
			std::vector<std::uint8_t> check(bytes.size());
			ok = r_mem(cand, check.data(), check.size()) &&
				std::memcmp(check.data(), bytes.data(), bytes.size()) == 0;
			if (!ok)
			{
				RCLOG("try-install[%s]: readback verify failed at 0x%llX",
					origin, (unsigned long long)cand);
			}
		}

		protect_remote(cand, bytes.size(), old_prot, nullptr);
		FlushInstructionCache(memory->get_process_handle(),
			(void*)cand, bytes.size());

		if (ok)
		{
			const DWORD exec_prot = query_protect(cand);
			if (!is_executable_protect(exec_prot))
			{
				RCLOG("try-install[%s]: not executable after commit 0x%llX prot=0x%lX",
					origin, (unsigned long long)cand, (unsigned long)exec_prot);
				ok = false;
			}
		}

		if (ok)
		{
			const int cfg = query_remote_cfg_state();
			const bool marked = mark_cfg(cand);
			if (!marked)
			{
				if (cfg == 1)
				{
					RCLOG("try-install[%s]: CFG ON and target not marked -> reject 0x%llX",
						origin, (unsigned long long)cand);
					ok = false;
				}
				else
				{
					RCLOG("try-install[%s]: CFG off, mark advisory only (0x%llX)",
						origin, (unsigned long long)cand);
				}
			}

			if (ok)
			{
				const DWORD after = query_protect(cand);
				if (!is_executable_protect(after))
				{
					RCLOG("try-install[%s]: not executable after CFG update 0x%llX",
						origin, (unsigned long long)cand);
					ok = false;
				}
			}
		}

		if (!ok)
		{
			// restore exact original bytes + original protection
			write_protected(cand, original.data(), original.size());
			protect_remote(cand, original.size(), old_prot, nullptr);
			return false;
		}

		if (out_original)
		{
			*out_original = std::move(original);
		}

		RCLOG("try-install[%s]: SUCCESS at 0x%llX",
			origin, (unsigned long long)cand);
		return true;
	}

	std::uintptr_t get_module_base()
	{
		return memory->find_module_address("RobloxPlayerBeta.exe");
	}

	bool get_camera_position(math::vector3& out)
	{
		if (!game::datamodel.address)
		{
			return false;
		}

		const std::uint64_t workspace_addr =
			memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::Workspace);
		if (!workspace_addr)
		{
			return false;
		}

		const std::uint64_t cam =
			memory->read<std::uint64_t>(workspace_addr + Offsets::Workspace::CurrentCamera);
		if (!cam)
		{
			return false;
		}

		out = memory->read<math::vector3>(cam + Offsets::Camera::Position);
		return true;
	}
}

namespace raycast_silent
{
	bool installed()
	{
		return g_hook.installed;
	}

	bool aiming()
	{
		return g_hook.active;
	}

	bool install()
	{
		if (g_hook.installed)
		{
			return true;
		}

		RCLOG("==== Install begin ====");

		const std::uintptr_t base = get_module_base();
		if (!base)
		{
			return false;
		}

		auto now = std::chrono::steady_clock::now();
		if (g_lastFail.time_since_epoch().count() != 0 &&
			now - g_lastFail < std::chrono::milliseconds(1500))
		{
			return false;
		}

		const std::size_t image = module_image_size(base);
		if (!image)
		{
			g_lastFail = now;
			refuse("module image header unreadable");
			return false;
		}

		const std::uintptr_t desc = desc_rva();
		if (!in_image(image, desc, 0x100))
		{
			g_lastFail = now;
			refuse("raycast descriptor rva outside module image");
			return false;
		}

		const std::uintptr_t fn_rva = Offsets::Raycast::RaycastBoundFnRva;
		if (!fn_rva || !in_image(image, fn_rva, 0x10))
		{
			g_lastFail = now;
			refuse("raycast bound fn rva invalid for this module");
			return false;
		}

		const std::uintptr_t slot = base + desc + bound_fn_offset();
		if (!in_image(image, desc + bound_fn_offset(),
			sizeof(std::uint64_t)))
		{
			g_lastFail = now;
			refuse("raycast bound fn slot outside module image");
			return false;
		}

		const DWORD slot_prot = query_protect(slot);
		if (!slot_prot || (slot_prot & (PAGE_NOACCESS | PAGE_GUARD)))
		{
			g_lastFail = now;
			refuse("raycast bound fn slot not readable");
			return false;
		}

		const std::uintptr_t fn = memory->read<std::uint64_t>(slot);
		const std::uintptr_t expected = base + fn_rva;
		if (!addr_ok(fn) || fn != expected)
		{
			g_lastFail = now;
			refuse("bound fn pointer does not match descriptor rva");
			return false;
		}

		// hyperion maps the exe image with protections VirtualQueryEx does not
		// report honestly; the engine jumps into this pointer, so trust that
		// over the queried page flag and keep the equality/in-image checks above
		const DWORD fn_prot = query_protect(fn);
		if (!is_executable_protect(fn_prot))
		{
			note("protect advisory", slot, fn, fn_prot);
		}

		if (!g_hook.state)
		{
			g_hook.state = (std::uintptr_t)VirtualAllocEx(
				memory->get_process_handle(), nullptr, page_sz(),
				MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		}

		if (!g_hook.state)
		{
			g_lastFail = now;
			refuse("raycast state allocation failed");
			return false;
		}

		auto thunk = make_hook_thunk(g_hook.state, fn);

		if (thunk.size() > 0x400)
		{
			g_lastFail = now;
			refuse("hook thunk exceeds 0x400 bytes");
			return false;
		}

		bool owned = false;
		std::uintptr_t stub = 0;
		std::vector<std::uint8_t> stub_original;

		// probe mitigations once per install
		query_remote_cfg_state();
		const int acg = query_remote_acg_state();

		// strategy 1 (PRIMARY): signed loaded-image cave. ACG-safe.
		{
			std::vector<std::uintptr_t> tried;
			tried.reserve(64);
			RCLOG("Install: strategy 1 -- module cave search");
			const auto deadline =
				std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
			while (!stub && std::chrono::steady_clock::now() < deadline)
			{
				const std::uintptr_t cand = find_exec_cave(thunk.size(), tried);
				if (!cand)
				{
					break;
				}

				std::vector<std::uint8_t> original;
				if (try_install_at(cand, thunk, "cave", &original))
				{
					stub = cand;
					owned = false;
					stub_original = std::move(original);
					break;
				}

				tried.push_back(cand);
			}
		}

		// strategy 2 (LAST RESORT): private RWX page, only when ACG is off
		if (!stub && acg != 1)
		{
			RCLOG("Install: strategy 2 -- private exec page (ACG off)");
			const std::uintptr_t p = alloc_exec_page();
			if (p)
			{
				if (try_install_at(p, thunk, "alloc", nullptr))
				{
					stub = p;
					owned = true;
				}
				else
				{
					free_remote(p);
				}
			}
		}
		else if (!stub)
		{
			RCLOG("Install: ACG on, skipping private page fallback");
		}

		auto abandon_stub = [&]()
		{
			if (owned)
			{
				free_remote(stub);
			}
			else if (stub && !stub_original.empty())
			{
				write_protected(stub, stub_original.data(), stub_original.size());
			}
		};

		if (!stub)
		{
			g_lastFail = now;
			RCLOG("Install: no compatible stub location found");
			refuse("no executable cave and allocation failed");
			return false;
		}

		RCLOG("Install: stub locked at 0x%llX (owned=%d)",
			(unsigned long long)stub, owned ? 1 : 0);

		raycast_state_t empty{};
		SetLastError(0);
		if (!w_mem(g_hook.state, &empty, sizeof(empty)))
		{
			g_lastFail = now;
			abandon_stub();
			refuse("raycast state write failed");
			return false;
		}

		if (!write_protected(slot, &stub, sizeof(stub)) ||
			memory->read<std::uint64_t>(slot) != stub)
		{
			write_protected(slot, &fn, sizeof(fn));
			g_lastFail = now;
			abandon_stub();
			refuse("bound fn slot write did not stick");
			return false;
		}

		g_hook.module_base = base;
		g_hook.originalFunction = fn;
		g_hook.slot = slot;
		g_hook.thunk = stub;
		g_hook.thunk_size = thunk.size();
		g_hook.thunk_owned = owned;
		g_hook.original_bytes = std::move(stub_original);
		g_hook.installed = true;
		g_hook.active = false;
		RCLOG("Install ok");
		note("installed", slot, stub, fn_prot);
		return true;
	}

	void remove()
	{
		if (g_hook.installed && addr_ok(g_hook.originalFunction) &&
			addr_ok(g_hook.slot))
		{
			write_protected(g_hook.slot, &g_hook.originalFunction,
				sizeof(g_hook.originalFunction));
		}

		if (g_hook.thunk && !g_hook.thunk_owned &&
			!g_hook.original_bytes.empty())
		{
			// exact restore: 0xCC padding leaves permanent forensic evidence
			write_protected(g_hook.thunk,
				g_hook.original_bytes.data(),
				g_hook.original_bytes.size());
		}

		if (g_hook.thunk && g_hook.thunk_owned)
		{
			free_remote(g_hook.thunk);
		}

		if (g_hook.state)
		{
			free_remote(g_hook.state);
		}

		g_hook = {};
		g_wallbang = false;
		g_remote_cfg_state = -1;
		g_remote_acg_state = -1;
	}

	void ensure(bool want)
	{
		static std::uintptr_t s_last_base = 0;
		static auto s_last_lookup = std::chrono::steady_clock::now();

		if (!want && !g_hook.installed)
		{
			return;
		}

		const auto now = std::chrono::steady_clock::now();
		if (now - s_last_lookup >= std::chrono::milliseconds(2000))
		{
			s_last_base = get_module_base();
			s_last_lookup = now;
		}

		if (g_hook.installed && s_last_base && g_hook.module_base &&
			g_hook.module_base != s_last_base)
		{
			remove();
		}

		// hyperion can flip ACG on after launch; re-probe on a cadence
		static auto s_last_mitigation_probe =
			std::chrono::steady_clock::now() - std::chrono::seconds(60);
		if (std::chrono::duration_cast<std::chrono::seconds>(
			now - s_last_mitigation_probe).count() >= 5)
		{
			s_last_mitigation_probe = now;
			const int prev_acg = g_remote_acg_state;
			g_remote_acg_state = -1;
			const int cur_acg = query_remote_acg_state();
			if (prev_acg == 0 && cur_acg == 1 && g_hook.installed &&
				g_hook.thunk_owned)
			{
				// ACG flipped on and our stub is in a private page; tear it
				// down before roblox dispatches through a dead page
				RCLOG("Ensure: ACG turned on after install, tearing down private stub");
				remove();
			}
			g_remote_cfg_state = -1;
			query_remote_cfg_state();
		}

		if (want)
		{
			if (!s_last_base)
			{
				return;
			}

			if (g_hook.installed && g_hook.thunk && g_hook.slot)
			{
				std::uintptr_t cur = memory->read<std::uint64_t>(g_hook.slot);
				if (cur != g_hook.thunk)
				{
					g_hook.installed = false;
				}
			}

			if (!g_hook.installed)
			{
				if (!g_hook.module_base)
				{
					g_hook.module_base = s_last_base;
				}
				install();
			}
		}
		else if (g_hook.installed)
		{
			remove();
		}
	}

	void set_active(bool on, const math::vector3& world_target, bool wallbang)
	{
		if (!on)
		{
			if (g_hook.active && g_hook.state)
			{
				std::uint32_t v = 0;
				w_mem(g_hook.state, &v, sizeof(v));
				g_hook.active = false;
			}
			g_wallbang = false;
			return;
		}

		if (!g_hook.installed || !g_hook.state)
		{
			return;
		}

		float pos[3]{ world_target.x, world_target.y, world_target.z };
		std::uint32_t flags = 0;
		if (wallbang)
		{
			flags = 1u;
		}
		float scale = g_pending_scale;
		if (scale < 0.1f) scale = 0.1f;
		if (scale > 10.f) scale = 10.f;
		std::uint32_t one = 1;

		float cam[3]{ 0.f, 0.f, 0.f };
		math::vector3 cam_pos{};
		if (get_camera_position(cam_pos))
		{
			cam[0] = cam_pos.x;
			cam[1] = cam_pos.y;
			cam[2] = cam_pos.z;
		}

		w_mem(g_hook.state + offsetof(raycast_state_t, reserved), &flags, sizeof(flags));
		w_mem(g_hook.state + offsetof(raycast_state_t, target_x), pos, sizeof(pos));
		w_mem(g_hook.state + offsetof(raycast_state_t, scale), &scale, sizeof(scale));
		w_mem(g_hook.state + offsetof(raycast_state_t, cam_x), cam, sizeof(cam));
		w_mem(g_hook.state + offsetof(raycast_state_t, active), &one, sizeof(one));
		g_hook.active = true;
		g_wallbang = wallbang;
	}

	void set_scale(float scale)
	{
		if (scale < 0.1f) scale = 0.1f;
		if (scale > 10.f) scale = 10.f;
		g_pending_scale = scale;
		if (g_hook.installed && g_hook.state && g_hook.active)
		{
			w_mem(g_hook.state + offsetof(raycast_state_t, scale), &scale, sizeof(scale));
		}
	}
}
