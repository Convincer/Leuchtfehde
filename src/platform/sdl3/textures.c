#include "artwork.h"
#include <math.h>

static const uint8_t *sprite_pixels(LfAssets assets, unsigned path, int *width, int *height)
{
    const LfAsset *sprite = lf_asset_find(assets, 3 * 65536 + path);
    if (!sprite || sprite->kind != LF_SPRITE)
        return NULL;
    const LfAsset *texture = lf_asset_find(assets, lf_u32(sprite->data));
    if (!texture || texture->kind != LF_TEXTURE)
        return NULL;
    *width = (int)lf_u32(texture->data);
    *height = (int)lf_u32(texture->data + 4);
    if (*width <= 0 || *height <= 0 || *width > SDL_MAX_SINT32 / 4 ||
        lf_f32(sprite->data + 12) != *width || lf_f32(sprite->data + 16) != *height)
        return NULL;
    return texture->data + 8;
}

static SDL_Texture *upload_texture(SDL_Renderer *renderer, const uint8_t *data, int width,
                                   int height)
{
    SDL_Texture *image = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                           SDL_TEXTUREACCESS_STATIC, width, height);
    if (!image || !SDL_UpdateTexture(image, NULL, data, width * 4) ||
        !SDL_SetTextureBlendMode(image, SDL_BLENDMODE_BLEND))
        return NULL;
    return image;
}

static SDL_Texture *load_sprite(BoardScreen *screen, unsigned id)
{
    int width, height;
    const LfAsset *ref = lf_asset_find(screen->assets, 3 * 65536 + id);
    if (!ref || ref->kind != LF_SPRITE)
        return NULL;
    const LfAsset *texture = lf_asset_find(screen->assets, lf_u32(ref->data));
    if (texture && texture->kind == LF_OPAQUE_RUNS) {
        /* lf_assets_open checked the decoded size and run sum. */
        width = (int)lf_u32(texture->data);
        height = (int)lf_u32(texture->data + 4);
        Uint8 *rgba = SDL_malloc(width * height * 4);
        if (!rgba)
            return NULL;
        Uint8 *dst = rgba;
        for (const Uint8 *run = texture->data + 8; run < texture->data + texture->size; run += 4)
            for (unsigned i = 0; i < run[0]; i++) {
                *dst++ = run[1];
                *dst++ = run[2];
                *dst++ = run[3];
                *dst++ = 255;
            }
        SDL_Texture *image = upload_texture(screen->renderer, rgba, width, height);
        SDL_free(rgba);
        return image;
    }
    const uint8_t *data = sprite_pixels(screen->assets, id, &width, &height);
    return data ? upload_texture(screen->renderer, data, width, height) : NULL;
}

/* Bake the moving meniscus into the circular mask once, so even the
   software renderer can draw each liquid level with one texture copy. */
Uint8 *liquid_atlas(LfAssets assets, SDL_AtomicInt *progress)
{
    int width, height;
    const uint8_t *mask = sprite_pixels(assets, 216, &width, &height);
    if (!mask || width != LIQUID_SIDE || height != LIQUID_SIDE)
        return NULL;
    const uint8_t *water = sprite_pixels(assets, 196, &width, &height);
    if (!water || width != LIQUID_SIDE || height != 61)
        return NULL;
    int pitch = LIQUID_SIDE * LIQUID_PHASES;
    Uint8 *atlas = SDL_malloc(pitch * LIQUID_SIDE * LIQUID_LEVELS * 4);
    if (!atlas)
        return NULL;
    for (int phase = 0; phase < LIQUID_PHASES; ++phase) {
        float blend = .5f + .5f * cosf(2 * LF_PI * phase / LIQUID_PHASES);
        for (int row = 0; row < LIQUID_LEVELS; ++row)
            for (int y = 0; y < LIQUID_SIDE; ++y)
                for (int x = 0; x < LIQUID_SIDE; ++x) {
                    int water_y =
                        y + 4 -
                        (int)roundf((LIQUID_LEVELS - 1 - row) * LIQUID_SIDE / (float)LIQUID_LEVELS);
                    float opacity = 0;
                    if (water_y >= 0) {
                        const Uint8 *line = water + water_y * LIQUID_SIDE * 4 + 3;
                        opacity =
                            (blend * line[x * 4] + (1 - blend) * line[(LIQUID_SIDE - 1 - x) * 4]) /
                            255;
                    }
                    Uint8 *pixel =
                        atlas + ((row * LIQUID_SIDE + y) * pitch + phase * LIQUID_SIDE + x) * 4;
                    pixel[0] = pixel[1] = pixel[2] = 255;
                    pixel[3] = (Uint8)(mask[(y * LIQUID_SIDE + x) * 4 + 3] * opacity);
                }
        SDL_SetAtomicInt(progress, 30 + 45 * (phase + 1) / LIQUID_PHASES);
    }
    return atlas;
}

bool artwork_open(BoardScreen *screen, const Uint8 *atlas)
{
    static const unsigned background_ids[] = {164, 195, 148, 165, 214, 167, 185, 163};
    static const unsigned frames[] = {142, 179, 198, 181}, fills[] = {215, 144, 202, 190};
    for (unsigned i = 0; i < 8; ++i)
        if (!(screen->background[i] = load_sprite(screen, background_ids[i])))
            return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!(screen->bonus[i] = load_sprite(screen, frames[i])) ||
            !(screen->symbol[i] = load_sprite(screen, fills[i])))
            return false;
    screen->circle = load_sprite(screen, 216);
    screen->ring = load_sprite(screen, 160);
    screen->glow = load_sprite(screen, 155);
    screen->wave = upload_texture(screen->renderer, atlas, LIQUID_SIDE * LIQUID_PHASES,
                                  LIQUID_SIDE * LIQUID_LEVELS);
    screen->halo = load_sprite(screen, 171);
    screen->unit = load_sprite(screen, 211);
    screen->tick = load_sprite(screen, 172);
    screen->neutral = load_sprite(screen, 184);
    screen->hand = load_sprite(screen, 178);
    screen->focus = load_sprite(screen, 205);
    screen->arrow = load_sprite(screen, 182);
    screen->badge = load_sprite(screen, 192);
    screen->retry = load_sprite(screen, 177);
    return screen->circle && screen->ring && screen->glow && screen->wave && screen->halo &&
           screen->unit && screen->tick && screen->neutral && screen->hand && screen->focus &&
           screen->arrow && screen->badge && screen->retry;
}
