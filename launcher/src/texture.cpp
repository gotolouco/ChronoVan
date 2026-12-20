// texture.cpp - see texture.h. stb_image 2.28 from tools/nativ/third_party/stb (public domain / MIT).
#include "texture.h"

#include <SDL3/SDL.h>

#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO   // the file is read with SDL_LoadFile, so UTF-8 paths work on Windows too
#include "stb_image.h"

Texture load_texture(SDL_GPUDevice *gpu, const std::string &path) {
    Texture t;
    size_t size = 0;
    void *file = SDL_LoadFile(path.c_str(), &size);
    if (!file) return t;
    int w = 0, h = 0, n = 0;
    stbi_uc *px = stbi_load_from_memory(static_cast<const stbi_uc *>(file), (int)size, &w, &h, &n, 4);
    SDL_free(file);
    if (!px) return t;

    SDL_GPUTextureCreateInfo ti = {};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(gpu, &ti);

    const Uint32 bytes = (Uint32)w * (Uint32)h * 4;
    SDL_GPUTransferBufferCreateInfo bi = {};
    bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    bi.size = bytes;
    SDL_GPUTransferBuffer *tb = tex ? SDL_CreateGPUTransferBuffer(gpu, &bi) : nullptr;
    void *dst = tb ? SDL_MapGPUTransferBuffer(gpu, tb, false) : nullptr;
    if (!dst) {
        if (tb) SDL_ReleaseGPUTransferBuffer(gpu, tb);
        if (tex) SDL_ReleaseGPUTexture(gpu, tex);
        stbi_image_free(px);
        return t;
    }
    std::memcpy(dst, px, bytes);
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    stbi_image_free(px);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
    if (!cmd) { SDL_ReleaseGPUTransferBuffer(gpu, tb); SDL_ReleaseGPUTexture(gpu, tex); return t; }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src = {};
    src.transfer_buffer = tb;   // tightly packed rows (pixels_per_row = rows_per_layer = 0)
    SDL_GPUTextureRegion region = {};
    region.texture = tex;
    region.w = (Uint32)w;
    region.h = (Uint32)h;
    region.d = 1;
    SDL_UploadToGPUTexture(copy, &src, &region, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(gpu, tb);   // released by SDL once the upload no longer uses it

    t.tex = tex;
    t.w = w;
    t.h = h;
    return t;
}

void release_texture(SDL_GPUDevice *gpu, Texture &t) {
    if (t.tex) SDL_ReleaseGPUTexture(gpu, t.tex);
    t = Texture();
}
