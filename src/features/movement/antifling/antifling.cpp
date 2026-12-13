#include "antifling.h"

#include <sdk/sdk.h>
#include <memory/memory.h>
#include <offsets/Offsets.hpp>
#include <settings.h>

#include <vector>
#include <thread>
#include <chrono>

namespace movement { namespace antifling {

struct body_part
{
    std::uint64_t addr;
    char name[32];
};

static std::vector<body_part> g_parts = {};
static math::vector3 g_saved_pos = {};
static bool g_has_saved = false;
static std::uint64_t g_lp_addr = 0;

void refresh_parts()
{
    g_parts.clear();
    g_lp_addr = 0;

    auto local = cache::get_local_player();
    if (local.instance.address == 0)
        return;

    g_lp_addr = local.instance.address;

    for (const auto& entry : local.parts)
    {
        if (entry.second.address == 0)
            continue;

        body_part bp{};
        bp.addr = entry.second.address;
        strncpy_s(bp.name, entry.first.c_str(), sizeof(bp.name) - 1);
        g_parts.push_back(bp);
    }
}

void run()
{
    while (true)
    {
            if (!memory->attached.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
        std::this_thread::sleep_for(std::chrono::microseconds(200));

        if (!settings::antifling::enabled)
        {
            g_has_saved = false;
            g_parts.clear();
            continue;
        }

        if (g_parts.empty())
        {
            refresh_parts();
            if (g_parts.empty())
                continue;
        }

        std::uint64_t hrp_addr = 0;
        for (const auto& bp : g_parts)
        {
            if (strcmp(bp.name, "HumanoidRootPart") == 0)
            {
                hrp_addr = bp.addr;
                break;
            }
        }

        if (hrp_addr == 0)
        {
            refresh_parts();
            continue;
        }

        auto prim_mem = hrp_addr + Offsets::BasePart::Primitive;
        std::uint64_t prim = memory->read<std::uint64_t>(prim_mem);
        if (prim == 0 || prim < 0x10000)
        {
            refresh_parts();
            continue;
        }

        auto lin = memory->read<math::vector3>(prim + Offsets::Primitive::AssemblyLinearVelocity);
        auto ang = memory->read<math::vector3>(prim + Offsets::Primitive::AssemblyAngularVelocity);

        float lin_spd = lin.x * lin.x + lin.y * lin.y + lin.z * lin.z;
        float ang_spd = ang.x * ang.x + ang.y * ang.y + ang.z * ang.z;

        float lin_threshold = 100.f * 100.f;
        float ang_threshold = 50.f * 50.f;

        if (lin_spd < lin_threshold && ang_spd < ang_threshold)
        {
            auto pos = memory->read<math::vector3>(prim + Offsets::Primitive::Position);
            if (!std::isnan(pos.x) && !std::isnan(pos.y) && !std::isnan(pos.z) &&
                (std::abs(pos.x) > 0.1f || std::abs(pos.y) > 0.1f || std::abs(pos.z) > 0.1f))
            {
                g_saved_pos = pos;
                g_has_saved = true;
            }
            continue;
        }

        float fling_lin = 300.f * 300.f;
        float fling_ang = 200.f * 200.f;

        if (lin_spd < fling_lin && ang_spd < fling_ang)
            continue;

        math::vector3 zero = { 0.f, 0.f, 0.f };

        for (int i = 0; i < 100; i++)
        {
            if (!memory->attached.load(std::memory_order_acquire))
                break;

            if (g_has_saved)
                memory->write<math::vector3>(prim + Offsets::Primitive::Position, g_saved_pos);

            memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyLinearVelocity, zero);
            memory->write<math::vector3>(prim + Offsets::Primitive::AssemblyAngularVelocity, zero);

            for (const auto& bp : g_parts)
            {
                std::uint64_t bp_prim = memory->read<std::uint64_t>(bp.addr + Offsets::BasePart::Primitive);
                if (bp_prim == 0 || bp_prim < 0x10000)
                    continue;

                memory->write<math::vector3>(bp_prim + Offsets::Primitive::AssemblyLinearVelocity, zero);
                memory->write<math::vector3>(bp_prim + Offsets::Primitive::AssemblyAngularVelocity, zero);
            }

            std::this_thread::yield();
        }

        g_has_saved = false;
    }
}

} }
