#include "boss_assets.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static constexpr float kPi = 3.14159265358979323846f;

static const BossMeta kBossTable[(int)BossId::Count] = {
    { BossId::KingFossil,         "KING FOSSIL",         "COELACANTH",      0x58B8FFFFu },
    { BossId::ElectricFan,        "ELECTRIC FAN",        "SEA ANEMONE",     0xFF9922FFu },
    { BossId::ElectricFanBlue,    "ELECTRIC FAN II",     "AZURE ANEMONE",   0x38D4FFFFu },
    { BossId::DualShears,         "DUAL SHEARS",         "GIANT LOBSTER",   0xFF3E2EFFu },
    { BossId::FattyGlutton,       "FATTY GLUTTON",       "PIRANHA",         0xE8A838FFu },
    { BossId::TitanicLance,       "TITANIC LANCE",       "BELEMNITE SQUID", 0xD8E4F8FFu },
    { BossId::PricklyAngler,      "PRICKLY ANGLER",      "ANGLERFISH",      0xFFDD33FFu },
    { BossId::NeonLightIllusion,  "NEON LIGHT ILLUSION", "NAUTILUS",        0xF066FFFFu },
    { BossId::AncientDozer,       "ANCIENT DOZER",       "TRILOBITE",       0xD48838FFu },
    { BossId::CrustyHammer,       "CRUSTY HAMMER",       "MANTIS SHRIMP",   0x36E088FFu },
    { BossId::DeadlyCrescent,     "DEADLY CRESCENT",     "OCEAN SUNFISH",   0x78C8FFFFu },
    { BossId::OdiousTrident,      "ODIOUS TRIDENT",      "HAMMERHEAD",      0x6699DDFFu },
    { BossId::DangerousBud,       "DANGEROUS BUD",       "NUDIBRANCH",      0xFF55BBFFu },
    { BossId::GreatThing,         "GREAT THING",         "SPERM WHALE",     0xFF3322FFu },
    { BossId::StormCauser,        "STORM CAUSER",        "MANTA RAY",       0x44BBFFFFu },
    { BossId::RiskStorage,        "RISK STORAGE",        "GOBLIN SHARK",    0xFF7788FFu },
    { BossId::VermilionCoronatus, "VERMILION CORONATUS", "SEADRAGON",       0xFF2848FFu },
};

const BossMeta& rg_boss_for_zone(int zone_index) {
    static const BossId kZoneMap[28] = {
        BossId::KingFossil,         // 0: A
        BossId::ElectricFan,        // 1: B
        BossId::ElectricFanBlue,    // 2: C
        BossId::DualShears,         // 3: D
        BossId::FattyGlutton,       // 4: E
        BossId::TitanicLance,       // 5: F
        BossId::PricklyAngler,      // 6: G
        BossId::NeonLightIllusion,  // 7: H
        BossId::PricklyAngler,      // 8: I
        BossId::NeonLightIllusion,  // 9: J
        BossId::AncientDozer,       // 10: K
        BossId::CrustyHammer,       // 11: L
        BossId::AncientDozer,       // 12: M
        BossId::CrustyHammer,       // 13: N
        BossId::CrustyHammer,       // 14: O
        BossId::DeadlyCrescent,     // 15: P
        BossId::OdiousTrident,      // 16: Q
        BossId::DangerousBud,       // 17: R
        BossId::DeadlyCrescent,     // 18: S
        BossId::OdiousTrident,      // 19: T
        BossId::DangerousBud,       // 20: U
        BossId::GreatThing,         // 21: V
        BossId::StormCauser,        // 22: W
        BossId::StormCauser,        // 23: X
        BossId::RiskStorage,        // 24: Y
        BossId::RiskStorage,        // 25: Z
        BossId::VermilionCoronatus, // 26: Z'
        BossId::VermilionCoronatus  // 27: V'
    };
    if (zone_index < 0 || zone_index >= 28) zone_index = 0;
    return kBossTable[(int)kZoneMap[zone_index]];
}

namespace {

static inline uint32_t pack(int r, int g, int b, int a = 255) {
    return ((uint32_t)std::clamp(r, 0, 255) << 24)
         | ((uint32_t)std::clamp(g, 0, 255) << 16)
         | ((uint32_t)std::clamp(b, 0, 255) << 8)
         | (uint32_t)std::clamp(a, 0, 255);
}

static inline uint32_t lerp_col(uint32_t a, uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = (int)((a >> 24) & 0xFFu), ag = (int)((a >> 16) & 0xFFu), ab = (int)((a >> 8) & 0xFFu);
    int br = (int)((b >> 24) & 0xFFu), bg = (int)((b >> 16) & 0xFFu), bb = (int)((b >> 8) & 0xFFu);
    return pack((int)(ar + (br - ar) * t), (int)(ag + (bg - ag) * t), (int)(ab + (bb - ab) * t), 255);
}

static inline uint32_t shade_col(uint32_t c, float k) {
    int r = (int)(((c >> 24) & 0xFFu) * k);
    int g = (int)(((c >> 16) & 0xFFu) * k);
    int b = (int)(((c >> 8)  & 0xFFu) * k);
    return pack(r, g, b, 255);
}

struct Canvas {
    uint32_t* px;
    int w, h;
    bool flash = false;

    inline uint32_t maybe_flash(uint32_t c) const {
        return flash ? lerp_col(c, 0xFFFFFFFFu, 0.72f) : c;
    }

    inline void blend_px(int x, int y, uint32_t col, float alpha) {
        if (x < 0 || x >= w || y < 0 || y >= h || alpha <= 0.002f) return;
        float a = std::clamp(alpha, 0.0f, 1.0f);
        uint32_t dst = px[(size_t)y * w + x];
        int dr = (int)((dst >> 24) & 0xFFu), dg = (int)((dst >> 16) & 0xFFu), db = (int)((dst >> 8) & 0xFFu);
        int sr = (int)((col >> 24) & 0xFFu), sg = (int)((col >> 16) & 0xFFu), sb = (int)((col >> 8) & 0xFFu);
        px[(size_t)y * w + x] = pack((int)(dr + (sr - dr) * a), (int)(dg + (sg - dg) * a), (int)(db + (sb - db) * a));
    }

    inline void add_px(int x, int y, uint32_t col, float alpha) {
        if (x < 0 || x >= w || y < 0 || y >= h || alpha <= 0.002f) return;
        uint32_t dst = px[(size_t)y * w + x];
        int dr = (int)((dst >> 24) & 0xFFu), dg = (int)((dst >> 16) & 0xFFu), db = (int)((dst >> 8) & 0xFFu);
        int sr = (int)((col >> 24) & 0xFFu), sg = (int)((col >> 16) & 0xFFu), sb = (int)((col >> 8) & 0xFFu);
        px[(size_t)y * w + x] = pack(dr + (int)(sr * alpha), dg + (int)(sg * alpha), db + (int)(sb * alpha));
    }

