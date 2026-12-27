/*
    This is where it all ends.

    And starts: main() makes the window, with OpenGL in it, and runs the board
    (board.h) there.
*/

#include "board.h"
#include "font.h"
#include "viewport.h"

#include <cerrno>
#include <SDL3/SDL_main.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

// The shaders, font and sounds are found from the folder the board runs in,
// so make that the one the program is in, wherever it's started from
static void go_to_program_folder()
{
    const char *folder = SDL_GetBasePath();
    if(folder == NULL || access((std::string(folder) + "shaders").c_str(), R_OK) != 0){
        return;
    }
    if(chdir(folder) != 0){
        printf("Can't go to %s: %s\n", folder, strerror(errno));
    }
}

// The window we be doing the doo in, and its OpenGL context
class WINDOW{
    public:
        ~WINDOW();
        // Prints why and returns false if it can't
        bool open();
        SDL_Window *window = NULL;
    private:
        SDL_GLContext context = NULL;
};

bool WINDOW::open()
{
    // The shaders are written for 3.3.  Macs only have it without the parts
    // that were on their way out, which is what forward compatible means.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);

    // The board scales to whatever size this ends up (viewport.h)
    int width, height;
    defaultWindowSize(&width, &height);
    printf("Requested window size: %dx%d\n", width, height);
    window = SDL_CreateWindow("Open Sound Board", width, height,
                              SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(window == NULL){
        printf("Can't open a window: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetWindowMinimumSize(window, SCREEN_WIDTH / 4, SCREEN_HEIGHT / 4);

    context = SDL_GL_CreateContext(window);
    if(context == NULL){
        printf("Can't start OpenGL 3.3: %s\n", SDL_GetError());
        return false;
    }
    if(!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)){
        printf("Can't find OpenGL's functions in the driver\n");
        return false;
    }
    // New frames wait for the screen to be ready for one.  It works without.
    if(!SDL_GL_SetSwapInterval(1)){
        printf("No vsync: %s\n", SDL_GetError());
    }
    updateViewport(window);
    return true;
}

WINDOW::~WINDOW()
{
    if(context != NULL){
        SDL_GL_DestroyContext(context);
    }
    if(window != NULL){
        SDL_DestroyWindow(window);
    }
}

// Everything in here is gone, in the opposite order, before SDL is
static bool run_board()
{
    WINDOW window;
    if(!window.open()){
        return false;
    }
    FONT font;
    if(!font.load("fonts/LiberationSans-Regular.ttf", 128)){
        return false;
    }
    BOARD board(window.window, font);
    board.run();
    return true;
}

int main(int, char *[])
{
    go_to_program_folder();
    // What the desktop's volume mixer calls it
    SDL_SetAppMetadata("Open Sound Board", NULL, NULL);
    if(!SDL_Init(SDL_INIT_VIDEO)){
        printf("Can't start SDL: %s\n", SDL_GetError());
        return 1;
    }
    bool ran = run_board();
    audio_stop();   // while there's still an SDL
    SDL_Quit();
    return ran ? 0 : 1;
}
