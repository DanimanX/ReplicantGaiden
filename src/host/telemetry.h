#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

// Live gameplay telemetry extracted from Darius Gaiden Work RAM (0x400000..0x41FFFF)
// and host controller state, used to drive the interactive 16:9 cockpit bezel.
struct GameTelemetry {
    // Live P1 controls (true = pressed)
    bool up = false, down = false, left = false, right = false;
    bool btn_shot = false, btn_bomb = false, btn_c = false, btn_v = false;
    bool btn_start = false, btn_coin = false;

    // Game & stage state
    bool in_game = false;
    int zone_index = 0;          // 0..27 (Zone A .. Z'/V')
    int stage_round = 1;         // 1..7
    float stage_progress = 0.0f; // 0.0 .. 1.0 (0% .. 100%)
    uint32_t visited_mask = 1u;  // bitmask of visited zones (bit 0 = Zone A)
    int path_zones[7] = {0, -1, -1, -1, -1, -1, -1};

    // Player 1 ship status & power-ups (from PlayerState @ 0x41B190)
    int lives = 3;
    int shield_hp = 0;
    int invuln_timer = 0;
    int shot_level = 0;          // +0x54: Missile -> Laser -> Wave
    int bomb_level = 0;          // +0x56: Bomb gauge
    int arm_level = 0;           // +0x58: Arm/Shield tier (<5 Green, <10 Silver, 10+ Gold)
    int bh_bombs = 0;            // +0x62: Black Hole Bombs
    uint32_t score = 0;

    // Active boss state (scanned from obj_pool groups 3 & 4)
    bool boss_active = false;
    int boss_hp = 0;
    int boss_max_hp = 0;
    float boss_hp_pct = 0.0f;    // 0.0 .. 1.0
    int boss_hit_flash = 0;      // frames remaining for hit-flash animation
    int boss_defeat_flash = 0;   // frames remaining for "DESTROYED" animation

    // Internal tracking state across frames
    int prev_zone_ = -1;
    int prev_boss_hp_ = 0;
    uint32_t scroll_start_ = 0;
    bool scroll_primed_ = false;

    static inline uint16_t rd16(const uint8_t* wram, uint32_t off) {
        return (uint16_t)((uint16_t)wram[off] << 8 | wram[off + 1]);
    }
    static inline uint32_t rd32(const uint8_t* wram, uint32_t off) {
        return ((uint32_t)wram[off] << 24) | ((uint32_t)wram[off + 1] << 16)
             | ((uint32_t)wram[off + 2] << 8) | (uint32_t)wram[off + 3];
    }

    // Darius Gaiden 28-zone names (Stage 1..7 pyramid: 1+2+3+4+5+6+7 = 28 zones)
    static const char* zone_name(int idx) {
        static const char* const kNames[28] = {
            "A",
            "B", "C",
            "D", "E", "F",
            "G", "H", "I", "J",
            "K", "L", "M", "N", "O",
            "P", "Q", "R", "S", "T", "U",
            "V", "W", "X", "Y", "Z", "Z'", "V'"
        };
        if (idx < 0 || idx >= 28) return "A";
        return kNames[idx];
    }

    static int zone_to_round(int idx) {
        if (idx <= 0) return 1;
        if (idx <= 2) return 2;
        if (idx <= 5) return 3;
        if (idx <= 9) return 4;
        if (idx <= 14) return 5;
        if (idx <= 20) return 6;
        return 7;
    }

    // Update controls from active-low hardware input registers
    void update_inputs(uint16_t in0, uint16_t in1, uint8_t coin_pins) {
        up        = (in1 & (1u << 0)) == 0;
        down      = (in1 & (1u << 1)) == 0;
        left      = (in1 & (1u << 2)) == 0;
        right     = (in1 & (1u << 3)) == 0;
        btn_shot  = (in0 & (1u << 0)) == 0;
        btn_bomb  = (in0 & (1u << 1)) == 0;
        btn_c     = (in0 & (1u << 2)) == 0;
        btn_v     = (in0 & (1u << 3)) == 0;
        btn_start = (in0 & (1u << 12)) == 0;
        btn_coin  = (coin_pins & 0x10u) == 0;
    }