    void line(float x0, float y0, float x1, float y1, uint32_t col, float alpha = 1.0f, bool additive = false) {
        col = maybe_flash(col);
        float dx = x1 - x0, dy = y1 - y0;
        float steps = std::max(std::fabs(dx), std::fabs(dy));
        int n = std::max(1, (int)std::ceil(steps));
        for (int i = 0; i <= n; ++i) {
            float t = (float)i / (float)n;
            int ix = (int)std::lrint(x0 + dx * t);
            int iy = (int)std::lrint(y0 + dy * t);
            if (additive) add_px(ix, iy, col, alpha);
            else blend_px(ix, iy, col, alpha);
        }
    }

    void capsule(float x0, float y0, float x1, float y1, float r, uint32_t top_c, uint32_t bot_c, uint32_t rim_c) {
        top_c = maybe_flash(top_c); bot_c = maybe_flash(bot_c); rim_c = maybe_flash(rim_c);
        int ix0 = std::max(0, (int)std::floor(std::min(x0, x1) - r - 2));
        int ix1 = std::min(w - 1, (int)std::ceil(std::max(x0, x1) + r + 2));
        int iy0 = std::max(0, (int)std::floor(std::min(y0, y1) - r - 2));
        int iy1 = std::min(h - 1, (int)std::ceil(std::max(y0, y1) + r + 2));
        float vx = x1 - x0, vy = y1 - y0;
        float v2 = std::max(1e-4f, vx * vx + vy * vy);
        for (int y = iy0; y <= iy1; ++y) {
            for (int x = ix0; x <= ix1; ++x) {
                float px_ = (float)x - x0, py_ = (float)y - y0;
                float proj = std::clamp((px_ * vx + py_ * vy) / v2, 0.0f, 1.0f);
                float cx = x0 + proj * vx, cy = y0 + proj * vy;
                float d = std::hypot((float)x - cx, (float)y - cy);
                if (d <= r + 1.0f) {
                    if (d > r - 1.0f) {
                        blend_px(x, y, rim_c, std::clamp(r + 1.0f - d, 0.0f, 1.0f));
                    } else {
                        float ny = (((float)y - cy) / std::max(1.0f, r)) * 0.5f + 0.5f;
                        uint32_t c = lerp_col(top_c, bot_c, ny);
                        if (ny < 0.25f) c = lerp_col(c, 0xFFFFFFFFu, (0.25f - ny) * 1.4f);
                        blend_px(x, y, c, 1.0f);
                    }
                }
            }
        }
    }

    void fill_circle(float cx, float cy, float r, uint32_t col, float alpha = 1.0f, bool additive = false) {
        col = maybe_flash(col);
        int x0 = std::max(0, (int)std::floor(cx - r - 1));
        int x1 = std::min(w - 1, (int)std::ceil(cx + r + 1));
        int y0 = std::max(0, (int)std::floor(cy - r - 1));
        int y1 = std::min(h - 1, (int)std::ceil(cy + r + 1));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                float d = std::hypot((float)x - cx, (float)y - cy);
                if (d <= r) {
                    float edge = std::clamp(r - d + 0.5f, 0.0f, 1.0f);
                    if (additive) add_px(x, y, col, alpha * edge);
                    else blend_px(x, y, col, alpha * edge);
                }
            }
        }
    }

    // Metallic 3D-shaded ellipsoid (top specular highlight -> midtone -> dark shadow underside)
    void shaded_ellipse(float cx, float cy, float rx, float ry, uint32_t hi_c, uint32_t mid_c, uint32_t lo_c, uint32_t rim_c) {
        hi_c = maybe_flash(hi_c); mid_c = maybe_flash(mid_c); lo_c = maybe_flash(lo_c); rim_c = maybe_flash(rim_c);
        if (rx < 1.0f || ry < 1.0f) return;
        int x0 = std::max(0, (int)std::floor(cx - rx - 1));
        int x1 = std::min(w - 1, (int)std::ceil(cx + rx + 1));
        int y0 = std::max(0, (int)std::floor(cy - ry - 1));
        int y1 = std::min(h - 1, (int)std::ceil(cy + ry + 1));
        for (int y = y0; y <= y1; ++y) {
            float ny = ((float)y - cy) / ry;
            for (int x = x0; x <= x1; ++x) {
                float nx = ((float)x - cx) / rx;
                float d2 = nx * nx + ny * ny;
                if (d2 <= 1.0f) {
                    if (d2 > 0.86f) {
                        blend_px(x, y, rim_c, 0.95f);
                    } else {
                        float t = ny * 0.5f + 0.5f;
                        uint32_t c = (t < 0.45f) ? lerp_col(hi_c, mid_c, t / 0.45f)
                                                 : lerp_col(mid_c, lo_c, (t - 0.45f) / 0.55f);
                        // Metallic specular band near top-left
                        float spec = std::max(0.0f, 1.0f - std::hypot(nx + 0.25f, ny + 0.48f) * 1.9f);
                        if (spec > 0.0f) c = lerp_col(c, 0xFFFFFFFFu, spec * 0.48f);
                        blend_px(x, y, c, 1.0f);
                    }
                }
            }
        }
    }

    struct Pt { float x, y; };

    // Top-lit gradient-shaded armored polygon with crisp metallic rim & dark outline
    void shaded_poly(const Pt* pts, int n, uint32_t hi_c, uint32_t mid_c, uint32_t lo_c, uint32_t rim_c, bool specular = true) {
        if (n < 3) return;
        hi_c = maybe_flash(hi_c); mid_c = maybe_flash(mid_c); lo_c = maybe_flash(lo_c); rim_c = maybe_flash(rim_c);
        float miny = pts[0].y, maxy = pts[0].y;
        for (int i = 1; i < n; ++i) {
            miny = std::min(miny, pts[i].y);
            maxy = std::max(maxy, pts[i].y);
        }
        float span_y = std::max(1.0f, maxy - miny);
        int iy0 = std::max(0, (int)std::floor(miny));
        int iy1 = std::min(h - 1, (int)std::ceil(maxy));
        float xs[32];
        for (int y = iy0; y <= iy1; ++y) {
            float fy = (float)y + 0.5f;
            float ty = std::clamp((fy - miny) / span_y, 0.0f, 1.0f);
            uint32_t row_c = (ty < 0.42f) ? lerp_col(hi_c, mid_c, ty / 0.42f)
                                          : lerp_col(mid_c, lo_c, (ty - 0.42f) / 0.58f);
            if (specular && ty > 0.14f && ty < 0.24f) {
                row_c = lerp_col(row_c, 0xFFFFFFFFu, 0.25f);
            }
            int cnt = 0;
            for (int i = 0; i < n && cnt < 32; ++i) {
                const Pt& a = pts[i];
                const Pt& b = pts[(i + 1) % n];
                if ((a.y <= fy && b.y > fy) || (b.y <= fy && a.y > fy)) {
                    xs[cnt++] = a.x + (fy - a.y) * (b.x - a.x) / (b.y - a.y);
                }
            }
            std::sort(xs, xs + cnt);
            for (int k = 0; k + 1 < cnt; k += 2) {
                int ix0 = std::max(0, (int)std::ceil(xs[k]));
                int ix1 = std::min(w - 1, (int)std::floor(xs[k + 1]));
                for (int x = ix0; x <= ix1; ++x) {
                    px[(size_t)y * w + x] = row_c;
                }
            }
        }
        for (int i = 0; i < n; ++i) {
            const Pt& a = pts[i];
            const Pt& b = pts[(i + 1) % n];
            line(a.x, a.y, b.x, b.y, rim_c, 0.95f);
        }
    }

    void glow_eye(float cx, float cy, float r, uint32_t col, float pulse) {
        fill_circle(cx, cy, r * 2.4f, col, 0.30f * pulse, true);
        fill_circle(cx, cy, r * 1.25f, pack(16, 18, 28), 0.95f);
        fill_circle(cx, cy, r, col, 1.0f);
        fill_circle(cx - r * 0.28f, cy - r * 0.28f, std::max(1.2f, r * 0.42f), 0xFFFFFFFFu, 0.95f);
    }

    void armor_plates(float x0, float x1, float y_top, float y_bot, int count, uint32_t dark_c, uint32_t hi_c) {
        for (int i = 1; i < count; ++i) {
            float t = (float)i / (float)count;
            float x = x0 + (x1 - x0) * t;
            line(x, y_top, x + 3.0f, y_bot, dark_c, 0.78f);
            line(x + 1.0f, y_top, x + 4.0f, y_bot, hi_c, 0.42f);
        }
    }

    void tooth(float x, float y, float w_, float h_, bool down) {
        Pt t[3] = {
            { x - w_ * 0.5f, y },
            { x + w_ * 0.5f, y },
            { x, y + (down ? h_ : -h_) }
        };
        shaded_poly(t, 3, 0xFFFFFFFFu, 0xDCE4F0FFu, 0x8A98B0FFu, 0x384254FFu, false);
    }
};

} // namespace

