#include "triggerbot.h"

#include <thread>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <windows.h>

#include <game/game.h>
#include <memory/memory.h>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <settings.h>
#include <menu/keybind/keybind.h>
#include <cache/cache.h>
#include <cache/bodyparts/bodyparts.h>
#include <features/humanize/humanize.h>
#include <features/silentaim/silentaim.h>
#include <features/aimbot/aimbot.h>

namespace
{
	static bool is_enemy(const cache::entity_t& entity, const cache::entity_t& local_player)
	{
		if (entity.instance.address == local_player.instance.address)
			return false;

		if (settings::triggerbot::teamcheck && cache::same_team(entity, local_player))
			return false;

		if (settings::triggerbot::knock_check && entity.knocked)
			return false;

		return true;
	}

	static bool get_target_point(const cache::entity_t& entity, const math::matrix4& view, const math::vector2& dims, math::vector3& out_world, math::vector2& out_screen)
	{
		if (!bodyparts::get_part_position(entity, "Head", out_world))
		{
			if (!bodyparts::get_part_position(entity, "HumanoidRootPart", out_world))
				return false;
		}

		if (!game::visengine.world_to_screen(out_world, out_screen, dims, view))
			return false;

		out_screen.x -= game::window_offset_x;
		out_screen.y -= game::window_offset_y;
		return true;
	}

	static float screen_distance(const math::vector2& a, const math::vector2& b)
	{
		const float dx = b.x - a.x;
		const float dy = b.y - a.y;
		return std::sqrt(dx * dx + dy * dy);
	}

	static void fire_click()
	{
		INPUT input{};
		input.type = INPUT_MOUSE;
		input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
		SendInput(1, &input, sizeof(INPUT));
		std::this_thread::sleep_for(std::chrono::milliseconds(8));
		input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
		SendInput(1, &input, sizeof(INPUT));
	}

	static void silent_shot(const cache::entity_t& entity, const math::vector3& world_pos, const math::vector2& screen_pos, const math::vector2& cursor_pos)
	{
		std::lock_guard<std::mutex> lock(silentaim::state_mtx);
		silentaim::state.target = entity;
		silentaim::state.target_world_pos = world_pos;
		silentaim::state.target_screen_pos = screen_pos;
		silentaim::state.spoof_pos_x = static_cast<std::uint64_t>(cursor_pos.x);
		silentaim::state.spoof_pos_y = static_cast<std::uint64_t>(cursor_pos.y);
		silentaim::state.data_ready = true;
	}
}

void triggerbot::run()
{
	using namespace std::chrono_literals;

	keybind::keybind_t kb{};
	kb.key = settings::triggerbot::keybind;
	kb.mode = static_cast<keybind::activation_mode>(settings::triggerbot::activation_mode);

	while (true)
	{
		if (!memory->attached.load(std::memory_order_acquire))
		{
			std::this_thread::sleep_for(200ms);
			continue;
		}

		kb.key = settings::triggerbot::keybind;
		kb.mode = static_cast<keybind::activation_mode>(settings::triggerbot::activation_mode);

		if (!settings::triggerbot::enabled || !keybind::is_active(kb))
		{
			std::this_thread::sleep_for(15ms);
			continue;
		}

		auto snap = cache::get_snapshot();
		if (!snap || snap->local_player.instance.address == 0)
		{
			std::this_thread::sleep_for(10ms);
			continue;
		}

		if (!game::visengine.address)
		{
			std::this_thread::sleep_for(10ms);
			continue;
		}

		const math::matrix4 view = game::visengine.get_viewmatrix();
		math::vector2 dims = game::visengine.get_dimensions();

		POINT cursor{};
		if (!GetCursorPos(&cursor))
		{
			std::this_thread::sleep_for(5ms);
			continue;
		}
		const math::vector2 cursor_pos{ static_cast<float>(cursor.x), static_cast<float>(cursor.y) };

		const cache::entity_t* target_entity = nullptr;
		math::vector2 target_screen{};
		math::vector3 target_world{};

		if (settings::triggerbot::aimbot_target_only)
		{
			std::uint64_t aim_target_address = 0;
			if (aimbot::sticky_target.instance.address != 0)
				aim_target_address = aimbot::sticky_target.instance.address;
			else if (aimbot::player.instance.address != 0)
				aim_target_address = aimbot::player.instance.address;

			if (aim_target_address != 0)
			{
				for (const auto& entity : snap->players)
				{
					if (entity.instance.address != aim_target_address)
						continue;
					if (!is_enemy(entity, snap->local_player))
						break;

					if (get_target_point(entity, view, dims, target_world, target_screen))
					{
						const float distance = screen_distance(cursor_pos, target_screen);
						if (!settings::triggerbot::use_fov || distance <= settings::triggerbot::fov)
							target_entity = &entity;
					}
					break;
				}
			}
		}
		else
		{
			float best_distance = FLT_MAX;

			for (const auto& entity : snap->players)
			{
				if (!is_enemy(entity, snap->local_player))
					continue;

				math::vector3 world{};
				math::vector2 screen{};
				if (!get_target_point(entity, view, dims, world, screen))
					continue;

				const float distance = screen_distance(cursor_pos, screen);
				if (settings::triggerbot::use_fov && distance > settings::triggerbot::fov)
					continue;

				if (distance < best_distance)
				{
					best_distance = distance;
					target_entity = &entity;
					target_screen = screen;
					target_world = world;
				}
			}
		}

		if (!target_entity)
		{
			std::this_thread::sleep_for(5ms);
			continue;
		}

		int delay = humanize::delay_ms(settings::triggerbot::min_delay_ms, settings::triggerbot::max_delay_ms);
		if (delay <= 0)
			delay = settings::triggerbot::min_delay_ms;
		if (delay > 0)
			std::this_thread::sleep_for(std::chrono::milliseconds(delay));

		if (settings::triggerbot::silent && settings::silentaim::enabled)
			silent_shot(*target_entity, target_world, target_screen, cursor_pos);
		else
			fire_click();

		std::this_thread::sleep_for(5ms);
	}
}