    // Sample Darius Gaiden Work RAM (0x20000 bytes, base 0x400000)
    void sample_wram(const uint8_t* wram) {
        if (!wram) return;

        // Player 1 state at 0x41B190 (offset 0x1B190)
        constexpr uint32_t P1 = 0x1B190u;
        const int16_t p1_lives = (int16_t)rd16(wram, P1 + 0x4Cu);
        const uint8_t game_flags = wram[0x06BB5u];
        in_game = (p1_lives >= 0) && ((game_flags & 0x01u) == 0);

        if (in_game) {
            lives        = std::clamp((int)p1_lives, 0, 9);
            shield_hp    = std::clamp((int)(int16_t)rd16(wram, P1 + 0x4Eu), 0, 20);
            invuln_timer = std::max(0, (int)(int16_t)rd16(wram, P1 + 0x50u));
            shot_level   = std::clamp((int)rd16(wram, P1 + 0x54u), 0, 24);
            bomb_level   = std::clamp((int)rd16(wram, P1 + 0x56u), 0, 15);
            arm_level    = std::clamp((int)rd16(wram, P1 + 0x58u), 0, 20);
            bh_bombs     = std::clamp((int)(int16_t)rd16(wram, P1 + 0x62u), 0, 9);
            score        = rd32(wram, P1 + 0x48u);
        } else {
            lives = 0; shield_hp = 0; invuln_timer = 0;
            shot_level = 0; bomb_level = 0; arm_level = 0; bh_bombs = 0;
        }

        // Stage / Zone index at 0x40B2DC, round at 0x40B2DE
        int z = (int)rd16(wram, 0x0B2DCu);
        if (z < 0 || z >= 28) z = 0;
        zone_index = z;
        int r = (int)rd16(wram, 0x0B2DEu);
        stage_round = (r >= 1 && r <= 7) ? r : zone_to_round(z);

        // Track branching path history
        if (z != prev_zone_) {
            if (z == 0 || !in_game) {
                visited_mask = (1u << (unsigned)z);
                for (int i = 0; i < 7; ++i) path_zones[i] = -1;
                path_zones[0] = z;
            } else {
                visited_mask |= (1u << (unsigned)z);
                int ridx = std::clamp(zone_to_round(z) - 1, 0, 6);
                path_zones[ridx] = z;
            }
            prev_zone_ = z;
            boss_max_hp = 0;
            prev_boss_hp_ = 0;
            boss_active = false;
            boss_defeat_flash = 0;
            scroll_primed_ = false;
        }

        // Stage scroll progress from tl_scroll_pos @ 0x40B30C (16.16 fixed point)
        uint32_t scroll_int = rd32(wram, 0x0B30Cu) >> 16;
        if (!scroll_primed_) {
            scroll_start_ = scroll_int;
            scroll_primed_ = true;
        }
        uint32_t delta = (scroll_int >= scroll_start_) ? (scroll_int - scroll_start_) : scroll_int;
        // Typical Darius Gaiden stage scroll span before boss is ~0x1600 pixels
        float pct = (float)delta / 5632.0f;
        stage_progress = std::clamp(pct, 0.0f, 1.0f);

        // Scan object pool groups 3 & 4 for active boss entity (0x410000 alloc bitmap, 0x410060 pool)
        int best_hp = 0;
        for (int g = 3; g <= 4; ++g) {
            uint32_t free_mask = rd32(wram, 0x10000u + (uint32_t)g * 4u);
            uint32_t alive_mask = ~free_mask;
            if (!alive_mask) continue;
            for (int s = 0; s < 32; ++s) {
                if ((alive_mask & (1u << (unsigned)s)) == 0) continue;
                uint32_t obj = 0x10060u + (uint32_t)g * 0xD80u + (uint32_t)s * 0x6Cu;
                if (obj + 0x38u > 0x20000u) continue;
                int32_t hp_fix = (int32_t)rd32(wram, obj + 0x24u);
                int hp_int = hp_fix >> 16;
                // Boss cores have high HP (typically 40..2500); filter out small projectiles/parts
                if (hp_int >= 12 && hp_int < 10000) {
                    if (hp_int > best_hp) best_hp = hp_int;
                }
            }
        }

        if (boss_hit_flash > 0) boss_hit_flash--;
        if (boss_defeat_flash > 0) boss_defeat_flash--;

        if (best_hp > 0) {
            boss_active = true;
            boss_hp = best_hp;
            if (best_hp > boss_max_hp) boss_max_hp = best_hp;
            if (prev_boss_hp_ > 0 && best_hp < prev_boss_hp_) {
                boss_hit_flash = 8;
            }
            prev_boss_hp_ = best_hp;
            boss_hp_pct = boss_max_hp > 0 ? std::clamp((float)boss_hp / (float)boss_max_hp, 0.0f, 1.0f) : 1.0f;
            stage_progress = 1.0f; // Stage reached boss
        } else {
            if (boss_active && prev_boss_hp_ > 0) {
                boss_defeat_flash = 90;
            }
            boss_active = false;
            boss_hp = 0;
            boss_hp_pct = 0.0f;
            prev_boss_hp_ = 0;
        }
    }
};
