#include "rapidfire.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>

void rage::rapidfire::run()
{
	static std::chrono::steady_clock::time_point last_scan{};

	while (true) {
            if (!memory->attached.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
		if (settings::rage::rapidfire == false) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_scan).count() < 50) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}
		last_scan = now;

		rbx::instance_t local_character = cache::get_local_player().instance;

		if (!local_character.address) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		rbx::instance_t backpack = local_character.find_first_child("Backpack");
		if (!backpack.address) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		std::vector<rbx::instance_t> tools = backpack.get_children();
		for (rbx::instance_t tool : tools) {
			if (tool.get_class_name() != "Tool" && tool.get_name() != "Combat") continue;

			rbx::instance_t shooting = tool.find_first_child("ShootingCooldown");
			rbx::instance_t tolerance = tool.find_first_child("ToleranceCooldown");

			if (shooting.address) {
				shooting.set_instance_double(0.0001);
			}
			if (tolerance.address) {
				tolerance.set_instance_double(0.0001);
			}
		}
	}
}
