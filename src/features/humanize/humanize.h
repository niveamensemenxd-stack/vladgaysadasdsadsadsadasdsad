#pragma once
#include <algorithm>
#include <random>

#include <settings.h>

namespace humanize
{

	inline int delay_ms(int min_ms, int max_ms)
	{
		if (!settings::humanization::enabled)
			return 0;

		thread_local std::mt19937 rng(std::random_device{}());

		const int lo = min_ms < max_ms ? min_ms : max_ms;
		const int hi = min_ms < max_ms ? max_ms : min_ms;
		if (hi <= 0)
			return 0;

		int span = hi - lo;
		if (settings::humanization::jitter_percent > 0)
			span += span * settings::humanization::jitter_percent / 100;

		int delay = lo;
		if (span > 0)
			delay = lo + static_cast<int>(rng() % static_cast<unsigned>(span + 1));

		if (settings::humanization::randomize_cadence)
		{
			const int drift = span > 4 ? span / 4 : 1;
			const int delta = static_cast<int>(rng() % 3u) - 1;
			delay += delta * drift;
		}

		if (delay < 0) delay = 0;
		const int cap = hi + span;
		if (delay > cap) delay = cap;
		return delay;
	}

	inline float scatter(float magnitude)
	{
		if (!settings::humanization::enabled || magnitude <= 0.0f)
			return 0.0f;

		thread_local std::mt19937 rng(std::random_device{}());
		const int q = static_cast<int>(rng() % 1001u);
		return (static_cast<float>(q) / 1000.0f - 0.5f) * 2.0f * magnitude;
	}
}
