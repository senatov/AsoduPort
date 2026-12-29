// ASODU color mimic application: argument parsing, SDL lifetime, slide loading,
// emulator persistence, and screenshots. Drawing lives in mimic_renderer.cpp.
//
// Usage: asodu-mimic [--slide N] [--shot FILE.bmp] [--seconds S]
// Keys: 1..5 switch slides, Esc/Q quits.

#define SDL_MAIN_HANDLED
#include "SDL.h"

#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <system_error>
#include <vector>

#include "../database.h"
#include "../demo_runtime.h"
#include "../legacy_repository.h"
#include "../mimic_model.h"
#include "../slide.h"
#include "mimic_renderer.h"

#ifndef ASODU_DATA_DIR
#define ASODU_DATA_DIR "data/slides"
#endif

namespace {

bool parseInt(const char* text, int& value) {
    if (!text || *text == '\0')
        return false;
    const char* end = text + std::strlen(text);
    const auto result = std::from_chars(text, end, value);
    return result.ec == std::errc() && result.ptr == end;
}

bool parseDouble(const char* text, double& value) {
    if (!text || *text == '\0')
        return false;
    char* end = nullptr;
    errno = 0;
    const double parsed = std::strtod(text, &end);
    if (end == text || !end || *end != '\0' || errno == ERANGE ||
        !std::isfinite(parsed))
        return false;
    value = parsed;
    return true;
}

void printUsage(const char* program) {
    std::fprintf(stderr,
        "Usage: %s [--slide N] [--shot FILE.bmp] [--seconds S]\n"
        "  --slide N    start with slide MEL_0N (1..5, default 1)\n"
        "  --shot FILE  render for --seconds, save a BMP screenshot and exit\n"
        "  --seconds S  non-negative simulation time before the screenshot\n",
        program);
}

void shutdownSdl(SDL_Renderer* renderer, SDL_Window* window) {
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    SDL_Quit();
}

} // namespace

