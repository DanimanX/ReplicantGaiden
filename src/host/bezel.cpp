#include "bezel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static constexpr float kPi = 3.14159265358979323846f;

BezelRenderer::~BezelRenderer() {
    release();
}

void BezelRenderer::release() {
    if (chassis_tex_) { SDL_DestroyTexture(chassis_tex_); chassis_tex_ = nullptr; }
    if (boss_tex_)    { SDL_DestroyTexture(boss_tex_);    boss_tex_ = nullptr; }
}

bool BezelRenderer::is_active(int out_w, int out_h, const BezelConfig& cfg) const {
    if (!cfg.enabled || out_w <= 0 || out_h <= 0) return false;
    return ((float)out_w / (float)out_h) >= 1.48f;
}

SDL_FRect BezelRenderer::compute_game_rect(int out_w, int out_h, const BezelConfig& cfg) const {
    if (!is_active(out_w, out_h, cfg)) {
        return SDL_FRect{0, 0, (float)out_w, (float)out_h};
    }
    // Maximize the central 4:3 square vertically (~94% of screen height) so it reaches near the top & bottom,
    // leaving thin metallic LED strips top/bottom and generous ~15% left/right side panels on 16:9!
    const float top_margin = (float)out_h * 0.030f;
    const float bot_margin = (float)out_h * 0.030f;
    float gh = (float)out_h - top_margin - bot_margin;
    float gw = gh * (4.0f / 3.0f);
    // Guarantee at least 12% side panel width on each side
    const float max_gw = (float)out_w * 0.76f;
    if (gw > max_gw) {
        gw = max_gw;
        gh = gw * (3.0f / 4.0f);
    }
    const float gx = ((float)out_w - gw) * 0.5f;
    const float gy = ((float)out_h - gh) * 0.5f;
    return SDL_FRect{ gx, gy, gw, gh };
}

static inline uint32_t pack_rgba(int r, int g, int b, int a) {
    return ((uint32_t)std::clamp(r, 0, 255) << 24)
         | ((uint32_t)std::clamp(g, 0, 255) << 16)
         | ((uint32_t)std::clamp(b, 0, 255) << 8)
         | (uint32_t)std::clamp(a, 0, 255);
}

void BezelRenderer::bake_chassis(std::vector<uint32_t>& px, int w, int h) const {
    px.assign((size_t)w * h, 0);

    // Center cutout matches compute_game_rect at 16:9
    const int top_m = (int)(h * 0.030f);
    const int bot_m = h - top_m;
    const int gh = bot_m - top_m;
    const int gw = (int)(gh * (4.0f / 3.0f));
    const int gx0 = (w - gw) / 2;
    const int gx1 = gx0 + gw;
    const int rim = 10;

    for (int y = 0; y < h; ++y) {
        const bool in_y = (y >= top_m && y < bot_m);
        const float yn = (float)y / (float)h;
        for (int x = 0; x < w; ++x) {
            // Transparent central game aperture
            if (in_y && x >= gx0 && x < gx1) {
                px[(size_t)y * w + x] = 0x00000000u;
                continue;
            }
            const float xn = (float)x / (float)w;

            // Base gunmetal dark chassis with subtle brushed horizontal texture & vignette
            int base_r = 14 + (int)(6.0f * (1.0f - std::fabs(yn - 0.5f) * 2.0f));
            int base_g = 18 + (int)(7.0f * (1.0f - std::fabs(yn - 0.5f) * 2.0f));
            int base_b = 26 + (int)(9.0f * (1.0f - std::fabs(yn - 0.5f) * 2.0f));
            if ((y & 3) == 0) { base_r -= 2; base_g -= 2; base_b -= 2; }

            // Subtle cyan ambient glow on left side, crimson ambient glow on right side
            if (xn < 0.25f) {
                float t = 1.0f - xn / 0.25f;
                base_g += (int)(12.0f * t);
                base_b += (int)(22.0f * t);
            } else if (xn > 0.75f) {
                float t = (xn - 0.75f) / 0.25f;
                base_r += (int)(22.0f * t);
                base_g += (int)(4.0f * t);
            }

            // Metallic CRT bezel rim surrounding the game aperture
            const bool near_rim = (x >= gx0 - rim && x < gx1 + rim && y >= top_m - rim && y < bot_m + rim);
            if (near_rim) {
                int dx_l = gx0 - x, dx_r = x - (gx1 - 1);
                int dy_t = top_m - y, dy_b = y - (bot_m - 1);
                int d = std::max(std::max(dx_l, dx_r), std::max(dy_t, dy_b));
                float bevel = 1.0f - (float)std::clamp(d, 0, rim) / (float)rim;
                base_r = 38 + (int)(54.0f * bevel);
                base_g = 44 + (int)(58.0f * bevel);
                base_b = 56 + (int)(64.0f * bevel);
                // Cyan accent light strip on left rim, crimson accent strip on right rim
                if (dx_l >= 1 && dx_l <= 4 && yn > 0.25f && yn < 0.75f) {
                    base_r = 20; base_g = 225; base_b = 255;
                } else if (dx_r >= 1 && dx_r <= 4 && yn > 0.25f && yn < 0.75f) {
                    base_r = 255; base_g = 48; base_b = 64;
                }
            }

            // Top & bottom diagonal glowing chevron LED bars (cyan on left half -> red on right half)
            const bool in_top_bar = (y >= 6 && y <= top_m - 6 && x >= gx0 - 20 && x <= gx1 + 20);
            const bool in_bot_bar = (y >= bot_m + 6 && y <= h - 7 && x >= gx0 - 20 && x <= gx1 + 20);
            if (in_top_bar || in_bot_bar) {
                int stripe = (x + (in_top_bar ? y : -y)) % 18;
                if (stripe < 0) stripe += 18;
                if (stripe < 9) {
                    float mix = std::clamp((xn - 0.20f) / 0.60f, 0.0f, 1.0f);
                    base_r = (int)(10.0f * (1.0f - mix) + 255.0f * mix);
                    base_g = (int)(225.0f * (1.0f - mix) + 46.0f * mix);
                    base_b = (int)(255.0f * (1.0f - mix) + 64.0f * mix);
                } else {
                    base_r = 12; base_g = 15; base_b = 22;
                }
            }

            // Outer frame edge highlight (cyan left, red right)
            if (x <= 3 || x >= w - 4 || y <= 2 || y >= h - 3) {
                if (xn < 0.5f) { base_r = 20; base_g = 155; base_b = 195; }
                else           { base_r = 205; base_g = 38;  base_b = 52;  }
            }

            px[(size_t)y * w + x] = pack_rgba(base_r, base_g, base_b, 255);
        }
    }
}

