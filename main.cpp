#include "include.hxx"
#include <crashlog/crashlog.h>
#include <features/config/config.h>
#include <features/avatarmanager/avatarmanager.h>
#include <features/esp/parser/meshparser.h>
#include <features/silentaim/raycast/raycast_silent.h>
#include <features/visuals/nativechams/native_chams.h>

std::atomic<bool> g_request_unload{ false };

namespace
{
    const char* BINARY_NAME = "RobloxPlayerBeta.exe";

    std::atomic<bool> g_session_dead{ false };
    std::atomic<HWND> g_bound_window{ nullptr };
    std::atomic<DWORD> g_bound_pid{ 0 };
    std::atomic<std::uint64_t> g_game_module_base{ 0 };
    std::atomic<std::uint64_t> g_bound_datamodel{ 0 };
    std::atomic<int> g_status_generation{ 0 };
    inline std::string g_status_text = "starting...";

    void set_status(const char* line)
    {
        static std::string last;
        if (last != line)
        {
            last = line;
            g_status_text = line;
            g_status_generation.fetch_add(1, std::memory_order_release);
            crashlog::breadcrumb("status: %s", line);
        }
        SetConsoleTitleA(("vladgay.cc - " + std::string(line)).c_str());
    }

    std::uint32_t find_game_window_pid(HWND* out_window)
    {
        HWND game_window = FindWindowW(nullptr, L"Roblox");
        if (!game_window)
            return 0;

        RECT rc{};
        if (!GetClientRect(game_window, &rc) ||
            (rc.right - rc.left) <= 0 || (rc.bottom - rc.top) <= 0)
            return 0;

        DWORD pid = 0;
        GetWindowThreadProcessId(game_window, &pid);
        if (!pid)
            return 0;

        if (out_window)
            *out_window = game_window;

        return pid;
    }

    bool attach_owner_alive()
    {
        DWORD exit_code = 0;
        HANDLE proc = memory->get_process_handle();
        return proc && proc != INVALID_HANDLE_VALUE &&
            GetExitCodeProcess(proc, &exit_code) && exit_code == STILL_ACTIVE;
    }

    bool game_session_alive(HWND game_window, DWORD owner_pid)
    {
        if (!game_window || !IsWindow(game_window))
            return false;
        DWORD current_owner = 0;
        return GetWindowThreadProcessId(game_window, &current_owner) && current_owner == owner_pid;
    }

    bool process_image_is(DWORD pid, const char* expected_name)
    {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return false;

        std::string name(expected_name);
        std::wstring wname(name.begin(), name.end());

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);

        bool matches = false;
        if (Process32FirstW(snapshot, &entry))
        {
            do
            {
                if (entry.th32ProcessID == pid && !lstrcmpiW(entry.szExeFile, wname.c_str()))
                {
                    matches = true;
                    break;
                }
            } while (Process32NextW(snapshot, &entry));
        }

