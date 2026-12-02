#include "boss_assets.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static constexpr float kPi = 3.14159265358979323846f;

static const BossMeta kBossTable[(int)BossId::Count] = {
    { BossId::KingFossil,         "KING FOSSIL",         "COELACANTH",      0xFF3A44FFu },
    { BossId::ElectricFan,        "ELECTRIC FAN",        "SEA ANEMONE",     0xFF5533FFu },
    { BossId::ElectricFanBlue,    "ELECTRIC FAN II",     "AZURE ANEMONE",   0x33CCFFFFu },
    { BossId::DualShears,         "DUAL SHEARS",         "GIANT LOBSTER",   0xFF4422FFu },
    { BossId::FattyGlutton,       "FATTY GLUTTON",       "PIRANHA",         0xFF8822FFu },
    { BossId::TitanicLance,       "TITANIC LANCE",       "BELEMNITE SQUID", 0xFF3366FFu },
    { BossId::PricklyAngler,      "PRICKLY ANGLER",      "ANGLERFISH",      0xFFAA22FFu },
    { BossId::NeonLightIllusion,  "NEON LIGHT ILLUSION", "NAUTILUS",        0xEE44FFFFu },
    { BossId::AncientDozer,       "ANCIENT DOZER",       "TRILOBITE",       0xDD6633FFu },
    { BossId::CrustyHammer,       "CRUSTY HAMMER",       "MANTIS SHRIMP",   0xFF5544FFu },
    { BossId::DeadlyCrescent,     "DEADLY CRESCENT",     "OCEAN SUNFISH",   0xFFCC33FFu },
    { BossId::OdiousTrident,      "ODIOUS TRIDENT",      "HAMMERHEAD",      0xFF3355FFu },
    { BossId::DangerousBud,       "DANGEROUS BUD",       "NUDIBRANCH",      0xFF44AAFFu },
    { BossId::GreatThing,         "GREAT THING",         "SPERM WHALE",     0xFF2222FFu },
    { BossId::StormCauser,        "STORM CAUSER",        "MANTA RAY",       0x44AAFFFFu },
    { BossId::RiskStorage,        "RISK STORAGE",        "GOBLIN SHARK",    0xFF3333FFu },
    { BossId::VermilionCoronatus, "VERMILION CORONATUS", "SEADRAGON",       0xFF2266FFu },
};

