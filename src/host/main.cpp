// ReplicantGaiden host: window, input, pacing, settings, in-game menu.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
extern "C" {
#include "f3.h"
#include "f3_video.h"
}
#include "settings.h"

static f3_machine_t M;

static std::string find_rom(const Settings& s, int argc, char** argv) {
    for (int i = 1; i < argc; i++)
        if (argv[i][0] != '-' && std::strstr(argv[i], ".zip")) return argv[i];
    if (!s.rom.empty()) return s.rom;
    for (const char* p : {"dariusg.zip", "roms/dariusg.zip"}) {
        FILE* f = std::fopen(p, "rb");
        if (f) { std::fclose(f); return p; }
    }
    return "";
}

struct MenuItem { const char* name; };

int main(int argc, char** argv) {
    Settings st;
    st.load("settings.ini");
    std::string rom = find_rom(st, argc, argv);
    if (rom.empty()) {
        std::fprintf(stderr, "ReplicantGaiden: ROM not found. Put your dariusg.zip next to the executable, "
                             "in roms/, or pass it as an argument (or rom= in settings.ini).\n");
        return 1;
    }
    char err[256];
    if (f3_init(&M, rom.c_str(), err, sizeof err)) {
        std::fprintf(stderr, "ReplicantGaiden: %s\n", err);
        return 1;
    }
    f3_eeprom_load(&M, "eeprom.nv");

    // --headless N out.ppm [scale]: run N frames without a window, write the last frame (CI smoke test)
    for (int i = 1; i + 2 < argc; i++) {
        if (std::strcmp(argv[i], "--headless") != 0) continue;
        int n = std::atoi(argv[i + 1]);
        int sc = (i + 3 < argc && argv[i + 3][0] != '-') ? std::atoi(argv[i + 3]) : 1;
        if (sc < 1 || sc > 4) sc = 1;
        // --press KEY:from-to (frames); KEY = 5 coin, 1/2 start, u/d/l/r stick, z/x/c/v buttons
        struct Press { char k; int a, b; };
        std::vector<Press> presses;
        for (int j = 1; j + 1 < argc; j++) {
            Press pr; if (std::strcmp(argv[j], "--press") == 0 && std::sscanf(argv[j + 1], "%c:%d-%d", &pr.k, &pr.a, &pr.b) == 3) presses.push_back(pr);
        }
        for (int f = 0; f < n; f++) {
            M.in0 = 0xFFFF; M.in1 = 0xFFFF; M.coin_pins = 0xFE;
            for (auto& pr : presses) {
                if (f < pr.a || f > pr.b) continue;
                switch (pr.k) {
                case '5': M.coin_pins &= (uint8_t)~0x10; break;
                case '1': M.in0 &= (uint16_t)~(1u << 12); break;
                case '2': M.in0 &= (uint16_t)~(1u << 13); break;
                case 'z': M.in0 &= (uint16_t)~(1u << 0); break;
                case 'x': M.in0 &= (uint16_t)~(1u << 1); break;
                case 'u': M.in1 &= (uint16_t)~(1u << 0); break;
                case 'd': M.in1 &= (uint16_t)~(1u << 1); break;
                case 'l': M.in1 &= (uint16_t)~(1u << 2); break;
                case 'r': M.in1 &= (uint16_t)~(1u << 3); break;
                }
            }
            f3_run_frame(&M);
        }
        std::vector<uint32_t> img((size_t)F3V_WIDTH * F3V_HEIGHT * sc * sc);
        f3v_inputs_t in = {};
        in.tilemap = M.rs.tilemap; in.tilemap_hi = M.rs.tilemap_hi;
        in.sprites = M.rs.sprites; in.sprites_hi = M.rs.sprites_hi;
        in.pal = M.pal; in.spr = M.spr; in.pf = M.pf; in.text = M.text; in.chr = M.chr;
        in.line = M.line; in.pivot = M.pivot; in.ctrl = M.vc;
        f3v_render(&in, img.data(), sc);
        FILE* o = std::fopen(argv[i + 2], "wb");
        if (!o) { std::perror("open output"); return 1; }
        std::fprintf(o, "P6\n%d %d\n255\n", F3V_WIDTH * sc, F3V_HEIGHT * sc);
        for (uint32_t px : img) { unsigned char c[3] = {(unsigned char)(px >> 24), (unsigned char)(px >> 16), (unsigned char)(px >> 8)}; std::fwrite(c, 1, 3, o); }
        std::fclose(o);
        f3_free(&M);
        return 0;
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* win = SDL_CreateWindow("ReplicantGaiden", 320 * st.window_scale * 4 / 3 * 1, 240 * st.window_scale,
                                       SDL_WINDOW_RESIZABLE);
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, nullptr) : nullptr;
    if (!ren) { std::fprintf(stderr, "window failed: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderVSync(ren, 0);
    if (st.fullscreen) SDL_SetWindowFullscreen(win, true);

    int tex_scale = 0;
    SDL_Texture* tex = nullptr;
    std::vector<uint32_t> pix;
    bool menu = false; int sel = 0;
    bool running = true, paused = false;
    Uint64 last = SDL_GetTicksNS();
    double acc = 0;
    const double frame_ns = 1e9 / 58.94;
    double fps = 0; int fps_frames = 0; Uint64 fps_t = last;
    const int NITEMS = 5;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                SDL_Keycode k = e.key.key;
                if (k == SDLK_ESCAPE || k == SDLK_TAB) menu = !menu;
                else if (k == SDLK_F11) { st.fullscreen = !st.fullscreen; SDL_SetWindowFullscreen(win, st.fullscreen); }
                else if (k == SDLK_P) paused = !paused;
                else if (menu) {
                    if (k == SDLK_UP) sel = (sel + NITEMS - 1) % NITEMS;
                    if (k == SDLK_DOWN) sel = (sel + 1) % NITEMS;
                    int d = (k == SDLK_RIGHT) - (k == SDLK_LEFT);
                    if (d || k == SDLK_RETURN) {
                        if (!d) d = 1;
                        if (sel == 0) st.render_scale = (st.render_scale - 1 + d + 4) % 4 + 1;
                        if (sel == 1) st.aspect = (st.aspect + d + 3) % 3;
                        if (sel == 2) st.linear = !st.linear;
                        if (sel == 3) st.show_fps = !st.show_fps;
                        if (sel == 4) { st.save("settings.ini"); menu = false; }
                    }
                }
            }
        }
        // input (active low)
        const bool* ks = SDL_GetKeyboardState(nullptr);
        uint16_t in0 = 0xFFFF, in1 = 0xFFFF;
        auto hold = [&](uint16_t& r, int bit, bool on) { if (on && !menu) r &= (uint16_t)~(1u << bit); };
        hold(in0, 0, ks[SDL_SCANCODE_Z]);  hold(in0, 1, ks[SDL_SCANCODE_X]);
        hold(in0, 2, ks[SDL_SCANCODE_C]);  hold(in0, 3, ks[SDL_SCANCODE_V]);
        hold(in0, 12, ks[SDL_SCANCODE_1]); hold(in0, 13, ks[SDL_SCANCODE_2]);
        hold(in0, 9, ks[SDL_SCANCODE_F1]); hold(in0, 8, ks[SDL_SCANCODE_F2]);
        hold(in1, 0, ks[SDL_SCANCODE_UP]); hold(in1, 1, ks[SDL_SCANCODE_DOWN]);
        hold(in1, 2, ks[SDL_SCANCODE_LEFT]); hold(in1, 3, ks[SDL_SCANCODE_RIGHT]);
        M.in0 = in0; M.in1 = in1;
        M.coin_pins = (uint8_t)(0xFE & ~((!menu && ks[SDL_SCANCODE_5]) ? 0x10 : 0));

        Uint64 now = SDL_GetTicksNS();
        acc += (double)(now - last); last = now;
        if (acc > frame_ns * 5) acc = frame_ns * 5;
        bool ran = false;
        while (acc >= frame_ns) {
            acc -= frame_ns;
            if (!paused && !menu) { f3_run_frame(&M); ran = true; fps_frames++; }
        }
        if (now - fps_t > 1000000000ull) { fps = fps_frames * 1e9 / (double)(now - fps_t); fps_frames = 0; fps_t = now; }

        if (tex_scale != st.render_scale) {
            if (tex) SDL_DestroyTexture(tex);
            tex_scale = st.render_scale;
            tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING,
                                    F3V_WIDTH * tex_scale, F3V_HEIGHT * tex_scale);
            pix.assign((size_t)F3V_WIDTH * F3V_HEIGHT * tex_scale * tex_scale, 0);
            ran = true;
        }
        if (ran) {
            f3v_inputs_t in = {};
            in.tilemap = M.rs.tilemap; in.tilemap_hi = M.rs.tilemap_hi;
            in.sprites = M.rs.sprites; in.sprites_hi = M.rs.sprites_hi;
            in.pal = M.pal; in.spr = M.spr; in.pf = M.pf; in.text = M.text; in.chr = M.chr;
            in.line = M.line; in.pivot = M.pivot; in.ctrl = M.vc;
            f3v_render(&in, pix.data(), tex_scale);
            SDL_UpdateTexture(tex, nullptr, pix.data(), F3V_WIDTH * tex_scale * 4);
        }
        SDL_SetTextureScaleMode(tex, st.linear ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        int ww, wh; SDL_GetWindowSize(win, &ww, &wh);
        float w = (float)ww, h = (float)wh;
        float ar = st.aspect == 0 ? 4.0f / 3.0f : (float)(int)F3V_WIDTH / (float)(int)F3V_HEIGHT;
        if (st.aspect == 2) ar = w / h;               // stretch
        float dw = w, dh = w / ar;
        if (dh > h) { dh = h; dw = h * ar; }
        if (st.aspect == 1) {                          // integer scale
            int k = (int)SDL_min(w / (float)(int)F3V_WIDTH, h / (float)(int)F3V_HEIGHT);
            if (k >= 1) { dw = (float)((int)F3V_WIDTH * k); dh = (float)((int)F3V_HEIGHT * k); }
        }
        SDL_FRect dst{(w - dw) / 2, (h - dh) / 2, dw, dh};
        SDL_RenderTexture(ren, tex, nullptr, &dst);
        if (st.show_fps) { SDL_SetRenderDrawColor(ren, 255, 255, 0, 255); SDL_RenderDebugTextFormat(ren, 4, 4, "%.1f fps", fps); }
        if (menu) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 200);
            SDL_FRect box{w / 2 - 190, h / 2 - 90, 380, 180};
            SDL_RenderFillRect(ren, &box);
            static const char* aspects[] = {"4:3 original", "Integer", "Stretch"};
            char line[5][64];
            std::snprintf(line[0], 64, "Internal resolution: %dx (%dx%d)", st.render_scale, F3V_WIDTH * st.render_scale, F3V_HEIGHT * st.render_scale);
            std::snprintf(line[1], 64, "Aspect: %s", aspects[st.aspect]);
            std::snprintf(line[2], 64, "Filter: %s", st.linear ? "Bilinear" : "Nearest");
            std::snprintf(line[3], 64, "FPS overlay: %s", st.show_fps ? "On" : "Off");
            std::snprintf(line[4], 64, "Save settings and close");
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            SDL_RenderDebugText(ren, w / 2 - 170, h / 2 - 76, "ReplicantGaiden  -  Esc/Tab: close");
            for (int i = 0; i < NITEMS; i++) {
                SDL_SetRenderDrawColor(ren, i == sel ? 255 : 170, i == sel ? 220 : 170, i == sel ? 60 : 170, 255);
                SDL_RenderDebugTextFormat(ren, w / 2 - 170, h / 2 - 40 + i * 20, "%s %s", i == sel ? ">" : " ", line[i]);
            }
        }
        SDL_RenderPresent(ren);
        SDL_Delay(1);
    }
    f3_eeprom_save(&M, "eeprom.nv");
    st.fullscreen = (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != 0;
    st.save("settings.ini");
    f3_free(&M);
    if (tex) SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
