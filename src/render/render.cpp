#define IMGUI_DEFINE_MATH_OPERATORS
#include <render/render.h>

#include <dwmapi.h>
#include <cstdio>
#include <chrono>
#include <cstdint>
#include <thread>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <tuple>

#include <settings.h>
#include <features/esp/esp.h>
#include <features/silentaim/silentaim.h>
#include <features/rage/hitlogs/hitlogs.h>
#include <cache/cache.h>
#include <cache/custom_entities/custom_entities.h>
#include <cache/bodyparts/bodyparts.h>
#include <features/esp/parser/meshparser.h>
#include <features/visuals/nativechams/native_chams.h>
#include <features/explorer/explorer.h>
#include <memory/memory.h>
#include <game/game.h>
#include <Offsets/Offsets.hpp>
#include <menu/keybind/keybind.h>
#include "../src/menu/menu.h"
#include <features/config/config.h>
#include <cstring>
#include <cstdlib>

namespace helper
{
	void draw_text_outlined(ImDrawList* draw, ImFont* font, float font_size, ImVec2 pos, ImU32 col, const char* text_begin, const char* text_end = nullptr);
	void box(ImVec2& c1, ImVec2& c2, ImU32 color);
	void corner_box(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 col, float thickness = 1.f);
	void outlined_polyline(ImDrawList* draw, ImVec2* points, int count, ImU32 col, float thickness, ImU32 outline_col, float outline_thickness, bool use_outline, bool closed);
}
#include "../../ext/font/tahoma.h"
#include "../../ext/font/sp7.h"
#include "../../ext/font/arial.h"
#include "../../ext/font/config/font_config.h"
#include "../../ext/imgui/imgui.h"
#include "../../ext/imgui/imgui_internal.h"
#include "../../ext/imgui/misc/imgui_freetype.h"
#include "../../ext/imgui/addons/imgui_addons.h"
#include "textures/texture.h"
#include <features/aimbot/aimbot.h>
#include "../../ext/dicons/warn.h"
#include "3d/main_api.hpp"
#include "3d/parsers/obj_parser.hpp"
#include "3d/texture/texture_cache.hpp"
#include <features/avatarmanager/avatarmanager.h>
#include <wallcheck/wallcheck.h>
#include <menu/radar/radar.h>
#include <features/rage/hittracers/hittracers.h>
#include <gamesupport/bladeball/bladeball.h>
#include <gamesupport/gamesupport.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace
{
	// Raw-input virtual cursor. The game owns mouse capture, so WM_MOUSEMOVE
	// never reaches this window with usable deltas. RIDEV_INPUTSINK still
	// delivers a copy of every raw mouse packet to us without touching the
	// OS cursor position, clip rectangle, or visibility.
	float g_vcursor_x = 0.f;
	float g_vcursor_y = 0.f;
	bool g_vcursor_ready = false;
	bool g_raw_registered = false;

	void ensure_raw_input(HWND hwnd)
	{
		if (g_raw_registered || !hwnd)
			return;

		RAWINPUTDEVICE rid{};
		rid.usUsagePage = 0x01;
		rid.usUsage = 0x02;
		rid.dwFlags = RIDEV_INPUTSINK;
		rid.hwndTarget = hwnd;
		g_raw_registered = RegisterRawInputDevices(&rid, 1, sizeof(rid)) == TRUE;
	}

	void seed_virtual_cursor(HWND hwnd)
	{
		POINT p{};
		if (!GetCursorPos(&p))
			return;
		ScreenToClient(hwnd, &p);
		g_vcursor_x = static_cast<float>(p.x);
		g_vcursor_y = static_cast<float>(p.y);
		g_vcursor_ready = true;
	}

	void apply_raw_motion(const RAWMOUSE& mouse)
	{
		if (!g_vcursor_ready)
			return;

		if (mouse.usFlags & MOUSE_MOVE_ABSOLUTE)
		{
			const float w = static_cast<float>(GetSystemMetrics(SM_CXSCREEN));
			const float h = static_cast<float>(GetSystemMetrics(SM_CYSCREEN));
			g_vcursor_x = w * (static_cast<float>(mouse.lLastX) / 65535.f);
			g_vcursor_y = h * (static_cast<float>(mouse.lLastY) / 65535.f);
		}
		else
		{
			g_vcursor_x += static_cast<float>(mouse.lLastX);
			g_vcursor_y += static_cast<float>(mouse.lLastY);
		}

		const float w = static_cast<float>(GetSystemMetrics(SM_CXSCREEN) - 1);
		const float h = static_cast<float>(GetSystemMetrics(SM_CYSCREEN) - 1);
		if (g_vcursor_x < 0.f) g_vcursor_x = 0.f;
		if (g_vcursor_y < 0.f) g_vcursor_y = 0.f;
		if (g_vcursor_x > w) g_vcursor_x = w;
		if (g_vcursor_y > h) g_vcursor_y = h;
	}
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
	{
		return true;
	}

	switch (msg)
	{
	case WM_INPUT:
	{
		UINT size = 0;
		if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, nullptr,
			&size, sizeof(RAWINPUTHEADER)) != 0 || size == 0 || size > 128)
			break;

		RAWINPUT raw{};
		size = sizeof(raw);
		if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw,
			&size, sizeof(RAWINPUTHEADER)) != size)
			break;

		if (raw.header.dwType == RIM_TYPEMOUSE)
			apply_raw_motion(raw.data.mouse);
		break;
	}

	case WM_SYSCOMMAND:
		if ((wParam & 0xfff0) == SC_KEYMENU)
		{
			return 0;
		}
		break;

	case WM_SYSKEYDOWN:
		if (wParam == VK_F4) {
			DestroyWindow(hwnd);
			return 0;
		}
		break;

	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	case WM_CLOSE:
		return 0;
	case WM_MOUSEACTIVATE:
		// Never steal focus from the game: clicks land on the menu, W/A/S/D
		// keep going to Roblox.
		return MA_NOACTIVATE;
	}

	return DefWindowProcA(hwnd, msg, wParam, lParam);
}