void BezelRenderer::ensure_textures(SDL_Renderer* ren) {
    if (!chassis_tex_) {
        chassis_tex_ = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, kChassisW, kChassisH);
        if (chassis_tex_) {
            std::vector<uint32_t> px;
            bake_chassis(px, kChassisW, kChassisH);
            SDL_UpdateTexture(chassis_tex_, nullptr, px.data(), kChassisW * 4);
            SDL_SetTextureBlendMode(chassis_tex_, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(chassis_tex_, SDL_SCALEMODE_LINEAR);
        }
    }
    if (!boss_tex_) {
        boss_tex_ = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, kBossW, kBossH);
        if (boss_tex_) {
            boss_px_.assign((size_t)kBossW * kBossH, 0x101018FFu);
            SDL_SetTextureScaleMode(boss_tex_, SDL_SCALEMODE_LINEAR);
        }
    }
}

namespace {

static void fill_rect(SDL_Renderer* ren, float x, float y, float w, float h,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    SDL_SetRenderDrawColor(ren, r, g, b, a);
    SDL_FRect rc{ x, y, w, h };
    SDL_RenderFillRect(ren, &rc);
}

static void draw_box(SDL_Renderer* ren, float x, float y, float w, float h,
                     uint8_t br, uint8_t bg, uint8_t bb,
                     uint8_t fr, uint8_t fg, uint8_t fb, uint8_t fa = 225) {
    fill_rect(ren, x, y, w, h, fr, fg, fb, fa);
    // Crisp glowing border (2px)
    fill_rect(ren, x, y, w, 2.0f, br, bg, bb, 235);
    fill_rect(ren, x, y + h - 2.0f, w, 2.0f, br, bg, bb, 235);
    fill_rect(ren, x, y, 2.0f, h, br, bg, bb, 235);
    fill_rect(ren, x + w - 2.0f, y, 2.0f, h, br, bg, bb, 235);
    // Corner accent ticks
    fill_rect(ren, x, y, 14.0f, 3.0f, br, bg, bb, 255);
    fill_rect(ren, x + w - 14.0f, y + h - 3.0f, 14.0f, 3.0f, br, bg, bb, 255);
}

static void draw_circle_outline(SDL_Renderer* ren, float cx, float cy, float r, int segs,
                                uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca = 255) {
    SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
    float px = cx + r, py = cy;
    for (int i = 1; i <= segs; ++i) {
        float a = (float)i * 2.0f * kPi / (float)segs;
        float nx = cx + std::cos(a) * r;
        float ny = cy + std::sin(a) * r;
        SDL_RenderLine(ren, px, py, nx, ny);
        px = nx; py = ny;
    }
}

static void fill_disc(SDL_Renderer* ren, float cx, float cy, float r,
                      uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca = 255) {
    SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
    int ir = (int)std::ceil(r);
    for (int dy = -ir; dy <= ir; ++dy) {
        float dx = std::sqrt(std::max(0.0f, r * r - (float)(dy * dy)));
        SDL_FRect row{ cx - dx, cy + (float)dy, dx * 2.0f, 1.0f };
        SDL_RenderFillRect(ren, &row);
    }
}

static void draw_text_scaled(SDL_Renderer* ren, float x, float y, float scale,
                             uint8_t r, uint8_t g, uint8_t b, const char* txt) {
    if (!txt || !*txt || scale <= 0.01f) return;
    SDL_SetRenderScale(ren, scale, scale);
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderDebugText(ren, x / scale, y / scale, txt);
    SDL_SetRenderScale(ren, 1.0f, 1.0f);
}

} // namespace

