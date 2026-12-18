// ui.h - the launcher window's contents: four actions, a progress bar and the job log.
#pragma once

struct SDL_Window;

bool app_init(SDL_Window *window);   // false: the window still opens and shows why the launcher cannot work
void app_frame();                    // one Dear ImGui frame, between NewFrame and Render
void app_shutdown();                 // ends a running job (the game started by "Play" keeps running)
