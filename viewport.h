/*
    Window scaling.

    The whole scene is laid out in a fixed SCREEN_WIDTH x SCREEN_HEIGHT logical
    space (1280x720).  The window itself can be any size: the scene is scaled to
    the largest 16:9 area that fits and centered, with black bars on the sides
    or top and bottom.  Mouse positions are mapped back into the logical space,
    so all the hit testing keeps working in 1280x720 coordinates.
*/

#ifndef VIEWPORT_H
#define VIEWPORT_H

#include <SDL3/SDL.h>

// Starting window size for the main display: SCREEN_WIDTH x SCREEN_HEIGHT, but
// never more than 90% of the display's usable area.  Where windows are measured
// in pixels (X11) it's scaled by the display's scale; on Wayland the desktop
// does that itself.
void defaultWindowSize(int *w, int *h);

// Fit the GL viewport to the window.  Call once the GL context exists and
// again whenever the window changes size.
void updateViewport(SDL_Window *window);

// Map a point in window coordinates to logical scene coordinates.
void windowToLogical(float window_x, float window_y, int *x, int *y);

// SDL_GetMouseState, but the position is in logical scene coordinates.
SDL_MouseButtonFlags getLogicalMouseState(int *x, int *y);

#endif // VIEWPORT_H