void BezelRenderer::draw_7seg_char(SDL_Renderer* ren, float x, float y, float w, float h, char ch,
                                   uint8_t r, uint8_t g, uint8_t b) const {
    // 7-segment bitmask: bit0=top, 1=tr, 2=br, 3=bot, 4=bl, 5=tl, 6=mid
    uint8_t mask = 0;
    switch (ch) {
    case '0': mask = 0x3F; break; case '1': mask = 0x06; break; case '2': mask = 0x5B; break;
    case '3': mask = 0x4F; break; case '4': mask = 0x66; break; case '5': mask = 0x6D; break;
    case '6': mask = 0x7D; break; case '7': mask = 0x07; break; case '8': mask = 0x7F; break;
    case '9': mask = 0x6F; break; case 'A': mask = 0x77; break; case 'B': mask = 0x7C; break;
    case 'C': mask = 0x39; break; case 'D': mask = 0x5E; break; case 'E': mask = 0x79; break;
    case 'F': mask = 0x71; break; case 'G': mask = 0x3D; break; case 'H': mask = 0x76; break;
    case 'I': mask = 0x06; break; case 'J': mask = 0x1E; break; case 'L': mask = 0x38; break;
    case 'N': mask = 0x54; break; case 'O': mask = 0x3F; break; case 'P': mask = 0x73; break;
    case 'Q': mask = 0x67; break; case 'R': mask = 0x50; break; case 'S': mask = 0x6D; break;
    case 'T': mask = 0x78; break; case 'U': mask = 0x3E; break; case 'V': mask = 0x3E; break;
    case 'Y': mask = 0x6E; break; case 'Z': mask = 0x5B; break; case '-': mask = 0x40; break;
    default:  mask = 0x77; break;
    }
    const float t = std::max(2.0f, w * 0.17f);
    const float mh = h * 0.5f;
    auto seg = [&](int bit, float sx, float sy, float sw, float sh) {
        if (mask & (1u << bit)) fill_rect(ren, sx, sy, sw, sh, r, g, b, 255);
        else                    fill_rect(ren, sx, sy, sw, sh, 20, 42, 52, 110);
    };
    seg(0, x + t, y, w - 2 * t, t);
    seg(1, x + w - t, y + t, t, mh - 1.5f * t);
    seg(2, x + w - t, y + mh + 0.5f * t, t, mh - 1.5f * t);
    seg(3, x + t, y + h - t, w - 2 * t, t);
    seg(4, x, y + mh + 0.5f * t, t, mh - 1.5f * t);
    seg(5, x, y + t, t, mh - 1.5f * t);
    seg(6, x + t, y + mh - 0.5f * t, w - 2 * t, t);
}

void BezelRenderer::draw_silver_hawk(SDL_Renderer* ren, float cx, float cy, float sc,
                                     const GameTelemetry& tel, float time_s) const {
    const bool hit = (tel.invuln_timer > 0 && ((tel.invuln_timer / 4) & 1));
    const uint8_t cr = hit ? 255 : 40;
    const uint8_t cg = hit ? 110 : 230;
    const uint8_t cb = hit ? 110 : 255;

    // Animated engine thruster plumes
    const float thrust = 0.8f + 0.25f * std::sin(time_s * 24.0f) + (tel.right ? 0.35f : 0.0f);
    SDL_SetRenderDrawColor(ren, 60, 220, 255, 190);
    SDL_RenderLine(ren, cx - 28 * sc, cy - 8 * sc, cx - (52 * thrust) * sc, cy - 12 * sc);
    SDL_RenderLine(ren, cx - 28 * sc, cy - 4 * sc, cx - (60 * thrust) * sc, cy - 6 * sc);
    SDL_RenderLine(ren, cx - 28 * sc, cy + 4 * sc, cx - (60 * thrust) * sc, cy + 6 * sc);
    SDL_RenderLine(ren, cx - 28 * sc, cy + 8 * sc, cx - (52 * thrust) * sc, cy + 12 * sc);

    // Silver Hawk isometric/angled wireframe schematic
    const float bob = std::sin(time_s * 2.8f) * 3.0f * sc;
    const float y = cy + bob;
    SDL_SetRenderDrawColor(ren, cr, cg, cb, 235);
    // Fuselage nose & canopy
    SDL_RenderLine(ren, cx + 48 * sc, y, cx + 10 * sc, y - 10 * sc);
    SDL_RenderLine(ren, cx + 48 * sc, y, cx + 10 * sc, y + 10 * sc);
    SDL_RenderLine(ren, cx + 10 * sc, y - 10 * sc, cx - 28 * sc, y - 12 * sc);
    SDL_RenderLine(ren, cx + 10 * sc, y + 10 * sc, cx - 28 * sc, y + 12 * sc);
    SDL_RenderLine(ren, cx - 28 * sc, y - 12 * sc, cx - 28 * sc, y + 12 * sc);
    // Swept wings
    SDL_RenderLine(ren, cx + 14 * sc, y - 10 * sc, cx - 18 * sc, y - 34 * sc);
    SDL_RenderLine(ren, cx - 18 * sc, y - 34 * sc, cx - 32 * sc, y - 28 * sc);
    SDL_RenderLine(ren, cx - 32 * sc, y - 28 * sc, cx - 20 * sc, y - 11 * sc);

    SDL_RenderLine(ren, cx + 14 * sc, y + 10 * sc, cx - 18 * sc, y + 34 * sc);
    SDL_RenderLine(ren, cx - 18 * sc, y + 34 * sc, cx - 32 * sc, y + 28 * sc);
    SDL_RenderLine(ren, cx - 32 * sc, y + 28 * sc, cx - 20 * sc, y + 11 * sc);
    // Center spine & ribs
    SDL_RenderLine(ren, cx + 46 * sc, y, cx - 28 * sc, y);
    SDL_RenderLine(ren, cx + 16 * sc, y - 8 * sc, cx + 16 * sc, y + 8 * sc);
    SDL_RenderLine(ren, cx - 4 * sc,  y - 11 * sc, cx - 4 * sc, y + 11 * sc);
    SDL_RenderLine(ren, cx - 18 * sc, y - 32 * sc, cx - 18 * sc, y + 32 * sc);

    // Shield holographic energy ring if shield is active
    if (tel.shield_hp > 0) {
        uint8_t sr = 60, sg = 255, sb = 150;
        if (tel.arm_level >= 10) { sr = 255; sg = 215; sb = 60; }      // Gold Hyper Arm
        else if (tel.arm_level >= 5) { sr = 180; sg = 235; sb = 255; } // Silver Super Arm
        float pulse = 0.96f + 0.04f * std::sin(time_s * 8.0f);
        draw_circle_outline(ren, cx + 4 * sc, y, 42.0f * sc * pulse, 28, sr, sg, sb, 210);
        draw_circle_outline(ren, cx + 4 * sc, y, 45.0f * sc * pulse, 28, sr, sg, sb, 90);
    }
}