const BossMeta& rg_boss_for_zone(int zone_index) {
    // 28 Zones A..V' mapped to their canonical Darius Gaiden bosses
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

struct Canvas {
    uint32_t* px;
    int w, h;

    static inline uint32_t pack(int r, int g, int b, int a = 255) {
        r = std::clamp(r, 0, 255);
        g = std::clamp(g, 0, 255);
        b = std::clamp(b, 0, 255);
        a = std::clamp(a, 0, 255);
        return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | (uint32_t)a;
    }

    inline void blend_px(int x, int y, uint32_t col, float alpha) {
        if (x < 0 || x >= w || y < 0 || y >= h || alpha <= 0.001f) return;
        float a = std::clamp(alpha, 0.0f, 1.0f);
        uint32_t dst = px[(size_t)y * w + x];
        int dr = (int)((dst >> 24) & 0xFFu), dg = (int)((dst >> 16) & 0xFFu), db = (int)((dst >> 8) & 0xFFu);
        int sr = (int)((col >> 24) & 0xFFu), sg = (int)((col >> 16) & 0xFFu), sb = (int)((col >> 8) & 0xFFu);
        int nr = (int)(dr + (sr - dr) * a);
        int ng = (int)(dg + (sg - dg) * a);
        int nb = (int)(db + (sb - db) * a);
        px[(size_t)y * w + x] = pack(nr, ng, nb, 255);
    }

    inline void add_px(int x, int y, uint32_t col, float alpha) {
        if (x < 0 || x >= w || y < 0 || y >= h || alpha <= 0.001f) return;
        uint32_t dst = px[(size_t)y * w + x];
        int dr = (int)((dst >> 24) & 0xFFu), dg = (int)((dst >> 16) & 0xFFu), db = (int)((dst >> 8) & 0xFFu);
        int sr = (int)((col >> 24) & 0xFFu), sg = (int)((col >> 16) & 0xFFu), sb = (int)((col >> 8) & 0xFFu);
        px[(size_t)y * w + x] = pack(dr + (int)(sr * alpha), dg + (int)(sg * alpha), db + (int)(sb * alpha), 255);
    }

    void line(float x0, float y0, float x1, float y1, uint32_t col, float alpha = 1.0f, bool additive = false) {
        float dx = x1 - x0, dy = y1 - y0;
        float steps = std::max(std::fabs(dx), std::fabs(dy));
        if (steps < 0.5f) {
            if (additive) add_px((int)x0, (int)y0, col, alpha);
            else blend_px((int)x0, (int)y0, col, alpha);
            return;
        }
        int n = (int)std::ceil(steps);
        for (int i = 0; i <= n; ++i) {
            float t = (float)i / (float)n;
            int ix = (int)std::lrint(x0 + dx * t);
            int iy = (int)std::lrint(y0 + dy * t);
            if (additive) add_px(ix, iy, col, alpha);
            else blend_px(ix, iy, col, alpha);
        }
    }

    void thick_line(float x0, float y0, float x1, float y1, uint32_t col, float alpha = 1.0f) {
        line(x0, y0, x1, y1, col, alpha, false);
        line(x0, y0 + 1, x1, y1 + 1, col, alpha * 0.45f, false);
        line(x0 + 1, y0, x1 + 1, y1, col, alpha * 0.45f, false);
    }

    void fill_circle(float cx, float cy, float r, uint32_t col, float alpha = 1.0f, bool additive = false) {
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

    void fill_ellipse(float cx, float cy, float rx, float ry, uint32_t col, float alpha = 1.0f) {
        if (rx <= 0.5f || ry <= 0.5f) return;
        int x0 = std::max(0, (int)std::floor(cx - rx - 1));
        int x1 = std::min(w - 1, (int)std::ceil(cx + rx + 1));
        int y0 = std::max(0, (int)std::floor(cy - ry - 1));
        int y1 = std::min(h - 1, (int)std::ceil(cy + ry + 1));
        for (int y = y0; y <= y1; ++y) {
            float ny = ((float)y - cy) / ry;
            for (int x = x0; x <= x1; ++x) {
                float nx = ((float)x - cx) / rx;
                float d = nx * nx + ny * ny;
                if (d <= 1.0f) {
                    float shade = 0.72f + 0.28f * (1.0f - ny * 0.7f);
                    blend_px(x, y, col, alpha * shade);
                }
            }
        }
    }

    struct Pt { float x, y; };

    void fill_poly(const Pt* pts, int n, uint32_t fill_col, float fill_a, uint32_t edge_col, float edge_a) {
        if (n < 3) return;
        float miny = pts[0].y, maxy = pts[0].y;
        for (int i = 1; i < n; ++i) {
            miny = std::min(miny, pts[i].y);
            maxy = std::max(maxy, pts[i].y);
        }
        int iy0 = std::max(0, (int)std::floor(miny));
        int iy1 = std::min(h - 1, (int)std::ceil(maxy));
        float xs[32];
        for (int y = iy0; y <= iy1; ++y) {
            float fy = (float)y + 0.5f;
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
                    blend_px(x, y, fill_col, fill_a);
                }
            }
        }
        if (edge_a > 0.01f) {
            for (int i = 0; i < n; ++i) {
                const Pt& a = pts[i];
                const Pt& b = pts[(i + 1) % n];
                line(a.x, a.y, b.x, b.y, edge_col, edge_a, false);
            }
        }
    }

    void glow_eye(float cx, float cy, float r, uint32_t col, float pulse) {
        fill_circle(cx, cy, r * 2.2f, col, 0.25f * pulse, true);
        fill_circle(cx, cy, r, col, 0.95f, false);
        fill_circle(cx - r * 0.25f, cy - r * 0.25f, std::max(1.2f, r * 0.4f), 0xFFFFFFFFu, 0.9f, false);
    }

    void draw_rib_grid(float cx, float cy, float rx, float ry, int ribs, uint32_t wire, float alpha) {
        for (int i = -ribs; i <= ribs; ++i) {
            float t = (float)i / (float)(ribs + 1);
            float x = cx + t * rx;
            float hh = ry * std::sqrt(std::max(0.0f, 1.0f - t * t));
            line(x, cy - hh, x, cy + hh, wire, alpha, true);
        }
        line(cx - rx * 0.92f, cy, cx + rx * 0.92f, cy, wire, alpha * 0.9f, true);
    }
};

} // namespace

