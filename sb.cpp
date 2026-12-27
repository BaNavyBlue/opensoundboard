/*
    This is where it all ends.

*/

#include "board.h"
#include "font.h"
#include <cerrno>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <SDL3/SDL_main.h>
#include "viewport.h"

//Starts up SDL window
bool init();

//Initializes OGL rendering.
bool initGL();

//Frees media and shuts down SDL
void close();

//The Window We be doing the doo
SDL_Window* gWindow = NULL;

//OpenGL context
SDL_GLContext gContext;

int main( int, char *[] ){

    // The shaders, font and sounds are found from the folder the board runs
    // in, so make that the one the program is in, wherever it's started from
    const char *program_folder = SDL_GetBasePath();
    if(program_folder != NULL){
        if(access((std::string(program_folder) + "shaders").c_str(), R_OK) == 0 && chdir(program_folder) != 0){
            printf("Can't go to %s: %s\n", program_folder, strerror(errno));
        }
    }

    //Start up SDL and create window
    if( !init() )
    {
        printf( "Failed to initialize!\n" );
        close();
        return 1;
    }

    //Enable text input
    SDL_StartTextInput( gWindow );

    if( !load_font() )
    {
        close();
        return 1;
    }
    {
        //Gone before the GL context is
        BOARD board( gWindow );
        board.run();
    }

    //Disable text input
    SDL_StopTextInput( gWindow );

    //Free resources and close SDL
    close();

    return 0;
}

bool init()
{
	//Initialization flag
	bool success = true;

	//What the desktop's volume mixer calls it
	SDL_SetAppMetadata( "Open Sound Board", NULL, NULL );

	//Initialize SDL
	if( !SDL_Init( SDL_INIT_VIDEO ) )
	{
		printf( "SDL could not initialize! SDL Error: %s\n", SDL_GetError() );
		success = false;
	}
	else
	{
		//Use OpenGL 3.1 core
		SDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 3 );
		SDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 1 );
		SDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE );

		//Create window, sized for the display's pixel density and resizable;
		//the scene scales to whatever size it ends up (see viewport.h)
		int winW, winH;
		defaultWindowSize( &winW, &winH );
		printf( "Requested window size: %dx%d\n", winW, winH );
		gWindow = SDL_CreateWindow( "Open Sound Board", winW, winH,
		                            SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY );
		if( gWindow == NULL )
		{
			printf( "Window could not be created! SDL Error: %s\n", SDL_GetError() );
			success = false;
		}
		else
		{
			SDL_SetWindowMinimumSize( gWindow, SCREEN_WIDTH / 4, SCREEN_HEIGHT / 4 );

			//Create context
			gContext = SDL_GL_CreateContext( gWindow );
			if( gContext == NULL )
			{
				printf( "OpenGL context could not be created! SDL Error: %s\n", SDL_GetError() );
				success = false;
			}
			else
			{
				//Initialize GLEW
				//glewExperimental = GL_TRUE; 
				//GLenum glewError = glewInit();
				//if( glewError != GLEW_OK )
				//{
				//	printf( "Error initializing GLEW! %s\n", glewGetErrorString( glewError ) );
				//}

                // glad: load all OpenGL function pointers
                // ---------------------------------------
                if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress))
                {
                    std::cout << "Failed to initialize GLAD" << std::endl;
                    return false;
                }

                //Fit the scene to the window
                updateViewport( gWindow );

				//Use Vsync
				if( !SDL_GL_SetSwapInterval( 1 ) )
				{
					printf( "Warning: Unable to set VSync! SDL Error: %s\n", SDL_GetError() );
				}

				//Initialize OpenGL
				if( !initGL() )
				{
					printf( "Unable to initialize OpenGL!\n" );
					success = false;
				}

			}
		}
	}

	return success;
}

bool initGL()
{
	//Success flag
	bool success = true;

    
 	
	return success;
}

void close()
{
	//Stop the sound before SDL goes
	audio_stop();


	//Destroy window	
	SDL_DestroyWindow( gWindow );
	gWindow = NULL;
	//Quit SDL subsystems
	SDL_Quit();
}
