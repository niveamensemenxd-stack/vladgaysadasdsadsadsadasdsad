#include "bladeball.h"

#include <settings.h>
#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <Offsets/Offsets.hpp>
#include <memory/memory.h>
#include <gamesupport/gamesupport.h>
#include <imgui/imgui.h>

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace bladeball
{
    struct cached_pointer_t
    {
        std::uint64_t address{ 0 };
        std::uint64_t owning_workspace{ 0 };
    };
    static cached_pointer_t s_balls_folder;

    static rbx::instance_t resolve_balls_folder()
    {
        const std::uint64_t ws_addr = game::workspace.address;
        if (!ws_addr) { s_balls_folder = {}; return {}; }

        if (s_balls_folder.address && s_balls_folder.owning_workspace == ws_addr)
        {
            std::uint64_t parent = memory->read<std::uint64_t>(s_balls_folder.address + Offsets::Instance::Parent);
            if (parent == ws_addr)
                return rbx::instance_t{ s_balls_folder.address };
        }

        rbx::instance_t bf = game::workspace.find_first_child("Balls");
        s_balls_folder.address = bf.address;
        s_balls_folder.owning_workspace = ws_addr;
        return bf;
    }

    static std::vector<rbx::instance_t> get_balls()
    {
        std::vector<rbx::instance_t> out;
        if (!memory->attached.load(std::memory_order_acquire)) return out;

        rbx::instance_t bf = resolve_balls_folder();
        if (bf.address)
        {
            out = bf.get_children();
            if (!out.empty()) return out;
        }

        if (!game::workspace.address) return out;
        for (auto& ch : game::workspace.get_children())
        {
            if (!ch.address) continue;
            std::string nm = ch.get_name();
            if (nm.empty()) continue;
            if (!std::all_of(nm.begin(), nm.end(), [](unsigned char c) { return std::isdigit(c); }))
                continue;
            char* endp = nullptr;
            long n = std::strtol(nm.c_str(), &endp, 10);
            if (endp && *endp == '\0' && n >= 1 && n <= 999999)
                out.push_back(ch);
        }
        return out;
    }

    struct local_state_t
    {
        std::uint64_t player_addr{ 0 };
        std::uint64_t char_addr{ 0 };
        std::uint64_t hrp_addr{ 0 };
        std::uint64_t hrp_prim{ 0 };
        math::vector3 pos{};
        bool valid{ false };
    };

    static local_state_t read_local_state()
    {
        local_state_t st;
        if (!memory->attached.load(std::memory_order_acquire)) return st;
        if (!game::players.address) return st;

        st.player_addr = memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer);
        if (!st.player_addr) return st;

        rbx::player_t p{ st.player_addr };
        st.char_addr = p.get_model_instance().address;
        if (!st.char_addr) return st;

        rbx::instance_t character{ st.char_addr };
        for (auto& c : character.get_children())
        {
            if (!c.address) continue;
            std::string nm = c.get_name();
            if (nm == "HumanoidRootPart") { st.hrp_addr = c.address; break; }
        }
        if (!st.hrp_addr) return st;

        st.hrp_prim = memory->read<std::uint64_t>(st.hrp_addr + Offsets::BasePart::Primitive);
        if (!st.hrp_prim) return st;

        st.pos = memory->read<math::vector3>(st.hrp_prim + Offsets::Primitive::Position);
        st.valid = (st.pos.x != 0.f || st.pos.y != 0.f || st.pos.z != 0.f);
        return st;
    }

    static std::uint64_t s_last_char_addr = 0;
    static std::uint64_t s_last_hrp_addr = 0;
    static std::uint64_t s_last_hrp_prim = 0;

    static local_state_t read_local_state_cached()
    {
        local_state_t st;
        if (!memory->attached.load(std::memory_order_acquire)) return st;
        if (!game::players.address) return st;

        st.player_addr = memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer);
        if (!st.player_addr) return st;

        rbx::player_t p{ st.player_addr };
        st.char_addr = p.get_model_instance().address;
        if (!st.char_addr) return st;

        if (st.char_addr != s_last_char_addr)
        {
            s_last_char_addr = st.char_addr;
            s_last_hrp_addr = 0;
            s_last_hrp_prim = 0;
        }

        if (!s_last_hrp_addr)
        {
            rbx::instance_t character{ st.char_addr };
            for (auto& c : character.get_children())
            {
                if (!c.address) continue;
                if (c.get_name() == "HumanoidRootPart")
                {
                    s_last_hrp_addr = c.address;
                    s_last_hrp_prim = memory->read<std::uint64_t>(c.address + Offsets::BasePart::Primitive);
                    break;
                }
            }
        }

        if (!s_last_hrp_prim) return st;

        st.hrp_addr = s_last_hrp_addr;
        st.hrp_prim = s_last_hrp_prim;
        st.pos      = memory->read<math::vector3>(st.hrp_prim + Offsets::Primitive::Position);
        st.valid    = (st.pos.x != 0.f || st.pos.y != 0.f || st.pos.z != 0.f);
        return st;
    }

    static void do_click()
    {
        INPUT i[2] = {};
        i[0].type = INPUT_MOUSE;
        i[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        i[1].type = INPUT_MOUSE;
        i[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, i, sizeof(INPUT));
    }

    static void press_key(std::uint16_t vk, DWORD hold_ms = 25)
    {
        if (!vk) return;
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = vk;
        i.ki.dwFlags = 0;
        SendInput(1, &i, sizeof(INPUT));
        std::this_thread::sleep_for(std::chrono::milliseconds(hold_ms));
        i.ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(1, &i, sizeof(INPUT));
    }

    static void press_space()   { press_key(VK_SPACE, 40); }

    constexpr float kHitRadius = 4.5f;

    constexpr float kMaxHorizon = 3.0f;

    constexpr int   kParryCooldownMs = 130;

    constexpr int   kEvadeCooldownMs   = 700;
    constexpr int   kAbilityCooldownMs = 350;

    struct ball_track_t
    {
        math::vector3 last_pos{};
        math::vector3 last_vel{};

        math::vector3 vel_dir_5_frames_ago{};
        int  frame_counter{ 0 };
        std::chrono::steady_clock::time_point last_time{};
        std::chrono::steady_clock::time_point last_seen{};
    };
    static std::unordered_map<std::uint64_t, ball_track_t> s_ball_tracks;

    static void gc_ball_tracks(std::chrono::steady_clock::time_point now)
    {
        for (auto it = s_ball_tracks.begin(); it != s_ball_tracks.end();)
        {
            auto age = std::chrono::duration_cast<std::chrono::seconds>(now - it->second.last_seen).count();
            if (age > 2) it = s_ball_tracks.erase(it);
            else ++it;
        }
    }

    struct ball_info_t
    {
        std::uint64_t addr{ 0 };
        math::vector3 pos{};
        math::vector3 vel{};
        math::vector3 vel_dir{};
        float dist{ 0.f };
        float tth{ -1.f };
        float speed{ 0.f };
        float curve_deg{ 0.f };
        float aim_offset_deg{ 0.f };
        bool  targeting_us{ false };
        bool  converging{ false };
    };

    static bool ball_color_is_red(std::uint64_t ball_addr)
    {
        math::vector3 c = memory->read<math::vector3>(ball_addr + Offsets::BasePart::Color3);
        return c.x > 0.5f && c.y < 0.2f && c.z < 0.2f;
    }

    static bool ball_targets_us(rbx::instance_t& ball, std::uint64_t char_addr, std::uint64_t player_addr)
    {
        if (ball_color_is_red(ball.address)) return true;

        auto tgt = ball.find_first_child("Target");
        if (!tgt.address) return false;
        std::uint64_t ref = memory->read<std::uint64_t>(tgt.address + Offsets::Misc::Value);
        if (!ref) return false;
        return (ref == char_addr) || (ref == player_addr);
    }

    static math::vector3 read_ball_velocity(std::uint64_t prim_addr,
                                            const math::vector3& pos,
                                            std::uint64_t ball_addr,
                                            std::chrono::steady_clock::time_point now,
                                            ball_track_t& track)
    {
        math::vector3 raw{};
        if (prim_addr)
            raw = memory->read<math::vector3>(prim_addr + Offsets::Primitive::AssemblyLinearVelocity);

        math::vector3 diff{};
        if (track.frame_counter > 0)
        {
            float dt = std::chrono::duration<float>(now - track.last_time).count();
            if (dt > 0.0005f && dt < 0.2f)
                diff = (pos - track.last_pos) * (1.f / dt);
        }

        math::vector3 vel = (raw.length() >= 0.5f) ? raw : diff;

        if ((track.frame_counter % 5) == 0 && vel.length() > 0.001f)
            track.vel_dir_5_frames_ago = vel * (1.f / vel.length());

        track.last_pos = pos;
        track.last_vel = vel;
        track.last_time = now;
        track.last_seen = now;
        track.frame_counter++;

        return vel;
    }

    static float compute_tth(const math::vector3& bpos,
                             const math::vector3& vel,
                             const math::vector3& ppos)
    {
        math::vector3 rel = bpos - ppos;
        float a = vel.length_sq();
        if (a < 0.0001f) return -1.f;

        float bdot = rel.dot(vel);
        float c    = rel.length_sq() - kHitRadius * kHitRadius;
        float disc = bdot * bdot - a * c;
        if (disc < 0.f) return -1.f;

        float sq = std::sqrt(disc);
        float t0 = (-bdot - sq) / a;
        float t1 = (-bdot + sq) / a;

        float t = -1.f;
        if (t0 >= 0.f && t1 >= 0.f) t = (std::min)(t0, t1);
        else if (t0 >= 0.f) t = t0;
        else if (t1 >= 0.f) t = t1;

        return (t >= 0.f && t <= kMaxHorizon) ? t : -1.f;
    }

    static ball_info_t analyze_ball(const math::vector3& ppos,
                                    rbx::instance_t& b,
                                    std::chrono::steady_clock::time_point now)
    {
        ball_info_t info;
        info.addr = b.address;

        rbx::primitive_t prim = rbx::part_t{ b.address }.get_primitive();
        math::vector3 bpos = prim.get_position();
        if (!bpos.x && !bpos.y && !bpos.z) { info.addr = 0; return info; }

        ball_track_t& track = s_ball_tracks[b.address];
        math::vector3 vel = read_ball_velocity(prim.address, bpos, b.address, now, track);

        info.pos    = bpos;
        info.vel    = vel;
        info.speed  = vel.length();
        info.vel_dir = (info.speed > 0.001f) ? vel * (1.f / info.speed) : math::vector3{};

        math::vector3 rel = bpos - ppos;
        info.dist = rel.length();

        math::vector3 to_player = (info.dist > 0.001f) ? (rel * (-1.f / info.dist)) : math::vector3{};
        if (info.vel_dir.length_sq() > 0.001f && to_player.length_sq() > 0.001f)
        {
            float c = (std::max)(-1.f, (std::min)(1.f, info.vel_dir.dot(to_player)));
            info.aim_offset_deg = std::acos(c) * 57.2957795131f;
        }

        if (track.vel_dir_5_frames_ago.length_sq() > 0.001f && info.vel_dir.length_sq() > 0.001f)
        {
            float c = (std::max)(-1.f, (std::min)(1.f, info.vel_dir.dot(track.vel_dir_5_frames_ago)));
            info.curve_deg = std::acos(c) * 57.2957795131f;
        }

        info.tth = compute_tth(bpos, vel, ppos);
        info.converging = (info.tth >= 0.f) || (info.dist <= kHitRadius);
        return info;
    }

    static bool is_curveball(const ball_info_t& info)
    {
        if (!settings::bladeball::anti_curve) return false;

        if (info.dist < 5.0f) return false;

        if (info.speed < 20.0f) return false;

        float th = settings::bladeball::anti_curve_deg;
        return info.aim_offset_deg > th || info.curve_deg > th;
    }

    struct scan_result_t
    {
        ball_info_t threat;
        ball_info_t panic;
        ball_info_t closest;
    };

    static scan_result_t scan_all(const math::vector3& ppos,
                                  std::uint64_t char_addr,
                                  std::uint64_t player_addr,
                                  std::chrono::steady_clock::time_point now)
    {
        scan_result_t r;
        float panic = settings::bladeball::panic_distance;

        for (auto& b : get_balls())
        {
            if (!b.address) continue;
            ball_info_t inf = analyze_ball(ppos, b, now);
            if (inf.addr == 0) continue;

            inf.targeting_us = ball_targets_us(b, char_addr, player_addr);

            if (r.closest.addr == 0 || inf.dist < r.closest.dist)
                r.closest = inf;

            if (inf.dist <= panic)
            {
                if (r.panic.addr == 0 || inf.dist < r.panic.dist)
                    r.panic = inf;
            }

            if (!inf.converging) continue;
            if (!inf.targeting_us && inf.dist > panic * 1.5f) continue;
            if (r.threat.addr == 0 || (inf.tth >= 0.f &&
                (r.threat.tth < 0.f || inf.tth < r.threat.tth)))
                r.threat = inf;
        }
        return r;
    }

    static std::uint64_t s_last_parried_ball = 0;
    static auto s_last_parry   = std::chrono::steady_clock::now();
    static auto s_last_evade   = std::chrono::steady_clock::now();
    static auto s_last_ability = std::chrono::steady_clock::now();

    static bool can_parry_now(std::chrono::steady_clock::time_point now)
    {
        auto since = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last_parry).count();
        return since >= kParryCooldownMs;
    }

    static void fire_parry(std::chrono::steady_clock::time_point now,
                           std::uint64_t ball_addr,
                           const char* reason,
                           const ball_info_t& info)
    {
        s_last_parry = now;
        s_last_parried_ball = ball_addr;
        do_click();
        if (settings::bladeball::debug_output)
            printf("[bladeball] parry (%s) tth=%.0fms dist=%.1f speed=%.1f aim=%.1fdeg curve=%.1fdeg\n",
                reason,
                info.tth >= 0.f ? info.tth * 1000.f : -1.f,
                info.dist, info.speed, info.aim_offset_deg, info.curve_deg);
    }

    static void reactive_tick(const scan_result_t& s, std::chrono::steady_clock::time_point now)
    {

        float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
        const ball_info_t* pick = nullptr;

        if (s.panic.addr) pick = &s.panic;
        else if (s.threat.addr && s.threat.dist <= base) pick = &s.threat;

        if (!pick) return;
        if (!can_parry_now(now)) return;
        if (is_curveball(*pick)) return;

        fire_parry(now, pick->addr, "reactive", *pick);
    }

    static void predictive_tick(const scan_result_t& s, std::chrono::steady_clock::time_point now)
    {

        if (s.panic.addr && can_parry_now(now))
        {
            fire_parry(now, s.panic.addr, "panic", s.panic);
            return;
        }

        if (!s.threat.addr || s.threat.tth < 0.f) { s_last_parried_ball = 0; return; }
        if (s.threat.addr == s_last_parried_ball) return;

        float lead = settings::bladeball::parry_lead_ms / 1000.f;
        if (settings::bladeball::ping_compensation)
            lead += settings::bladeball::ping_estimate / 2000.f;

        if (s.threat.tth > lead) return;
        if (!can_parry_now(now)) return;
        if (is_curveball(s.threat)) return;

        fire_parry(now, s.threat.addr, "predictive", s.threat);
    }

    static float dynamic_threshold(float ball_speed_toward_player)
    {
        constexpr float BASE     = 0.20f;
        constexpr float SCALE_FAST = 0.050f;
        constexpr float SCALE_SLOW = 0.100f;
        if (ball_speed_toward_player > 60.f)
            return (std::max)(0.20f, BASE - ball_speed_toward_player * SCALE_FAST);
        return (std::min)(0.01f, BASE + ball_speed_toward_player * SCALE_SLOW);
    }

    static void hybrid_tick(const scan_result_t& s, std::chrono::steady_clock::time_point now)
    {

        float panic_r = settings::bladeball::panic_distance;

        if (s.panic.addr && can_parry_now(now))
        {
            fire_parry(now, s.panic.addr, "immediate", s.panic);
            return;
        }

        if (!s.threat.addr) return;

        math::vector3 rel = s.threat.pos;

        math::vector3 to_player = rel;
        (void)to_player;
        float aim_rad  = s.threat.aim_offset_deg * 0.01745329252f;
        float vel_toward = s.threat.speed * std::cos(aim_rad);
        if (vel_toward <= 0.f) return;

        float lead_studs = 0.f;
        if (settings::bladeball::parry_lead_ms > 0.f)
            lead_studs = (settings::bladeball::parry_lead_ms / 1000.f) * s.threat.speed;
        float effective_dist = (std::max)(0.f, s.threat.dist - lead_studs);
        float tth = effective_dist / vel_toward;

        float tth_budget = dynamic_threshold(vel_toward);
        if (settings::bladeball::ping_compensation)
            tth_budget += settings::bladeball::ping_estimate / 2000.f;

        if (tth > tth_budget) return;
        if (!can_parry_now(now)) return;
        if (is_curveball(s.threat)) return;

        fire_parry(now, s.threat.addr, "predictive", s.threat);
    }

    static void clash_tick(const scan_result_t& s, std::chrono::steady_clock::time_point now)
    {
        float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
        bool any_in_range = (s.threat.addr && s.threat.dist <= base) ||
                            (s.panic.addr) ||
                            (s.closest.addr && s.closest.dist <= base);
        if (!any_in_range) return;

        auto since = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last_parry).count();
        if (since < 30) return;

        s_last_parry = now;
        do_click();
    }

    static void auto_ability_tick(const ball_info_t& threat, std::chrono::steady_clock::time_point now)
    {
        if (!threat.addr || !settings::bladeball::auto_ability_key) return;
        float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
        bool ready = (threat.dist <= base * 0.5f) || (threat.tth >= 0.f && threat.tth < 0.25f);
        auto since = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last_ability).count();
        if (!ready || since < kAbilityCooldownMs) return;

        s_last_ability = now;
        press_key((std::uint16_t)settings::bladeball::auto_ability_key);
    }

    static void emergency_evade_tick(const ball_info_t& closest, std::chrono::steady_clock::time_point now)
    {
        if (!closest.addr) return;
        if (closest.dist > settings::bladeball::emergency_evade_distance) return;
        auto since = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last_evade).count();
        if (since < kEvadeCooldownMs) return;

        s_last_evade = now;
        press_space();
        if (settings::bladeball::debug_output)
            printf("[bladeball] evade dist=%.1f\n", closest.dist);
    }

    void run()
    {
        while (true)
        {
            if (!memory->attached.load(std::memory_order_acquire))
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            if (!settings::bladeball::autoparry &&
                !settings::bladeball::emergency_evade &&
                !settings::bladeball::auto_ability &&
                !settings::bladeball::clash_mode)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
                continue;
            }
            if (!game::datamodel.address || !game::workspace.address || !game::players.address)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            std::uint64_t game_id = memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::GameId);
            if (game_id != gamesupport::game_ids::BladeBall)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(150));
                continue;
            }

            local_state_t lp = read_local_state_cached();
            if (!lp.valid)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                continue;
            }

            auto now = std::chrono::steady_clock::now();
            gc_ball_tracks(now);

            scan_result_t s = scan_all(lp.pos, lp.char_addr, lp.player_addr, now);

            if (settings::bladeball::clash_mode)
            {
                clash_tick(s, now);
            }
            else if (settings::bladeball::autoparry)
            {
                switch (settings::bladeball::parry_mode)
                {
                case 0:  reactive_tick(s, now); break;
                case 1:  predictive_tick(s, now); break;
                default: hybrid_tick(s, now); break;
                }
            }

            if (settings::bladeball::auto_ability)
                auto_ability_tick(s.threat.addr ? s.threat : s.closest, now);
            if (settings::bladeball::emergency_evade)
                emergency_evade_tick(s.closest, now);

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    static void draw_text_outlined(ImDrawList* draw, ImFont* font, float font_size,
                                   ImVec2 pos, ImU32 col, const char* text)
    {
        ImFont* f = font ? font : ImGui::GetFont();
        pos.x = std::round(pos.x);
        pos.y = std::round(pos.y);

        const char* end = text + std::strlen(text);
        int len = (int)(end - text);
        if (len <= 0) return;

        ImU32 outline = IM_COL32(0, 0, 0, 255);
        static const ImVec2 offsets[8] = {
            {-1,-1},{0,-1},{1,-1},{-1,0},{1,0},{-1,1},{0,1},{1,1}
        };
        for (int i = 0; i < 8; i++)
            draw->AddText(f, font_size, ImVec2(pos.x + offsets[i].x, pos.y + offsets[i].y), outline, text, end);
        draw->AddText(f, font_size, pos, col, text, end);
    }

    void render_esp()
    {
        if (!memory->attached.load(std::memory_order_acquire)) return;
        if (!game::visengine.address) return;

        local_state_t lp = read_local_state_cached();
        if (!lp.valid) return;

        math::vector2 dims = game::visengine.get_dimensions();
        math::matrix4 vm   = game::visengine.get_viewmatrix();

        float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();

        if (settings::bladeball::draw_parry_dist)
        {
            constexpr int SEGS = 64;
            ImVec2 pts[SEGS + 1];
            int valid = 0;
            bool all = true;
            for (int i = 0; i <= SEGS; i++)
            {
                float a = (float)i / (float)SEGS * 6.28318530718f;
                math::vector3 wp{
                    lp.pos.x + base * std::cos(a),
                    lp.pos.y,
                    lp.pos.z + base * std::sin(a)
                };
                math::vector2 sp{};
                if (game::visengine.world_to_screen(wp, sp, dims, vm))
                    pts[valid++] = { sp.x, sp.y };
                else
                    all = false;
            }
            if (valid > 1)
            {
                ImU32 col = IM_COL32(
                    (int)(settings::bladeball::parry_dist_color[0] * 255.f),
                    (int)(settings::bladeball::parry_dist_color[1] * 255.f),
                    (int)(settings::bladeball::parry_dist_color[2] * 255.f),
                    (int)(settings::bladeball::parry_dist_color[3] * 255.f));
                dl->AddPolyline(pts, valid, col, all ? ImDrawFlags_Closed : ImDrawFlags_None, 1.5f);
            }
        }

        if (!settings::bladeball::esp_lines && !settings::bladeball::ball_telemetry) return;

        math::vector2 pscreen{};
        bool have_ps = game::visengine.world_to_screen(lp.pos, pscreen, dims, vm);

        ImU32 line_col = IM_COL32(
            (int)(settings::bladeball::esp_lines_color[0] * 255.f),
            (int)(settings::bladeball::esp_lines_color[1] * 255.f),
            (int)(settings::bladeball::esp_lines_color[2] * 255.f),
            (int)(settings::bladeball::esp_lines_color[3] * 255.f));

        ImU32 tel_col = IM_COL32(
            (int)(settings::bladeball::ball_telemetry_color[0] * 255.f),
            (int)(settings::bladeball::ball_telemetry_color[1] * 255.f),
            (int)(settings::bladeball::ball_telemetry_color[2] * 255.f),
            (int)(settings::bladeball::ball_telemetry_color[3] * 255.f));

        auto now = std::chrono::steady_clock::now();
        for (auto& b : get_balls())
        {
            if (!b.address) continue;
            rbx::primitive_t prim = rbx::part_t{ b.address }.get_primitive();
            math::vector3 bpos = prim.get_position();
            if (!bpos.x && !bpos.y && !bpos.z) continue;

            math::vector2 bscreen{};
            if (!game::visengine.world_to_screen(bpos, bscreen, dims, vm)) continue;

            if (settings::bladeball::esp_lines && have_ps)
                dl->AddLine({ pscreen.x, pscreen.y }, { bscreen.x, bscreen.y }, line_col, 2.f);

            if (settings::bladeball::ball_telemetry)
            {
                ball_track_t& tr = s_ball_tracks[b.address];
                math::vector3 vel = read_ball_velocity(prim.address, bpos, b.address, now, tr);
                float speed = vel.length();
                float dist = lp.pos.distance(bpos);
                float tth = compute_tth(bpos, vel, lp.pos);

                char buf[96];
                if (tth >= 0.f)
                    std::snprintf(buf, sizeof(buf), "%.0f s/s | %.1f | %.0f ms", speed, dist, tth * 1000.f);
                else
                    std::snprintf(buf, sizeof(buf), "%.0f s/s | %.1f", speed, dist);
                draw_text_outlined(dl, nullptr, 13.f, ImVec2(bscreen.x + 6.f, bscreen.y), tel_col, buf);
            }
        }
    }
}