void BezelRenderer::draw_left_panel(SDL_Renderer* ren, float sx, float sy, float lx, float lw, float top_y, float bot_y,
                                    const GameTelemetry& tel, const BezelConfig& cfg, float time_s) {
    const float pad = std::max(4.0f, 8.0f * sx);
    const float x = lx + pad;
    const float w = lw - pad * 2.0f;
    const float avail_h = bot_y - top_y;
    const float gap = std::max(5.0f, 10.0f * sy);
    const float ts = std::max(1.0f, std::floor(std::min(w / 170.0f, sy * 1.45f)));

    // ---- BOX 1 (Top ~27%): ANIMATED ARCADE STICK & BUTTONS ----
    const float h1 = avail_h * 0.27f;
    const float y1 = top_y;
    draw_box(ren, x, y1, w, h1, 0, 210, 255, 8, 16, 26, 232);
    draw_text_scaled(ren, x + 8 * sx, y1 + 6 * sy, ts, 90, 235, 255, "CTRL LINK");

    if (cfg.anim_controls) {
        // Left sub-area: 8-way joystick grid + animated stick
        const float jcx = x + w * 0.24f;
        const float jcy = y1 + h1 * 0.56f;
        const float jr  = std::min(w * 0.165f, h1 * 0.29f);

        // Directional gate grid
        draw_circle_outline(ren, jcx, jcy, jr, 20, 25, 110, 140, 180);
        SDL_SetRenderDrawColor(ren, 25, 100, 130, 140);
        SDL_RenderLine(ren, jcx - jr, jcy, jcx + jr, jcy);
        SDL_RenderLine(ren, jcx, jcy - jr, jcx, jcy + jr);
        SDL_RenderLine(ren, jcx - jr * 0.7f, jcy - jr * 0.7f, jcx + jr * 0.7f, jcy + jr * 0.7f);
        SDL_RenderLine(ren, jcx - jr * 0.7f, jcy + jr * 0.7f, jcx + jr * 0.7f, jcy - jr * 0.7f);

        // Compute joystick deflection
        float dx = (tel.right ? 1.0f : 0.0f) - (tel.left ? 1.0f : 0.0f);
        float dy = (tel.down  ? 1.0f : 0.0f) - (tel.up   ? 1.0f : 0.0f);
        const float len = std::hypot(dx, dy);
        if (len > 0.01f) { dx /= len; dy /= len; }

        // Highlight active direction pip on gate
        if (len > 0.01f) {
            fill_disc(ren, jcx + dx * jr, jcy + dy * jr, std::max(3.0f, jr * 0.16f), 0, 245, 255, 245);
        }

        // Stick shaft & glowing ball-top
        const float bx = jcx + dx * jr * 0.62f;
        const float by = jcy + dy * jr * 0.62f;
        SDL_SetRenderDrawColor(ren, 110, 225, 255, 255);
        SDL_RenderLine(ren, jcx, jcy, bx, by);
        SDL_RenderLine(ren, jcx + 1, jcy, bx + 1, by);
        const float ball_r = std::max(5.0f, jr * 0.34f);
        fill_disc(ren, bx, by, ball_r + 2.5f, 0, 220, 255, len > 0.01f ? 140 : 55);
        fill_disc(ren, bx, by, ball_r, len > 0.01f ? 110 : 35, len > 0.01f ? 250 : 180, 255, 255);
        fill_disc(ren, bx - ball_r * 0.25f, by - ball_r * 0.25f, ball_r * 0.35f, 225, 255, 255, 230);

        // Right sub-area: 6 arcade buttons lighting up live
        const float bx0 = x + w * 0.71f;
        const float br = std::min(w * 0.080f, h1 * 0.120f);
        struct BtnSpec { float ox, oy; bool on; const char* lbl; };
        const BtnSpec btns[6] = {
            { -br * 1.35f, -br * 1.15f, tel.btn_shot,  "S" },
            {  br * 1.35f, -br * 1.15f, tel.btn_bomb,  "B" },
            { -br * 1.35f,  br * 1.25f, tel.btn_c,     "C" },
            {  br * 1.35f,  br * 1.25f, tel.btn_v,     "V" },
            { -br * 1.35f,  br * 3.35f, tel.btn_start, "1P" },
            {  br * 1.35f,  br * 3.35f, tel.btn_coin,  "CN" },
        };
        for (int i = 0; i < 6; ++i) {
            const float cx = bx0 + btns[i].ox;
            const float cy = y1 + h1 * 0.44f + btns[i].oy;
            const float rad = (i >= 4) ? br * 0.72f : br;
            if (btns[i].on) {
                fill_disc(ren, cx, cy, rad * 1.45f, 0, 230, 255, 110);
                fill_disc(ren, cx, cy, rad, 130, 255, 255, 255);
            } else {
                fill_disc(ren, cx, cy, rad, 18, 42, 58, 240);
                draw_circle_outline(ren, cx, cy, rad, 16, 40, 175, 210, 220);
            }
            draw_text_scaled(ren, cx - (std::strlen(btns[i].lbl) * 4.0f * ts), cy - 4.0f * ts,
                             ts, btns[i].on ? 10 : 120, btns[i].on ? 20 : 215, btns[i].on ? 30 : 240, btns[i].lbl);
        }
    }

    // ---- BOX 2 (Middle ~40%): STAGE/ZONE 7-SEG COUNTER + SHIP HEALTH & POWER-UPS ----
    const float h2 = avail_h * 0.40f;
    const float y2 = y1 + h1 + gap;
    draw_box(ren, x, y2, w, h2, 0, 195, 245, 8, 15, 24, 232);

    // 7-Segment Stage & Zone LED Panel
    const float led_x = x + 8 * sx;
    const float led_y = y2 + 8 * sy;
    const float led_w = w - 16 * sx;
    const float led_h = h2 * 0.24f;
    draw_box(ren, led_x, led_y, led_w, led_h, 40, 120, 150, 4, 9, 14, 255);

    const float seg_h = led_h * 0.68f;
    const float seg_w = seg_h * 0.56f;
    const float seg_y = led_y + (led_h - seg_h) * 0.5f;
    draw_text_scaled(ren, led_x + 6 * sx, led_y + 4 * sy, ts, 90, 195, 220, "STG");
    draw_7seg_char(ren, led_x + led_w * 0.28f, seg_y, seg_w, seg_h, (char)('0' + std::clamp(tel.stage_round, 1, 7)), 40, 245, 255);
    draw_text_scaled(ren, led_x + led_w * 0.46f, led_y + 4 * sy, ts, 90, 195, 220, "ZN");
    const char* zname = GameTelemetry::zone_name(tel.zone_index);
    draw_7seg_char(ren, led_x + led_w * 0.66f, seg_y, seg_w, seg_h, zname[0], 0, 255, 210);
    if (zname[1] == '\'') {
        fill_rect(ren, led_x + led_w * 0.66f + seg_w + 3 * sx, seg_y, 3 * sx, seg_h * 0.3f, 0, 255, 210, 255);
    }

    // Ship Health: LIVES + SHIELD + BLACK HOLE BOMBS
    float row_y = led_y + led_h + 10 * sy;
    const float row_step = (h2 - (led_h + 18 * sy)) / 6.0f;

    char buf[48];
    std::snprintf(buf, sizeof buf, "LIVES %d  BOMB %d", tel.lives, tel.bh_bombs);
    draw_text_scaled(ren, led_x, row_y, ts, 150, 240, 255, buf);
    row_y += row_step * 0.9f;

    // Lives pips
    for (int i = 0; i < 6; ++i) {
        const float px = led_x + i * (led_w / 6.0f);
        const float pw = (led_w / 6.0f) - 4 * sx;
        if (i < tel.lives) fill_rect(ren, px, row_y, pw, row_step * 0.45f, 0, 235, 255, 255);
        else               fill_rect(ren, px, row_y, pw, row_step * 0.45f, 18, 34, 46, 200);
    }
    row_y += row_step * 0.85f;

    // Shield Health bar (color-coded by ARM tier: Green / Silver / Gold)
    auto draw_gauge = [&](const char* label, int val, int max_val, uint8_t r, uint8_t g, uint8_t b) {
        char lb[32];
        std::snprintf(lb, sizeof lb, "%s %d", label, val);
        draw_text_scaled(ren, led_x, row_y, ts, 140, 220, 240, lb);
        const float bar_x = led_x + led_w * 0.46f;
        const float bar_w = led_w * 0.54f;
        const float bar_h = std::max(5.0f, row_step * 0.46f);
        const int segs = 10;
        const int lit = max_val > 0 ? std::clamp((val * segs + max_val - 1) / max_val, 0, segs) : 0;
        const float sw = (bar_w - (float)(segs - 1) * 2.0f) / (float)segs;
        for (int i = 0; i < segs; ++i) {
            if (i < lit) fill_rect(ren, bar_x + i * (sw + 2.0f), row_y, sw, bar_h, r, g, b, 255);
            else         fill_rect(ren, bar_x + i * (sw + 2.0f), row_y, sw, bar_h, 18, 32, 44, 190);
        }
        row_y += row_step;
    };

    uint8_t ar = 50, ag = 240, ab = 135;
    if (tel.arm_level >= 10) { ar = 255; ag = 215; ab = 55; }
    else if (tel.arm_level >= 5) { ar = 170; ag = 235; ab = 255; }
    draw_gauge("SHIELD", tel.shield_hp, 12, ar, ag, ab);
    draw_gauge("SHOT",   tel.shot_level, 15, 255, 90, 90);
    draw_gauge("BOMB",   tel.bomb_level, 12, 80, 235, 110);
    draw_gauge("ARM",    tel.arm_level, 15, 70, 190, 255);

    // ---- BOX 3 (Bottom ~31%): SILVER HAWK WIREFRAME SCHEMATIC ----
    const float y3 = y2 + h2 + gap;
    const float h3 = bot_y - y3;
    draw_box(ren, x, y3, w, h3, 0, 200, 255, 6, 14, 24, 232);
    draw_text_scaled(ren, x + 8 * sx, y3 + 6 * sy, ts, 80, 225, 255, "SILVER HAWK");
    const float ship_sc = std::min(w / 148.0f, h3 / 116.0f);
    draw_silver_hawk(ren, x + w * 0.58f, y3 + h3 * 0.55f, ship_sc, tel, time_s);
}

