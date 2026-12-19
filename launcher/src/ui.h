// ui.h - the launcher window's contents: four actions, a progress bar, the job log and the port settings.
#pragma once

struct SDL_Window;
struct SDL_GPUDevice;

bool app_init(SDL_Window *window, SDL_GPUDevice *gpu);   // false: the window still opens and shows why the launcher cannot work
void app_frame();                                        // one Dear ImGui frame, between NewFrame and Render
int app_hit_test(int x, int y, int w, int h);              // SDL_HitTestResult for the borderless window (window points)
bool app_quit_requested();                               // the window was asked to close: false while a running build waits for the player to confirm
void app_shutdown();                                     // ends a running job (not the game started by Play); frees the images
