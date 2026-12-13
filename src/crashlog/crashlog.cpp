#include "crashlog.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <tlhelp32.h>
#include <dbghelp.h>
#include <signal.h>
#include <process.h>
#include <stdlib.h>
#include <exception>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdint>
#include <string>

#include <autooffset/autooffset.h>
#include <settings.h>

#pragma comment(lib, "dbghelp.lib")

namespace crashlog
{
	namespace
	{
		constexpr int k_max_modules = 512;
		constexpr int k_max_frames = 48;

		HANDLE g_log = INVALID_HANDLE_VALUE;
		volatile LONG g_busy = 0;
		char g_breadcrumb[1024] = { 0 };
		char g_path[MAX_PATH * 2] = { 0 };

		struct module_t
		{
			std::uint64_t base;
			std::uint64_t size;
			char name[MAX_PATH];
		};

		module_t g_modules[k_max_modules];
		int g_module_count = 0;

		void raw_write(const char* text, std::size_t len)
		{
			if (g_log == INVALID_HANDLE_VALUE || !text || !len)
				return;
			DWORD written = 0;
			WriteFile(g_log, text, static_cast<DWORD>(len), &written, nullptr);
		}

		void line(const char* fmt, ...)
		{
			char buf[2048];
			va_list args;
			va_start(args, fmt);
			const int n = _vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
			va_end(args);
			if (n <= 0)
				return;
			const std::size_t len = static_cast<std::size_t>(n) < sizeof(buf) - 2
				? static_cast<std::size_t>(n)
				: sizeof(buf) - 2;
			raw_write(buf, len);
			raw_write("\r\n", 2);
		}

		std::wstring exe_directory()
		{
			wchar_t buf[MAX_PATH * 4] = { 0 };
			const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 4);
			if (n == 0)
				return L".";
			std::wstring p(buf, n);
			const std::size_t at = p.find_last_of(L"\\/");
			return at == std::wstring::npos ? std::wstring(L".") : p.substr(0, at);
		}