void BezelRenderer::draw_branch_minimap(SDL_Renderer* ren, float x, float y, float w, float h,
                                        const GameTelemetry& tel, float time_s) const {
    // Darius Gaiden 28-zone pyramid: 7 columns (Stages 1..7), row r in col c (0..c)
    // Node index in 0..27: base(c) = c*(c+1)/2, idx = base(c) + r
    auto node_pos = [&](int c, int r, float& ox, float& oy) {
        const float px = x + 14.0f + (float)c * ((w - 28.0f) / 6.0f);
        const float span = (h - 26.0f);
        const float cy = y + h * 0.54f;
        const float dy = span / 7.2f;
        const float py = cy + ((float)r - (float)c * 0.5f) * dy;
        ox = px; oy = py;
    };

    // Draw branching edges first
    for (int c = 0; c < 6; ++c) {
        const int base_c = c * (c + 1) / 2;
        const int base_n = (c + 1) * (c + 2) / 2;
        for (int r = 0; r <= c; ++r) {
            const int u = base_c + r;
            float x0, y0; node_pos(c, r, x0, y0);
            for (int dr = 0; dr <= 1; ++dr) {
                const int v = base_n + r + dr;
                float x1, y1; node_pos(c + 1, r + dr, x1, y1);
                const bool both_visited = ((tel.visited_mask & (1u << u)) != 0) && ((tel.visited_mask & (1u << v)) != 0);
                const bool next_branch = (u == tel.zone_index);
                if (both_visited)      SDL_SetRenderDrawColor(ren, 255, 200, 65, 255);
                else if (next_branch)  SDL_SetRenderDrawColor(ren, 255, 70, 85, 235);
                else                   SDL_SetRenderDrawColor(ren, 105, 28, 36, 145);
                SDL_RenderLine(ren, x0, y0, x1, y1);
            }
        }
    }

    // Draw zone nodes
    const float nr = std::max(2.6f, std::min(w, h) * 0.028f);
    const float pulse = 0.7f + 0.3f * std::sin(time_s * 8.0f);
    for (int c = 0; c < 7; ++c) {
        const int base_c = c * (c + 1) / 2;
        for (int r = 0; r <= c; ++r) {
            const int idx = base_c + r;
            float nx, ny; node_pos(c, r, nx, ny);
            const bool is_cur = (idx == tel.zone_index);
            const bool visited = (tel.visited_mask & (1u << idx)) != 0;
            if (is_cur) {
                fill_disc(ren, nx, ny, nr * 1.9f, 255, 65, 75, (uint8_t)(160 * pulse));
                fill_disc(ren, nx, ny, nr * 1.15f, 255, 245, 190, 255);
            } else if (visited) {
                fill_disc(ren, nx, ny, nr, 255, 195, 55, 255);
            } else {
                fill_disc(ren, nx, ny, nr * 0.78f, 125, 34, 44, 210);
            }
        }
    }
}

