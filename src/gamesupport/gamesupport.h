#pragma once

#include <cstdint>
#include <string_view>

namespace gamesupport
{
	enum class GameKey : std::uint8_t
	{
		Unknown = 0,
		BadBusiness,
		PhantomForces,
		BladeBall,
	};

	namespace game_ids
	{
		constexpr std::uint64_t BadBusiness    = 1168263273ULL;
		constexpr std::uint64_t PhantomForces  = 113491250ULL;
		constexpr std::uint64_t BladeBall      = 4777817887ULL;
	}

	struct Detection final
	{
		GameKey key{ GameKey::Unknown };
		std::uint64_t game_id{ 0 };
		std::uint64_t place_id{ 0 };
		bool supported{ false };
		std::string_view name{ "Unknown" };
	};

	Detection detect(std::uint64_t game_id, std::uint64_t place_id);

	void log_support_status(const Detection& d);
}
