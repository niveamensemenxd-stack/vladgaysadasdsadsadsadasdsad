#include "tickrate.h"

#include <game/game.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>

namespace movement
{
	namespace tickrate
	{
		static bool was_enabled = false;
		static bool had_override = false;
		static float original_tickrate = 0.0f;
		static float last_written = -1.0f;
		static std::chrono::steady_clock::time_point last_write{};

		static float read_tickrate()
		{
			uint64_t world = memory->read<uint64_t>(game::workspace.address + Offsets::Workspace::World);
			if (world == 0)
				return 0.0f;
			return memory->read<float>(world + Offsets::World::worldStepsPerSec);
		}

		static void tickrate_thread()
		{
			using namespace std::chrono_literals;

			for (;;)
			{
				std::this_thread::sleep_for(50ms);

				if (memory->get_module_address() == 0)
					continue;

				bool is_enabled = settings::movement::tickrate::enabled;
				if (is_enabled)
				{
					if (!had_override)
					{
						float current = read_tickrate();
						if (current != 0.0f)
						{
							original_tickrate = current;
							had_override = true;
						}
					}

					float tickrate_value = settings::movement::tickrate::value;
					if (tickrate_value < 0.0f)
						tickrate_value = 0.0f;
					if (tickrate_value > 1000.0f)
						tickrate_value = 1000.0f;

					auto now = std::chrono::steady_clock::now();
					bool stale = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_write).count() > 1000;
					if (tickrate_value != last_written || stale)
					{
						rbx::humanoid_t::write_tickrate(tickrate_value);
						last_written = tickrate_value;
						last_write = now;
					}
					was_enabled = true;
				}
				else if (was_enabled || had_override)
				{
					if (had_override)
					{
						rbx::humanoid_t::write_tickrate(original_tickrate);
						had_override = false;
					}
					last_written = -1.0f;
					was_enabled = false;
				}
			}
		}

		void run()
		{
			std::thread(tickrate_thread).detach();
		}
	}
}
