/*
    What Windows needs before main() runs.
*/

#include <windows.h>

#include <SDL2/SDL.h>
#include <cstdio>

namespace {

// Runs before main()
const bool ready = []{
    // main() is the usual one, not the one SDL would put in its place
    SDL_SetMainReady();
    // A program with a window has no console.  Started from one, it can still
    // print there; and what's printed isn't lost if it's sent to a file.
    if(GetStdHandle(STD_OUTPUT_HANDLE) == NULL && AttachConsole(ATTACH_PARENT_PROCESS)){
        FILE *out;
        freopen_s(&out, "CONOUT$", "w", stdout);
        freopen_s(&out, "CONOUT$", "w", stderr);
    }
    return true;
}();

} // namespace
