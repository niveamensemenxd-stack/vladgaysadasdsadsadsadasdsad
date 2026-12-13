#include "native_chams.h"

#include <d3d11.h>
#include <dxgi1_5.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace native_chams
{
	namespace
	{
		using present_fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
		using present1_fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT,
			const DXGI_PRESENT_PARAMETERS*);
		using resize_fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT,
			UINT, DXGI_FORMAT, UINT);
		using draw_fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);

		draw_fn g_draw_original = nullptr;
		std::atomic<unsigned long long> g_draw_calls{ 0 };
		std::atomic<unsigned long long> g_present_hits{ 0 };

		constexpr UINT k_present_index = 8;
		constexpr UINT k_resize_index = 13;
		// IDXGISwapChain base occupies slots 0..17 (Present=8, GetBuffer=9,
		// ResizeBuffers=13). Present1 is the first IDXGISwapChain1 method: 18.
		constexpr UINT k_present1_index = 18;
		// ID3D11DeviceContext: 7 VSSetConstantBuffers .. 12 IASetVertexBuffers,
		// 13 IASetIndexBuffer, 14 DrawIndexed. Hooking 12 would pass the vertex
		// buffer signature through the draw thunk and corrupt the pipeline.
		constexpr UINT k_draw_index = 14;

		struct swap_entry
		{
			ID3D11Device* device = nullptr;
			ID3D11DeviceContext* context = nullptr;
			ID3D11RenderTargetView* rtv = nullptr;
			UINT width = 0;
			UINT height = 0;
		};

		std::mutex g_hook_mtx;
		std::mutex g_install_mtx;
		std::unordered_map<void**, present_fn> g_present_orig;
		std::unordered_map<void**, present1_fn> g_present1_orig;
		std::unordered_map<void**, resize_fn> g_resize_orig;
		std::unordered_map<IDXGISwapChain*, swap_entry> g_swaps;
		std::atomic<long long> g_last_present_ms{ 0 };
		bool g_installed = false;

		long long now_ms()
		{
			return std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		bool diag_due_pub(long long& last, long long period_ms)
		{
			const long long now = now_ms();
			if (now - last < period_ms)
				return false;
			last = now;
			return true;
		}

		bool is_overlay_window(HWND hwnd)
		{
			char name[64]{};
			if (!hwnd || !GetClassNameA(hwnd, name, sizeof(name)))
				return true;
			return std::strcmp(name, "T4") == 0;
		}

		void release_swap_entry(swap_entry& e)
		{
			if (e.rtv) e.rtv->Release();
			if (e.context) e.context->Release();
			if (e.device) e.device->Release();
			e = {};
		}

		swap_entry* acquire_target(IDXGISwapChain* swap, UINT& width, UINT& height)
		{
			DXGI_SWAP_CHAIN_DESC desc{};
			if (FAILED(swap->GetDesc(&desc)))
			{
				static long long last = 0;
				if (diag_due_pub(last, 2000))
					diag("swap: GetDesc failed %p", swap);
				return nullptr;
			}
			if (is_overlay_window(desc.OutputWindow))
			{
				static long long last = 0;
				if (diag_due_pub(last, 5000))
				{
					char name[64]{};
					GetClassNameA(desc.OutputWindow, name, sizeof(name));
					diag("swap: skip overlay class=%s hwnd=%p", name, desc.OutputWindow);
				}
				return nullptr;
			}

			width = desc.BufferDesc.Width;
			height = desc.BufferDesc.Height;

			auto it = g_swaps.find(swap);
			if (it != g_swaps.end() && it->second.rtv)
			{
				DXGI_SWAP_CHAIN_DESC current{};
				if (SUCCEEDED(swap->GetDesc(&current)) &&
					current.BufferDesc.Width == it->second.width &&
					current.BufferDesc.Height == it->second.height)
				{
					width = it->second.width;
					height = it->second.height;
					return &it->second;
				}
				release_swap_entry(it->second);
			}

			swap_entry fresh{};
			if (FAILED(swap->GetDevice(__uuidof(ID3D11Device),
				reinterpret_cast<void**>(&fresh.device))) || !fresh.device)
			{
				static long long last = 0;
				if (diag_due_pub(last, 2000))
					diag("swap: GetDevice failed");
				return nullptr;
			}

			fresh.device->GetImmediateContext(&fresh.context);

			ID3D11Texture2D* back_buffer = nullptr;
			if (SUCCEEDED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D),
				reinterpret_cast<void**>(&back_buffer))) && back_buffer)
			{
				D3D11_TEXTURE2D_DESC td{};
				back_buffer->GetDesc(&td);
				fresh.width = td.Width;
				fresh.height = td.Height;

				if (FAILED(fresh.device->CreateRenderTargetView(back_buffer, nullptr,
					&fresh.rtv)))
				{
					back_buffer->Release();
					release_swap_entry(fresh);
					return nullptr;
				}
				back_buffer->Release();
			}

			if (!fresh.rtv)
			{
				release_swap_entry(fresh);
				return nullptr;
			}

			width = fresh.width;
			height = fresh.height;

			auto& slot = g_swaps[swap];
			if (slot.rtv || slot.device)
				release_swap_entry(slot);
			slot = fresh;
			return &slot;
		}

		void render_guarded(swap_entry* entry, UINT width, UINT height)
		{
			// No destructible objects in this frame: SEH wrapper is legal here.
			__try
			{
				render_device(entry->device, entry->context, entry->rtv, width, height);
			}
			__except (EXCEPTION_EXECUTE_HANDLER)
			{
				// A fault in the chams pass must never take the game down.
			}
		}

		void STDMETHODCALLTYPE draw_hook(ID3D11DeviceContext* ctx, UINT index_count,
			UINT start_index, INT base_vertex)
		{
			++g_draw_calls;
			if (g_draw_original)
				g_draw_original(ctx, index_count, start_index, base_vertex);
		}

		HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* swap, UINT sync_interval,
			UINT flags)
		{
			void** vtbl = *reinterpret_cast<void***>(swap);
			present_fn original = nullptr;
			{
				std::lock_guard<std::mutex> lock(g_hook_mtx);
				auto it = g_present_orig.find(vtbl);
				if (it != g_present_orig.end())
					original = it->second;
			}

			if (original)
			{
				static std::atomic<int> hits{ 0 };
				const int hit = ++hits;
				++g_present_hits;

				std::lock_guard<std::mutex> lock(g_hook_mtx);
				UINT width = 0;
				UINT height = 0;
				if (swap_entry* entry = acquire_target(swap, width, height))
				{
					g_last_present_ms.store(now_ms());
					if (hit <= 3 || hit % 600 == 0)
						diag("present swap=%p vtbl=%p size=%ux%u", swap, vtbl,
							width, height);
					render_guarded(entry, width, height);
				}
			}

			if (original)
				return original(swap, sync_interval, flags);

			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain* swap, UINT sync_interval,
			UINT flags, const DXGI_PRESENT_PARAMETERS* params)
		{
			void** vtbl = *reinterpret_cast<void***>(swap);
			present1_fn original = nullptr;
			{
				std::lock_guard<std::mutex> lock(g_hook_mtx);
				auto it = g_present1_orig.find(vtbl);
				if (it != g_present1_orig.end())
					original = it->second;
			}

			if (original)
			{
				static std::atomic<int> hits{ 0 };
				const int hit = ++hits;
				++g_present_hits;

				std::lock_guard<std::mutex> lock(g_hook_mtx);
				UINT width = 0;
				UINT height = 0;
				if (swap_entry* entry = acquire_target(swap, width, height))
				{
					g_last_present_ms.store(now_ms());
					if (hit <= 3 || hit % 600 == 0)
						diag("present swap=%p vtbl=%p size=%ux%u", swap, vtbl,
							width, height);
					render_guarded(entry, width, height);
				}
			}

			if (original)
				return original(swap, sync_interval, flags, params);

			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE resize_hook(IDXGISwapChain* swap, UINT buffer_count,
			UINT width, UINT height, DXGI_FORMAT format, UINT swap_flags)
		{
			void** vtbl = *reinterpret_cast<void***>(swap);
			resize_fn original = nullptr;
			{
				std::lock_guard<std::mutex> lock(g_hook_mtx);
				auto it = g_resize_orig.find(vtbl);
				if (it != g_resize_orig.end())
					original = it->second;

				auto sit = g_swaps.find(swap);
				if (sit != g_swaps.end())
					release_swap_entry(sit->second);
			}

			if (original)
				return original(swap, buffer_count, width, height, format, swap_flags);

			return S_OK;
		}

		bool patch_slot(void** vtbl, UINT index, void* replacement, void** original)
		{
			if (!vtbl || !replacement)
				return false;

			DWORD old_protect = 0;
			void** slot = &vtbl[index];
			if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_protect))
				return false;

			*original = *slot;
			*slot = replacement;

			DWORD ignored = 0;
			VirtualProtect(slot, sizeof(void*), old_protect, &ignored);
			return true;
		}

		bool slot_valid(void** vtbl, UINT index)
		{
			if (!vtbl)
				return false;
			void* fn = vtbl[index];
			if (!fn)
				return false;
			MEMORY_BASIC_INFORMATION mbi{};
			if (!VirtualQuery(fn, &mbi, sizeof(mbi)))
				return false;
			if (mbi.State != MEM_COMMIT)
				return false;
			const DWORD protection = mbi.Protect & 0xFF;
			return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ ||
				protection == PAGE_EXECUTE_READWRITE ||
				protection == PAGE_EXECUTE_WRITECOPY;
		}

		void patch_interface(void* iface, bool extended)
		{
			if (!iface)
				return;

			void** vtbl = *reinterpret_cast<void***>(iface);

			bool need_present = false;
			bool need_resize = false;
			bool need_present1 = false;
			{
				std::lock_guard<std::mutex> lock(g_hook_mtx);
				need_present = g_present_orig.count(vtbl) == 0;
				need_resize = g_resize_orig.count(vtbl) == 0;
				need_present1 = extended && g_present1_orig.count(vtbl) == 0;
			}

			if (!need_present && !need_resize && !need_present1)
				return;

			void* present_original = nullptr;
			void* resize_original = nullptr;
			void* present1_original = nullptr;

			if (need_present &&
				!patch_slot(vtbl, k_present_index,
					reinterpret_cast<void*>(&present_hook), &present_original))
				return;
			if (need_resize)
				patch_slot(vtbl, k_resize_index,
					reinterpret_cast<void*>(&resize_hook), &resize_original);
			if (need_present1)
				patch_slot(vtbl, k_present1_index,
					reinterpret_cast<void*>(&present1_hook), &present1_original);

			std::lock_guard<std::mutex> lock(g_hook_mtx);
			if (present_original)
				g_present_orig[vtbl] = reinterpret_cast<present_fn>(present_original);
			if (resize_original)
				g_resize_orig[vtbl] = reinterpret_cast<resize_fn>(resize_original);
			if (present1_original)
				g_present1_orig[vtbl] = reinterpret_cast<present1_fn>(present1_original);
			diag("patch: vtbl=%p present=%p present1=%p resize=%p", vtbl,
				present_original, present1_original, resize_original);
		}
	}

	bool game_present_recent()
	{
		const long long last = g_last_present_ms.load();
		static long long last_stat = 0;
		if (diag_due_pub(last_stat, 3000))
			diag("stats: game_present=%lld present_hits=%llu drawindexed=%llu",
				last, g_present_hits.load(), g_draw_calls.load());
		return last != 0 && (now_ms() - last) < 2000;
	}

	bool install_d3d11_hook()
	{
		std::lock_guard<std::mutex> install_lock(g_install_mtx);
		{
			std::lock_guard<std::mutex> lock(g_hook_mtx);
			if (g_installed)
				return true;
		}
		diag("install: start");
		diag("modules: vulkan-1=%d d3d12=%d d3d11=%d dxgi=%d",
			GetModuleHandleA("vulkan-1.dll") != nullptr,
			GetModuleHandleA("d3d12.dll") != nullptr,
			GetModuleHandleA("d3d11.dll") != nullptr,
			GetModuleHandleA("dxgi.dll") != nullptr);

		WNDCLASSEXA wc{};
		wc.cbSize = sizeof(wc);
		wc.style = CS_CLASSDC;
		wc.lpfnWndProc = DefWindowProcA;
		wc.hInstance = GetModuleHandleA(nullptr);
		wc.lpszClassName = "T4Probe";
		RegisterClassExA(&wc);

		HWND probe = CreateWindowExA(0, "T4Probe", "", WS_POPUP, 0, 0, 4, 4,
			nullptr, nullptr, wc.hInstance, nullptr);
		if (!probe)
			return false;

		DXGI_SWAP_CHAIN_DESC sd{};
		sd.BufferCount = 1;
		sd.BufferDesc.Width = 4;
		sd.BufferDesc.Height = 4;
		sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		sd.OutputWindow = probe;
		sd.SampleDesc.Count = 1;
		sd.Windowed = TRUE;
		sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

		ID3D11Device* device = nullptr;
		ID3D11DeviceContext* context = nullptr;
		IDXGISwapChain* swap = nullptr;
		D3D_FEATURE_LEVEL level{};

		HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
			nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &sd, &swap, &device, &level,
			&context);
		if (FAILED(hr))
		{
			hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP,
				nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &sd, &swap, &device, &level,
				&context);
		}

		if (FAILED(hr) || !swap)
		{
			diag("install: dummy swapchain failed hr=0x%08X", static_cast<unsigned>(hr));
			DestroyWindow(probe);
			UnregisterClassA("T4Probe", wc.hInstance);
			return false;
		}

		if (context)
		{
			void** dvt = *reinterpret_cast<void***>(context);
			void* draw_original = nullptr;
			if (patch_slot(dvt, k_draw_index, reinterpret_cast<void*>(&draw_hook),
				&draw_original) && draw_original)
			{
				g_draw_original = reinterpret_cast<draw_fn>(draw_original);
				diag("draw hook: vtbl=%p orig=%p valid=%d", dvt, draw_original,
					slot_valid(dvt, k_draw_index) ? 1 : 0);
			}
			else
				diag("draw hook failed vtbl=%p", dvt);
		}

		patch_interface(swap, false);

		const IID* iids[] = {
			&__uuidof(IDXGISwapChain1),
			&__uuidof(IDXGISwapChain2),
			&__uuidof(IDXGISwapChain3),
			&__uuidof(IDXGISwapChain4),
		};
		for (int i = 0; i < 4; ++i)
		{
			void* queried = nullptr;
			const HRESULT qhr = swap->QueryInterface(*iids[i], &queried);
			diag("qi: swapchain%d hr=0x%08X ptr=%p vtbl=%p", i + 1,
				static_cast<unsigned>(qhr), queried,
				queried ? *reinterpret_cast<void***>(queried) : nullptr);
			if (SUCCEEDED(qhr) && queried)
			{
				patch_interface(queried, true);
				reinterpret_cast<IUnknown*>(queried)->Release();
			}
		}

		// Guaranteed IDXGISwapChain1 vtable: an object created through factory2.
		// QI on the legacy object can return the base 18-slot array, where slot 18
		// does not exist and writing it would corrupt dxgi .rdata.
		IDXGIFactory2* factory = nullptr;
		if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory2),
			reinterpret_cast<void**>(&factory))) && factory)
		{
			DXGI_SWAP_CHAIN_DESC1 d1{};
			d1.Width = 4;
			d1.Height = 4;
			d1.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			d1.SampleDesc.Count = 1;
			d1.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			d1.BufferCount = 2;
			d1.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
			IDXGISwapChain1* swap1 = nullptr;
			const HRESULT shr = factory->CreateSwapChainForHwnd(device, probe, &d1,
				nullptr, nullptr, &swap1);
			diag("factory1: hr=0x%08X ptr=%p vtbl=%p", static_cast<unsigned>(shr),
				swap1, swap1 ? *reinterpret_cast<void***>(swap1) : nullptr);
			if (SUCCEEDED(shr) && swap1)
			{
				patch_interface(swap1, true);
				swap1->Release();
			}
			factory->Release();
		}
		else
		{
			diag("factory1: unavailable");
		}

		{
			std::lock_guard<std::mutex> lock(g_hook_mtx);
			g_installed = true;
		}

		swap->Release();
		if (context) context->Release();
		if (device) device->Release();

		DestroyWindow(probe);
		// class stays registered; unregistering while other threads may still
		// reference the vtable is not worth the race.
		{
			std::lock_guard<std::mutex> lock(g_hook_mtx);
			diag("install: ok vtables=%zu present1=%zu", g_present_orig.size(),
				g_present1_orig.size());
		}
		return true;
	}
}
