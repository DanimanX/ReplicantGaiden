#pragma once
#include "sdl_compat.h"
#include "telemetry.h"
#include "boss_assets.h"
#include <cstdint>
#include <vector>

struct BezelConfig {
    bool enabled = true;
    bool anim_controls = true;
    bool boss_minimap = true;
    int scanlines = 0; // 0 = Off, 1 = Subtle, 2 = Strong
};

// Interactive 16:9 cyberpunk cockpit bezel inspired by Darius Gaiden arcade cabinets.
// Maximizes the central 4:3 game viewport vertically (~94% of screen height) while
// rendering live animated controls, stage/zone 7-segment display, ship health & power-ups,
// Silver Hawk wireframe (left cyan panel) and branching zone minimap, radar stage %,
// boss HP bar, and animated per-boss miniature portraits (right red panel).
class BezelRenderer {
public:
    BezelRenderer() = default;
    ~BezelRenderer();

    BezelRenderer(const BezelRenderer&) = delete;
    BezelRenderer& operator=(const BezelRenderer&) = delete;

    // Returns true if the bezel is enabled AND the output window is wide enough (>= 1.48 aspect).
    bool is_active(int out_w, int out_h, const BezelConfig& cfg) const;

    // Computes the maximized central 4:3 game rectangle in output pixel coordinates.
    SDL_FRect compute_game_rect(int out_w, int out_h, const BezelConfig& cfg) const;

    // Draws the bezel frame, left/right animated panels, and optional scanlines over the game area.
    // Call AFTER drawing the game texture into `game_rect` (the bezel center is transparent).
    void render(SDL_Renderer* ren, int out_w, int out_h,
                const SDL_FRect& game_rect,
                const GameTelemetry& tel,
                const BezelConfig& cfg,
                float time_s);

    void release();

private:
    static constexpr int kChassisW = 1280;
    static constexpr int kChassisH = 720;
    static constexpr int kBossW = 224;
    static constexpr int kBossH = 148;

    SDL_Texture* chassis_tex_ = nullptr;
    SDL_Texture* boss_tex_ = nullptr;
    std::vector<uint32_t> boss_px_;
    float last_boss_update_ = -1.0f;

    void ensure_textures(SDL_Renderer* ren);
    void bake_chassis(std::vector<uint32_t>& px, int w, int h) const;

    // Helper drawing routines (virtual 1920x1080 coordinates mapped to output size)
    void draw_left_panel(SDL_Renderer* ren, float sx, float sy, float lx, float lw, float top_y, float bot_y,
                         const GameTelemetry& tel, const BezelConfig& cfg, float time_s);
    void draw_right_panel(SDL_Renderer* ren, float sx, float sy, float rx, float rw, float top_y, float bot_y,
                          const GameTelemetry& tel, const BezelConfig& cfg, float time_s);
    void draw_7seg_char(SDL_Renderer* ren, float x, float y, float w, float h, char ch,
                        uint8_t r, uint8_t g, uint8_t b) const;
    void draw_silver_hawk(SDL_Renderer* ren, float cx, float cy, float scale,
                          const GameTelemetry& tel, float time_s) const;
    void draw_branch_minimap(SDL_Renderer* ren, float x, float y, float w, float h,
                             const GameTelemetry& tel, float time_s) const;
    void draw_radar_and_boss_hp(SDL_Renderer* ren, float x, float y, float w, float h,
                                const GameTelemetry& tel, float time_s) const;
};