void rg_boss_render_portrait(uint32_t* rgba, int w, int h,
                             BossId id, float time_s,
                             bool boss_active, float hp_pct,
                             bool hit_flash, bool defeated)
{
    if (!rgba || w <= 4 || h <= 4) return;
    Canvas cv{ rgba, w, h };

    const BossMeta& meta = kBossTable[std::clamp((int)id, 0, (int)BossId::Count - 1)];
    uint32_t accent = meta.accent_rgba;
    if (hit_flash) accent = 0xFFFFFFFFu;
    else if (defeated) accent = 0xFF6622FFu;

    // 1. Tactical dark crimson/slate backdrop + holographic grid
    const uint32_t bg0 = Canvas::pack(12, 10, 16);
    const uint32_t bg1 = Canvas::pack(22, 11, 17);
    for (int y = 0; y < h; ++y) {
        uint32_t row_c = (y % 4 == 0) ? bg1 : bg0;
        for (int x = 0; x < w; ++x) {
            rgba[(size_t)y * w + x] = row_c;
        }
    }
    const uint32_t grid_c = Canvas::pack(70, 22, 30);
    for (int x = 16; x < w; x += 22) cv.line((float)x, 0, (float)x, (float)h, grid_c, 0.35f);
    for (int y = 16; y < h; y += 22) cv.line(0, (float)y, (float)w, (float)y, grid_c, 0.35f);

    // Coordinate helpers (normalized -1..+1 mapped to portrait box)
    const float bob = std::sin(time_s * 2.4f) * (h * 0.035f);
    const float cx = w * 0.50f;
    const float cy = h * 0.52f + bob;
    const float sx = w * 0.42f;
    const float sy = h * 0.40f;
    const float pulse = 0.72f + 0.28f * std::sin(time_s * (boss_active ? 7.5f : 3.0f));
    const float fin_wave = std::sin(time_s * 4.2f);
    const float jaw_open = (0.5f + 0.5f * std::sin(time_s * (boss_active ? 5.0f : 2.2f)));

    // Metallic armor fill & biomechanical red wireframe colors
    uint32_t armor_dark  = hit_flash ? 0xD8D8E8FFu : Canvas::pack(42, 46, 56);
    uint32_t armor_mid   = hit_flash ? 0xFFFFFFFFu : Canvas::pack(74, 80, 94);
    uint32_t armor_light = hit_flash ? 0xFFFFFFFFu : Canvas::pack(128, 136, 152);
    uint32_t wire        = hit_flash ? 0xFFFFFFFFu : accent;

    auto P = [&](float nx, float ny) -> Canvas::Pt { return { cx + nx * sx, cy + ny * sy }; };

    // 2. Draw unique articulated biomechanical boss silhouette + wireframe per BossId!
    switch (id) {
    case BossId::KingFossil: {
        // Iconic Coelacanth (matching bezel_ref.jpg!)
        Canvas::Pt dorsal[] = { P(-0.18f, -0.35f), P(0.18f, -0.82f + fin_wave * 0.08f), P(0.45f, -0.68f + fin_wave * 0.06f), P(0.32f, -0.25f) };
        cv.fill_poly(dorsal, 4, armor_dark, 0.92f, armor_light, 0.9f);
        for (int i = 0; i < 4; ++i) {
            float t = (float)i / 3.0f;
            cv.line(cx + (-0.10f + t * 0.35f) * sx, cy - 0.32f * sy,
                    cx + (0.18f + t * 0.24f) * sx, cy + (-0.76f + t * 0.12f + fin_wave * 0.07f) * sy, wire, 0.75f, true);
        }
        // Tail & rear body
        Canvas::Pt tail[] = { P(0.50f, -0.22f), P(0.98f, -0.45f + fin_wave * 0.10f), P(0.92f, 0.0f), P(0.98f, 0.45f + fin_wave * 0.10f), P(0.50f, 0.24f) };
        cv.fill_poly(tail, 5, armor_dark, 0.9f, wire, 0.85f);
        // Main armored hull
        Canvas::Pt body[] = {
            P(-0.88f, 0.04f), P(-0.62f, -0.30f), P(-0.12f, -0.44f), P(0.55f, -0.30f),
            P(0.68f, 0.02f), P(0.52f, 0.34f), P(-0.15f, 0.38f), P(-0.62f, 0.26f)
        };
        cv.fill_poly(body, 8, armor_mid, 0.95f, armor_light, 0.95f);
        cv.draw_rib_grid(cx + 0.10f * sx, cy, sx * 0.48f, sy * 0.32f, 4, wire, 0.55f);
        // Animated articulated lower jaw + teeth
        float j = jaw_open * 0.16f;
        Canvas::Pt jaw[] = { P(-0.86f, 0.14f + j), P(-0.42f, 0.22f + j * 0.4f), P(-0.46f, 0.38f + j * 0.5f), P(-0.82f, 0.28f + j) };
        cv.fill_poly(jaw, 4, armor_dark, 0.95f, armor_light, 0.95f);
        for (int t = 0; t < 4; ++t) {
            float tx = -0.80f + t * 0.09f;
            cv.line(cx + tx * sx, cy + 0.12f * sy, cx + (tx + 0.03f) * sx, cy + (0.20f + j * 0.5f) * sy, 0xFFFFFFFFu, 0.9f);
        }
        // Pectoral fin (animated)
        Canvas::Pt pfin[] = { P(-0.08f, 0.18f), P(0.32f, 0.62f - fin_wave * 0.09f), P(0.48f, 0.46f - fin_wave * 0.06f), P(0.18f, 0.16f) };
        cv.fill_poly(pfin, 4, armor_dark, 0.92f, armor_light, 0.9f);
        // Armored gill plate & glowing eye
        cv.line(cx - 0.30f * sx, cy - 0.36f * sy, cx - 0.22f * sx, cy + 0.30f * sy, wire, 0.9f, true);
        cv.glow_eye(cx - 0.54f * sx, cy - 0.10f * sy, std::max(3.5f, sy * 0.12f), wire, pulse);
        break;
    }
    case BossId::ElectricFan:
    case BossId::ElectricFanBlue: {
        // Sea Anemone: central armored stalk + 12 swaying electric tentacles
        cv.fill_ellipse(cx, cy + 0.26f * sy, sx * 0.44f, sy * 0.30f, armor_mid, 0.95f);
        cv.draw_rib_grid(cx, cy + 0.26f * sy, sx * 0.40f, sy * 0.25f, 4, wire, 0.6f);
        for (int i = 0; i < 11; ++i) {
            float a = -kPi * 0.88f + (float)i * (kPi * 0.76f / 10.0f);
            float sway = std::sin(time_s * 4.5f + i * 0.7f) * 0.16f;
            float x0 = cx + std::cos(a) * sx * 0.30f;
            float y0 = cy + 0.12f * sy + std::sin(a) * sy * 0.16f;
            float x1 = cx + std::cos(a + sway) * sx * 0.86f;
            float y1 = cy - 0.05f * sy + std::sin(a + sway) * sy * 0.78f;
            cv.thick_line(x0, y0, x1, y1, armor_light, 0.85f);
            cv.line(x0, y0, x1, y1, wire, 0.8f, true);
            cv.fill_circle(x1, y1, 3.0f, wire, pulse, true);
        }
        cv.glow_eye(cx, cy + 0.16f * sy, std::max(4.5f, sy * 0.16f), wire, pulse);
        break;
    }
    case BossId::DualShears: {
        // Giant Lobster: segmented tail + dual snapping mechanical claws!
        for (int seg = 0; seg < 4; ++seg) {
            float ox = 0.20f + seg * 0.18f;
            cv.fill_ellipse(cx + ox * sx, cy + seg * 0.03f * sy, sx * (0.24f - seg * 0.03f), sy * (0.28f - seg * 0.04f), armor_mid, 0.92f);
            cv.line(cx + ox * sx, cy - 0.25f * sy, cx + ox * sx, cy + 0.25f * sy, wire, 0.7f, true);
        }
        // Upper & lower massive claws snapping
        float snap = jaw_open * 0.18f;
        Canvas::Pt claw_u[] = { P(-0.15f, -0.18f), P(-0.62f, -0.52f), P(-0.92f, -0.34f - snap), P(-0.56f, -0.18f), P(-0.88f, -0.08f + snap), P(-0.48f, -0.02f) };
        Canvas::Pt claw_d[] = { P(-0.15f,  0.18f), P(-0.62f,  0.52f), P(-0.92f,  0.34f + snap), P(-0.56f,  0.18f), P(-0.88f,  0.08f - snap), P(-0.48f,  0.02f) };
        cv.fill_poly(claw_u, 6, armor_dark, 0.95f, armor_light, 0.95f);
        cv.fill_poly(claw_d, 6, armor_dark, 0.95f, armor_light, 0.95f);
        cv.glow_eye(cx - 0.12f * sx, cy - 0.14f * sy, 3.5f, wire, pulse);
        cv.glow_eye(cx - 0.12f * sx, cy + 0.14f * sy, 3.5f, wire, pulse);
        break;
    }
    case BossId::FattyGlutton: {
        // Heavy Armored Piranha with huge chomping maw
        Canvas::Pt fin_t[] = { P(-0.10f, -0.48f), P(0.28f, -0.82f + fin_wave * 0.08f), P(0.45f, -0.40f) };
        cv.fill_poly(fin_t, 3, armor_dark, 0.9f, wire, 0.9f);
        cv.fill_ellipse(cx + 0.04f * sx, cy, sx * 0.62f, sy * 0.56f, armor_mid, 0.95f);
        cv.draw_rib_grid(cx + 0.04f * sx, cy, sx * 0.54f, sy * 0.46f, 4, wire, 0.55f);
        // Tail
        Canvas::Pt tail[] = { P(0.58f, 0.0f), P(0.95f, -0.38f + fin_wave * 0.1f), P(0.95f, 0.38f + fin_wave * 0.1f) };
        cv.fill_poly(tail, 3, armor_dark, 0.9f, armor_light, 0.9f);
        // Huge chomping jaw
        float j = jaw_open * 0.22f;
        Canvas::Pt maw[] = { P(-0.82f, 0.05f + j), P(-0.34f, 0.05f), P(-0.36f, 0.42f + j * 0.4f), P(-0.76f, 0.34f + j) };
        cv.fill_poly(maw, 4, armor_dark, 0.95f, armor_light, 0.95f);
        for (int t = 0; t < 5; ++t) {
            float tx = -0.76f + t * 0.09f;
            cv.line(cx + tx * sx, cy + 0.02f * sy, cx + (tx + 0.03f) * sx, cy + (0.14f + j * 0.5f) * sy, 0xFFFFFFFFu, 0.95f);
        }
        cv.glow_eye(cx - 0.34f * sx, cy - 0.22f * sy, 4.5f, wire, pulse);
        break;
    }
    case BossId::TitanicLance: {
        // Belemnite / Orthoceras armored missile-squid
        Canvas::Pt shell[] = { P(-0.08f, -0.32f), P(0.96f, 0.0f), P(-0.08f, 0.32f), P(-0.30f, 0.22f), P(-0.30f, -0.22f) };
        cv.fill_poly(shell, 5, armor_mid, 0.95f, armor_light, 0.95f);
        for (int r = 0; r < 5; ++r) {
            float rx = -0.05f + r * 0.19f;
            float hh = 0.30f * (1.0f - (float)r * 0.16f);
            cv.line(cx + rx * sx, cy - hh * sy, cx + rx * sx, cy + hh * sy, wire, 0.8f, true);
        }
        // Flowing front tentacles
        for (int t = -2; t <= 2; ++t) {
            float y0 = cy + t * 0.09f * sy;
            float wave = std::sin(time_s * 5.0f + t * 0.9f) * 0.14f;
            cv.thick_line(cx - 0.28f * sx, y0, cx - 0.90f * sx, y0 + (t * 0.10f + wave) * sy, wire, 0.85f);
        }
        cv.glow_eye(cx - 0.18f * sx, cy - 0.06f * sy, 4.0f, wire, pulse);
        break;
    }
    case BossId::PricklyAngler: {
        // Anglerfish with glowing bioluminescent lure!
        cv.fill_ellipse(cx + 0.05f * sx, cy + 0.06f * sy, sx * 0.58f, sy * 0.48f, armor_mid, 0.95f);
        cv.draw_rib_grid(cx + 0.05f * sx, cy + 0.06f * sy, sx * 0.48f, sy * 0.40f, 3, wire, 0.55f);
        // Antenna & pulsing lure
        float lx = cx - 0.72f * sx + std::sin(time_s * 3.5f) * 6.0f;
        float ly = cy - 0.44f * sy + std::cos(time_s * 3.5f) * 4.0f;
        cv.thick_line(cx - 0.10f * sx, cy - 0.40f * sy, cx - 0.38f * sx, cy - 0.74f * sy, armor_light, 0.9f);
        cv.thick_line(cx - 0.38f * sx, cy - 0.74f * sy, lx, ly, armor_light, 0.9f);
        cv.glow_eye(lx, ly, 5.5f, 0xFFFF66FFu, pulse);
        // Spiky jaw
        float j = jaw_open * 0.18f;
        Canvas::Pt jaw[] = { P(-0.68f, 0.16f + j), P(-0.22f, 0.26f), P(-0.28f, 0.48f), P(-0.62f, 0.38f + j) };
        cv.fill_poly(jaw, 4, armor_dark, 0.95f, wire, 0.9f);
        cv.glow_eye(cx - 0.32f * sx, cy - 0.12f * sy, 4.0f, wire, pulse);
        break;
    }
    case BossId::NeonLightIllusion: {
        // Nautilus spiral shell + pulsing neon core
        cv.fill_circle(cx + 0.10f * sx, cy - 0.04f * sy, sy * 0.58f, armor_mid, 0.95f);
        for (int i = 0; i < 24; ++i) {
            float a0 = (float)i * 0.45f + time_s * 0.8f;
            float a1 = a0 + 0.45f;
            float r0 = sy * (0.10f + 0.020f * i);
            float r1 = sy * (0.10f + 0.020f * (i + 1));
            cv.line(cx + 0.10f * sx + std::cos(a0) * r0, cy - 0.04f * sy + std::sin(a0) * r0,
                    cx + 0.10f * sx + std::cos(a1) * r1, cy - 0.04f * sy + std::sin(a1) * r1, wire, 0.9f, true);
        }
        for (int t = 0; t < 5; ++t) {
            float wave = std::sin(time_s * 4.5f + t) * 0.12f;
            cv.thick_line(cx - 0.30f * sx, cy + (0.08f + t * 0.08f) * sy,
                          cx - 0.86f * sx, cy + (0.04f + t * 0.12f + wave) * sy, wire, 0.8f);
        }
        cv.glow_eye(cx - 0.22f * sx, cy + 0.04f * sy, 4.2f, wire, pulse);
        break;
    }
    case BossId::AncientDozer: {
        // Armored Trilobite / Horseshoe Crab
        Canvas::Pt dome[] = { P(-0.88f, 0.20f), P(-0.55f, -0.45f), P(0.35f, -0.52f), P(0.88f, -0.10f), P(0.82f, 0.30f), P(-0.80f, 0.34f) };
        cv.fill_poly(dome, 6, armor_mid, 0.95f, armor_light, 0.95f);
        for (int r = -3; r <= 3; ++r) {
            float rx = r * 0.22f;
            cv.line(cx + rx * sx, cy - 0.44f * sy, cx + rx * sx, cy + 0.30f * sy, wire, 0.75f, true);
        }
        // Moving mechanical legs underneath
        for (int l = 0; l < 6; ++l) {
            float lx = -0.55f + l * 0.22f;
            float step = std::sin(time_s * 6.0f + l * 1.2f) * 0.10f;
            cv.thick_line(cx + lx * sx, cy + 0.28f * sy, cx + (lx - 0.08f + step) * sx, cy + 0.62f * sy, armor_light, 0.9f);
        }
        cv.glow_eye(cx - 0.48f * sx, cy - 0.06f * sy, 4.2f, wire, pulse);
        break;
    }
    case BossId::CrustyHammer: {
        // Mantis Shrimp with spring-loaded hammer arms
        Canvas::Pt body[] = { P(-0.48f, -0.20f), P(0.30f, -0.35f), P(0.86f, -0.05f), P(0.75f, 0.30f), P(-0.40f, 0.22f) };
        cv.fill_poly(body, 5, armor_mid, 0.95f, armor_light, 0.95f);
        cv.draw_rib_grid(cx + 0.18f * sx, cy, sx * 0.50f, sy * 0.26f, 4, wire, 0.65f);
        float punch = std::max(0.0f, std::sin(time_s * 5.0f)) * 0.26f;
        Canvas::Pt hammer[] = { P(-0.36f, 0.08f), P(-0.68f - punch, 0.26f), P(-0.88f - punch, 0.02f), P(-0.66f - punch, -0.14f) };
        cv.fill_poly(hammer, 4, armor_dark, 0.95f, wire, 0.95f);
        cv.glow_eye(cx - 0.44f * sx, cy - 0.24f * sy, 4.0f, wire, pulse);
        break;
    }
    case BossId::DeadlyCrescent: {
        // Ocean Sunfish (tall vertical disc with huge dorsal & ventral fins)
        Canvas::Pt top_fin[] = { P(-0.08f, -0.38f), P(0.28f, -0.90f + fin_wave * 0.08f), P(0.45f, -0.36f) };
        Canvas::Pt bot_fin[] = { P(-0.08f,  0.38f), P(0.28f,  0.90f - fin_wave * 0.08f), P(0.45f,  0.36f) };
        cv.fill_poly(top_fin, 3, armor_dark, 0.92f, armor_light, 0.9f);
        cv.fill_poly(bot_fin, 3, armor_dark, 0.92f, armor_light, 0.9f);
        cv.fill_ellipse(cx, cy, sx * 0.54f, sy * 0.52f, armor_mid, 0.95f);
        cv.draw_rib_grid(cx, cy, sx * 0.46f, sy * 0.44f, 4, wire, 0.65f);
        cv.glow_eye(cx - 0.26f * sx, cy - 0.14f * sy, 4.5f, wire, pulse);
        break;
    }
    case BossId::OdiousTrident: {
        // Hammerhead Shark
        Canvas::Pt dorsal[] = { P(-0.06f, -0.26f), P(0.22f, -0.78f + fin_wave * 0.06f), P(0.36f, -0.22f) };
        cv.fill_poly(dorsal, 3, armor_dark, 0.95f, armor_light, 0.95f);
        Canvas::Pt tail[] = { P(0.55f, 0.0f), P(0.96f, -0.50f + fin_wave * 0.1f), P(0.84f, 0.0f), P(0.94f, 0.36f + fin_wave * 0.1f) };
        cv.fill_poly(tail, 4, armor_dark, 0.95f, wire, 0.9f);
        Canvas::Pt body[] = { P(-0.78f, -0.04f), P(-0.20f, -0.28f), P(0.60f, -0.14f), P(0.60f, 0.16f), P(-0.20f, 0.28f), P(-0.78f, 0.10f) };
        cv.fill_poly(body, 6, armor_mid, 0.95f, armor_light, 0.95f);
        // Hammerhead T-bar
        Canvas::Pt hammer[] = { P(-0.88f, -0.34f), P(-0.62f, -0.30f), P(-0.62f, 0.30f), P(-0.88f, 0.34f) };
        cv.fill_poly(hammer, 4, armor_dark, 0.95f, wire, 0.95f);
        cv.glow_eye(cx - 0.78f * sx, cy - 0.24f * sy, 3.5f, wire, pulse);
        cv.glow_eye(cx - 0.78f * sx, cy + 0.24f * sy, 3.5f, wire, pulse);
        break;
    }
    case BossId::DangerousBud: {
        // Bioluminescent Nudibranch / Sea Slug with waving cerata plumes
        cv.fill_ellipse(cx, cy + 0.18f * sy, sx * 0.72f, sy * 0.30f, armor_mid, 0.95f);
        cv.draw_rib_grid(cx, cy + 0.18f * sy, sx * 0.62f, sy * 0.24f, 5, wire, 0.6f);
        for (int i = 0; i < 7; ++i) {
            float bx = -0.45f + i * 0.16f;
            float sway = std::sin(time_s * 4.0f + i * 0.8f) * 0.12f;
            cv.thick_line(cx + bx * sx, cy - 0.04f * sy, cx + (bx + sway) * sx, cy - 0.62f * sy, wire, 0.9f);
            cv.fill_circle(cx + (bx + sway) * sx, cy - 0.62f * sy, 3.2f, wire, pulse, true);
        }
        cv.glow_eye(cx - 0.52f * sx, cy + 0.08f * sy, 3.8f, wire, pulse);
        break;
    }
    case BossId::GreatThing: {
        // Legendary Final Boss: GREAT THING (Colossal Armored Sperm Whale!)
        Canvas::Pt tail[] = { P(0.62f, 0.0f), P(0.98f, -0.48f + fin_wave * 0.08f), P(0.88f, 0.0f), P(0.98f, 0.48f + fin_wave * 0.08f) };
        cv.fill_poly(tail, 4, armor_dark, 0.95f, wire, 0.95f);
        // Massive blocky armored head + hull
        Canvas::Pt whale[] = {
            P(-0.92f, -0.36f), P(-0.84f, -0.52f), P(0.18f, -0.50f), P(0.70f, -0.18f),
            P(0.70f, 0.22f), P(0.10f, 0.34f), P(-0.46f, 0.22f), P(-0.92f, 0.14f)
        };
        cv.fill_poly(whale, 8, armor_mid, 0.96f, armor_light, 0.98f);
        cv.draw_rib_grid(cx - 0.12f * sx, cy - 0.08f * sy, sx * 0.68f, sy * 0.38f, 6, wire, 0.65f);
        // Heavy armored lower jaw
        float j = jaw_open * 0.16f;
        Canvas::Pt jaw[] = { P(-0.88f, 0.20f + j), P(-0.34f, 0.24f), P(-0.36f, 0.44f + j * 0.4f), P(-0.84f, 0.36f + j) };
        cv.fill_poly(jaw, 4, armor_dark, 0.95f, wire, 0.95f);
        // Missile bay glow slits + menacing crimson eye
        cv.line(cx - 0.78f * sx, cy - 0.24f * sy, cx - 0.12f * sx, cy - 0.24f * sy, wire, 0.95f, true);
        cv.glow_eye(cx - 0.56f * sx, cy + 0.02f * sy, 5.0f, 0xFF2222FFu, pulse);
        break;
    }
    case BossId::StormCauser: {
        // Manta Ray / Sea Devil with sweeping wings
        float flap = fin_wave * 0.20f;
        Canvas::Pt wings[] = {
            P(-0.76f, 0.0f), P(-0.18f, -0.82f + flap), P(0.36f, -0.26f),
            P(0.95f, 0.0f), P(0.36f, 0.26f), P(-0.18f, 0.82f - flap)
        };
        cv.fill_poly(wings, 6, armor_mid, 0.95f, armor_light, 0.95f);
        cv.line(cx - 0.72f * sx, cy, cx + 0.92f * sx, cy, wire, 0.9f, true);
        cv.line(cx - 0.18f * sx, cy - (0.78f - flap) * sy, cx - 0.18f * sx, cy + (0.78f - flap) * sy, wire, 0.7f, true);
        cv.glow_eye(cx - 0.54f * sx, cy - 0.12f * sy, 3.6f, wire, pulse);
        cv.glow_eye(cx - 0.54f * sx, cy + 0.12f * sy, 3.6f, wire, pulse);
        break;
    }
    case BossId::RiskStorage: {
        // Goblin Shark with protruding blade snout & extendable jaw
        Canvas::Pt body[] = { P(-0.96f, -0.18f), P(-0.42f, -0.36f), P(0.45f, -0.28f), P(0.92f, 0.0f), P(0.45f, 0.30f), P(-0.42f, 0.26f) };
        cv.fill_poly(body, 6, armor_mid, 0.95f, armor_light, 0.95f);
        cv.draw_rib_grid(cx + 0.06f * sx, cy, sx * 0.56f, sy * 0.26f, 5, wire, 0.65f);
        float ext = jaw_open * 0.20f;
        Canvas::Pt jaw[] = { P(-0.76f - ext, 0.06f), P(-0.36f, 0.08f), P(-0.38f, 0.38f), P(-0.72f - ext, 0.28f) };
        cv.fill_poly(jaw, 4, armor_dark, 0.95f, wire, 0.95f);
        cv.glow_eye(cx - 0.46f * sx, cy - 0.12f * sy, 4.2f, wire, pulse);
        break;
    }
    case BossId::VermilionCoronatus:
    default: {
        // Leafy Seadragon: sinuous S-curved biomechanical dragon
        Canvas::Pt prev = P(-0.74f, -0.36f);
        for (int i = 1; i <= 10; ++i) {
            float t = (float)i / 10.0f;
            float nx = -0.74f + t * 1.56f;
            float ny = std::sin(t * kPi * 2.0f + time_s * 3.0f) * 0.30f;
            Canvas::Pt cur = P(nx, ny);
            cv.fill_circle(cur.x, cur.y, sy * (0.20f - t * 0.10f), armor_mid, 0.95f);
            cv.thick_line(prev.x, prev.y, cur.x, cur.y, wire, 0.9f);
            // Leafy biomechanical appendages
            if (i % 2 == 0) {
                cv.line(cur.x, cur.y, cur.x + 8.0f, cur.y - 22.0f + fin_wave * 5.0f, wire, 0.85f, true);
                cv.line(cur.x, cur.y, cur.x + 8.0f, cur.y + 22.0f - fin_wave * 5.0f, wire, 0.85f, true);
            }
            prev = cur;
        }
        cv.glow_eye(cx - 0.68f * sx, cy - 0.34f * sy, 4.4f, wire, pulse);
        break;
    }
    }

    // 3. Holographic CRT scanline sweep & tactical target brackets
    int scan_y = (int)std::fmod(time_s * 48.0f, (float)h);
    cv.line(0, (float)scan_y, (float)w, (float)scan_y, wire, 0.30f, true);
    cv.line(0, (float)((scan_y + 1) % h), (float)w, (float)((scan_y + 1) % h), wire, 0.16f, true);

    // Corner targeting brackets
    const float b = 10.0f;
    const uint32_t brk = boss_active ? wire : Canvas::pack(140, 48, 56);
    cv.line(4, 4, 4 + b, 4, brk, 0.85f); cv.line(4, 4, 4, 4 + b, brk, 0.85f);
    cv.line((float)w - 5, 4, (float)w - 5 - b, 4, brk, 0.85f); cv.line((float)w - 5, 4, (float)w - 5, 4 + b, brk, 0.85f);
    cv.line(4, (float)h - 5, 4 + b, (float)h - 5, brk, 0.85f); cv.line(4, (float)h - 5, 4, (float)h - 5 - b, brk, 0.85f);
    cv.line((float)w - 5, (float)h - 5, (float)w - 5 - b, (float)h - 5, brk, 0.85f); cv.line((float)w - 5, (float)h - 5, (float)w - 5, (float)h - 5 - b, brk, 0.85f);

    // Subtle HP-reactive critical pulse overlay when boss HP < 25%
    if (boss_active && hp_pct > 0.0f && hp_pct < 0.25f) {
        float warn = 0.10f + 0.10f * std::sin(time_s * 14.0f);
        for (int y = 0; y < h; y += 2) {
            cv.line(0, (float)y, (float)w, (float)y, 0xFF1122FFu, warn, true);
        }
    }
}
