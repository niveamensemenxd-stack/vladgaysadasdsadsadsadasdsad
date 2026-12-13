#include "experimental.h"

#include <memory/memory.h>
#include <Offsets/FFlags.hpp>

#include <windows.h>

#include <chrono>
#include <cstdint>
#include <thread>

namespace
{
	constexpr int kFlagCount = 3;

	const std::uintptr_t kFlagOffsets[kFlagCount] = {
		FFlagOffsets::FFlags::RenderFastClusterOcclusionCulling4,
		FFlagOffsets::FFlags::DebugDisableModelClusterOcclusionCulling,
		FFlagOffsets::FFlags::DebugDisableLightOcclusionCullTest,
	};

	std::size_t image_size(std::uint64_t base)
	{
		IMAGE_DOS_HEADER dos = memory->read<IMAGE_DOS_HEADER>(base);
		if (dos.e_magic != IMAGE_DOS_SIGNATURE)
		{
			return 0;
		}

		IMAGE_NT_HEADERS64 nt =
			memory->read<IMAGE_NT_HEADERS64>(base + static_cast<std::uint64_t>(dos.e_lfanew));
		if (nt.Signature != IMAGE_NT_SIGNATURE)
		{
			return 0;
		}

		return static_cast<std::size_t>(nt.OptionalHeader.SizeOfImage);
	}

	bool in_image(std::size_t image, std::uintptr_t rva, std::size_t bytes)
	{
		if (!image || !bytes)
		{
			return false;
		}

		const std::uintptr_t end = rva + bytes;
		return end > rva && end <= image;
	}
}

void experimental::occlusion::run()
{
	bool captured[kFlagCount]{};
	bool original[kFlagCount]{};
	std::uint64_t captured_base = 0;

	for (;;)
	{
		if (!memory->attached.load(std::memory_order_acquire))
		{
			for (int i = 0; i < kFlagCount; ++i)
			{
				captured[i] = false;
			}
			captured_base = 0;
			settings::experimental::status_occlusion_active = false;
			settings::experimental::status_client_attached = false;
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			continue;
		}

		const std::uint64_t base = memory->get_module_address();
		if (!base)
		{
			settings::experimental::status_client_attached = false;
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			continue;
		}

		settings::experimental::status_client_attached = true;

		if (captured_base && captured_base != base)
		{
			for (int i = 0; i < kFlagCount; ++i)
			{
				captured[i] = false;
			}
		}
		captured_base = base;

		const std::size_t image = image_size(base);
		if (!image)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
			continue;
		}

		const bool master = settings::experimental::occlusion_disable;
		const bool wanted[kFlagCount] = {
			master && settings::experimental::occlusion_fastcluster,
			master && settings::experimental::occlusion_disable_model,
			master && settings::experimental::occlusion_disable_light,
		};

		int active = 0;

		for (int i = 0; i < kFlagCount; ++i)
		{
			if (!in_image(image, kFlagOffsets[i], sizeof(bool)))
			{
				captured[i] = false;
				continue;
			}

			const std::uint64_t addr = base + kFlagOffsets[i];

			if (wanted[i])
			{
				if (!captured[i])
				{
					original[i] = memory->read<bool>(addr);
					captured[i] = true;
				}

				memory->write<bool>(addr, true);
				++active;
			}
			else if (captured[i])
			{
				memory->write<bool>(addr, original[i]);
				captured[i] = false;
			}
		}

		settings::experimental::status_occlusion_active = active > 0;

		std::this_thread::sleep_for(std::chrono::milliseconds(500));
	}
}
