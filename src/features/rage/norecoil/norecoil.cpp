#include "norecoil.h"

#include <windows.h>
#include <thread>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

#include <game/game.h>
#include <cache/cache.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <settings.h>

namespace
{
	bool mouse_is_down()
	{
		return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	}

	void apply_camera_offset_lock(std::uint64_t humanoid, float strength_pct)
	{
		if (!humanoid) return;

		math::vector3 current = memory->read<math::vector3>(humanoid + Offsets::Humanoid::CameraOffset);

		if (std::isnan(current.x) || std::isnan(current.y) || std::isnan(current.z))
			return;

		const float mag2 = current.x * current.x + current.y * current.y + current.z * current.z;
		if (mag2 < 1e-6f) return;

		const float s = std::clamp(strength_pct * 0.01f, 0.f, 1.f);
		math::vector3 corrected{
			current.x * (1.f - s),
			current.y * (1.f - s),
			current.z * (1.f - s),
		};
		memory->write<math::vector3>(humanoid + Offsets::Humanoid::CameraOffset, corrected);
	}

	struct rot_lock_state_t
	{
		bool armed = false;
		math::matrix3 snapshot{};
	};

	void apply_camera_rotation_lock(std::uint64_t camera_addr, rot_lock_state_t& st, float strength_pct)
	{
		if (!camera_addr) { st.armed = false; return; }

		const bool firing = mouse_is_down();
		if (!firing) { st.armed = false; return; }

		if (!st.armed)
		{
			st.snapshot = memory->read<math::matrix3>(camera_addr + Offsets::Camera::Rotation);
			st.armed = true;
			return;
		}

		const float s = std::clamp(strength_pct * 0.01f, 0.f, 1.f);
		if (s <= 0.f) return;

		math::matrix3 current = memory->read<math::matrix3>(camera_addr + Offsets::Camera::Rotation);
		math::matrix3 corrected = current;
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j)
				corrected.m[i][j] = current.m[i][j] * (1.f - s) + st.snapshot.m[i][j] * s;

		memory->write<math::matrix3>(camera_addr + Offsets::Camera::Rotation, corrected);
	}

	std::uint64_t get_current_camera()
	{
		if (!game::datamodel.address) return 0;
		const std::uint64_t workspace = memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::Workspace);
		if (!workspace) return 0;
		return memory->read<std::uint64_t>(workspace + Offsets::Workspace::CurrentCamera);
	}
}

void rage::norecoil::run()
{
	using namespace std::chrono_literals;

	rot_lock_state_t rot_state{};

	for (;;)
	{
		std::this_thread::sleep_for(5ms);

		if (!memory->attached.load(std::memory_order_acquire))
		{
			std::this_thread::sleep_for(200ms);
			continue;
		}

		if (!settings::norecoil::enabled)
		{
			rot_state.armed = false;
			std::this_thread::sleep_for(50ms);
			continue;
		}

		if (settings::norecoil::only_while_firing && !mouse_is_down())
		{
			rot_state.armed = false;
			continue;
		}

		try
		{
			const cache::entity_t local = cache::get_local_player();
			const float strength = settings::norecoil::strength;
			const int mode = settings::norecoil::mode;

			if (mode == 0 || mode == 2)
			{
				if (local.humanoid.address)
					apply_camera_offset_lock(local.humanoid.address, strength);
			}

			if (mode == 1 || mode == 2)
			{
				const std::uint64_t cam = get_current_camera();
				apply_camera_rotation_lock(cam, rot_state, strength);
			}
		}
		catch (...)
		{
			rot_state.armed = false;
		}
	}
}