render_t::render_t()
{
	detail = std::make_unique<detail_t>();
}

render_t::~render_t()
{
	destroy_imgui();
	destroy_window();
	destroy_device();
}

bool render_t::create_window()
{
	detail->window_class.cbSize = sizeof(detail->window_class);
	detail->window_class.style = CS_CLASSDC;
	detail->window_class.lpszClassName = "T4";
	detail->window_class.hInstance = GetModuleHandleA(0);
	detail->window_class.lpfnWndProc = wnd_proc;
	detail->window_class.hCursor = LoadCursorA(nullptr, IDC_ARROW);

	RegisterClassExA(&detail->window_class);

	detail->window = CreateWindowExA(
		WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
		detail->window_class.lpszClassName,
		"T4",
		WS_POPUP,
		0,
		0,
		GetSystemMetrics(SM_CXSCREEN),
		GetSystemMetrics(SM_CYSCREEN),
		0,
		0,
		detail->window_class.hInstance,
		0
	);

	if (!detail->window)
	{
		return false;
	}

	// Client-area glass. Positive margins only draw a themed frame inward on
	// Win10 and leave the swapchain background opaque, so use the full-client
	// negative margin that DWM composites on both Win10 and Win11.
	MARGINS margins{ -1, -1, -1, -1 };
	DwmExtendFrameIntoClientArea(detail->window, &margins);

	ShowWindow(detail->window, SW_SHOWNA);
	UpdateWindow(detail->window);

	return true;
}

bool render_t::create_device()
{
	DXGI_SWAP_CHAIN_DESC swap_chain_desc{};

	swap_chain_desc.BufferCount = 1;

	swap_chain_desc.BufferDesc.Width = 0;
	swap_chain_desc.BufferDesc.Height = 0;
	swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

	swap_chain_desc.OutputWindow = detail->window;

	swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swap_chain_desc.Windowed = 1;

	swap_chain_desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

	swap_chain_desc.SampleDesc.Count = 1;
	swap_chain_desc.SampleDesc.Quality = 0;

	swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;

	D3D_FEATURE_LEVEL feature_level;
	D3D_FEATURE_LEVEL feature_level_list[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

	HRESULT result = D3D11CreateDeviceAndSwapChain(
		nullptr,
		D3D_DRIVER_TYPE_HARDWARE,
		nullptr,
		0,
		feature_level_list,
		2,
		D3D11_SDK_VERSION,
		&swap_chain_desc,
		&detail->swap_chain,
		&detail->device,
		&feature_level,
		&detail->device_context
	);

	if (result == DXGI_ERROR_UNSUPPORTED)
	{
		result = D3D11CreateDeviceAndSwapChain(
			nullptr,
			D3D_DRIVER_TYPE_WARP,
			nullptr,
			0,
			feature_level_list,
			2,
			D3D11_SDK_VERSION,
			&swap_chain_desc,
			&detail->swap_chain,
			&detail->device,
			&feature_level,
			&detail->device_context
		);
	}

	if (result != S_OK)
	{
		MessageBoxA(nullptr, "This software can not run on your computer.", "Critical Problem", MB_ICONERROR | MB_OK);
		return false;
	}

	if (!detail->swap_chain || !detail->device || !detail->device_context)
	{
		return false;
	}

	ID3D11Texture2D* back_buffer{ nullptr };
	detail->swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));

	if (back_buffer)
	{
		detail->device->CreateRenderTargetView(back_buffer, nullptr, &detail->render_target_view);
		back_buffer->Release();

		return true;
	}

	return false;
}