void BezelRenderer::draw_radar_and_boss_hp(SDL_Renderer* ren, float x, float y, float w, float h,
                                           const GameTelemetry& tel, float time_s) const {
    const float ts = std::max(1.0f, std::floor(w / 170.0f));

    // Upper ~66%: Circular Tactical Radar + Stage Progress %
    const float rcx = x + w * 0.50f;
    const float rcy = y + h * 0.36f;
    const float rad = std::min(w * 0.34f, h * 0.28f);

    draw_circle_outline(ren, rcx, rcy, rad, 28, 220, 48, 60, 210);
    draw_circle_outline(ren, rcx, rcy, rad * 0.66f, 24, 150, 32, 42, 160);
    draw_circle_outline(ren, rcx, rcy, rad * 0.33f, 20, 120, 26, 36, 140);
    SDL_SetRenderDrawColor(ren, 140, 32, 42, 150);
    SDL_RenderLine(ren, rcx - rad, rcy, rcx + rad, rcy);
    SDL_RenderLine(ren, rcx, rcy - rad, rcx, rcy + rad);

    // Rotating radar sweep beam
    const float ang = time_s * 2.2f;
    for (int i = 0; i < 6; ++i) {
        float a = ang - (float)i * 0.08f;
        uint8_t alpha = (uint8_t)(210 - i * 32);
        SDL_SetRenderDrawColor(ren, 255, 60, 72, alpha);
        SDL_RenderLine(ren, rcx, rcy, rcx + std::cos(a) * rad, rcy + std::sin(a) * rad);
    }

    // Stage progress percentage readout overlaid cleanly below radar
    const int pct = (int)std::lrint(tel.stage_progress * 100.0f);
    char pbuf[32];
    if (tel.boss_active) std::snprintf(pbuf, sizeof pbuf, "STAGE 100%% [BOSS]");
    else                 std::snprintf(pbuf, sizeof pbuf, "STAGE PROG  %3d%%", pct);
    draw_text_scaled(ren, x + 8.0f, y + h * 0.67f, ts,
                     tel.boss_active ? 255 : 255, tel.boss_active ? 90 : 185, tel.boss_active ? 90 : 120, pbuf);

    // Stage progress thin cyan/amber bar
    const float pb_x = x + 8.0f;
    const float pb_w = w - 16.0f;
    const float pb_y = y + h * 0.76f;
    fill_rect(ren, pb_x, pb_y, pb_w, 5.0f, 38, 18, 24, 220);
    fill_rect(ren, pb_x, pb_y, pb_w * std::clamp(tel.stage_progress, 0.0f, 1.0f), 5.0f, 40, 220, 255, 255);

    // Lower ~20%: BOSS HP SEGMENTED BAR (faithful to bezel_ref.jpg!)
    const float hp_y = y + h * 0.84f;
    const float hp_h = std::max(10.0f, h * 0.11f);
    draw_box(ren, pb_x, hp_y, pb_w, hp_h, 235, 65, 50, 22, 10, 14, 245);

    const int segs = 14;
    const float inner_x = pb_x + 4.0f;
    const float inner_w = pb_w - 8.0f;
    const float sw = (inner_w - (float)(segs - 1) * 2.0f) / (float)segs;
    const float pct_hp = tel.boss_active ? tel.boss_hp_pct : 1.0f;
    const int lit = tel.boss_active
        ? std::clamp((int)std::ceil(pct_hp * (float)segs), 0, segs)
        : 0;
    for (int i = 0; i < segs; ++i) {
        const float sx0 = inner_x + (float)i * (sw + 2.0f);
        if (i < lit) {
            float t = (float)i / (float)(segs - 1);
            uint8_t rr = 255;
            uint8_t gg = (uint8_t)(45 + 175 * t);
            uint8_t bb = (uint8_t)(30 + 30 * t);
            if (tel.boss_hit_flash > 0) { rr = 255; gg = 255; bb = 255; }
            fill_rect(ren, sx0, hp_y + 3.0f, sw, hp_h - 6.0f, rr, gg, bb, 255);
        } else {
            fill_rect(ren, sx0, hp_y + 3.0f, sw, hp_h - 6.0f, 52, 20, 24, 175);
        }
    }
}

