#include "viewport.h"
#include "My_Headers.h"
#include <cmath>

// Last fitted viewport, in drawable pixels, measured from the top left.
static SDL_Rect gView = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
// Drawable pixels per window unit (more than 1 on some high DPI setups).
static float gPixPerUnitX = 1.0f;
static float gPixPerUnitY = 1.0f;

// Largest SCREEN_WIDTH:SCREEN_HEIGHT rectangle centered in w x h.
static SDL_Rect fitAspect(int w, int h)
{
    SDL_Rect r;
    if ((long)w * SCREEN_HEIGHT > (long)h * SCREEN_WIDTH) {
        // Wider than 16:9: bars left and right
        r.h = h;
        r.w = (int)((long)h * SCREEN_WIDTH / SCREEN_HEIGHT);
    } else {
        // Taller than 16:9: bars top and bottom
        r.w = w;
        r.h = (int)((long)w * SCREEN_HEIGHT / SCREEN_WIDTH);
    }
    r.x = (w - r.w) / 2;
    r.y = (h - r.h) / 2;
    return r;
}

void defaultWindowSize(int display, int *w, int *h)
{
    float scale = 1.0f;

    float ddpi = 0.0f;
    if (SDL_GetDisplayDPI(display, &ddpi, NULL, NULL) == 0 && ddpi > 96.0f) {
        scale = ddpi / 96.0f;
    }

    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(display, &usable) == 0) {
        float fit = std::min(usable.w * 0.9f / SCREEN_WIDTH, usable.h * 0.9f / SCREEN_HEIGHT);
        scale = std::min(scale, fit);
    }

    *w = (int)(SCREEN_WIDTH * scale + 0.5f);
    *h = (int)(SCREEN_HEIGHT * scale + 0.5f);
}

void updateViewport(SDL_Window *window)
{
    int dw, dh, ww, wh;
    SDL_GL_GetDrawableSize(window, &dw, &dh);
    SDL_GetWindowSize(window, &ww, &wh);
    if (dw <= 0 || dh <= 0 || ww <= 0 || wh <= 0) {
        return; // minimized, keep the last good values
    }

    gView = fitAspect(dw, dh);
    gPixPerUnitX = (float)dw / ww;
    gPixPerUnitY = (float)dh / wh;

    // GL counts y from the bottom
    glViewport(gView.x, dh - gView.y - gView.h, gView.w, gView.h);
}

void windowToLogical(int *x, int *y)
{
    float px = *x * gPixPerUnitX;
    float py = *y * gPixPerUnitY;
    *x = (int)std::floor((px - gView.x) * SCREEN_WIDTH / gView.w);
    *y = (int)std::floor((py - gView.y) * SCREEN_HEIGHT / gView.h);
}

Uint32 getLogicalMouseState(int *x, int *y)
{
    Uint32 buttons = SDL_GetMouseState(x, y);
    windowToLogical(x, y);
    return buttons;
}