bool imgui_initialized = false;

bool render_t::create_imgui()
{
	using namespace ImGui;
	CreateContext();

	float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

	ImGuiIO& io = ImGui::GetIO(); (void)io;
	io.IniFilename = nullptr;

	ImGui::StyleColorsDark();

	io.Fonts->AddFontDefault();

	float dpi_scale = main_scale > 0.0f ? main_scale : 1.0f;

	ImFontConfig font_cfg_tahoma;
	font_cfg_tahoma.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_MonoHinting | ImGuiFreeTypeLoaderFlags_Monochrome;
	font_cfg_tahoma.PixelSnapH = true;
	font_cfg_tahoma.OversampleH = 2;
	font_cfg_tahoma.OversampleV = 1;
	font_cfg_tahoma.RasterizerMultiply = 1.05f;
	font_cfg_tahoma.GlyphOffset = ImVec2(0, 1);
	esp_font_tahoma = io.Fonts->AddFontFromMemoryTTF(const_cast<void*>(static_cast<const void*>(rawData)), sizeof(rawData), font_config::tahoma::font_size / dpi_scale, &font_cfg_tahoma, nullptr);

	ImFontConfig font_cfg_sp7;
	font_cfg_sp7.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_ForceAutoHint;
	font_cfg_sp7.GlyphOffset = ImVec2(0, 1);
	esp_font_sp7 = io.Fonts->AddFontFromMemoryTTF(const_cast<void*>(static_cast<const void*>(font_sp7)), font_sp7_size, font_config::sp7::font_size / dpi_scale, &font_cfg_sp7, nullptr);

	ImFontConfig font_cfg_arial;
	font_cfg_arial.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_ForceAutoHint;
	font_cfg_arial.GlyphOffset = ImVec2(0, 1);
	esp_font_arial = io.Fonts->AddFontFromMemoryTTF(const_cast<void*>(static_cast<const void*>(font_arial)), font_arial_size, font_config::arial::font_size / dpi_scale, &font_cfg_arial, nullptr);

	if (settings::visuals::esp_font == 0)
		esp_font = esp_font_tahoma;
	else if (settings::visuals::esp_font == 1)
		esp_font = esp_font_sp7;
	else
		esp_font = esp_font_arial;

	if (!ImGui_ImplWin32_Init(detail->window))
	{
		return false;
	}

	if (!detail->device || !detail->device_context)
	{
		return false;
	}

	if (!ImGui_ImplDX11_Init(detail->device, detail->device_context))
	{
		return false;
	}

	imgui_initialized = true;

	if (detail->device && detail->device_context)
	{
		g_avatar_manager = std::make_unique<AvatarManager>(detail->device, detail->device_context);
	}

	return true;
}

void render_t::destroy_device()
{
	if (detail->render_target_view) detail->render_target_view->Release();
	if (detail->swap_chain) detail->swap_chain->Release();
	if (detail->device_context) detail->device_context->Release();
	if (detail->device) detail->device->Release();
}

void render_t::destroy_window()
{
	DestroyWindow(detail->window);
	UnregisterClassA(detail->window_class.lpszClassName, detail->window_class.hInstance);
}

void render_t::destroy_imgui()
{
	if (!imgui_initialized) return;
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	imgui_initialized = false;
}

namespace
{
	// The game owns mouse capture and raw input, so WM_MOUSEMOVE never reaches
	// our window. Feed ImGui from the raw-input virtual cursor and global
	// button state; the OS cursor is left completely alone.
	void feed_overlay_input(HWND hwnd)
	{
		ImGuiIO& io = ImGui::GetIO();
		(void)hwnd;

		io.AddMousePosEvent(g_vcursor_x, g_vcursor_y);

		static const int buttons[5] = {
			VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2
		};
		for (int i = 0; i < 5; ++i)
			io.AddMouseButtonEvent(i, (GetAsyncKeyState(buttons[i]) & 0x8000) != 0);
	}
}

