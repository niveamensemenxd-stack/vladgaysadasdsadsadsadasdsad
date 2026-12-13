#include "hipheight.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>
#include <cstdint>

void rage::hipheight::run()
{
	while (true)
	{
            if (!memory->attached.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
		try
		{
			if (!game::datamodel.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			cache::entity_t local = cache::get_local_player();

			if (!local.humanoid.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
				continue;
			}

			if (settings::rage::hipheight::enabled)
			{
				const float height = settings::rage::hipheight::height;

				static float last_height = 0.0f;
				static std::uint64_t last_humanoid = 0;
				static std::chrono::steady_clock::time_point last_write{};

				auto now = std::chrono::steady_clock::now();
				bool stale = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_write).count() > 50;
				if (last_humanoid != local.humanoid.address || height != last_height || stale)
				{
					memory->write<float>(local.humanoid.address + Offsets::Humanoid::HipHeight, height);
					last_height = height;
					last_humanoid = local.humanoid.address;
					last_write = now;
				}
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		catch (...)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}
}
