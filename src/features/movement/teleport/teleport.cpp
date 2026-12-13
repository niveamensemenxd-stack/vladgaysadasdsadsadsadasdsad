#include "teleport.h"

#include <windows.h>
#include <thread>
#include <chrono>
#include <mutex>
#include <cmath>
#include <algorithm>

#include <memory/memory.h>
#include <settings.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <Offsets/Offsets.hpp>
#include <game/game.h>
#include <menu/keybind/keybind.h>

namespace teleport
{
	void request_teleport(const math::vector3& destination);

	namespace
	{
		enum class request_type_t
		{
			NONE,
			INSTANT,
			SMOOTH,
			LAUNCH
		};

		struct pending_t
		{
			request_type_t type{ request_type_t::NONE };
			math::vector3 destination{};
			std::uint64_t requested_at_ms{ 0 };
		};

		pending_t g_pending;
		std::mutex g_pending_mtx;

		struct smooth_state_t
		{
			bool active{ false };
			math::vector3 from{};
			math::vector3 to{};
			float speed{ 100.0f };
			std::uint64_t last_step_at_ms{ 0 };
		};
		smooth_state_t g_smooth;

		std::uint64_t now_ms()
		{
			return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count());
		}

		std::uint64_t get_local_root_primitive()
		{
			const cache::entity_t local = cache::get_local_player();
			auto it = local.parts.find("HumanoidRootPart");
			if (it == local.parts.end() || !it->second.address)
				return 0;
			return it->second.get_primitive().address;
		}

		math::vector3 read_position(std::uint64_t prim)
		{
			return memory->read<math::vector3>(prim + Offsets::Primitive::Position);
		}

		void write_position(std::uint64_t prim, const math::vector3& pos)
		{
			memory->write<math::vector3>(prim + Offsets::Primitive::Position, pos);
		}

