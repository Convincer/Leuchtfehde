#include "screen.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <string.h>

/* Rasterize the installed system font without redistributing it. */
typedef struct {
    SDL_Texture *texture;
    int x, y, advance;
} Glyph;

static Glyph glyphs[256];

bool font_open(SDL_Renderer *renderer)
{
#ifdef _WIN32
    char path[1024];
    const char *root = SDL_getenv("WINDIR");
    SDL_snprintf(path, sizeof path, "%s/Fonts/segoeuib.ttf", root ? root : "C:/Windows");
#elif defined(__APPLE__)
    const char *path = "/System/Library/Fonts/Supplemental/Arial Bold.ttf";
#else
    const char *path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf";
#endif
    FT_Library lib;
    FT_Face face;
    if (FT_Init_FreeType(&lib))
        return false;
    if (FT_New_Face(lib, path, 0, &face)) {
        FT_Done_FreeType(lib);
        return false;
    }
    bool ok = !FT_Set_Pixel_Sizes(face, 0, 48);
    for (unsigned c = 32; ok && c < 256; ++c) {
        if (c >= 127 && !strchr("\xC4\xD6\xDC\xDF\xE4\xF6\xFC", c))
            continue;
        if (FT_Load_Char(face, c, FT_LOAD_RENDER)) {
            ok = false;
            break;
        }
        FT_GlyphSlot slot = face->glyph;
        FT_Bitmap bitmap = slot->bitmap;
        Glyph *glyph = &glyphs[c];
        *glyph = (Glyph){NULL, slot->bitmap_left, -slot->bitmap_top, (int)(slot->advance.x >> 6)};
        if (!bitmap.width || !bitmap.rows)
            continue;
        SDL_Surface *surface = SDL_CreateSurface(bitmap.width, bitmap.rows, SDL_PIXELFORMAT_RGBA32);
        if (!surface) {
            ok = false;
            break;
        }
        for (unsigned y = 0; y < bitmap.rows; ++y)
            for (unsigned x = 0; x < bitmap.width; ++x) {
                Uint8 *p = (Uint8 *)surface->pixels + y * surface->pitch + x * 4;
                p[0] = p[1] = p[2] = 255;
                p[3] = bitmap.buffer[y * bitmap.pitch + x];
            }
        glyph->texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
        ok = glyph->texture && SDL_SetTextureBlendMode(glyph->texture, SDL_BLENDMODE_BLEND);
    }
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return ok;
}

static Glyph *next_glyph(const char **p)
{
    Uint32 c = SDL_StepUTF8(p, NULL);
    return &glyphs[c < 256 && glyphs[c].advance ? c : '?'];
}

/* Fit lines by advance, then check each ink rectangle before drawing. */
bool font_draw(SDL_Renderer *renderer, SDL_FRect box, const char *text, SDL_Color color)
{
    float width = 1, lines = 1;
    for (const char *p = text; *p;) {
        if (*p == '\n') {
            ++lines;
            ++p;
            continue;
        }
        float pen = 0;
        while (*p && *p != '\n') {
            Glyph *glyph = next_glyph(&p);
            pen += glyph->advance;
        }
        if (pen > width)
            width = pen;
    }
    float scale = SDL_min(box.w / (width + 16), box.h / (lines * 62));
    float y = box.y + box.h / 2 - lines * 31 * scale + 46 * scale;
    for (const char *p = text; *p; y += 62 * scale) {
        const char *start = p;
        float line_width = 0;
        while (*p && *p != '\n')
            line_width += next_glyph(&p)->advance;
        float x = box.x + (box.w - line_width * scale) / 2;
        while (start < p) {
            Glyph *glyph = next_glyph(&start);
            if (glyph->texture) {
                SDL_FRect dst = {x + glyph->x * scale, y + glyph->y * scale,
                                 glyph->texture->w * scale, glyph->texture->h * scale};
                if (dst.x < box.x - .01f || dst.y < box.y - .01f ||
                    dst.x + dst.w > box.x + box.w + .01f || dst.y + dst.h > box.y + box.h + .01f)
                    return SDL_SetError("Text outside layout: %s", text);
                if (!SDL_SetTextureColorMod(glyph->texture, color.r, color.g, color.b) ||
                    !SDL_RenderTexture(renderer, glyph->texture, NULL, &dst))
                    return false;
            }
            x += glyph->advance * scale;
        }
        if (*p)
            ++p;
    }
    return true;
}
