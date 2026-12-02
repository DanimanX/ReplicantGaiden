#pragma once
#include <cstdint>

// All 17 iconic biomechanical aquatic bosses of Darius Gaiden mapped to all 28 Zones (A..V').
enum class BossId : int {
    KingFossil = 0,       // Zone A  (Coelacanth)
    ElectricFan,          // Zone B  (Sea Anemone)
    ElectricFanBlue,      // Zone C  (Blue Sea Anemone)
    DualShears,           // Zone D  (Giant Lobster)
    FattyGlutton,         // Zone E  (Piranha)
    TitanicLance,         // Zone F  (Belemnite Squid)
    PricklyAngler,        // Zone G/I (Anglerfish)
    NeonLightIllusion,    // Zone H/J (Nautilus)
    AncientDozer,         // Zone K/M (Trilobite)
    CrustyHammer,         // Zone L/N/O (Mantis Shrimp)
    DeadlyCrescent,       // Zone P/S (Ocean Sunfish)
    OdiousTrident,        // Zone Q/T (Hammerhead Shark)
    DangerousBud,         // Zone R/U (Nudibranch)
    GreatThing,           // Zone V  (Sperm Whale)
    StormCauser,          // Zone W/X (Manta Ray)
    RiskStorage,          // Zone Y/Z (Goblin Shark)
    VermilionCoronatus,   // Zone Z'/V' (Leafy Seadragon)
    Count
};

struct BossMeta {
    BossId id;
    const char* name;
    const char* species;
    uint32_t accent_rgba; // Primary bioluminescent / wireframe tint
};

// Map Darius Gaiden zone index (0..27 = A..V') to its boss metadata.
const BossMeta& rg_boss_for_zone(int zone_index);

// Render an animated holographic biomechanical boss miniature into a packed 0xRRGGBBAA buffer.
// `time_s`: monotonic animation clock in seconds.
// `hp_pct`: 0.0..1.0 (when boss_active is true, affects core glow & warning intensity).
// `hit_flash`: true during damage flash frames.
// `defeated`: true during boss destruction sequence.
void rg_boss_render_portrait(uint32_t* rgba, int w, int h,
                             BossId id, float time_s,
                             bool boss_active, float hp_pct,
                             bool hit_flash, bool defeated);
