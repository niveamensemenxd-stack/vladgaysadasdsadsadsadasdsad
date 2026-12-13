#pragma once

#include <cstdint>
#include <string>

namespace rage
{
	namespace hitlogs
	{
		void push(std::uint64_t player_address, const std::string& player_name, int damage);
		void draw();
		void clear();
	}
}