void render_t::start_render()
{
	MSG msg;
	while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	static int last_affinity = -1;
	int target_affinity = settings::menu::streamproof ? 1 : 0;
	if (target_affinity != last_affinity)
	{
		SetWindowDisplayAffinity(detail->window, target_affinity ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
		last_affinity = target_affinity;
	}

	const int menu_key_mode = settings::menu::menu_keybind_activation_mode;
	if (menu_key_mode == 1)
	{
		running = (GetAsyncKeyState(settings::menu::menu_keybind) & 0x8000) != 0;
	}
	else if (menu_key_mode == 2)
	{
		running = true;
	}
	else if (GetAsyncKeyState(settings::menu::menu_keybind) & 1)
	{
		running = !running;
	}

	// Click-through is decided by the open state, not by which mode toggled it.
	// Previously hold/always modes never cleared WS_EX_TRANSPARENT, so clicks
	// fell straight through the menu into the game.
	static bool style_open = false;
	if (running != style_open)
	{
		style_open = running;
		const LONG_PTR style = running
			? (WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE)
			: (WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE);
		SetWindowLongPtrA(detail->window, GWL_EXSTYLE, style);
		SetWindowPos(detail->window, HWND_TOPMOST, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		native_chams::diag("menu: %s exstyle=0x%llX", running ? "open" : "closed",
			static_cast<unsigned long long>(style));
	}

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();

	{
		ImGuiIO& io = ImGui::GetIO();
		io.MouseDrawCursor = running;
	}

	if (running)
	{
		// Never touch ClipCursor/ShowCursor here. Roblox re-asserts its own
		// mouselock every frame; fighting it breaks camera drag and leaves the
		// OS cursor flickering. A raw-input virtual cursor keeps the menu
		// usable with zero interference.
		ensure_raw_input(detail->window);
		if (!g_vcursor_ready)
			seed_virtual_cursor(detail->window);
		feed_overlay_input(detail->window);

		static long long last_input_log = 0;
		const long long now_log = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		if (now_log - last_input_log >= 1000)
		{
			last_input_log = now_log;
			ImGuiIO& io = ImGui::GetIO();
			native_chams::diag(
				"input: io=%.1f,%.1f down0=%d vcur=%.0f,%.0f lmb=%d capture=%d raw=%d ex=0x%llX",
				io.MousePos.x, io.MousePos.y, io.MouseDown[0] ? 1 : 0,
				g_vcursor_x, g_vcursor_y,
				(GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0,
				io.WantCaptureMouse ? 1 : 0, g_raw_registered ? 1 : 0,
				static_cast<unsigned long long>(GetWindowLongPtrA(detail->window, GWL_EXSTYLE)));
		}
	}
	else
	{
		g_vcursor_ready = false;
	}

	ImGui::NewFrame();

	esp_font = (settings::visuals::esp_font == 0) ? esp_font_tahoma : esp_font_sp7;
}

void render_t::end_render()
{
	ImGui::Render();

	float clear_color[4]{ 0, 0, 0, 0 };
	detail->device_context->OMSetRenderTargets(1, &detail->render_target_view, nullptr);
	detail->device_context->ClearRenderTargetView(detail->render_target_view, clear_color);

	DXGI_SWAP_CHAIN_DESC swap_desc{};
	std::uint32_t target_width = 0;
	std::uint32_t target_height = 0;
	if (detail->swap_chain && SUCCEEDED(detail->swap_chain->GetDesc(&swap_desc)))
	{
		target_width = swap_desc.BufferDesc.Width;
		target_height = swap_desc.BufferDesc.Height;
	}
	if (!target_width || !target_height)
	{
		const ImVec2 display = ImGui::GetIO().DisplaySize;
		target_width = static_cast<std::uint32_t>(display.x);
		target_height = static_cast<std::uint32_t>(display.y);
	}

	// Chams belong to the game's own swapchain (Present hook). Only fall back to
	// the overlay device when the game is not presenting through us AND the
	// game window is foreground - a topmost overlay would otherwise paint
	// chams across Explorer and every other app.
	if (!native_chams::game_present_recent())
	{
		const HWND game_window = game::roblox_window;
		const HWND foreground = GetForegroundWindow();
		const bool game_foreground = game_window && foreground == game_window;
		if (game_foreground)
		{
			native_chams::render_device(detail->device, detail->device_context,
				detail->render_target_view, target_width, target_height);
		}
	}

	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

	detail->swap_chain->Present(1, 0);
}

void render_t::render_menu()
{
	Menu::DrawMenu();
}

void render_t::render_idle()
{
	ImDrawList* draw = ImGui::GetBackgroundDrawList();

	ImVec2 display = ImGui::GetIO().DisplaySize;

	ImFont* font = esp_font_tahoma ? esp_font_tahoma : ImGui::GetFont();
	const char* waiting_line = "Roblox closed - waiting for Roblox to reopen...";

	float main_size = 22.0f;

	ImVec2 msg_dims = font->CalcTextSizeA(main_size, FLT_MAX, 0.0f, waiting_line);

	float cx = display.x * 0.5f;
	float cy = display.y * 0.4f;

	helper::draw_text_outlined(draw, font, main_size, ImVec2(cx - msg_dims.x * 0.5f, cy), IM_COL32(255, 255, 255, 255), waiting_line);

	draw->AddRectFilled(ImVec2(0, 0), display, IM_COL32(0, 0, 0, 120));
}

static void draw_fov_circle(float fov_radius, float circle_colour[4], float outline_colour[4], bool attach_to_target = false)
{
	if (game::visengine.address == 0)
	{
		return;
	}

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	ImVec2 target_center{};
	float current_radius = fov_radius;

	if (attach_to_target && settings::silentaim::enabled)
	{
		const silentaim::silent_state_t st = silentaim::snapshot_state();
		if (st.data_ready && st.target.instance.address != 0)
		{
			const math::matrix4 view = game::visengine.get_viewmatrix();
			const math::vector2 dims = game::visengine.get_dimensions();

			math::vector2 target_screen_pos;
			if (game::visengine.world_to_screen(st.target_world_pos, target_screen_pos, dims, view))
			{
				target_center = ImVec2(target_screen_pos.x, target_screen_pos.y);
			}
			else
			{
				POINT cursor{};
				if (!GetCursorPos(&cursor))
					return;
				target_center = ImVec2(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
			}
		}
		else
		{
			POINT cursor{};
			if (!GetCursorPos(&cursor))
				return;
			target_center = ImVec2(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
		}
	}
	else
	{
		POINT cursor{};
		if (!GetCursorPos(&cursor))
		{
			return;
		}
		target_center = ImVec2(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
	}

	ImVec2 center = target_center;
	current_radius = fov_radius;

	ImU32 outline_col = IM_COL32(
		static_cast<int>(outline_colour[0] * 255.f),
		static_cast<int>(outline_colour[1] * 255.f),
		static_cast<int>(outline_colour[2] * 255.f),
		static_cast<int>(outline_colour[3] * 255.f)
	);

	ImU32 circle_col = IM_COL32(
		static_cast<int>(circle_colour[0] * 255.f),
		static_cast<int>(circle_colour[1] * 255.f),
		static_cast<int>(circle_colour[2] * 255.f),
		static_cast<int>(circle_colour[3] * 255.f)
	);

	draw->AddCircle(center, current_radius, outline_col, 0, 3.f);
	draw->AddCircle(center, current_radius, circle_col, 0, 1.f);
}

static void draw_custom_cursor()
{
	if (!settings::silentaim::enabled)
	{
		return;
	}

	const silentaim::silent_state_t st = silentaim::snapshot_state();
	if (!st.aim_indicator.address)
	{
		return;
	}

	bool is_visible = false;
	is_visible = memory->read<bool>(st.aim_indicator.address + Offsets::GuiObject::Visible);

	if (!is_visible)
	{
		return;
	}

	POINT pt;
	if (!GetCursorPos(&pt))
	{
		return;
	}

	bool right_click_held = GetAsyncKeyState(VK_RBUTTON);
	float gap = right_click_held ? 4.0f : 10.0f;

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	ImU32 col = IM_COL32(255, 255, 255, 255);

	float dot_size = 4.0f;
	float line_width = 2.0f;
	float line_length = 10.0f;

	ImVec2 center = { (float)pt.x, (float)pt.y };

	ImVec2 dot_min(center.x - dot_size * 0.5f, center.y - dot_size * 0.5f);
	ImVec2 dot_max(center.x + dot_size * 0.5f, center.y + dot_size * 0.5f);
	draw->AddRectFilled(dot_min, dot_max, col, 0.0f);

	ImVec2 top_min(center.x - line_width * 0.5f, center.y - gap - line_length);
	ImVec2 top_max(center.x + line_width * 0.5f, center.y - gap);
	draw->AddRectFilled(top_min, top_max, col, 0.0f);

	ImVec2 bottom_min(center.x - line_width * 0.5f, center.y + gap);
	ImVec2 bottom_max(center.x + line_width * 0.5f, center.y + gap + line_length);
	draw->AddRectFilled(bottom_min, bottom_max, col, 0.0f);

	ImVec2 left_min(center.x - gap - line_length, center.y - line_width * 0.5f);
	ImVec2 left_max(center.x - gap, center.y + line_width * 0.5f);
	draw->AddRectFilled(left_min, left_max, col, 0.0f);

	ImVec2 right_min(center.x + gap, center.y - line_width * 0.5f);
	ImVec2 right_max(center.x + gap + line_length, center.y + line_width * 0.5f);
	draw->AddRectFilled(right_min, right_max, col, 0.0f);
}

static void draw_silent_aim_target_dot()
{
	if (!settings::silentaim::draw_target_dot || !settings::silentaim::enabled)
		return;

	const silentaim::silent_state_t st = silentaim::snapshot_state();
	if (!st.data_ready || !st.target.instance.address)
		return;

	if (!game::visengine.address)
		return;

	const math::matrix4 view = game::visengine.get_viewmatrix();
	const math::vector2 dims = game::visengine.get_dimensions();

	math::vector2 screen_pos;
	if (!game::visengine.world_to_screen(st.target_world_pos, screen_pos, dims, view))
		return;

	if (screen_pos.x < 0.0f || screen_pos.y < 0.0f || screen_pos.x > dims.x || screen_pos.y > dims.y)
		return;

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	ImU32 dot_color = IM_COL32(
		static_cast<int>(settings::silentaim::target_dot_color[0] * 255.f),
		static_cast<int>(settings::silentaim::target_dot_color[1] * 255.f),
		static_cast<int>(settings::silentaim::target_dot_color[2] * 255.f),
		static_cast<int>(settings::silentaim::target_dot_color[3] * 255.f)
	);

	ImVec2 center(screen_pos.x, screen_pos.y);
	float dot_size = settings::silentaim::target_dot_size;

	draw->AddCircleFilled(center, dot_size, dot_color, 0);
}

static void draw_silent_aim_snap_line()
{
	if (!settings::silentaim::draw_snap_line || !settings::silentaim::enabled)
		return;

	const silentaim::silent_state_t st = silentaim::snapshot_state();
	if (!st.data_ready || !st.target.instance.address)
		return;

	if (!game::visengine.address)
		return;

	POINT cursor{};
	if (!GetCursorPos(&cursor))
		return;

	const math::matrix4 view = game::visengine.get_viewmatrix();
	const math::vector2 dims = game::visengine.get_dimensions();

	math::vector3 head_world_pos;
	if (!bodyparts::get_part_position(st.target, "Head", head_world_pos))
		return;

	math::vector2 head_screen_pos;
	if (!game::visengine.world_to_screen(head_world_pos, head_screen_pos, dims, view))
		return;

	if (head_screen_pos.x < 0.0f || head_screen_pos.y < 0.0f || head_screen_pos.x > 10000.0f || head_screen_pos.y > 10000.0f)
		return;

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	ImVec2 cursor_pos(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
	ImVec2 head_pos(head_screen_pos.x, head_screen_pos.y);

	float dx = head_pos.x - cursor_pos.x;
	float dy = head_pos.y - cursor_pos.y;
	float distance = std::sqrt(dx * dx + dy * dy);

	if (distance > 0.0f)
	{
		const float dot_spacing = 15.0f;
		const float dot_radius = 3.0f;
		const int num_dots = static_cast<int>(distance / dot_spacing) + 1;

		ImDrawListFlags old_flags = draw->Flags;
		draw->Flags |= ImDrawListFlags_AntiAliasedFill | ImDrawListFlags_AntiAliasedLines;

		const int snap_r = static_cast<int>(settings::silentaim::snap_line_color[0] * 255.f);
		const int snap_g = static_cast<int>(settings::silentaim::snap_line_color[1] * 255.f);
		const int snap_b = static_cast<int>(settings::silentaim::snap_line_color[2] * 255.f);
		const float snap_a = settings::silentaim::snap_line_color[3] * 255.f;
		const ImU32 outer_glow_1 = IM_COL32(snap_r, snap_g, snap_b, static_cast<int>(snap_a * 0.08f));
		const ImU32 outer_glow_2 = IM_COL32(snap_r, snap_g, snap_b, static_cast<int>(snap_a * 0.15f));
		const ImU32 mid_glow = IM_COL32(snap_r, snap_g, snap_b, static_cast<int>(snap_a * 0.3f));
		const ImU32 inner_glow = IM_COL32(snap_r, snap_g, snap_b, static_cast<int>(snap_a * 0.5f));
		const ImU32 core_color = IM_COL32(snap_r, snap_g, snap_b, static_cast<int>(snap_a * 0.8f));

		for (int i = 0; i <= num_dots; i++)
		{
			float t = static_cast<float>(i) / static_cast<float>(num_dots);
			ImVec2 dot_pos(
				cursor_pos.x + dx * t,
				cursor_pos.y + dy * t
			);

			draw->AddCircleFilled(dot_pos, dot_radius + 7.0f, outer_glow_1, 0);
			draw->AddCircleFilled(dot_pos, dot_radius + 5.0f, outer_glow_2, 0);
			draw->AddCircleFilled(dot_pos, dot_radius + 3.0f, mid_glow, 0);
			draw->AddCircleFilled(dot_pos, dot_radius + 1.5f, inner_glow, 0);
			draw->AddCircleFilled(dot_pos, dot_radius, core_color, 0);
		}

		draw->Flags = old_flags;
	}
}

static ID3D11ShaderResourceView* g_warn_icon_texture = nullptr;
static bool g_warn_icon_loaded = false;
std::unique_ptr<AvatarManager> g_avatar_manager = nullptr;

static void load_warn_icon()
{
	if (g_warn_icon_loaded || !render || !render->detail || !render->detail->device)
		return;

	const unsigned char* icon_data = &warn_icon_data[0];
	constexpr size_t icon_data_size = 9621;

	g_warn_icon_texture = D3D11CreateTextureFromBytes(
		render->detail->device,
		icon_data,
		icon_data_size
	);

	if (g_warn_icon_texture)
		g_warn_icon_loaded = true;
}

static ImU32 get_blink_color(float speed = 2.0f)
{
	float time = static_cast<float>(ImGui::GetTime()) * speed;
	float cycle = fmodf(time, 2.0f);

	if (cycle < 1.0f)
	{
		return IM_COL32(255, 0, 0, 255);
	}
	else
	{
		return IM_COL32(0, 0, 0, 255);
	}
}

static void draw_target_warning_icon()
{
	if (!settings::visuals::target_warning_icon)
		return;

	if (!game::visengine.address)
		return;

	load_warn_icon();

	if (!g_warn_icon_texture)
		return;

	cache::entity_t target_entity{};
	bool has_target = false;

	if (settings::aimbot::enabled && aimbot::player.instance.address != 0)
	{
		target_entity = aimbot::player;
		has_target = true;
	}
	else if (settings::silentaim::enabled)
	{
		const silentaim::silent_state_t st = silentaim::snapshot_state();
		if (st.data_ready && st.target.instance.address != 0)
		{
			target_entity = st.target;
			has_target = true;
		}
	}

	if (!has_target)
		return;

	const math::matrix4 view = game::visengine.get_viewmatrix();
	const math::vector2 dims = game::visengine.get_dimensions();

	float left = FLT_MAX, top = FLT_MAX;
	float right = -FLT_MAX, bottom = -FLT_MAX;
	bool valid = false;

	static const math::vector3 corners[] = {
		{ -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 },
		{ -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 }
	};

	for (auto& parts : target_entity.parts)
	{
		rbx::part_t part = parts.second;
		rbx::primitive_t prim = part.get_primitive();
		auto size = prim.get_size();
		auto pos = prim.get_position();
		auto rot = prim.get_rotation();

		if (size.x == 0 || size.y == 0 || size.z == 0)
			continue;

		for (auto& corner : corners)
		{
			math::vector3 world = pos + rot * math::vector3
			{
				corner.x * size.x * 0.5f,
				corner.y * size.y * 0.5f,
				corner.z * size.z * 0.5f
			};

			math::vector2 out{};
			if (game::visengine.world_to_screen(world, out, dims, view))
			{
				valid = true;
				left = min(left, out.x);
				top = min(top, out.y);
				right = max(right, out.x);
				bottom = max(bottom, out.y);
			}
		}
	}

	if (!valid || left >= right || top >= bottom)
		return;

	float box_center_x = (left + right) * 0.5f;
	float box_top = top;

	ImFont* font;
	float font_size;
	if (settings::visuals::esp_font == 0)
	{
		font = esp_font_tahoma;
		font_size = font_config::tahoma::font_size;
	}
	else if (settings::visuals::esp_font == 1)
	{
		font = esp_font_sp7;
		font_size = font_config::sp7::font_size;
	}
	else
	{
		font = esp_font_arial;
		font_size = font_config::arial::font_size;
	}
	if (!font)
		font = ImGui::GetFont();

	std::string name_to_display = target_entity.display_name.empty() ? target_entity.name : target_entity.display_name;
	float text_width = font->CalcTextSizeA(font_size, FLT_MAX, 0.f, name_to_display.c_str()).x;
	float name_y = box_top - font_size - 5.f;

	float icon_size = 24.0f;
	float icon_y = name_y - icon_size - 3.0f;

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	ImVec2 icon_min(box_center_x - icon_size * 0.5f, icon_y);
	ImVec2 icon_max(box_center_x + icon_size * 0.5f, icon_y + icon_size);

	ImU32 blink_color = get_blink_color(2.0f);
	draw->AddImage(reinterpret_cast<ImTextureID>(g_warn_icon_texture), icon_min, icon_max, ImVec2(0, 0), ImVec2(1, 1), blink_color);
}

static void draw_matcha_crosshair()
{
	const auto& cfg = settings::matcha::ui;
	if (!cfg.xhair)
		return;

	const ImVec2 display = ImGui::GetIO().DisplaySize;
	const ImVec2 center(display.x * 0.5f, display.y * 0.5f);
	const float gap = cfg.xhairGap;
	const float len = cfg.xhairSize;
	const float thick = cfg.xhairThick;
	const ImU32 col = IM_COL32(255, 255, 255, 255);

	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	draw->AddRectFilled(ImVec2(center.x - gap - len, center.y - thick * 0.5f), ImVec2(center.x - gap, center.y + thick * 0.5f), col);
	draw->AddRectFilled(ImVec2(center.x + gap, center.y - thick * 0.5f), ImVec2(center.x + gap + len, center.y + thick * 0.5f), col);
	draw->AddRectFilled(ImVec2(center.x - thick * 0.5f, center.y - gap - len), ImVec2(center.x + thick * 0.5f, center.y - gap), col);
	draw->AddRectFilled(ImVec2(center.x - thick * 0.5f, center.y + gap), ImVec2(center.x + thick * 0.5f, center.y + gap + len), col);
}

void render_t::render_visuals()
{
	if (settings::custom_entities::show_custom_entities || settings::custom_entities::auto_refresh)
		custom_entities::update_containers();
	if (g_avatar_manager && (settings::visuals::avatar || settings::visuals::client_avatar))
		g_avatar_manager->update();
	if (settings::visuals::radar_enabled)
		radar::run();
	esp::run();

	if (settings::aimbot::draw_fov && settings::aimbot::enabled)
	{
		draw_fov_circle(settings::aimbot::fov, settings::aimbot::fov_circle_colour, settings::aimbot::fov_outline_colour);
	}

	if (settings::silentaim::draw_fov && settings::silentaim::enabled)
	{
		draw_fov_circle(settings::silentaim::fov, settings::silentaim::fov_circle_colour, settings::silentaim::fov_outline_colour, settings::silentaim::attach_fov_to_target);
	}

	draw_custom_cursor();
	draw_matcha_crosshair();
	draw_silent_aim_target_dot();
	draw_silent_aim_snap_line();
	draw_target_warning_icon();

	if (settings::visuals::debug_wallcheck)
	{
		wallcheck->draw_debug();
	}

	static bool radar_wallcheck_cached = false;
	static auto last_cache_time = std::chrono::steady_clock::now();
	auto now = std::chrono::steady_clock::now();
	if (settings::visuals::radar_enabled)
	{
		bool should_cache = !radar_wallcheck_cached;
		if (!should_cache && std::chrono::duration_cast<std::chrono::seconds>(now - last_cache_time).count() > 5)
			should_cache = true;
		if (should_cache)
		{
			radar_wallcheck_cached = wallcheck->cache_workspace();
			last_cache_time = now;
		}
	}
	else
	{
		radar_wallcheck_cached = false;
	}

	rage::draw_hit_tracers();
	rage::hitlogs::draw();

	const std::uint64_t cur_game_id = game::datamodel.address
		? memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::GameId) : 0ULL;
	if (cur_game_id == gamesupport::game_ids::BladeBall)
		bladeball::render_esp();

	Menu::DrawWatermark();
}
