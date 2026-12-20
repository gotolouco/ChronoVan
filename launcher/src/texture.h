// texture.h - images for the launcher window (PNG / JPEG through stb_image, uploaded to an SDL_GPU texture).
#pragma once
#include <string>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

struct Texture {
    SDL_GPUTexture *tex = nullptr;   // Dear ImGui's texture id with the SDL_GPU backend (ImTextureID = SDL_GPUTexture *)
    int w = 0, h = 0;
    explicit operator bool() const { return tex != nullptr; }
};

// Loads path into a sampled RGBA8 texture. An empty Texture when the file is missing or cannot be decoded.
Texture load_texture(SDL_GPUDevice *gpu, const std::string &path);
void release_texture(SDL_GPUDevice *gpu, Texture &t);