        CloseHandle(snapshot);
        return matches;
    }

    std::string journal_path()
    {
        char exe[MAX_PATH] = { 0 };
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string p(exe);
        const std::size_t at = p.find_last_of("\\/");
        if (at != std::string::npos)
            p.resize(at);
        return p + "\\last-client-writes.log";
    }

    void teardown()
    {
        if (memjournal::count() > 0)
            memjournal::dump(journal_path().c_str());

        memory->release_attachment();
        game::roblox_window = nullptr;
        g_bound_window.store(nullptr);
        g_bound_pid.store(0);
        g_game_module_base.store(0);
        g_bound_datamodel.store(0);
        g_session_dead.store(false);
    }

    void liveness_watchdog()
    {
        int consecutive_fails = 0;
        while (true)
        {
            if (memory->attached.load(std::memory_order_acquire) && !g_session_dead.load())
            {
                HWND w = g_bound_window.load();
                DWORD pid = g_bound_pid.load();

                bool owner_alive = false;
                {
                    DWORD exit_code = 0;
                    HANDLE proc = memory->get_process_handle();
                    owner_alive = proc && proc != INVALID_HANDLE_VALUE &&
                        GetExitCodeProcess(proc, &exit_code) && exit_code == STILL_ACTIVE;
                }

                bool window_alive = true;
                if (w)
                {
                    if (!IsWindow(w))
                    {
                        window_alive = false;
                    }
                    else
                    {
                        DWORD cur = 0;
                        window_alive = GetWindowThreadProcessId(w, &cur) && cur == pid;
                    }
                }

                bool datamodel_alive = true;
                std::uint64_t mod = g_game_module_base.load();
                std::uint64_t bound_dm = g_bound_datamodel.load();
                if (mod && bound_dm)
                {
                    std::uint64_t fake_dm = memory->read<std::uint64_t>(mod + Offsets::FakeDataModel::Pointer);
                    if (fake_dm == 0)
                    {
                        datamodel_alive = false;
                    }
                    else
                    {
                        std::uint64_t real_dm = memory->read<std::uint64_t>(fake_dm + Offsets::FakeDataModel::RealDataModel);
                        if (real_dm == 0 || real_dm != bound_dm)
                            datamodel_alive = false;
                    }
                }

                if (!owner_alive || !window_alive)
                {
                    memory->attached.store(false, std::memory_order_release);
                    g_session_dead.store(true, std::memory_order_release);
                    consecutive_fails = 0;
                }
                else if (!datamodel_alive)
                {
                    consecutive_fails++;
                    if (consecutive_fails >= 2)
                    {
                        memory->attached.store(false, std::memory_order_release);
                        g_session_dead.store(true, std::memory_order_release);
                        consecutive_fails = 0;
                    }
                }
                else
                {
                    consecutive_fails = 0;
                }
            }
            else
            {
                consecutive_fails = 0;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

int main()
{
    crashlog::install();

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    external_config::load();

    std::thread(cache::run).detach();
    std::thread(liveness_watchdog).detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));

    std::thread(AutoRescanHandler).detach();
    std::thread(aimbot::run).detach();
    std::thread(silentaim::run).detach();
    std::thread(rage::hitsounds_detector_thread).detach();
    std::thread(rage::hittracers_detector_thread).detach();
    std::thread(rage::orbit::run).detach();
    std::thread(rage::rapidfire::run).detach();
    std::thread(rage::hitbox_expander::run).detach();
    std::thread(rage::spin360::run).detach();
    std::thread(rage::noclip::run).detach();
    std::thread(rage::hipheight::run).detach();
    std::thread(rage::norecoil::run).detach();
    std::thread(movement::run).detach();
    std::thread(movement::gravity::run).detach();
    std::thread(lighting::fog::run).detach();
    std::thread(lighting::exposure::run).detach();
    std::thread(lighting::clocktime::run).detach();
    std::thread(lighting::shadows::run).detach();
    std::thread(lighting::world::run).detach();
    std::thread(arm_modifier::run).detach();
    std::thread(exploits::headless::run).detach();
    std::thread(exploits::korblox::run).detach();
    std::thread(exploits::displayfps::run).detach();
    std::thread(exploits::antiafk::run).detach();
    std::thread(experimental::occlusion::run).detach();
    std::thread(exploits::fpscaps::run).detach();
    std::thread(exploits::freezeplayer::run).detach();
    std::thread(triggerbot::run).detach();
    std::thread(movement::freecam::run).detach();
    std::thread(movement::antifling::run).detach();
    std::thread(teleport::run).detach();
    std::thread(menu::console::run).detach();
    std::thread(bladeball::run).detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));

    if (!external_config::autoload_config.empty())
    {
        if (config::config_exists(external_config::autoload_config))
        {
            config::load_config(external_config::autoload_config);
        }
    }

    if (!render->create_window())
    {
        printf("failed to create window\n");
        printf("\nPress ENTER to exit...\n");
        return 1;
    }

    if (!render->create_device())
    {
        printf("failed to create device\n");
        printf("\nPress ENTER to exit...\n");
        return 1;
    }

    if (!render->create_imgui())
    {
        printf("failed to create imgui\n");
        printf("\nPress ENTER to exit...\n");
        return 1;
    }

    try
    {
        native_chams::install_d3d11_hook();
    }
    catch (...)
    {
        printf("d3d11 hook install failed\n");
    }

    if (!Menu::Initialize(render->detail->window, render->detail->device, render->detail->device_context))
    {
        printf("failed to initialize menu\n");
        printf("\nPress ENTER to exit...\n");
        return 1;
    }

    auto invalidate_game_state = []()
    {
        game::datamodel = rbx::instance_t{};
        game::visengine = rbx::visualengine_t{};
        game::workspace = rbx::instance_t{};
        game::players = rbx::instance_t{};
        game::local_player = rbx::instance_t{};
        game::local_character = rbx::instance_t{};
        game::camera = 0;
        game::roblox_window = nullptr;
    };

    auto cleanup_for_disconnect = [&]()
    {
        invalidate_game_state();
        cache::publish_snapshot(std::make_shared<cache::snapshot_t>());

        raycast_silent::ensure(false);

        aimbot::player = cache::entity_t{};
        aimbot::sticky_target = cache::entity_t{};
        aimbot::last_target = cache::entity_t{};
        {
            std::lock_guard<std::mutex> lock(aimbot::previous_positions_mtx);
            aimbot::previous_positions.clear();
        }

        silentaim::state = {};
        rage::clear_tracers();

        if (g_avatar_manager)
            g_avatar_manager->clearCache();

        meshparser::clear_caches();

        game::is_phantom_forces = false;
        settings::globals::is_game_active = false;
        render->running = false;

        AutoRescan::needsRescan.store(true);
        AutoRescan::forceRescan.store(true);
    };

    auto pump_idle_frame = [&]()
    {
        render->start_render();
        render->end_render();
    };

    while (true)
    {
        set_status("Waiting for Roblox to initialize...");
        HWND game_window = nullptr;
        while (find_game_window_pid(&game_window) == 0)
        {
            pump_idle_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        game::roblox_window = game_window;

        DWORD owner_pid = 0;
        if (!game_window || !GetWindowThreadProcessId(game_window, &owner_pid) || owner_pid == 0)
        {
            teardown();
            continue;
        }

        if (!process_image_is(owner_pid, BINARY_NAME))
        {
            teardown();
            continue;
        }

        if (!memory->attach_to_pid(owner_pid))
        {
            pump_idle_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        g_session_dead.store(false);
        g_bound_window.store(game_window);
        g_bound_pid.store(owner_pid);

        bool module_ready = false;
        while (!module_ready)
        {
            if (!game_session_alive(game_window, owner_pid))
                break;

            if (memory->find_module_address(BINARY_NAME))
            {
                module_ready = true;
                break;
            }

            pump_idle_frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        if (!module_ready)
        {
            teardown();
            continue;
        }

        set_status("Waiting for game to initialize...");
        bool loaded = false;
        bool offset_warning_shown = false;
        {
            autooffset::run();

            const auto module = memory->get_module_address();
            const auto phase3_start = std::chrono::steady_clock::now();

            while (!loaded)
            {
                if (!attach_owner_alive() || !game_session_alive(game_window, owner_pid))
                    break;

                const std::uint64_t fake_datamodel = memory->read<std::uint64_t>(module + Offsets::FakeDataModel::Pointer);
                if (fake_datamodel != 0)
                {
                    const std::uint64_t real_dm = memory->read<std::uint64_t>(fake_datamodel + Offsets::FakeDataModel::RealDataModel);
                    game::datamodel = rbx::instance_t(real_dm);

                    if (game::datamodel.address != 0)
                    {
                        game::players = game::datamodel.find_first_child_by_class("Players");
                        if (game::players.address != 0)
                        {
                            game::local_player = memory->read<rbx::instance_t>(game::players.address + Offsets::Player::LocalPlayer);
                            if (game::local_player.address != 0)
                            {
                                loaded = true;
                                break;
                            }
                        }
                    }
                }

                if (!offset_warning_shown &&
                    std::chrono::steady_clock::now() - phase3_start > std::chrono::seconds(10))
                {
                    offset_warning_shown = true;
                }

                pump_idle_frame();
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        }

        if (!loaded)
        {
            teardown();
            continue;
        }

        game::visengine = { memory->read<std::uint64_t>(memory->get_module_address() + Offsets::VisualEngine::Pointer) };

        g_game_module_base.store(memory->get_module_address());
        g_bound_datamodel.store(game::datamodel.address);

        set_status("Game loaded");
        settings::globals::is_game_active = true;

        ForceRescan();

        auto last_check = std::chrono::steady_clock::now();
        while (true)
        {
            if (g_request_unload.load(std::memory_order_acquire))
            {
                raycast_silent::ensure(false);
                cleanup_for_disconnect();
                render->running = false;
                break;
            }

            if (g_session_dead.load(std::memory_order_acquire))
            {
                set_status("Roblox closed - waiting to reopen...");
                cleanup_for_disconnect();
                break;
            }

            if (std::chrono::steady_clock::now() - last_check > std::chrono::milliseconds(500))
            {
                last_check = std::chrono::steady_clock::now();

                if (!attach_owner_alive() || !game_session_alive(game::roblox_window, memory->get_process_id()))
                {
                    set_status("Roblox closed - waiting to reopen...");
                    cleanup_for_disconnect();
                    break;
                }
            }

            render->start_render();

            if (!should_render_ui())
            {
                render->end_render();
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            bool any_visuals = settings::visuals::enable_enemies || settings::visuals::enable_client ||
                settings::visuals::view_hitbox || settings::visuals::skeleton ||
                settings::visuals::offscreen_arrows || settings::visuals::item_esp ||
                settings::visuals::npc_esp || settings::visuals::radar_enabled ||
                settings::aimbot::draw_fov || settings::aimbot::enabled ||
                settings::silentaim::draw_fov || settings::silentaim::enabled ||
                settings::silentaim::draw_target_dot || settings::silentaim::draw_snap_line ||
                settings::visuals::target_warning_icon || settings::rage::hit_tracers ||
                render->running;

            if (any_visuals)
            {
                render->render_visuals();
            }

            if (render->running)
            {
                render->render_menu();
            }

            render->end_render();

            static auto last_frame = std::chrono::steady_clock::now();
            const auto frame_target = std::chrono::microseconds(7000);
            const auto elapsed = std::chrono::steady_clock::now() - last_frame;
            if (elapsed < frame_target)
                std::this_thread::sleep_for(frame_target - elapsed);
            last_frame = std::chrono::steady_clock::now();
        }

        set_status("Waiting for Roblox...");
        teardown();
        ForceRescan();

        if (g_request_unload.load(std::memory_order_acquire))
        {
            return 0;
        }
    }

    return 0;
}