int main(int argc, char** argv) {
    int slideIdx = 0;
    std::string shotPath;
    double shotAfter = 4.0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        }
        if (arg == "--slide") {
            int number = 0;
            if (++i >= argc || !parseInt(argv[i], number) ||
                number < 1 || number > 5) {
                std::fprintf(stderr, "--slide expects an integer from 1 to 5\n");
                return 2;
            }
            slideIdx = number - 1;
        } else if (arg == "--shot") {
            if (++i >= argc || *argv[i] == '\0') {
                std::fprintf(stderr, "--shot expects a non-empty file path\n");
                return 2;
            }
            shotPath = argv[i];
        } else if (arg == "--seconds") {
            if (++i >= argc || !parseDouble(argv[i], shotAfter) || shotAfter < 0.0) {
                std::fprintf(stderr, "--seconds expects a non-negative finite number\n");
                return 2;
            }
        } else {
            std::fprintf(stderr, "Unknown argument: %s\n", arg.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }

    const char* databaseEnvironment = std::getenv("ASODU_DB");
    if (!databaseEnvironment || !*databaseEnvironment) {
        std::fprintf(stderr,
            "ASODU_DB must name a writable database copy; the canonical data/asodu.db is read-only input.\n"
            "Example: cp data/asodu.db /tmp/asodu.db && ASODU_DB=/tmp/asodu.db %s --slide 1\n",
            argv[0]);
        return 2;
    }
    const std::string databasePath = databaseEnvironment;
    asodu::Database database(databasePath);
    std::string databaseError;
    if (!database.open(databaseError) || !database.ensureRuntimeSchema(databaseError)) {
        std::fprintf(stderr, "Cannot open SQLite database %s: %s\n",
                     databasePath.c_str(), databaseError.c_str());
        return 1;
    }
    asodu::DemoRuntime demo(database);
    if (!demo.initialize(databaseError)) {
        std::fprintf(stderr, "Cannot initialize processing runtime: %s\n",
                     databaseError.c_str());
        return 1;
    }

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* win = SDL_CreateWindow("ASODU Mimic",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 800,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        shutdownSdl(nullptr, nullptr);
        return 1;
    }
    SDL_SetWindowMinimumSize(win, 640, 480);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren)
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        std::fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        shutdownSdl(nullptr, win);
        return 1;
    }
    if (SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND) != 0)
        std::fprintf(stderr, "SDL_SetRenderDrawBlendMode: %s\n", SDL_GetError());

    asodu::LegacyRepository legacy(database);

    std::array<asodu::Slide, 5> slides;
    std::array<asodu::MimicIndicators, 5> mimicIndicators;
    auto loadSlide = [&](int idx) -> bool {
        if (slides[idx].width() > 0)
            return true;
        char file[64];
        std::snprintf(file, sizeof file, "mel_%02d.json", idx + 1);
        const std::string path = std::string(ASODU_DATA_DIR) + "/" + file;
        if (!slides[idx].load(path)) {
            std::fprintf(stderr, "cannot load %s\n", path.c_str());
            return false;
        }
        slides[idx].setName(file);

        const auto slideCode = legacy.slideCodeForFile(file, databaseError);
        if (!slideCode && !databaseError.empty())
            std::fprintf(stderr, "SQLite slide catalog: %s\n", databaseError.c_str());
        const int code = slideCode.value_or(8 + idx);
        std::vector<asodu::MimicElement> elements;
        if (!legacy.loadMimicElements(code, elements, databaseError)) {
            std::fprintf(stderr, "SQLite mimic read: %s\n", databaseError.c_str());
            return true; // Keep the static vector slide usable without G11 data.
        }
        if (!asodu::mapLegacyMimicElements(
                elements, demo.channels(), legacy, slides[idx].width(),
                slides[idx].height(), mimicIndicators[idx], databaseError)) {
            std::fprintf(stderr, "SQLite mimic mapping: %s\n", databaseError.c_str());
            return true;
        }
        std::fprintf(stderr, "Mimic %s: mapped=%zu unmapped=%zu invalid=%zu\n",
                     file, mimicIndicators[idx].mappedElements,
                     mimicIndicators[idx].unmappedElements,
                     mimicIndicators[idx].invalidElements);
        return true;
    };
    if (!loadSlide(slideIdx)) {
        shutdownSdl(ren, win);
        return 1;
    }

    const auto start = std::chrono::steady_clock::now();
    bool running = true;
    int exitCode = 0;
    double lastDatabaseSave = -1.0;
    bool databaseSaveFailed = false;
    int cur = slideIdx;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                running = false;
            else if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE ||
                    event.key.keysym.sym == SDLK_q)
                    running = false;
                else if (event.key.keysym.sym >= SDLK_1 &&
                         event.key.keysym.sym <= SDLK_5) {
                    const int idx = event.key.keysym.sym - SDLK_1;
                    if (loadSlide(idx))
                        cur = idx;
                }
            }
        }

        const double t = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
        if (!demo.advance(t, databaseError)) {
            std::fprintf(stderr, "Processing update: %s\n", databaseError.c_str());
            exitCode = 1;
            running = false;
            continue;
        }
        const auto& channels = demo.channels();
        if (t - lastDatabaseSave >= 0.5) {
            lastDatabaseSave = t;
            databaseError.clear();
            if (demo.persist(t, databaseError)) {
                databaseSaveFailed = false;
            } else {
                if (!databaseSaveFailed)
                    std::fprintf(stderr, "SQLite sample write: %s\n", databaseError.c_str());
                databaseSaveFailed = true;
            }
        }

        int width = 0, height = 0;
        SDL_GetRendererOutputSize(ren, &width, &height);
        const asodu::Slide& slide = slides[cur];
        asodu::gui::renderMimicFrame(
            ren, width, height, slide, mimicIndicators[cur], channels, t);
        SDL_RenderPresent(ren);

        if (static_cast<int>(t * 2) != static_cast<int>((t - 0.016) * 2)) {
            // Index order is the explicit TelemetryEmulator view contract
            // (six analog tags followed by three discrete tags).
            char title[512];
            std::snprintf(title, sizeof title,
                "ASODU Mimic — %s   T-101 %.1f  P-101 %.2f  F-101 %.1f  L-101 %.1f  V-101 %.2f  X-101 %.1f   M-101 %s  M-102 %s  AL-01 %s",
                slide.name().c_str(),
                channels[0].value, channels[1].value, channels[2].value,
                channels[3].value, channels[4].value, channels[5].value,
                channels[6].value > 0.5 ? "ON" : "OFF",
                channels[7].value > 0.5 ? "ON" : "OFF",
                channels[8].value > 0.5 ? "ON" : "OFF");
            SDL_SetWindowTitle(win, title);
        }

        if (!shotPath.empty() && t >= shotAfter) {
            SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
                0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            if (!surface) {
                std::fprintf(stderr, "SDL_CreateRGBSurfaceWithFormat: %s\n", SDL_GetError());
                exitCode = 1;
            } else {
                if (SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888,
                                         surface->pixels, surface->pitch) != 0) {
                    std::fprintf(stderr, "SDL_RenderReadPixels: %s\n", SDL_GetError());
                    exitCode = 1;
                } else if (SDL_SaveBMP(surface, shotPath.c_str()) != 0) {
                    std::fprintf(stderr, "SDL_SaveBMP %s: %s\n",
                                 shotPath.c_str(), SDL_GetError());
                    exitCode = 1;
                } else {
                    std::fprintf(stderr, "saved %s at t=%.1fs\n", shotPath.c_str(), t);
                }
                SDL_FreeSurface(surface);
            }
            running = false;
        }

        SDL_Delay(8);
    }

    shutdownSdl(ren, win);
    return exitCode;
}
