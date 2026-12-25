// main.cpp - ChronoVan launcher: an SDL3 window with Dear ImGui on SDL_GPU (Vulkan / D3D12 / Metal, whatever SDL picks).
// Same stack as Project Nativ's runtime overlay, so it can follow the runtime to Linux, the Steam Deck and macOS.
#include "engine.h"
#include "input_profiles.h"
#include "project.h"
#include "ui.h"
#include "update.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlgpu3.h"

#include <string>

int main(int argc, char **argv) {
    // the throwaway Ctrl+C helper of Job::interrupt (engine.cpp): no window, no SDL
    if (argc == 3 && SDL_strcmp(argv[1], "--ctrl-c") == 0) return engine_send_ctrl_c(argv[2]);
    // the profile checks of input_profiles.cpp, run by hand or by tools: no window, no SDL_Init
    if (argc == 3 && SDL_strcmp(argv[1], "--input-selftest") == 0) {
        std::string report;
        int bad = input::selftest(report);
        bad += build_outdated_selftest(report);
        bad += language_selftest(report);
        SDL_SaveFile(argv[2], report.data(), report.size());
        return bad;
    }
    // an update that was cut short is put back before any project file is read
    if (update::repair_before_start()) return 0;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ChronoVan", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_Window *window = SDL_CreateWindow("ChronoVan Launcher", 960, 640, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_BORDERLESS);
    SDL_GPUDevice *gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_METALLIB, false, nullptr);
    if (!window || !gpu || !SDL_ClaimWindowForGPUDevice(gpu, window)) {
        const std::string why = std::string(window && !gpu ? "No usable graphics device (Vulkan or Direct3D 12) was found.\n"
                                                             "Update your graphics driver, then start ChronoVan again.\n\n"
                                                           : "") + SDL_GetError();
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ChronoVan", why.c_str(), window);
        SDL_Quit();
        return 1;
    }
    // VSYNC waits for the screen inside the driver, busy on one core (#11); MAILBOX does not wait or tear: the loop paces itself
    SDL_SetGPUSwapchainParameters(gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
        SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_MAILBOX) ? SDL_GPU_PRESENTMODE_MAILBOX : SDL_GPU_PRESENTMODE_VSYNC);
    SDL_SetWindowMinimumSize(window, 720, 480);
    SDL_SetWindowAspectRatio(window, 1.5f, 1.5f);   // the design grid is 960 x 640
    // no system title bar: the design draws its own frame; drag, resize and the window buttons come from ui.cpp
    SDL_SetWindowHitTest(window, [](SDL_Window *w, const SDL_Point *pt, void *) -> SDL_HitTestResult {
        int ww = 0, wh = 0;
        SDL_GetWindowSize(w, &ww, &wh);
        return (SDL_HitTestResult)app_hit_test(pt->x, pt->y, ww, wh);
    }, nullptr);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;   // nothing written next to the launcher
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    app_init(window, gpu);      // also sets the style and loads fonts and images
    const float scale = SDL_GetWindowDisplayScale(window);
    if (scale > 1.0f) ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui::GetStyle().FontScaleDpi = scale > 0.0f ? scale : 1.0f;

    ImGui_ImplSDL3_InitForSDLGPU(window);
    ImGui_ImplSDLGPU3_InitInfo info = {};
    info.Device = gpu;
    info.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(gpu, window);
    info.MSAASamples = SDL_GPU_SAMPLECOUNT_1;
    ImGui_ImplSDLGPU3_Init(&info);

    bool quit = false;
    Uint64 frame_at = 0;
    while (!quit) {
        // 60 frames a second at most, 15 without focus (#11)
        const Uint64 frame_ms = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) ? 16 : 66;
        const Uint64 since = SDL_GetTicks() - frame_at;
        if (since < frame_ms) SDL_Delay((Uint32)(frame_ms - since));
        frame_at = SDL_GetTicks();
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (!input::event(ev)) ImGui_ImplSDL3_ProcessEvent(&ev);   // a key or button the Controls page is waiting for is not for ImGui
            if (ev.type == SDL_EVENT_QUIT && app_quit_requested()) quit = true;
            if (ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && ev.window.windowID == SDL_GetWindowID(window) &&
                app_quit_requested())
                quit = true;
        }
        update::frame();
        if (update::relaunching()) break;   // tools\update.ps1 starts the new launcher once this one is gone
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) { SDL_Delay(50); continue; }

        // while a key or button is awaited the pad must not also drive the menus (the press would click the row again)
        if (input::capturing()) io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        else io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        ImGui_ImplSDLGPU3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        app_frame();
        ImGui::Render();
        ImDrawData *dd = ImGui::GetDrawData();

        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) continue;
        SDL_GPUTexture *swap = nullptr;
        if (SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &swap, nullptr, nullptr) && swap &&
            dd->DisplaySize.x > 0 && dd->DisplaySize.y > 0) {
            ImGui_ImplSDLGPU3_PrepareDrawData(dd, cmd);
            SDL_GPUColorTargetInfo target = {};
            target.texture = swap;
            target.clear_color = SDL_FColor{13 / 255.0f, 10 / 255.0f, 18 / 255.0f, 1.0f};   // the design's window colour
            target.load_op = SDL_GPU_LOADOP_CLEAR;
            target.store_op = SDL_GPU_STOREOP_STORE;
            SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
            ImGui_ImplSDLGPU3_RenderDrawData(dd, cmd, pass);
            SDL_EndGPURenderPass(pass);
        }
        SDL_SubmitGPUCommandBuffer(cmd);
    }

    app_shutdown();
    SDL_WaitForGPUIdle(gpu);
    ImGui_ImplSDL3_Shutdown();
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();
    SDL_ReleaseWindowFromGPUDevice(gpu, window);
    SDL_DestroyGPUDevice(gpu);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
