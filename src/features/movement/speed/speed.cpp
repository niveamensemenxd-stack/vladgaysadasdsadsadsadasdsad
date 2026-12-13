#include "speed.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/math/math.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>
#include <menu/keybind/keybind.h>

#include <windows.h>
#include <thread>
#include <chrono>

static void speed_hack()
{
	auto local = cache::get_local_player();
	if (local.instance.address == 0)
		return;

	auto root_it = local.parts.find("HumanoidRootPart");
	if (root_it == local.parts.end() || root_it->second.address == 0)
		return;

	rbx::primitive_t prim = root_it->second.get_primitive();
	if (prim.address == 0)
		return;

	if (game::camera == 0)
		return;

	math::matrix3 rotation = memory->read<math::matrix3>(game::camera + Offsets::Camera::Rotation);

	math::vector3 move_direction(0.0f, 0.0f, 0.0f);
	if (GetAsyncKeyState('W') & 0x8000) move_direction.z -= 1.0f;
	if (GetAsyncKeyState('S') & 0x8000) move_direction.z += 1.0f;
	if (GetAsyncKeyState('A') & 0x8000) move_direction.x -= 1.0f;
	if (GetAsyncKeyState('D') & 0x8000) move_direction.x += 1.0f;

	if (move_direction.length() > 0.0f)
	{
		move_direction = move_direction.normalized();
		math::vector3 rotated_direction = rotation * move_direction;
		rotated_direction.y = 0.0f;
		rotated_direction = rotated_direction.normalized();

		if (settings::movement::speedhack::mode == 0)
		{
			math::vector3 current_velocity = memory->read<math::vector3>(prim.address + Offsets::Primitive::AssemblyLinearVelocity);

			math::vector3 new_velocity = rotated_direction * settings::movement::speedhack::speed;
			new_velocity.y = current_velocity.y;
			memory->write<math::vector3>(prim.address + Offsets::Primitive::AssemblyLinearVelocity, new_velocity);
		}
		else if (settings::movement::speedhack::mode == 1)
		{
			if (local.humanoid.address != 0)
			{
				static float last_walkspeed = -1.0f;
				static std::chrono::steady_clock::time_point last_write{};

				float target = settings::movement::speedhack::speed;
				auto now = std::chrono::steady_clock::now();
				bool stale = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_write).count() > 100;
				if (target != last_walkspeed || stale)
				{
					memory->write<float>(local.humanoid.address + Offsets::Humanoid::Walkspeed, target);
					memory->write<float>(local.humanoid.address + Offsets::Humanoid::WalkspeedCheck, target);
					last_walkspeed = target;
					last_write = now;
				}
			}
		}
	}
}

void movement::speed::run()
{
	keybind::keybind_t speedhack_kb{};
	bool speedhack_was_active = false;

	for (;;)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));

		speedhack_kb.key = settings::movement::speedhack::keybind;
		speedhack_kb.mode = static_cast<keybind::activation_mode>(settings::movement::speedhack::activation_mode);

		bool speedhack_is_active = settings::movement::speedhack::enabled && keybind::is_active(speedhack_kb);
		if (speedhack_is_active)
		{
			speed_hack();
			speedhack_was_active = true;
		}

		else if (speedhack_was_active && settings::movement::speedhack::mode == 1)
		{
			auto local = cache::get_local_player();
			if (local.humanoid.address != 0)
			{
				memory->write<float>(local.humanoid.address + Offsets::Humanoid::Walkspeed, 16.0f);
				memory->write<float>(local.humanoid.address + Offsets::Humanoid::WalkspeedCheck, 16.0f);
			}
			speedhack_was_active = false;
		}
		else
		{
			speedhack_was_active = false;
		}
	}
}