void rg_boss_render_portrait(uint32_t* rgba, int w, int h,
                             BossId id, float time_s,
                             bool boss_active, float hp_pct,
                             bool hit_flash, bool defeated)
{
    if (!rgba || w <= 4 || h <= 4) return;
    Canvas cv{ rgba, w, h, hit_flash };

    const BossMeta& meta = kBossTable[std::clamp((int)id, 0, (int)BossId::Count - 1)];
    const uint32_t accent = meta.accent_rgba;

    // 1. Deep-space / abyssal ocean tactical backdrop (lets vibrant boss colors pop!)
    for (int y = 0; y < h; ++y) {
        float yn = (float)y / (float)h;
        uint32_t bg = lerp_col(pack(10, 14, 28), pack(18, 10, 22), yn);
        if ((y & 3) == 0) bg = shade_col(bg, 0.88f);
        for (int x = 0; x < w; ++x) rgba[(size_t)y * w + x] = bg;
    }
    const uint32_t grid_c = pack(40, 52, 78);
    for (int x = 18; x < w; x += 24) cv.line((float)x, 0, (float)x, (float)h, grid_c, 0.25f);
    for (int y = 18; y < h; y += 24) cv.line(0, (float)y, (float)w, (float)y, grid_c, 0.25f);

    // Soft spotlight behind the boss
    cv.fill_circle(w * 0.50f, h * 0.52f, std::min(w, h) * 0.44f, accent, 0.14f, true);

    const float bob = std::sin(time_s * 2.5f) * (h * 0.032f);
    const float cx = w * 0.50f;
    const float cy = h * 0.53f + bob;
    const float sx = w * 0.43f;
    const float sy = h * 0.41f;
    const float pulse = 0.72f + 0.28f * std::sin(time_s * (boss_active ? 8.0f : 3.2f));
    const float fin_wave = std::sin(time_s * 4.4f);
    const float jaw = 0.5f + 0.5f * std::sin(time_s * (boss_active ? 5.2f : 2.3f));

    auto P = [&](float nx, float ny) -> Canvas::Pt { return { cx + nx * sx, cy + ny * sy }; };

    // 2. Full-color arcade-faithful biomechanical bosses!
    switch (id) {
    case BossId::KingFossil: {
        // ZONE A: KING FOSSIL — Iconic Cobalt-Blue & Silver Armored Coelacanth with Crimson Fin Membranes & Gold Eye!
        const uint32_t blue_hi = pack(145, 205, 255), blue_mid = pack(54, 112, 195), blue_lo = pack(24, 46, 98), outline = pack(18, 28, 52);
        const uint32_t sil_hi  = pack(230, 240, 255), sil_mid  = pack(148, 165, 192), sil_lo  = pack(74, 88, 115);
        const uint32_t red_hi  = pack(255, 95, 115),  red_mid  = pack(198, 34, 62),   red_lo  = pack(105, 14, 34);
        const uint32_t gold_hi = pack(255, 230, 110), gold_mid = pack(215, 155, 36),  gold_lo = pack(125, 76, 16);

        // Tall lobed dorsal fin (crimson membrane + armored blue spines)
        Canvas::Pt d1[] = { P(-0.18f, -0.36f), P(0.10f, -0.86f + fin_wave * 0.08f), P(0.36f, -0.74f + fin_wave * 0.06f), P(0.28f, -0.28f) };
        cv.shaded_poly(d1, 4, red_hi, red_mid, red_lo, outline);
        for (int i = 0; i < 5; ++i) {
            float t = (float)i / 4.0f;
            cv.line(cx + (-0.12f + t * 0.34f) * sx, cy - 0.32f * sy,
                    cx + (0.10f + t * 0.25f) * sx, cy + (-0.82f + t * 0.12f + fin_wave * 0.07f) * sy, sil_hi, 0.9f);
        }
        // Secondary rear dorsal & anal fins
        Canvas::Pt d2[] = { P(0.34f, -0.32f), P(0.56f, -0.64f + fin_wave * 0.07f), P(0.68f, -0.50f), P(0.54f, -0.20f) };
        cv.shaded_poly(d2, 4, red_hi, red_mid, red_lo, outline);
        Canvas::Pt a2[] = { P(0.32f, 0.30f), P(0.54f, 0.62f - fin_wave * 0.07f), P(0.66f, 0.46f), P(0.54f, 0.20f) };
        cv.shaded_poly(a2, 4, red_hi, red_mid, red_lo, outline);

        // Iconic tri-lobed Coelacanth mechanical tail
        Canvas::Pt tail[] = {
            P(0.52f, -0.22f), P(0.96f, -0.50f + fin_wave * 0.10f), P(0.88f, -0.14f),
            P(0.99f, 0.00f + fin_wave * 0.06f), P(0.88f, 0.14f),
            P(0.96f, 0.50f + fin_wave * 0.10f), P(0.52f, 0.22f)
        };
        cv.shaded_poly(tail, 7, red_hi, red_mid, blue_lo, outline);
        cv.line(cx + 0.56f * sx, cy, cx + 0.96f * sx, cy + fin_wave * 0.05f * sy, sil_hi, 0.9f);

        // Glowing crimson oral plasma cannon inside open mouth
        float j = jaw * 0.16f;
        cv.fill_circle(cx - 0.54f * sx, cy + (0.12f + j * 0.4f) * sy, sy * 0.16f, pack(255, 55, 65), 0.75f * pulse, true);

        // Main armored coelacanth hull (cobalt blue top + silver belly armor)
        Canvas::Pt body[] = {
            P(-0.88f, 0.02f), P(-0.68f, -0.28f), P(-0.22f, -0.46f), P(0.36f, -0.38f),
            P(0.66f, -0.16f), P(0.70f, 0.06f), P(0.56f, 0.30f), P(0.06f, 0.40f),
            P(-0.42f, 0.28f), P(-0.82f, 0.12f)
        };
        cv.shaded_poly(body, 10, blue_hi, blue_mid, blue_lo, outline);

        // Silver armored scale plates along the flank
        Canvas::Pt belly[] = { P(-0.40f, 0.08f), P(0.56f, 0.04f), P(0.52f, 0.28f), P(0.05f, 0.38f), P(-0.38f, 0.26f) };
        cv.shaded_poly(belly, 5, sil_hi, sil_mid, sil_lo, outline);
        cv.armor_plates(cx - 0.22f * sx, cx + 0.54f * sx, cy - 0.36f * sy, cy + 0.32f * sy, 6, outline, blue_hi);

        // Heavy armored head cowl + golden mechanical gill vents
        Canvas::Pt head[] = { P(-0.88f, 0.02f), P(-0.68f, -0.28f), P(-0.28f, -0.40f), P(-0.20f, 0.10f), P(-0.46f, 0.16f), P(-0.84f, 0.10f) };
        cv.shaded_poly(head, 6, sil_hi, blue_mid, blue_lo, outline);
        for (int g = 0; g < 3; ++g) {
            float gx = cx + (-0.28f + g * 0.06f) * sx;
            cv.line(gx, cy - 0.22f * sy, gx + 4.0f, cy + 0.18f * sy, gold_hi, 0.9f);
        }

        // Articulated lower armored jaw + razor metallic teeth
        Canvas::Pt jaw_p[] = { P(-0.86f, 0.14f + j), P(-0.40f, 0.18f + j * 0.3f), P(-0.44f, 0.36f + j * 0.4f), P(-0.80f, 0.30f + j) };
        cv.shaded_poly(jaw_p, 4, sil_hi, sil_mid, blue_lo, outline);
        for (int t = 0; t < 4; ++t) {
            float tx = cx + (-0.78f + t * 0.09f) * sx;
            cv.tooth(tx, cy + 0.10f * sy, 4.5f, 6.5f, true);
            cv.tooth(tx + 2.0f, cy + (0.18f + j * 0.8f) * sy, 4.0f, 5.5f, false);
        }

        // Lobed pectoral fin (foreground, animated)
        Canvas::Pt pfin[] = { P(-0.14f, 0.14f), P(0.18f, 0.66f - fin_wave * 0.09f), P(0.38f, 0.56f - fin_wave * 0.06f), P(0.14f, 0.14f) };
        cv.shaded_poly(pfin, 4, gold_hi, gold_mid, gold_lo, outline);
        cv.line(cx - 0.04f * sx, cy + 0.20f * sy, cx + 0.24f * sx, cy + (0.58f - fin_wave * 0.08f) * sy, red_hi, 0.85f);

        // Glowing golden-amber mechanical eye
        cv.glow_eye(cx - 0.54f * sx, cy - 0.12f * sy, std::max(4.5f, sy * 0.13f), pack(255, 195, 35), pulse);
        break;
    }
    case BossId::ElectricFan:
    case BossId::ElectricFanBlue: {
        // ZONE B / C: ELECTRIC FAN — Vibrant Coral-Orange (B) or Azure-Blue (C) Armored Sea Anemone with Electric Tentacles!
        const bool blue = (id == BossId::ElectricFanBlue);
        const uint32_t hi  = blue ? pack(135, 225, 255) : pack(255, 180, 95);
        const uint32_t mid = blue ? pack(42, 125, 215)  : pack(225, 88, 36);
        const uint32_t lo  = blue ? pack(18, 48, 108)   : pack(115, 28, 18);
        const uint32_t el  = blue ? pack(120, 245, 255) : pack(255, 240, 85);
        const uint32_t out = pack(20, 18, 32);

        // 11 swaying electric armored tentacles with glowing tips
        for (int i = 0; i < 11; ++i) {
            float a = -kPi * 0.90f + (float)i * (kPi * 0.80f / 10.0f);
            float sway = std::sin(time_s * 4.8f + i * 0.65f) * 0.15f;
            float x0 = cx + std::cos(a) * sx * 0.34f;
            float y0 = cy + 0.14f * sy + std::sin(a) * sy * 0.18f;
            float xm = cx + std::cos(a + sway * 0.5f) * sx * 0.62f;
            float ym = cy - 0.02f * sy + std::sin(a + sway * 0.5f) * sy * 0.52f;
            float x1 = cx + std::cos(a + sway) * sx * 0.88f;
            float y1 = cy - 0.06f * sy + std::sin(a + sway) * sy * 0.80f;
            cv.capsule(x0, y0, xm, ym, 4.2f, hi, lo, out);
            cv.capsule(xm, ym, x1, y1, 3.0f, el, mid, out);
            cv.fill_circle(x1, y1, 4.5f, el, 0.75f * pulse, true);
        }
        // Armored anemone pedestal & crown
        cv.shaded_ellipse(cx, cy + 0.30f * sy, sx * 0.50f, sy * 0.34f, hi, mid, lo, out);
        cv.shaded_ellipse(cx, cy + 0.18f * sy, sx * 0.36f, sy * 0.22f, pack(230, 240, 255), mid, lo, out);
        cv.glow_eye(cx, cy + 0.18f * sy, std::max(5.5f, sy * 0.17f), blue ? pack(255, 70, 220) : pack(60, 255, 190), pulse);
        break;
    }
    case BossId::DualShears: {
        // ZONE D: DUAL SHEARS — Crimson-Red Armored Giant Lobster with Twin Snapping Pincers & Emerald Eyes!
        const uint32_t hi = pack(255, 120, 95), mid = pack(215, 42, 34), lo = pack(105, 16, 18), out = pack(30, 10, 14);
        const uint32_t gold = pack(255, 205, 70);
        // Segmented armored tail fan
        Canvas::Pt tfan[] = { P(0.72f, 0.0f), P(0.98f, -0.34f + fin_wave * 0.08f), P(0.96f, 0.0f), P(0.98f, 0.34f + fin_wave * 0.08f) };
        cv.shaded_poly(tfan, 4, gold, mid, lo, out);
        for (int s = 3; s >= 0; --s) {
            float ox = 0.16f + s * 0.18f;
            cv.shaded_ellipse(cx + ox * sx, cy + s * 0.02f * sy, sx * (0.26f - s * 0.03f), sy * (0.30f - s * 0.04f), hi, mid, lo, out);
        }
        // Cephalothorax carapace
        cv.shaded_ellipse(cx + 0.02f * sx, cy, sx * 0.34f, sy * 0.32f, hi, mid, lo, out);
        // Twin huge mechanical snapping pincers
        float snap = jaw * 0.18f;
        Canvas::Pt cu[] = { P(-0.14f, -0.18f), P(-0.56f, -0.58f), P(-0.94f, -0.38f - snap), P(-0.56f, -0.20f), P(-0.88f, -0.08f + snap), P(-0.46f, -0.02f) };
        Canvas::Pt cd[] = { P(-0.14f,  0.18f), P(-0.56f,  0.58f), P(-0.94f,  0.38f + snap), P(-0.56f,  0.20f), P(-0.88f,  0.08f - snap), P(-0.46f,  0.02f) };
        cv.shaded_poly(cu, 6, pack(255, 160, 110), mid, lo, out);
        cv.shaded_poly(cd, 6, pack(255, 160, 110), mid, lo, out);
        cv.fill_circle(cx - 0.42f * sx, cy - 0.32f * sy, 3.5f, gold, 0.95f);
        cv.fill_circle(cx - 0.42f * sx, cy + 0.32f * sy, 3.5f, gold, 0.95f);
        cv.glow_eye(cx - 0.22f * sx, cy - 0.15f * sy, 4.0f, pack(50, 255, 130), pulse);
        cv.glow_eye(cx - 0.22f * sx, cy + 0.15f * sy, 4.0f, pack(50, 255, 130), pulse);
        break;
    }
    case BossId::FattyGlutton: {
        // ZONE E: FATTY GLUTTON — Metallic Gold-Bronze & Teal Piranha with Crimson Fins & Massive Fanged Maw!
        const uint32_t hi = pack(255, 225, 135), mid = pack(196, 132, 42), lo = pack(84, 52, 22), out = pack(28, 18, 12);
        const uint32_t red_hi = pack(255, 95, 75), red_mid = pack(205, 34, 34), red_lo = pack(105, 14, 18);
        Canvas::Pt dfin[] = { P(-0.12f, -0.46f), P(0.24f, -0.86f + fin_wave * 0.08f), P(0.46f, -0.38f) };
        cv.shaded_poly(dfin, 3, red_hi, red_mid, red_lo, out);
        Canvas::Pt tail[] = { P(0.56f, 0.0f), P(0.96f, -0.42f + fin_wave * 0.10f), P(0.84f, 0.0f), P(0.96f, 0.42f + fin_wave * 0.10f) };
        cv.shaded_poly(tail, 4, red_hi, red_mid, red_lo, out);
        cv.shaded_ellipse(cx + 0.04f * sx, cy, sx * 0.62f, sy * 0.56f, hi, mid, lo, out);
        cv.armor_plates(cx - 0.26f * sx, cx + 0.48f * sx, cy - 0.44f * sy, cy + 0.44f * sy, 5, out, hi);
        float j = jaw * 0.20f;
        Canvas::Pt maw[] = { P(-0.84f, 0.06f + j), P(-0.32f, 0.04f), P(-0.34f, 0.46f + j * 0.3f), P(-0.78f, 0.38f + j) };
        cv.shaded_poly(maw, 4, pack(195, 215, 225), pack(96, 125, 138), pack(40, 56, 68), out);
        for (int t = 0; t < 5; ++t) {
            float tx = cx + (-0.76f + t * 0.09f) * sx;
            cv.tooth(tx, cy + 0.02f * sy, 5.0f, 7.5f, true);
            cv.tooth(tx + 2.0f, cy + (0.14f + j * 0.8f) * sy, 4.5f, 6.5f, false);
        }
        cv.glow_eye(cx - 0.34f * sx, cy - 0.22f * sy, 5.0f, pack(255, 70, 30), pulse);
        break;
    }
    case BossId::TitanicLance: {
        // ZONE F: TITANIC LANCE — Ivory-Silver & Navy Conical Belemnite Torpedo Squid with Crimson Stripes!
        const uint32_t hi = pack(242, 248, 255), mid = pack(145, 168, 205), lo = pack(48, 66, 108), out = pack(18, 24, 46);
        const uint32_t red = pack(235, 48, 72), gold = pack(255, 205, 75);
        for (int t = -2; t <= 2; ++t) {
            float y0 = cy + t * 0.10f * sy;
            float wv = std::sin(time_s * 5.0f + t * 0.9f) * 0.14f;
            cv.capsule(cx - 0.26f * sx, y0, cx - 0.90f * sx, y0 + (t * 0.11f + wv) * sy, 3.4f, pack(255, 145, 210), pack(135, 36, 95), out);
        }
        Canvas::Pt fin_u[] = { P(0.24f, -0.22f), P(0.68f, -0.54f + fin_wave * 0.06f), P(0.76f, -0.08f) };
        Canvas::Pt fin_d[] = { P(0.24f,  0.22f), P(0.68f,  0.54f - fin_wave * 0.06f), P(0.76f,  0.08f) };
        cv.shaded_poly(fin_u, 3, pack(255, 110, 125), red, pack(110, 18, 32), out);
        cv.shaded_poly(fin_d, 3, pack(255, 110, 125), red, pack(110, 18, 32), out);
        Canvas::Pt shell[] = { P(-0.30f, -0.24f), P(-0.04f, -0.34f), P(0.96f, 0.0f), P(-0.04f, 0.34f), P(-0.30f, 0.24f) };
        cv.shaded_poly(shell, 5, hi, mid, lo, out);
        for (int r = 0; r < 4; ++r) {
            float rx = cx + (-0.04f + r * 0.22f) * sx;
            float hh = (0.31f - r * 0.065f) * sy;
            cv.line(rx, cy - hh, rx, cy + hh, (r == 0) ? gold : red, 0.95f);
            cv.line(rx + 1.5f, cy - hh, rx + 1.5f, cy + hh, (r == 0) ? gold : red, 0.75f);
        }
        cv.glow_eye(cx - 0.18f * sx, cy - 0.05f * sy, 4.5f, pack(60, 235, 255), pulse);
        break;
    }
    case BossId::PricklyAngler: {
        // ZONE G / I: PRICKLY ANGLER — Deep Violet-Teal Spiny Anglerfish with Bright Golden Bioluminescent Lure!
        const uint32_t hi = pack(150, 125, 225), mid = pack(78, 56, 148), lo = pack(32, 22, 72), out = pack(16, 12, 34);
        const uint32_t teal = pack(60, 205, 195);
        // Dorsal spines
        for (int s = 0; s < 5; ++s) {
            float bx = -0.15f + s * 0.16f;
            Canvas::Pt sp[] = { P(bx - 0.06f, -0.38f), P(bx + 0.04f, -0.72f + fin_wave * 0.05f), P(bx + 0.10f, -0.34f) };
            cv.shaded_poly(sp, 3, pack(255, 120, 110), pack(205, 46, 62), lo, out, false);
        }
        cv.shaded_ellipse(cx + 0.08f * sx, cy + 0.08f * sy, sx * 0.58f, sy * 0.48f, hi, mid, lo, out);
        cv.shaded_ellipse(cx + 0.12f * sx, cy + 0.22f * sy, sx * 0.44f, sy * 0.26f, teal, pack(32, 115, 120), lo, out);
        // Illuminated antenna & golden lantern lure
        float lx = cx - 0.74f * sx + std::sin(time_s * 3.8f) * 5.0f;
        float ly = cy - 0.42f * sy + std::cos(time_s * 3.8f) * 4.0f;
        cv.capsule(cx - 0.08f * sx, cy - 0.36f * sy, cx - 0.42f * sx, cy - 0.72f * sy, 2.5f, hi, lo, out);
        cv.capsule(cx - 0.42f * sx, cy - 0.72f * sy, lx, ly, 2.0f, hi, lo, out);
        cv.glow_eye(lx, ly, 6.0f, pack(255, 240, 75), pulse);
        float j = jaw * 0.18f;
        Canvas::Pt jaw_p[] = { P(-0.70f, 0.18f + j), P(-0.20f, 0.26f), P(-0.26f, 0.50f), P(-0.64f, 0.40f + j) };
        cv.shaded_poly(jaw_p, 4, teal, mid, lo, out);
        for (int t = 0; t < 4; ++t) cv.tooth(cx + (-0.62f + t * 0.10f) * sx, cy + (0.20f + j * 0.8f) * sy, 4.5f, 7.0f, false);
        cv.glow_eye(cx - 0.30f * sx, cy - 0.10f * sy, 4.5f, pack(255, 85, 65), pulse);
        break;
    }
    case BossId::NeonLightIllusion: {
        // ZONE H / J: NEON LIGHT ILLUSION — Iridescent Pearl, Magenta & Cyan Spiral Nautilus!
        const uint32_t hi = pack(255, 235, 255), mid = pack(195, 110, 235), lo = pack(78, 32, 128), out = pack(26, 12, 48);
        for (int t = 0; t < 6; ++t) {
            float wv = std::sin(time_s * 4.6f + t * 0.8f) * 0.12f;
            cv.capsule(cx - 0.26f * sx, cy + (0.04f + t * 0.08f) * sy,
                       cx - 0.88f * sx, cy + (0.00f + t * 0.11f + wv) * sy, 3.0f, pack(110, 245, 255), pack(185, 50, 225), out);
        }
        cv.shaded_ellipse(cx + 0.10f * sx, cy - 0.04f * sy, sy * 0.62f, sy * 0.60f, hi, mid, lo, out);
        for (int i = 0; i < 26; ++i) {
            float a0 = (float)i * 0.42f + time_s * 0.7f;
            float a1 = a0 + 0.42f;
            float r0 = sy * (0.08f + 0.020f * i), r1 = sy * (0.08f + 0.020f * (i + 1));
            uint32_t sc = (i & 1) ? pack(80, 245, 255) : pack(255, 85, 220);
            cv.line(cx + 0.10f * sx + std::cos(a0) * r0, cy - 0.04f * sy + std::sin(a0) * r0,
                    cx + 0.10f * sx + std::cos(a1) * r1, cy - 0.04f * sy + std::sin(a1) * r1, sc, 0.95f, true);
        }
        cv.glow_eye(cx - 0.20f * sx, cy + 0.06f * sy, 4.8f, pack(85, 255, 230), pulse);
        break;
    }
    case BossId::AncientDozer: {
        // ZONE K / M: ANCIENT DOZER — Brass-Gold & Rust-Copper Armored Trilobite with Mechanical Legs!
        const uint32_t hi = pack(255, 210, 120), mid = pack(188, 114, 44), lo = pack(86, 44, 18), out = pack(28, 16, 10);
        for (int l = 0; l < 6; ++l) {
            float lx = -0.52f + l * 0.22f;
            float stp = std::sin(time_s * 6.0f + l * 1.1f) * 0.10f;
            cv.capsule(cx + lx * sx, cy + 0.26f * sy, cx + (lx - 0.08f + stp) * sx, cy + 0.64f * sy, 3.2f, pack(195, 205, 220), pack(78, 86, 102), out);
        }
        Canvas::Pt dome[] = { P(-0.88f, 0.20f), P(-0.56f, -0.46f), P(0.32f, -0.52f), P(0.88f, -0.10f), P(0.82f, 0.30f), P(-0.80f, 0.34f) };
        cv.shaded_poly(dome, 6, hi, mid, lo, out);
        cv.armor_plates(cx - 0.50f * sx, cx + 0.72f * sx, cy - 0.44f * sy, cy + 0.28f * sy, 7, out, hi);
        // Steel bulldozer front plow
        Canvas::Pt plow[] = { P(-0.92f, 0.16f), P(-0.62f, -0.12f), P(-0.56f, 0.34f), P(-0.86f, 0.36f) };
        cv.shaded_poly(plow, 4, pack(220, 230, 242), pack(126, 138, 158), pack(56, 64, 80), out);
        cv.glow_eye(cx - 0.46f * sx, cy - 0.06f * sy, 4.5f, pack(255, 55, 45), pulse);
        break;
    }
    case BossId::CrustyHammer: {
        // ZONE L / N / O: CRUSTY HAMMER — Emerald-Green & Turquoise Mantis Shrimp with Golden-Red Smashers!
        const uint32_t hi = pack(130, 255, 195), mid = pack(34, 178, 118), lo = pack(14, 78, 62), out = pack(12, 30, 26);
        Canvas::Pt body[] = { P(-0.48f, -0.22f), P(0.28f, -0.36f), P(0.88f, -0.06f), P(0.76f, 0.30f), P(-0.40f, 0.22f) };
        cv.shaded_poly(body, 5, hi, mid, lo, out);
        cv.armor_plates(cx - 0.28f * sx, cx + 0.72f * sx, cy - 0.30f * sy, cy + 0.24f * sy, 6, out, pack(255, 220, 95));
        float punch = std::max(0.0f, std::sin(time_s * 5.2f)) * 0.24f;
        Canvas::Pt ham[] = { P(-0.34f, 0.08f), P(-0.66f - punch, 0.32f), P(-0.90f - punch, 0.04f), P(-0.66f - punch, -0.16f) };
        cv.shaded_poly(ham, 4, pack(255, 215, 95), pack(225, 78, 36), pack(110, 24, 16), out);
        cv.glow_eye(cx - 0.46f * sx, cy - 0.26f * sy, 4.5f, pack(255, 235, 70), pulse);
        break;
    }
    case BossId::DeadlyCrescent: {
        // ZONE P / S: DEADLY CRESCENT — Luminous Silver-Blue Ocean Sunfish with Crimson-Orange Tall Fins!
        const uint32_t hi = pack(205, 235, 255), mid = pack(86, 152, 218), lo = pack(30, 62, 118), out = pack(16, 26, 52);
        const uint32_t fhi = pack(255, 155, 80), fmid = pack(225, 62, 42), flo = pack(115, 22, 24);
        Canvas::Pt tf[] = { P(-0.08f, -0.38f), P(0.28f, -0.92f + fin_wave * 0.08f), P(0.48f, -0.34f) };
        Canvas::Pt bf[] = { P(-0.08f,  0.38f), P(0.28f,  0.92f - fin_wave * 0.08f), P(0.48f,  0.34f) };
        cv.shaded_poly(tf, 3, fhi, fmid, flo, out);
        cv.shaded_poly(bf, 3, fhi, fmid, flo, out);
        cv.shaded_ellipse(cx, cy, sx * 0.56f, sy * 0.54f, hi, mid, lo, out);
        cv.glow_eye(cx + 0.08f * sx, cy, 6.0f, pack(70, 245, 255), pulse);
        cv.glow_eye(cx - 0.28f * sx, cy - 0.14f * sy, 4.5f, pack(255, 200, 55), pulse);
        break;
    }
    case BossId::OdiousTrident: {
        // ZONE Q / T: ODIOUS TRIDENT — Chrome-Blue Hammerhead Shark with Crimson Fins & Gold T-Crest!
        const uint32_t hi = pack(185, 215, 245), mid = pack(74, 116, 175), lo = pack(28, 46, 86), out = pack(14, 22, 44);
        Canvas::Pt df[] = { P(-0.08f, -0.24f), P(0.22f, -0.80f + fin_wave * 0.06f), P(0.38f, -0.20f) };
        cv.shaded_poly(df, 3, pack(255, 110, 110), pack(198, 38, 52), lo, out);
        Canvas::Pt tl[] = { P(0.54f, 0.0f), P(0.96f, -0.52f + fin_wave * 0.10f), P(0.84f, 0.0f), P(0.94f, 0.36f + fin_wave * 0.10f) };
        cv.shaded_poly(tl, 4, hi, mid, lo, out);
        Canvas::Pt bd[] = { P(-0.76f, -0.04f), P(-0.20f, -0.28f), P(0.60f, -0.14f), P(0.60f, 0.16f), P(-0.20f, 0.28f), P(-0.76f, 0.10f) };
        cv.shaded_poly(bd, 6, hi, mid, lo, out);
        Canvas::Pt hm[] = { P(-0.88f, -0.36f), P(-0.62f, -0.30f), P(-0.62f, 0.30f), P(-0.88f, 0.36f) };
        cv.shaded_poly(hm, 4, pack(255, 220, 110), pack(205, 145, 38), pack(105, 68, 18), out);
        cv.glow_eye(cx - 0.78f * sx, cy - 0.25f * sy, 3.8f, pack(255, 45, 55), pulse);
        cv.glow_eye(cx - 0.78f * sx, cy + 0.25f * sy, 3.8f, pack(255, 45, 55), pulse);
        break;
    }
    case BossId::DangerousBud: {
        // ZONE R / U: DANGEROUS BUD — Vivid Magenta-Purple & Neon-Yellow Nudibranch!
        const uint32_t hi = pack(255, 185, 240), mid = pack(196, 62, 165), lo = pack(86, 22, 92), out = pack(32, 10, 38);
        for (int i = 0; i < 7; ++i) {
            float bx = -0.46f + i * 0.16f;
            float sway = std::sin(time_s * 4.2f + i * 0.8f) * 0.12f;
            cv.capsule(cx + bx * sx, cy - 0.02f * sy, cx + (bx + sway) * sx, cy - 0.64f * sy, 4.0f, pack(255, 235, 80), mid, out);
            cv.fill_circle(cx + (bx + sway) * sx, cy - 0.64f * sy, 4.2f, pack(255, 245, 110), 0.8f * pulse, true);
        }
        cv.shaded_ellipse(cx, cy + 0.18f * sy, sx * 0.72f, sy * 0.32f, hi, mid, lo, out);
        cv.glow_eye(cx - 0.52f * sx, cy + 0.10f * sy, 4.2f, pack(75, 255, 230), pulse);
        break;
    }
    case BossId::GreatThing: {
        // ZONE V: GREAT THING — Legendary Armored Battleship Sperm Whale (Steel-Blue, Gold Jaw, Crimson Missile Bays)!
        const uint32_t hi = pack(195, 212, 235), mid = pack(92, 112, 146), lo = pack(34, 44, 68), out = pack(14, 18, 30);
        const uint32_t gold_hi = pack(255, 220, 105), gold_lo = pack(132, 82, 22);
        Canvas::Pt tl[] = { P(0.62f, 0.0f), P(0.98f, -0.50f + fin_wave * 0.08f), P(0.88f, 0.0f), P(0.98f, 0.50f + fin_wave * 0.08f) };
        cv.shaded_poly(tl, 4, hi, mid, lo, out);
        Canvas::Pt wh[] = {
            P(-0.92f, -0.36f), P(-0.84f, -0.54f), P(0.20f, -0.50f), P(0.70f, -0.18f),
            P(0.70f, 0.22f), P(0.10f, 0.34f), P(-0.46f, 0.22f), P(-0.92f, 0.14f)
        };
        cv.shaded_poly(wh, 8, hi, mid, lo, out);
        cv.armor_plates(cx - 0.72f * sx, cx + 0.56f * sx, cy - 0.46f * sy, cy + 0.24f * sy, 7, out, hi);
        // Glowing crimson dorsal missile bay strip
        Canvas::Pt bay[] = { P(-0.78f, -0.30f), P(-0.10f, -0.30f), P(-0.14f, -0.18f), P(-0.76f, -0.18f) };
        cv.shaded_poly(bay, 4, pack(255, 110, 75), pack(220, 32, 32), pack(110, 12, 18), out, false);
        // Heavy gilded armored lower jaw
        float j = jaw * 0.16f;
        Canvas::Pt jw[] = { P(-0.88f, 0.20f + j), P(-0.34f, 0.24f), P(-0.36f, 0.44f + j * 0.4f), P(-0.84f, 0.36f + j) };
        cv.shaded_poly(jw, 4, gold_hi, pack(205, 145, 40), gold_lo, out);
        cv.glow_eye(cx - 0.56f * sx, cy + 0.02f * sy, 5.2f, pack(255, 38, 38), pulse);
        break;
    }
    case BossId::StormCauser: {
        // ZONE W / X: STORM CAUSER — Electric Cobalt & Cyan Armored Manta Ray!
        const uint32_t hi = pack(125, 220, 255), mid = pack(34, 108, 212), lo = pack(16, 40, 96), out = pack(10, 20, 46);
        float flap = fin_wave * 0.18f;
        Canvas::Pt wg[] = {
            P(-0.76f, 0.0f), P(-0.18f, -0.84f + flap), P(0.36f, -0.26f),
            P(0.95f, 0.0f), P(0.36f, 0.26f), P(-0.18f, 0.84f - flap)
        };
        cv.shaded_poly(wg, 6, hi, mid, lo, out);
        cv.line(cx - 0.72f * sx, cy, cx + 0.92f * sx, cy, pack(230, 245, 255), 0.9f);
        cv.fill_circle(cx - 0.18f * sx, cy - (0.80f - flap) * sy, 4.0f, pack(255, 220, 75), 0.9f * pulse, true);
        cv.fill_circle(cx - 0.18f * sx, cy + (0.80f - flap) * sy, 4.0f, pack(255, 220, 75), 0.9f * pulse, true);
        cv.glow_eye(cx - 0.54f * sx, cy - 0.12f * sy, 3.8f, pack(255, 195, 45), pulse);
        cv.glow_eye(cx - 0.54f * sx, cy + 0.12f * sy, 3.8f, pack(255, 195, 45), pulse);
        break;
    }
    case BossId::RiskStorage: {
        // ZONE Y / Z: RISK STORAGE — Metallic Rose-Crimson Goblin Shark with Silver Blade Snout!
        const uint32_t hi = pack(255, 165, 175), mid = pack(198, 66, 86), lo = pack(92, 24, 38), out = pack(32, 10, 16);
        Canvas::Pt bd[] = { P(-0.96f, -0.18f), P(-0.42f, -0.38f), P(0.45f, -0.28f), P(0.94f, 0.0f), P(0.45f, 0.30f), P(-0.42f, 0.26f) };
        cv.shaded_poly(bd, 6, hi, mid, lo, out);
        float ext = jaw * 0.20f;
        Canvas::Pt jw[] = { P(-0.76f - ext, 0.06f), P(-0.36f, 0.08f), P(-0.38f, 0.40f), P(-0.72f - ext, 0.30f) };
        cv.shaded_poly(jw, 4, pack(235, 240, 250), pack(135, 145, 165), lo, out);
        for (int t = 0; t < 4; ++t) cv.tooth(cx + (-0.68f - ext + t * 0.09f) * sx, cy + 0.08f * sy, 4.2f, 6.5f, true);
        cv.glow_eye(cx - 0.46f * sx, cy - 0.12f * sy, 4.5f, pack(255, 220, 55), pulse);
        break;
    }
    case BossId::VermilionCoronatus:
    default: {
        // ZONE Z' / V': VERMILION CORONATUS — Regal Crimson & Gold Leafy Seadragon!
        const uint32_t hi = pack(255, 115, 105), mid = pack(215, 32, 48), lo = pack(98, 12, 24), out = pack(30, 8, 14);
        const uint32_t gold = pack(255, 215, 80);
        Canvas::Pt prev = P(-0.74f, -0.36f);
        for (int i = 1; i <= 10; ++i) {
            float t = (float)i / 10.0f;
            float nx = -0.74f + t * 1.56f;
            float ny = std::sin(t * kPi * 2.0f + time_s * 3.0f) * 0.30f;
            Canvas::Pt cur = P(nx, ny);
            if (i % 2 == 0) {
                cv.capsule(cur.x, cur.y, cur.x + 10.0f, cur.y - 24.0f + fin_wave * 5.0f, 3.0f, gold, mid, out);
                cv.capsule(cur.x, cur.y, cur.x + 10.0f, cur.y + 24.0f - fin_wave * 5.0f, 3.0f, gold, mid, out);
            }
            cv.shaded_ellipse(cur.x, cur.y, sy * (0.21f - t * 0.09f), sy * (0.18f - t * 0.08f), hi, mid, lo, out);
            prev = cur;
        }
        (void)prev;
        cv.glow_eye(cx - 0.68f * sx, cy - 0.34f * sy, 4.8f, pack(70, 255, 150), pulse);
        break;
    }
    }

    // 3. Subtle holographic scanline sweep + tactical corner brackets (preserves full color!)
    int scan_y = (int)std::fmod(time_s * 42.0f, (float)h);
    cv.line(0, (float)scan_y, (float)w, (float)scan_y, accent, 0.22f, true);

    const float b = 9.0f;
    const uint32_t brk = boss_active ? pack(255, 70, 80) : pack(120, 62, 74);
    cv.line(4, 4, 4 + b, 4, brk, 0.85f); cv.line(4, 4, 4, 4 + b, brk, 0.85f);
    cv.line((float)w - 5, 4, (float)w - 5 - b, 4, brk, 0.85f); cv.line((float)w - 5, 4, (float)w - 5, 4 + b, brk, 0.85f);
    cv.line(4, (float)h - 5, 4 + b, (float)h - 5, brk, 0.85f); cv.line(4, (float)h - 5, 4, (float)h - 5 - b, brk, 0.85f);
    cv.line((float)w - 5, (float)h - 5, (float)w - 5 - b, (float)h - 5, brk, 0.85f); cv.line((float)w - 5, (float)h - 5, (float)w - 5, (float)h - 5 - b, brk, 0.85f);

    if (defeated) {
        cv.fill_circle(cx, cy, std::min(w, h) * 0.35f, pack(255, 140, 40), 0.35f * pulse, true);
    } else if (boss_active && hp_pct > 0.0f && hp_pct < 0.25f) {
        float warn = 0.08f + 0.08f * std::sin(time_s * 14.0f);
        for (int y = 0; y < h; y += 2) cv.line(0, (float)y, (float)w, (float)y, pack(255, 30, 40), warn, true);
    }
}