		void collect_modules()
		{
			g_module_count = 0;
			const HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
			if (h == INVALID_HANDLE_VALUE)
				return;

			MODULEENTRY32W me{};
			me.dwSize = sizeof(me);
			if (Module32FirstW(h, &me))
			{
				do
				{
					if (g_module_count >= k_max_modules)
						break;
					module_t& m = g_modules[g_module_count++];
					m.base = reinterpret_cast<std::uint64_t>(me.modBaseAddr);
					m.size = me.modBaseSize;
					WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, m.name, sizeof(m.name) - 1, nullptr, nullptr);
					m.name[sizeof(m.name) - 1] = 0;
				} while (Module32NextW(h, &me));
			}
			CloseHandle(h);
		}

		const module_t* module_for(std::uint64_t addr)
		{
			for (int i = 0; i < g_module_count; i++)
			{
				if (addr >= g_modules[i].base && addr < g_modules[i].base + g_modules[i].size)
					return &g_modules[i];
			}
			return nullptr;
		}

		void describe_addr(std::uint64_t addr, char* out, std::size_t out_size)
		{
			const module_t* m = module_for(addr);
			if (m)
			{
				_snprintf_s(out, out_size, _TRUNCATE, "%s+0x%llX", m->name,
					static_cast<unsigned long long>(addr - m->base));
			}
			else
			{
				_snprintf_s(out, out_size, _TRUNCATE, "0x%llX (unmapped)",
					static_cast<unsigned long long>(addr));
			}
		}

		const char* exception_name(DWORD code)
		{
			switch (code)
			{
			case EXCEPTION_ACCESS_VIOLATION:      return "EXCEPTION_ACCESS_VIOLATION";
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
			case EXCEPTION_BREAKPOINT:            return "EXCEPTION_BREAKPOINT";
			case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
			case EXCEPTION_FLT_DIVIDE_BY_ZERO:    return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
			case EXCEPTION_ILLEGAL_INSTRUCTION:   return "EXCEPTION_ILLEGAL_INSTRUCTION";
			case EXCEPTION_INT_DIVIDE_BY_ZERO:    return "EXCEPTION_INT_DIVIDE_BY_ZERO";
			case EXCEPTION_IN_PAGE_ERROR:         return "EXCEPTION_IN_PAGE_ERROR";
			case EXCEPTION_PRIV_INSTRUCTION:      return "EXCEPTION_PRIV_INSTRUCTION";
			case EXCEPTION_STACK_OVERFLOW:        return "EXCEPTION_STACK_OVERFLOW";
			case EXCEPTION_GUARD_PAGE:            return "EXCEPTION_GUARD_PAGE";
			case EXCEPTION_INVALID_HANDLE:        return "EXCEPTION_INVALID_HANDLE";
			default:                              return "UNKNOWN";
			}
		}

		void walk_stack(const CONTEXT* ctx)
		{
			SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
			const HANDLE proc = GetCurrentProcess();
			if (!SymInitialize(proc, nullptr, TRUE))
			{
				line("stack: symbol handler unavailable (error %lu)", GetLastError());
				return;
			}

			STACKFRAME64 frame{};
			frame.AddrPC.Offset = ctx->Rip;
			frame.AddrPC.Mode = AddrModeFlat;
			frame.AddrFrame.Offset = ctx->Rbp;
			frame.AddrFrame.Mode = AddrModeFlat;
			frame.AddrStack.Offset = ctx->Rsp;
			frame.AddrStack.Mode = AddrModeFlat;

			CONTEXT live = *ctx;

			char image[MAX_PATH] = { 0 };
			GetModuleFileNameA(nullptr, image, MAX_PATH);
			line("stack:");
			for (int i = 0; i < k_max_frames; i++)
			{
				if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &frame,
					&live, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
					break;
				if (frame.AddrPC.Offset == 0)
					break;

				char where[512];
				describe_addr(frame.AddrPC.Offset, where, sizeof(where));

				char symbol[sizeof(SYMBOL_INFO) + 256] = { 0 };
				SYMBOL_INFO* info = reinterpret_cast<SYMBOL_INFO*>(symbol);
				info->SizeOfStruct = sizeof(SYMBOL_INFO);
				info->MaxNameLen = 255;

				DWORD64 displacement = 0;
				if (SymFromAddr(proc, frame.AddrPC.Offset, &displacement, info))
				{
					line("  #%-2d %p %s+0x%llX  %s", i, reinterpret_cast<void*>(frame.AddrPC.Offset),
						info->Name, static_cast<unsigned long long>(displacement), where);
				}
				else
				{
					line("  #%-2d %p %s", i, reinterpret_cast<void*>(frame.AddrPC.Offset), where);
				}

				if (frame.AddrPC.Offset < 0x10000)
					break;
			}

			SymCleanup(proc);
		}

		void write_header()
		{
			SYSTEMTIME st{};
			GetLocalTime(&st);

			wchar_t stamp[64];
			swprintf_s(stamp, L"crash-%04u%02u%02u-%02u%02u%02u.log",
				st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

			const std::wstring dir = exe_directory();
			const std::wstring full = dir + L"\\" + stamp;
			WideCharToMultiByte(CP_UTF8, 0, full.c_str(), -1, g_path, sizeof(g_path) - 1, nullptr, nullptr);

			g_log = CreateFileW(full.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
				nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

			if (g_log == INVALID_HANDLE_VALUE)
			{
				const std::wstring fallback = dir + L"\\crash.log";
				WideCharToMultiByte(CP_UTF8, 0, fallback.c_str(), -1, g_path, sizeof(g_path) - 1, nullptr, nullptr);
				g_log = CreateFileW(fallback.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
					nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			}

			if (g_log == INVALID_HANDLE_VALUE)
				return;

			char exe[MAX_PATH] = { 0 };
			GetModuleFileNameA(nullptr, exe, MAX_PATH);

			line("=== vladgay.cc crash log ===");
			line("time      : %04u-%02u-%02u %02u:%02u:%02u", st.wYear, st.wMonth, st.wDay,
				st.wHour, st.wMinute, st.wSecond);
			line("exe       : %s", exe);
			line("pid       : %lu", GetCurrentProcessId());
			line("thread    : %lu", GetCurrentThreadId());
			line("client    : %s",
				settings::globals::running_client_version.empty()
					? "unknown"
					: settings::globals::running_client_version.c_str());
			line("pack      : %s",
				settings::globals::live_client_version.empty()
					? "unknown"
					: settings::globals::live_client_version.c_str());
			line("breadcrumb: %s", g_breadcrumb[0] ? g_breadcrumb : "(none)");
			line("");
		}

		void write_footer()
		{
			if (g_log == INVALID_HANDLE_VALUE)
				return;
			line("");
			line("--- last known state ---");
			line("%s", autooffset::detail_text().c_str());
			line("");
			line("offsets loaded: %s", autooffset::loaded() ? "yes" : "no");
		}

		LONG WINAPI on_exception(EXCEPTION_POINTERS* info)
		{
			if (InterlockedCompareExchange(&g_busy, 1, 0) != 0)
				return EXCEPTION_CONTINUE_SEARCH;

			write_header();
			if (g_log != INVALID_HANDLE_VALUE)
			{
				const EXCEPTION_RECORD* rec = info ? info->ExceptionRecord : nullptr;
				const CONTEXT* ctx = info ? info->ContextRecord : nullptr;

				if (rec)
				{
					char where[512];
					describe_addr(reinterpret_cast<std::uint64_t>(rec->ExceptionAddress), where, sizeof(where));
					line("reason    : %s (0x%08lX)", exception_name(rec->ExceptionCode), rec->ExceptionCode);
					line("address   : %s", where);

					if (rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
						rec->NumberParameters >= 2)
					{
						const char* op = rec->ExceptionInformation[0] == 0 ? "read"
							: rec->ExceptionInformation[0] == 1 ? "write" : "execute";
						line("access    : %s at 0x%llX", op,
							static_cast<unsigned long long>(rec->ExceptionInformation[1]));
					}
				}

				if (ctx)
				{
					line("registers : rip=%p rsp=%p rbp=%p", reinterpret_cast<void*>(ctx->Rip),
						reinterpret_cast<void*>(ctx->Rsp), reinterpret_cast<void*>(ctx->Rbp));
					line("            rax=%p rbx=%p rcx=%p rdx=%p", reinterpret_cast<void*>(ctx->Rax),
						reinterpret_cast<void*>(ctx->Rbx), reinterpret_cast<void*>(ctx->Rcx),
						reinterpret_cast<void*>(ctx->Rdx));
					line("            rsi=%p rdi=%p r8 =%p r9 =%p", reinterpret_cast<void*>(ctx->Rsi),
						reinterpret_cast<void*>(ctx->Rdi), reinterpret_cast<void*>(ctx->R8),
						reinterpret_cast<void*>(ctx->R9));
					line("");

					collect_modules();
					walk_stack(ctx);
				}

				write_footer();
				FlushFileBuffers(g_log);
			}

			return EXCEPTION_CONTINUE_SEARCH;
		}

		void on_terminate()
		{
			if (InterlockedCompareExchange(&g_busy, 1, 0) != 0)
				TerminateProcess(GetCurrentProcess(), 3);

			write_header();
			line("reason    : std::terminate (unhandled C++ exception or noexcept violation)");
			line("");
			collect_modules();
			write_footer();
			if (g_log != INVALID_HANDLE_VALUE)
				FlushFileBuffers(g_log);
			TerminateProcess(GetCurrentProcess(), 3);
		}

		void on_signal(int sig)
		{
			if (InterlockedCompareExchange(&g_busy, 1, 0) != 0)
				_exit(sig);

			write_header();
			line("reason    : CRT signal %d (%s)", sig,
				sig == SIGABRT ? "SIGABRT" : sig == SIGFPE ? "SIGFPE" :
				sig == SIGILL ? "SIGILL" : sig == SIGSEGV ? "SIGSEGV" : "other");
			line("");
			collect_modules();
			write_footer();
			if (g_log != INVALID_HANDLE_VALUE)
				FlushFileBuffers(g_log);
			_exit(sig);
		}

		void on_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, std::uintptr_t)
		{
			on_signal(SIGABRT);
		}
	}

	void install()
	{
		collect_modules();
		SetUnhandledExceptionFilter(&on_exception);
		_set_invalid_parameter_handler(&on_invalid_parameter);
		std::set_terminate(&on_terminate);
		signal(SIGABRT, &on_signal);
		signal(SIGFPE, &on_signal);
		signal(SIGILL, &on_signal);
		signal(SIGSEGV, &on_signal);
		breadcrumb("crash handler armed");
	}

	void breadcrumb(const char* fmt, ...)
	{
		char buf[sizeof(g_breadcrumb)];
		va_list args;
		va_start(args, fmt);
		_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
		va_end(args);

		SYSTEMTIME st{};
		GetLocalTime(&st);
		_snprintf_s(g_breadcrumb, sizeof(g_breadcrumb), _TRUNCATE, "%02u:%02u:%02u.%03u %s",
			st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, buf);
	}

	const char* last_log_path()
	{
		return g_path;
	}
}
