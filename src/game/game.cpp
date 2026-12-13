#include "game.h"
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>

static void seh_do_invalidate(uint64_t ve_addr)
{
	__try
	{
		uint64_t rv = memory->read<uint64_t>(ve_addr + Offsets::VisualEngine::RenderView);
		if (rv == 0 || rv > 0x7FFFFFFFFFFF) return;
		memory->write<bool>(rv + Offsets::RenderView::LightingValid, false);
		if (Offsets::RenderView::SkyValid != 0)
			memory->write<bool>(rv + Offsets::RenderView::SkyValid, false);
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {}
}

void game::invalidate_render_view()
{
	if (visengine.address == 0) return;
	seh_do_invalidate(visengine.address);
}

	HWND game::get_roblox_window()
	{
		if (game::roblox_window && IsWindow(game::roblox_window))
		{
			DWORD owner_pid = 0;
			GetWindowThreadProcessId(game::roblox_window, &owner_pid);
			if (owner_pid == memory->get_process_id())
			{
				return game::roblox_window;
			}
			game::roblox_window = nullptr;
		}

		const DWORD bound_pid = memory->get_process_id();
	if (bound_pid == 0)
	{
		return nullptr;
	}

	HWND hwnd = nullptr;
	EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL
		{
			DWORD process_id = 0;
			GetWindowThreadProcessId(hwnd, &process_id);
			if (process_id == memory->get_process_id())
			{
				*reinterpret_cast<HWND*>(lParam) = hwnd;
				return FALSE;
			}
			return TRUE;
		}, reinterpret_cast<LPARAM>(&hwnd));

	if (hwnd)
	{
		game::roblox_window = hwnd;
	}

	return hwnd;
}

void game::update_window_offset()
{
	HWND roblox_window = game::get_roblox_window();
	if (roblox_window)
	{
		RECT client_rect{};
		POINT client_pos{};
		if (GetClientRect(roblox_window, &client_rect))
		{
			client_pos.x = client_rect.left;
			client_pos.y = client_rect.top;
			ClientToScreen(roblox_window, &client_pos);
			game::window_offset_x = (float)client_pos.x;
			game::window_offset_y = (float)client_pos.y;
		}
	}
	else
	{
		game::window_offset_x = 0.0f;
		game::window_offset_y = 0.0f;
	}
}