void BezelRenderer::draw_right_panel(SDL_Renderer* ren, float sx, float sy, float rx, float rw, float top_y, float bot_y,
                                     const GameTelemetry& tel, const BezelConfig& cfg, float time_s) {
    const float pad = std::max(4.0f, 8.0f * sx);
    const float x = rx + pad;
    const float w = rw - pad * 2.0f;
    const float avail_h = bot_y - top_y;
    const float gap = std::max(5.0f, 10.0f * sy);
    const float ts = std::max(1.0f, std::floor(std::min(w / 170.0f, sy * 1.45f)));

    // ---- BOX 1 (Top ~27%): ZONE TARGET + BRANCHING PATH MINIMAP ----
    const float h1 = avail_h * 0.27f;
    const float y1 = top_y;
    draw_box(ren, x, y1, w, h1, 255, 52, 68, 20, 10, 16, 232);
    char zhdr[32];
    std::snprintf(zhdr, sizeof zhdr, "ZONE TARGET: %s", GameTelemetry::zone_name(tel.zone_index));
    draw_text_scaled(ren, x + 8 * sx, y1 + 6 * sy, ts, 255, 110, 110, zhdr);
    if (cfg.boss_minimap) {
        draw_branch_minimap(ren, x + 4 * sx, y1 + 18 * sy, w - 8 * sx, h1 - 22 * sy, tel, time_s);
    }

    // ---- BOX 2 (Middle ~36%): RADAR + STAGE PROGRESS % + BOSS HP BAR ----
    const float h2 = avail_h * 0.36f;
    const float y2 = y1 + h1 + gap;
    draw_box(ren, x, y2, w, h2, 245, 58, 62, 18, 10, 15, 232);
    draw_text_scaled(ren, x + 8 * sx, y2 + 6 * sy, ts, 255, 130, 95,
                     tel.boss_active ? "WARNING: BOSS" : "TACTICAL RADAR");
    if (cfg.boss_minimap) {
        draw_radar_and_boss_hp(ren, x, y2 + 12 * sy, w, h2 - 14 * sy, tel, time_s);
    }

    // ---- BOX 3 (Bottom ~35%): ANIMATED BOSS MINIATURE PORTRAIT ----
    const float y3 = y2 + h2 + gap;
    const float h3 = bot_y - y3;
    draw_box(ren, x, y3, w, h3, 255, 44, 62, 16, 9, 14, 235);

    const BossMeta& boss = rg_boss_for_zone(tel.zone_index);
    draw_text_scaled(ren, x + 8 * sx, y3 + 6 * sy, ts, 255, 95, 105, boss.name);
    draw_text_scaled(ren, x + 8 * sx, y3 + 6 * sy + 11 * ts, ts, 195, 115, 125, boss.species);

    if (cfg.boss_minimap && boss_tex_) {
        // Update animated boss miniature at ~30 fps (smooth, ultra-low CPU cost)
        if (last_boss_update_ < 0.0f || (time_s - last_boss_update_) >= (1.0f / 30.0f) || tel.boss_hit_flash > 0) {
            last_boss_update_ = time_s;
            rg_boss_render_portrait(boss_px_.data(), kBossW, kBossH,
                                    boss.id, time_s,
                                    tel.boss_active, tel.boss_hp_pct,
                                    tel.boss_hit_flash > 0, tel.boss_defeat_flash > 0);
            SDL_UpdateTexture(boss_tex_, nullptr, boss_px_.data(), kBossW * 4);
        }
        const float px = x + 6 * sx;
        const float py = y3 + 22 * sy + 8 * ts;
        const float pw = w - 12 * sx;
        const float ph = std::max(16.0f, (y3 + h3 - 6 * sy) - py);
        SDL_FRect dst{ px, py, pw, ph };
        SDL_RenderTexture(ren, boss_tex_, nullptr, &dst);
    }
}