		void zero_velocities()
		{
			const cache::entity_t local = cache::get_local_player();
			const math::vector3 zero{ 0.f, 0.f, 0.f };

			for (const auto& [name, part] : local.parts)
			{
				if (!part.address)
					continue;
				const std::uint64_t prim = part.get_primitive().address;
				if (!prim)
					continue;
				memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyLinearVelocity, zero);
				memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyAngularVelocity, zero);
			}
		}

		void launch_impulse(const math::vector3& from, const math::vector3& to, std::uint64_t prim)
		{
			math::vector3 delta = to - from;
			const float dist = delta.distance({});
			if (dist < 0.01f)
				return;

			math::vector3 dir = delta;
			dir = dir * (1.0f / dist);

			const float speed = settings::teleport::speed > 10.0f ? settings::teleport::speed : 10.0f;
			memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyLinearVelocity, dir * speed);

			const math::vector3 zero{ 0.f, 0.f, 0.f };
			memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyAngularVelocity, zero);
		}

		bool write_and_verify(std::uint64_t prim, const math::vector3& dest)
		{
			const bool verify = settings::teleport::verify_position;
			const float threshold = settings::teleport::verify_threshold > 1.0f ? settings::teleport::verify_threshold : 1.0f;
			const int max_attempts = verify ? 3 : 1;

			for (int attempt = 0; attempt < max_attempts; attempt++)
			{
				write_position(prim, dest);

				if (!verify)
					return true;

				std::this_thread::sleep_for(std::chrono::milliseconds(20));

				const math::vector3 actual = read_position(prim);
				if (actual.distance(dest) <= threshold)
					return true;
			}

			return false;
		}

		bool start_request(const pending_t& req)
		{
			if (req.type == request_type_t::NONE)
				return false;

			std::uint64_t prim = get_local_root_primitive();
			if (!prim)
				return false;

			switch (req.type)
			{
			case request_type_t::INSTANT:
			{
				if (settings::teleport::anti_fling)
					zero_velocities();

				const bool ok = write_and_verify(prim, req.destination);

				if (settings::teleport::anti_fling)
					zero_velocities();

				return ok;
			}
			case request_type_t::LAUNCH:
			{
				const math::vector3 from = read_position(prim);
				launch_impulse(from, req.destination, prim);
				return true;
			}
			case request_type_t::SMOOTH:
			{
				g_smooth.active = true;
				g_smooth.from = read_position(prim);
				g_smooth.to = req.destination;
				g_smooth.speed = settings::teleport::speed > 10.0f ? settings::teleport::speed : 10.0f;
				g_smooth.last_step_at_ms = now_ms();

				if (settings::teleport::anti_fling)
					zero_velocities();

				if (g_smooth.from.distance(g_smooth.to) < 0.5f)
				{
					g_smooth.active = false;
					return true;
				}
				return true;
			}
			default:
				return false;
			}
		}

		void step_smooth()
		{
			if (!g_smooth.active)
				return;

			std::uint64_t prim = get_local_root_primitive();
			if (!prim)
			{
				g_smooth.active = false;
				return;
			}

			const std::uint64_t now = now_ms();
			const float dt = std::clamp((now - g_smooth.last_step_at_ms) / 1000.0f, 0.005f, 0.1f);
			g_smooth.last_step_at_ms = now;

			const math::vector3 current = read_position(prim);
			const math::vector3 delta = g_smooth.to - current;
			const float remaining = delta.distance({});

			if (remaining <= 0.1f)
			{
				if (settings::teleport::anti_fling)
					zero_velocities();
				g_smooth.active = false;
				return;
			}

			const float step_dist = g_smooth.speed * dt;
			math::vector3 next = current;
			if (step_dist >= remaining)
			{
				next = g_smooth.to;
				write_position(prim, next);
				if (settings::teleport::anti_fling)
					zero_velocities();
				g_smooth.active = false;
				return;
			}

			next = current + (delta * (step_dist / remaining));
			write_position(prim, next);
		}

		void handle_click_teleport()
		{
			if (!settings::teleport::click_teleport)
				return;
			if (game::camera == 0 || game::datamodel.address == 0)
				return;

			keybind::keybind_t keybind;
			keybind.key = settings::teleport::click_teleport_keybind;
			keybind.mode = static_cast<keybind::activation_mode>(settings::teleport::click_teleport_activation_mode);
			if (!keybind::is_active(keybind))
				return;

			std::uint64_t prim = get_local_root_primitive();
			if (!prim)
				return;

			const math::vector3 cam_pos = memory->read<math::vector3>(game::camera + Offsets::Camera::Position);
			const math::matrix3 cam_rot = memory->read<math::matrix3>(game::camera + Offsets::Camera::Rotation);
			const math::vector3 forward = cam_rot.forward();

			const float target_y = read_position(prim).y;

			if (std::fabs(forward.y) < 0.0001f)
				return;

			const float t = (target_y - cam_pos.y) / forward.y;
			if (t <= 0.0f || t > 2000.0f)
				return;

			const math::vector3 destination = cam_pos + (forward * t);

			request_teleport(destination);
		}

		bool poll_requests()
		{
			pending_t req;
			{
				std::lock_guard<std::mutex> lock(g_pending_mtx);
				req = g_pending;
				g_pending.type = request_type_t::NONE;
			}

			if (req.type == request_type_t::NONE)
				return false;

			g_smooth.active = false;

			start_request(req);
			return true;
		}
	}

	void teleport_to_position(float x, float y, float z)
	{
		request_teleport(math::vector3{ x, y, z });
	}

	void request_teleport(const math::vector3& destination)
	{
		std::lock_guard<std::mutex> lock(g_pending_mtx);

		g_pending.destination = destination;
		g_pending.requested_at_ms = now_ms();

		switch (settings::teleport::mode)
		{
		case 1: g_pending.type = request_type_t::SMOOTH; break;
		case 2: g_pending.type = request_type_t::LAUNCH; break;
		default: g_pending.type = request_type_t::INSTANT; break;
		}
	}

	void teleport_to_player(std::uint64_t player_instance_address)
	{
		if (!player_instance_address)
			return;

		rbx::player_t player{ player_instance_address };
		rbx::model_instance_t model = player.get_model_instance();
		if (model.address == 0)
			return;

		rbx::part_t root{ model.find_first_child("HumanoidRootPart").address };
		if (root.address == 0)
			root = { model.find_first_child("Torso").address };
		if (root.address == 0)
		{
			for (const rbx::instance_t& child : model.get_children())
			{
				const std::string class_name = child.get_class_name();
				if (class_name.find("Part") != std::string::npos)
				{
					root = { child.address };
					break;
				}
			}
		}
		if (root.address == 0)
			return;

		rbx::primitive_t prim = root.get_primitive();
		if (prim.address == 0)
			return;

		const int mode = settings::teleport::smooth_playerlist_tp ? 1 : settings::teleport::mode;
		{
			std::lock_guard<std::mutex> lock(g_pending_mtx);
			g_pending.destination = prim.get_position();
			g_pending.requested_at_ms = now_ms();
			switch (mode)
			{
			case 1: g_pending.type = request_type_t::SMOOTH; break;
			case 2: g_pending.type = request_type_t::LAUNCH; break;
			default: g_pending.type = request_type_t::INSTANT; break;
			}
		}
	}

	void run()
	{
		bool was_inactive = true;

		for (;;)
		{
			if (!settings::globals::is_game_active)
			{
				was_inactive = true;
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			if (was_inactive)
			{

				was_inactive = false;
				std::lock_guard<std::mutex> lock(g_pending_mtx);
				g_pending.type = request_type_t::NONE;
				g_smooth.active = false;
			}

			handle_click_teleport();
			poll_requests();
			step_smooth();

			std::this_thread::sleep_for(std::chrono::milliseconds(16));
		}
	}
}