void BezelRenderer::render(SDL_Renderer* ren, int out_w, int out_h,
                           const SDL_FRect& game_rect,
                           const GameTelemetry& tel,
                           const BezelConfig& cfg,
                           float time_s)
{
    if (!ren) return;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    // Optional subtle CRT scanlines over the game area (works even when bezel is off!)
    if (cfg.scanlines > 0) {
        const uint8_t alpha = (cfg.scanlines == 1) ? 45 : 95;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, alpha);
        const float step = std::max(2.0f, game_rect.h / 232.0f);
        for (float sy = game_rect.y; sy < game_rect.y + game_rect.h; sy += step) {
            SDL_FRect line{ game_rect.x, sy, game_rect.w, std::max(1.0f, step * 0.42f) };
            SDL_RenderFillRect(ren, &line);
        }
    }

    if (!is_active(out_w, out_h, cfg)) return;
    ensure_textures(ren);

    // 1. Draw metallic 16:9 cockpit chassis with transparent center aperture
    if (chassis_tex_) {
        SDL_FRect full{ 0, 0, (float)out_w, (float)out_h };
        SDL_RenderTexture(ren, chassis_tex_, nullptr, &full);
    }

    // 2. Compute left & right side panel regions flanking the maximized game viewport
    const float sx = (float)out_w / 1920.0f;
    const float sy = (float)out_h / 1080.0f;
    const float top_y = (float)out_h * 0.032f;
    const float bot_y = (float)out_h * 0.968f;
    const float left_w  = game_rect.x - 10.0f * sx;
    const float right_x = game_rect.x + game_rect.w + 10.0f * sx;
    const float right_w = (float)out_w - right_x;

    if (left_w > 48.0f) {
        draw_left_panel(ren, sx, sy, 0.0f, left_w, top_y, bot_y, tel, cfg, time_s);
    }
    if (right_w > 48.0f) {
        draw_right_panel(ren, sx, sy, right_x, right_w, top_y, bot_y, tel, cfg, time_s);
    }
}
