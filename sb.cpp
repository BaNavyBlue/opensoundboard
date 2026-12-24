/*
    This is where it all ends.

*/

//#include "My_Headers.h"
//#include "button.h"
#include "opt_window.h"
//#define _HAS_CXX17 1
#include <experimental/filesystem>
//#include "opt_field.h"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h> 
#include "layout.h"
#include "file_dialog.h"
#include "text_box.h"
#include "color_box.h"
#include "audio.h"
#include "master_strip.h"
#include "settings_box.h"
#include "mic_box.h"
#include "background.h"
#include "viewport.h"
//#include "shaderx.h"

// camera * UNUSED *
glm::vec3 cameraPos   = glm::vec3(0.0f, 0.0f,  0.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 0.0f,  0.0f);
unsigned int texture1, texture2;

const int VH_SPACING = 14;
const int HORZ_OFFSET = 152;
const int VERT_OFFSET = 52;
const float DEPTH_NEAR = 0.1f;
const float DEPTH_FAR = 10.0f;



//Starts up SDL window
bool init();

//Initializes OGL rendering.
bool initGL();

//Input handler
void handleKeys( unsigned char key, int x, int y );

//Per frame update
void update();

//Renders quad to the screen
void render();

//Frees media and shuts down SDL
void close();

void RenderText(Shader *shader, std::string text, float x, float y, float scale, glm::vec3 color);
void render_text(Shader &shader, const char *text, float x, float y, float sx, float sy);
void setUpFont(const char *file);
void renderFontmetrics();

// Using the SDL thread struct for a simple counter.
int counting_thread(void* data);

unsigned int atlas_tex = 0;
int atlas_width = 0;
int atlas_height = 0;

struct character_info {
    float ax; // advance.x
    float ay; // advance.y

    float bw; // bitmap.width;
    float bh; // bitmap.rows;

    float bl; // bitmap_left;
    float bt; // bitmap_top;

    float tx; // x offset of glyph in texture coordinates
} c[128];

//The Window We be doing the doo
SDL_Window* gWindow = NULL;

//OpenGL context
SDL_GLContext gContext;

unsigned int VBO, VAO, VBO1, VAO1;

//Render Flag
extern bool gRenderQuad = true;
//Main loop flag
extern bool quit = false;
extern bool esc_button = false;
extern bool button_window = false;
extern int button_win_ID = -1;
FIELD_TYPE menu_request = NONE;

std::map<char, Character> Characters;

int main(){

    //std::file
    //std::filesystem::directory_iterator d;
    std::vector<std::string> dir;
    for(auto& p: std::experimental::filesystem::directory_iterator("samples")){
        dir.push_back(p.path());
    }

    for(std::size_t i = 0; i < dir.size(); i++){
        printf("Filename: %s\n", dir[i].c_str());
    }
    
    //Start up SDL and create window
	if( !init() )
	{
		printf( "Failed to initialize!\n" );
	}
	else
	{
		

        // build and compile our shader program
        // ------------------------------------
        Shader ourShader("shaders/shader.vs", "shaders/shader.fs"); // you can name your shader files however you like
        //Not sure if will work out of this context, the Shader Struct

		//Event handler
		SDL_Event e;
		
		//Enable text input
		SDL_StartTextInput();

        // TTF Font stuff
        FT_Library ft;
        if (FT_Init_FreeType(&ft))
        {
            std::cout << "ERROR::FREETYPE: Could not init FreeType Library" << std::endl;
            return -1;
        }

        
	// load font as face
    FT_Face face;
    if (FT_New_Face(ft, "arial.ttf", 0, &face)) {
        std::cout << "ERROR::FREETYPE: Failed to load font" << std::endl;
        return -1;
    }
    else {
        // set size to load glyphs as
        FT_Set_Pixel_Sizes(face, 0, 128);

        // disable byte-alignment restriction
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        // load Most Printable characters of ASCII set
        for (unsigned char c = 32; c < 255; c++)
        {
            // Load character glyph 
            if (FT_Load_Char(face, c, FT_LOAD_RENDER))
            {
                std::cout << "ERROR::FREETYTPE: Failed to load Glyph" << std::endl;
                continue;
            }

            // generate texture
            unsigned int texture;
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RED,
                face->glyph->bitmap.width,
                face->glyph->bitmap.rows,
                0,
                GL_RED,
                GL_UNSIGNED_BYTE,
                face->glyph->bitmap.buffer
            );
            // set texture options
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            // now store character for later use
            Character character = {
                texture,
                glm::ivec2(face->glyph->bitmap.width, face->glyph->bitmap.rows),
                glm::ivec2(face->glyph->bitmap_left, face->glyph->bitmap_top),
                static_cast<unsigned int>(face->glyph->advance.x)
            };
            Characters.insert(std::pair<char, Character>(c, character));
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }





    // destroy FreeType once we're finished
    FT_Done_Face(face);
    FT_Done_FreeType(ft);

    Shader shader("shaders/text.vs", "shaders/text.fs");
    Shader myShader("shaders/my_text.vs", "shaders/my_text.fs");
    Shader window_shader("shaders/window_shader.vs","shaders/window_shader.fs");
    Shader background_shader("shaders/background.vs", "shaders/background.fs");
    Shader fieldTextShader("shaders/field_text.vs", "shaders/field_text.fs");
    float h_spacing = ((float)VH_SPACING / (SCREEN_WIDTH / 2.0f));
    float v_spacing = ((float)VH_SPACING / (SCREEN_HEIGHT / 2.0f));// + 1.0f;// * 0.7232f;
    float horz_off_model = ((float)HORZ_OFFSET / (SCREEN_WIDTH / 2));
    float vert_off_model = ((float)VERT_OFFSET / (SCREEN_HEIGHT / 2 ));// + 1.0f;
    glm::vec2 position = glm::vec2(-1.0, 3.25f - (v_spacing)); // button screen center
    printf("horz_off: %f vert_off: %f\n", horz_off_model, vert_off_model);
    printf("h_spacing: %f, v_spacing: %f\n", h_spacing, v_spacing);
    
    // Get data For Threads initialized;
    CountThreadData data;

    std::vector<countID> ButtonID;
    data.ButtonID = &ButtonID;
    data.counterLock = SDL_CreateMutex();
    data.quit = &quit;
    data.text_shader = &shader;
    
    
    std::vector<BUTTON> button_vec;
    for(int i = 0; i < 60; i++){
        BUTTON button(&ourShader, &myShader, &Characters);
        button.counterLock = data.counterLock; // give address of mutex to buttons
        button.ButtonID = &ButtonID; // vector for counter thread

        // One color per column: purple, blue, teal, green, yellow, red
        button.Button_Color = default_button_color(i);
        if(i % 6 == 0){
            position.x = -5.45f + h_spacing;
            if(i != 0){
                position.y -= 3*(vert_off_model + 2 * v_spacing);
            }
        }
        

        //printf("Position.x %f, Position.y %f\n", position.x, position.y);

        
        button.model = glm::mat4(1.0f);
        button.view = glm::mat4(1.0f);
        button.projection = glm::mat4(1.0f);
 
        // Apply Transformations to Button Shader
        // (transformations are: scale happens first, then rotation, and then final translation happens; reversed order) 
        button.model = glm::scale(button.model, glm::vec3(0.2f));
        button.model = glm::translate(button.model, glm::vec3(position, 0.0f)); 
        button.view = glm::lookAt(glm::vec3(0.0, 0.0, 1.0), glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 1.0, 0.0));  
     
        button.projection = glm::perspective(glm::radians(70.0f), (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, DEPTH_NEAR, DEPTH_FAR);
        button.Top_Left = button.projection*button.view*button.model*button.Top_Left;
        button.Bottom_Right = button.projection*button.view*button.model*button.Bottom_Right;
        
        glm::vec4 topL = button.Top_Left;
        glm::vec4 BotR = button.Bottom_Right;
        button.T_Left.x = (topL.x + 1.0f) * (SCREEN_WIDTH/2.0f);
        button.T_Left.y = (-topL.y + 1.0f)*SCREEN_HEIGHT / 2.0f;
        button.B_Right.x = (BotR.x + 1.0f)*SCREEN_WIDTH/2.0f;
        button.B_Right.y = (-BotR.y + 1.0f)*SCREEN_HEIGHT / 2.0f;
        button.init_button();
        button.Button_Window = new OPT_WINDOW(&window_shader, &fieldTextShader, &Characters, BUTTON_WIN);
        button.Button_Window->counterLock = data.counterLock;
        button.Button_Window->projection = button.projection;
        button.Button_Window->model = glm::mat4(1.0f);
        button.Button_Window->init_fields();//Field Type should be assigned now
        button_vec.push_back(button);

        position.x += 6*(horz_off_model + 2 * h_spacing);
    }
    // This is just a test of what will be button window
    OPT_WINDOW test(&window_shader, &fieldTextShader, &Characters, BUTTON_WIN);
    test.counterLock = data.counterLock;
    test.projection = glm::perspective(glm::radians(70.0f), (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, DEPTH_NEAR, DEPTH_FAR);
    test.model = glm::mat4(1.0f);
    for(int i = 0; i < 4; i++){
        printf("%f %f %f %f\n", test.model[i][0], test.model[i][1], test.model[i][2], test.model[i][3]);
    }
    printf("\n");

    test.model = glm::translate(test.model, glm::vec3(-0.8f, 0.125f, -1.0f));
    for(int i = 0; i < 4; i++){
        printf("%f %f %f %f\n", test.model[i][0], test.model[i][1], test.model[i][2], test.model[i][3]);
    }
    printf("\n");

    test.model = glm::scale(test.model, glm::vec3(SCALE_OPT_WIN));
    for(int i = 0; i < 4; i++){
        printf("%f %f %f %f\n", test.model[i][0], test.model[i][1], test.model[i][2], test.model[i][3]);
    }
    printf("\n");

    for(int i = 0; i < 4; i++){
        printf("%f %f %f %f\n", test.projection[i][0], test.projection[i][1], test.projection[i][2], test.projection[i][3]);
    }
    printf("\n");
    
    // need a bester way to do this wanted to try pointers but it wouldn't work glm::ret_pointer issue
    test.init_fields();
    test.TL_Corner = test.projection * test.model * test.TL_Corner; 
    test.BR_Corner = test.projection * test.model * test.BR_Corner;
    test.S_COORD_TL.x = (test.TL_Corner.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    test.S_COORD_TL.y = (-test.TL_Corner.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    test.S_COORD_BR.x = (test.BR_Corner.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    test.S_COORD_BR.y = (-test.BR_Corner.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    printf("TEST TL_w.x: %f TL_w.y: %f\n", test.TL_Corner.x, test.TL_Corner.y);
    printf("TEST BR_w.x: %f BR_w.y: %f\n", test.BR_Corner.x, test.BR_Corner.y);
    printf("TEST TL.x: %d TL.y: %d\n", test.S_COORD_TL.x, test.S_COORD_TL.y);
    printf("TEST BR.x: %d BR.y: %d\n", test.S_COORD_BR.x, test.S_COORD_BR.y);
    

    // This will probably stay as the escape button window;
    OPT_WINDOW esc_window(&window_shader, &fieldTextShader, &Characters, ESC_WIN);

    // Basic Rough Configuration for ESC Window
    esc_window.counterLock = data.counterLock;
    esc_window.projection =  glm::perspective(glm::radians(70.0f), (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, DEPTH_NEAR, DEPTH_FAR);
    esc_window.model = glm::mat4(1.0f);
    esc_window.model = glm::translate(esc_window.model, glm::vec3(0.0f,0.0f,-1.0f));
    esc_window.model = glm::scale(esc_window.model, glm::vec3(SCALE_OPT_WIN));

    // need to find a better way to do this tried with pointers but glm::value_ptr(model)
    // was casuing bad things
    esc_window.init_fields();

    esc_window.TL_Corner = esc_window.projection * esc_window.model * esc_window.TL_Corner; 
    esc_window.BR_Corner = esc_window.projection * esc_window.model * esc_window.BR_Corner;
    esc_window.S_COORD_TL.x = (esc_window.TL_Corner.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    esc_window.S_COORD_TL.y = (-esc_window.TL_Corner.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    esc_window.S_COORD_BR.x = (esc_window.BR_Corner.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    esc_window.S_COORD_BR.y = (-esc_window.BR_Corner.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    // Verify Bounding Corner Coordinates on screen
    printf("TL_w.x: %f TL_w.y: %f\n", esc_window.TL_Corner.x, esc_window.TL_Corner.y);
    printf("BR_w.x: %f BR_w.y: %f\n", esc_window.BR_Corner.x, esc_window.BR_Corner.y);
    printf("TL.x: %d TL.y: %d\n", esc_window.S_COORD_TL.x, esc_window.S_COORD_TL.y);
    printf("BR.x: %d BR.y: %d\n", esc_window.S_COORD_BR.x, esc_window.S_COORD_BR.y);
    
    glm::vec4 coordCheck = glm::vec4(-0.5f, 1.0f, 1.0f, 1.0f);

    SDL_Thread* threadID = SDL_CreateThread( counting_thread, "MagicThread", (void*)&data );
    
    // The board's starting sounds.
    struct StarterSound { const char *path; const char *label; };
    const StarterSound starter[] = {
        { "samples/low.wav",              "low.wav" },
        { "samples/medium.wav",           "medium.wav" },
        { "samples/high.wav",             "high.wav" },
        { "samples/GMILF.wav",            "GMILF.wav" },
        { "samples/WhyDidYouLeaveMe.wav", "WhyDidYou" },
        { "samples/cancer.wav",           "cancer.wav" },
        { "samples/HamburgerPrease.wav",  "HmbrgerPreas" },
        { "samples/WowIE.wav",            "WowIE" },
        { "samples/NoticeMe.wav",         "NoticeMe" },
    };
    // First, since sounds are loaded at the output's rate
    SETTINGS settings = load_settings();
    std::string audio_message;
    audio_set_latency(settings.latency, audio_message);
    bool audio_ok = audio_start(audio_message);
    printf("Loading Samples\n");
    // The last layout, or the starting sounds if there isn't one (or it's gone)
    std::string layout_message;
    bool reopen = settings.reopen_layout && !settings.last_layout.empty();
    bool reopened = reopen && load_layout(button_vec, settings.last_layout, layout_message);
    for(std::size_t i = 0; !reopened && i < sizeof(starter) / sizeof(starter[0]); i++){
        button_vec[i].label = starter[i].label;
        button_vec[i].set_sample(starter[i].path);   // prints why if it can't
    }
    printf("done loading samples\n");

    glm::mat4 projectionTTF = glm::ortho(0.0f, (float)SCREEN_WIDTH, 0.0f, (float)SCREEN_HEIGHT);
    shader.use();
    glUniformMatrix4fv(glGetUniformLocation(shader.ID, "projection"), 1, GL_FALSE, glm::value_ptr(projectionTTF));

    for(int i = 0; i < 3; i++){
        printf("ortho proj x: %f y: %f z: %f w: %f\n", projectionTTF[i][0], projectionTTF[i][1], projectionTTF[i][2], projectionTTF[i][3] );
    }
    
    
    // projection matrix?
    glm::mat4 model = glm::mat4(1.0f);
    for(int i = 0; i < 3; i++){
        printf("model proj x: %f y: %f z: %f w: %f\n", model[i][0], model[i][1], model[i][2], model[i][3] );
    }
    glm::mat4 trans = glm::mat4(1.0f);


    // The transform declaration
    unsigned int transformLoc = glGetUniformLocation(ourShader.ID, "transform");

    // pass projection matrix to shader (note that in this case it could change every frame)
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT, 0.1f, 100.0f);
    for(int i = 0; i < 3; i++){
        printf("pers proj x: %f y: %f z: %f w: %f\n", projection[i][0], projection[i][1], projection[i][2], projection[i][3] );
    }

    ourShader.setMat4("projection", projection);
    ourShader.use();
    glUniformMatrix4fv(glGetUniformLocation(ourShader.ID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    // camera/view transformation
    ourShader.use();
    glm::mat4 view = glm::mat4(1.0f);

    for(int i = 0; i < 3; i++){
        printf("view proj x: %f y: %f z: %f w: %f\n", view[i][0], view[i][1], view[i][2], view[i][3] );
    }
    ourShader.setMat4("view", view);

    ourShader.use();
    int modelLoc = glGetUniformLocation(ourShader.ID, "model");
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    // configure global opengl state
    // -----------------------------
    glEnable(GL_DEPTH_TEST);
    glEnable (GL_BLEND); glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    int x = 0, y = 0;
    char thisword[9] = { (char)181, 'B', 'i', 'z', 'q', 'i', 't','!', '\0'};
    if(!reopened){
        button_vec[0].label = thisword;
    }

    // Layouts (NEW, SAVE and LOAD on the Esc menu) and the status line that
    // says how they went.
    std::string dialog_path = reopened ? settings.last_layout : "";    // where the next layout dialog starts: the last layout saved or loaded
    std::string status_text;    // Latin-1, ready to draw
    bool status_ok = true;
    Uint32 status_until = 0;
    auto show_status = [&](const std::string &message, bool ok){
        status_text = utf8_to_latin1(message);
        status_ok = ok;
        status_until = SDL_GetTicks() + 6000;
        gRenderQuad = true;
    };
    if(reopen && audio_ok){
        show_status(layout_message, reopened);
    } else {
        show_status(audio_message, audio_ok);
    }
    // Save As suggests the last layout's file, or layouts/layout.json in the
    // folder the board runs from (made if it isn't there); Open starts in that file's folder.
    auto dialog_start = [&](bool save){
        std::string path = dialog_path;
        if(path.empty()){
            char cwd[4096];
            path = std::string(getcwd(cwd, sizeof(cwd)) ? cwd : ".") + "/";
            std::string folder = path + "layouts";
            std::error_code error;
            std::experimental::filesystem::create_directory(folder, error);
            if(std::experimental::filesystem::is_directory(folder, error)){
                path = folder + "/";
            }
            path += "layout.json";
        }
        return save ? path : path.substr(0, path.find_last_of('/') + 1);
    };

    // The name (top row) in a button's window
    TEXT_BOX name_box(&window_shader, &shader, &Characters);
    int name_slot = -1;         // the button being renamed

    // The master fader and level meter, right of the buttons
    MASTER_STRIP master_strip(&window_shader, &shader, &Characters);

    // The number under a fader, being typed
    TEXT_BOX fader_box(&window_shader, &shader, &Characters);
    int typed_fader = 0;

    // Color in a button's window
    COLOR_BOX color_box(&window_shader, &shader, &Characters);
    int color_slot = -1;        // the button being colored
    auto color_button = [&](glm::vec3 color){
        if(color_box.use() == LABEL_COLOR){
            settings.label_color = BUTTON::Label_Color = color;
            gRenderQuad = true;
            return;
        }
        if(color_box.use() == BOARD_TEXT_COLOR){
            settings.text_color = color;
            master_strip.set_text_color(color);
            gRenderQuad = true;
            return;
        }
        button_vec[color_slot].Button_Color = color;
        button_vec[color_slot].init_button();
        gRenderQuad = true;
    };

    // The light that follows the mouse
    MOUSE_LIGHT mouse_light;
    bool mouse_here = false;    // over the window

    // SETTINGS on the Esc menu
    SETTINGS_BOX settings_box(&window_shader, &shader, &Characters);
    SETTINGS saved_settings = settings, last_settings = settings;
    Uint32 settings_changed = 0;
    auto apply_settings = [&](){
        mouse_light.brightness = settings.glow;
        mouse_light.size = settings.glow_size;
        mouse_light.lag = settings.glow_lag;
        master_strip.fall_speed = settings.meter_fall;
        master_strip.limiter_on = settings.limiter;
        master_strip.set_text_color(settings.text_color);
        BUTTON::Label_Color = settings.label_color;
        audio_set_limiter(settings.limiter, powf(10.0f, settings.ceiling / 20.0f));
    };
    apply_settings();
    master_strip.set_fader(settings.master);
    master_strip.set_mic_fader(settings.mic_level);

    // MIC over the mic's fader
    MIC_BOX mic_box(&window_shader, &shader, &Characters);
    bool mic_was_live = false;

    // The picture behind the board
    BACKGROUND background(&background_shader);
    std::string background_message;
    if(!background.set(settings.background, background_message)){
        // Keep the setting: the picture may be on a drive that isn't there now
        printf("%s\n", background_message.c_str());
        show_status(background_message, false);
        if(settings.background != BACKGROUND_PIPES){
            background.set(BACKGROUND_PIPES, background_message);
        }
    }
    // Start in the picture's folder, or else ~/Pictures, or else home
    auto picture_start = [&](){
        if(!settings.background.empty() && settings.background[0] == '/'){
            return settings.background.substr(0, settings.background.find_last_of('/') + 1);
        }
        const char *home = getenv("HOME");
        std::string folder = std::string(home != NULL ? home : "") + "/";
        std::error_code error;
        bool pictures = std::experimental::filesystem::is_directory(folder + "Pictures", error);
        return pictures ? folder + "Pictures/" : folder;
    };

    // Sample Select in a button's window
    int sample_slot = -1;       // the button whose sound is being picked
    std::string sample_folder;  // where the last sound was picked
    char cwd_buf[4096];
    // The folder the board runs from, ending in '/'
    const std::string run_folder = std::string(getcwd(cwd_buf, sizeof(cwd_buf)) ? cwd_buf : ".") + "/";
    // Start in the last folder picked from, or else the button's own sound's
    // folder, or else samples/.
    auto sample_start = [&](const BUTTON &button){
        if(!sample_folder.empty()){
            return sample_folder;
        }
        std::string path = button.samplePath.empty() ? "samples/" : button.samplePath;
        if(path[0] != '/'){
            path = run_folder + path;
        }
        return path.substr(0, path.find_last_of('/') + 1);
    };

    //While application is running
    while( !quit )
    {
        //Handle events on queue
        while( SDL_PollEvent( &e ) != 0)
        {
            bool close_button_window = false;

            //User requests quit
            if( e.type == SDL_QUIT )
            {
                quit = true;
            }

            //A file dialog (SAVE, LOAD or Sample Select) closed
            if( e.type == file_dialog_event() )
            {
                FileDialogResult *result = (FileDialogResult*)e.user.data1;
                if( !result->error.empty() )
                {
                    printf( "%s\n", result->error.c_str() );
                    show_status( result->error, false );
                }
                else if( result->chosen && result->purpose == SAMPLE )
                {
                    std::string path = result->path;
                    std::string name = path.substr( path.find_last_of('/') + 1 );
                    sample_folder = path.substr( 0, path.find_last_of('/') + 1 );
                    // Sounds under the board's folder get a relative path, so
                    // layouts still work if the folder moves
                    if( path.compare( 0, run_folder.size(), run_folder ) == 0 )
                    {
                        path = path.substr( run_folder.size() );
                    }
                    bool ok = button_vec[sample_slot].choose_sample( path );
                    show_status( ok ? "Button " + std::to_string( sample_slot + 1 ) + " plays " + name
                                    : "Can't load " + name + " as a sound", ok );
                }
                else if( result->chosen && result->purpose == PICTURE )
                {
                    std::string message;
                    bool ok = background.set( result->path, message );
                    if( ok )
                    {
                        settings.background = result->path;
                    }
                    show_status( message, ok );
                }
                else if( result->chosen )
                {
                    std::string message;
                    bool ok;
                    if( result->purpose == SAVE )
                    {
                        // Don't save a color that isn't confirmed yet
                        if( color_box.is_open() ) color_button( color_box.original() );
                        ok = save_layout( button_vec, result->path, message );
                        if( color_box.is_open() ) color_button( color_box.value() );
                    }
                    else
                    {
                        ok = load_layout( button_vec, result->path, message );
                        if( ok )
                        {
                            // It was for a button of the old layout
                            color_box.close();
                            button_window = false;
                            button_win_ID = -1;
                        }
                    }
                    if( ok )
                    {
                        dialog_path = result->path;
                        settings.last_layout = result->path;
                    }
                    show_status( message, ok );
                }
                delete result;
            }

            if( e.type == SDL_MOUSEMOTION )
            {
                mouse_here = true;
            }
            else if( e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_LEAVE )
            {
                mouse_here = false;
            }

            //Window resized, moved to another display or uncovered
            if( e.type == SDL_WINDOWEVENT )
            {
                if( e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                    e.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED )
                {
                    updateViewport( gWindow );
                }
                gRenderQuad = true;
            }

            //The name box takes all the input while it's open
            if( name_box.is_open() )
            {
                if( name_box.handleEvent( &e, x, y ) == BOX_CONFIRMED )
                {
                    button_vec[name_slot].label = name_box.value();
                }
                continue;
            }

            //So does the box for a fader's number
            if( fader_box.is_open() )
            {
                if( fader_box.handleEvent( &e, x, y ) == BOX_CONFIRMED &&
                    !master_strip.type_fader( typed_fader, fader_box.value() ) )
                {
                    show_status( "Type a number of dB, like -6, or off", false );
                }
                continue;
            }

            //So does the color box; the button shows the color as it's picked
            if( color_box.is_open() )
            {
                COLOR_BOX_RESULT picked = color_box.handleEvent( &e, x, y );
                if( picked == COLOR_CHANGED )
                {
                    color_button( color_box.value() );
                }
                else if( picked == COLOR_CANCELLED )
                {
                    color_button( color_box.original() );
                }
                if( !color_box.is_open() && color_box.use() != BUTTON_COLOR )
                {
                    settings_box.open();    // back to where it was opened from
                }
                continue;
            }

            //And the settings box, whose changes show at once
            if( settings_box.is_open() )
            {
                int latency = settings.latency;
                std::string picture = settings.background;
                if( settings_box.handleEvent( &e, x, y, settings ) )
                {
                    apply_settings();
                    if( settings.latency != latency )
                    {
                        audio_ok = audio_set_latency( settings.latency, audio_message );
                        show_status( audio_message, audio_ok );
                    }
                    if( settings.background != picture )
                    {
                        std::string message;
                        bool ok = background.set( settings.background, message );
                        show_status( message, ok );
                    }
                }
                COLOR_USE text = settings_box.color_wanted();
                if( text == LABEL_COLOR )
                {
                    color_box.open( "Button text", settings.label_color, text );
                }
                else if( text == BOARD_TEXT_COLOR )
                {
                    color_box.open( "Board text", settings.text_color, text );
                }
                if( settings_box.picture_wanted() )
                {
                    if( file_dialog_open() )
                    {
                        show_status( "A file dialog is already open", false );
                    }
                    else if( !file_dialog_start( PICTURE, false, "Choose a background picture", picture_start(),
                                                 "Pictures | *.jpg *.jpeg *.png *.bmp *.JPG *.JPEG *.PNG *.BMP" ) )
                    {
                        show_status( "Can't open a file dialog", false );
                    }
                }
                continue;
            }

            //The faders, unless a button's window is open: that can be on top of them
            if( !button_window && master_strip.handleEvent( &e, x, y ) )
            {
                int typing = master_strip.typing_wanted();
                if( typing >= 0 )
                {
                    typed_fader = typing;
                    fader_box.open( master_strip.fader_name( typing ) + " fader, in dB (-60 to +6, or off)",
                                    master_strip.fader_text( typing ), 900 );
                }
                if( master_strip.mic_box_wanted() )
                {
                    if( mic_box.is_open() )
                    {
                        mic_box.close();
                    }
                    else if( !audio_has_mic() )
                    {
                        show_status( "The mic only works with JACK", false );
                    }
                    else
                    {
                        //Connected now, so its meter shows it
                        std::string input = audio_mic_open( settings.mic_input );
                        mic_box.open( audio_mic_inputs(), input );
                    }
                }
                continue;
            }

            //The mic's box takes the rest
            if( mic_box.is_open() )
            {
                std::string input = settings.mic_input;
                mic_box.handleEvent( &e, x, y, settings );
                if( settings.mic_input != input && !audio_mic_use( settings.mic_input ) )
                {
                    show_status( "Can't use " + settings.mic_input, false );
                }
                continue;
            }

            //Handle button option window
            if(button_window){
                OPT_FIELD *volume = button_vec[button_win_ID].Button_Window->volume_field();
                OPT_FIELD *pitch = button_vec[button_win_ID].Button_Window->pitch_field();
                //Dragging the pitch slider: the same as volume
                if( pitch->dragging )
                {
                    pitch->handleEvent( &e, x, y );
                    button_vec[button_win_ID].set_pitch( pitch->semitones() );
                }
                //Dragging the volume slider: the window stays open wherever the mouse goes
                else if( volume->dragging )
                {
                    volume->handleEvent( &e, x, y );
                    button_vec[button_win_ID].set_volume( volume->level );
                }
                //Mouse is left of the button
                else if( x < button_vec[button_win_ID].Button_Window->S_COORD_TL.x )
                {
                    button_window = false;
                }
                //Mouse is right of the button
                else if( x > button_vec[button_win_ID].Button_Window->S_COORD_BR.x )
                {
                    button_window = false;
                }
                //Mouse above the button
                else if( y < button_vec[button_win_ID].Button_Window->S_COORD_TL.y )
                {
                    button_window = false;
                }
                //Mouse below the button
                else if( y > button_vec[button_win_ID].Button_Window->S_COORD_BR.y )
                {
                    button_window = false;
                } 
                else
                {
                    // check button window fields
                    for(std::size_t i = 0; i < button_vec[button_win_ID].Button_Window->fields.size(); i++){
                        button_vec[button_win_ID].Button_Window->fields[i].handleEvent(&e, x, y);
                    }
                    if(volume->dragging){
                        button_vec[button_win_ID].set_volume(volume->level);
                    }
                    // Not only while it's dragged: a double click resets it
                    if(pitch->semitones() != button_vec[button_win_ID].pitch){
                        button_vec[button_win_ID].set_pitch(pitch->semitones());
                    }
                    // Name, Color, Remove or Sample Select: close the window, and note the button now,
                    // before another event can change button_win_ID
                    if(menu_request == LABEL){
                        name_slot = button_win_ID;
                        button_vec[button_win_ID].Button_Window->clear_hover();
                        close_button_window = true;
                    } else if(menu_request == COLOR){
                        color_slot = button_win_ID;
                        button_vec[button_win_ID].Button_Window->clear_hover();
                        close_button_window = true;
                    } else if(menu_request == REMOVE){
                        menu_request = NONE;
                        button_vec[button_win_ID].Button_Window->clear_hover();
                        close_button_window = true;
                        clear_button(button_vec[button_win_ID], button_win_ID);
                        show_status("Removed button " + std::to_string(button_win_ID + 1), true);
                    } else if(menu_request == SAMPLE){
                        if(!file_dialog_open()){
                            sample_slot = button_win_ID;
                        }
                        button_vec[button_win_ID].Button_Window->clear_hover();
                        close_button_window = true;
                    }
                }
                if(!button_window){
                    button_win_ID = -1;
                }
            }

            //Handle Escape key for menu
            if(e.type == SDL_KEYDOWN){
                if(e.key.keysym.sym == SDLK_ESCAPE){
                    esc_button = !esc_button;
                    if(!esc_button){
                        esc_window.clear_hover();
                    }
                }
            }
            if(esc_button){
                for(std::size_t i = 0; i < esc_window.fields.size(); i++){
                    esc_window.fields[i].handleEvent(&e, x, y);
                }
            }
            //Handle keypress with current mouse position
            else if( e.type == SDL_TEXTINPUT )
            {
                
                getLogicalMouseState( &x, &y );
                handleKeys( e.text.text[ 0 ], x, y );
            }
            for(int i = 0; i < 60; i++){
                button_vec[i].handleEvent(&e, x, y);
            }
            // Closed only now, so the click doesn't also play the button
            // under the window
            if(close_button_window){
                button_window = false;
                button_win_ID = -1;
                if(menu_request == LABEL){
                    menu_request = NONE;
                    esc_button = false;
                    esc_window.clear_hover();
                    name_box.open("Name for button " + std::to_string(name_slot + 1),
                                  button_vec[name_slot].label, LABEL_WIDTH);
                } else if(menu_request == COLOR){
                    menu_request = NONE;
                    esc_button = false;
                    esc_window.clear_hover();
                    color_box.open("Color for button " + std::to_string(color_slot + 1),
                                   button_vec[color_slot].Button_Color);
                }
            }
        }

        // NEW, SAVE or LOAD (Esc menu) or Sample Select (button window) was clicked
        if(menu_request != NONE){
            FIELD_TYPE request = menu_request;
            menu_request = NONE;
            // Close the menu, to show the board (and the dialog)
            esc_button = false;
            esc_window.clear_hover();
            gRenderQuad = true;
            if(request == NEW){
                clear_layout(button_vec);
                button_window = false;
                button_win_ID = -1;
                // Don't suggest saving the new board over the last layout
                if(!dialog_path.empty()){
                    dialog_path = dialog_path.substr(0, dialog_path.find_last_of('/') + 1) + "layout.json";
                }
                show_status("New board", true);
            } else if(request == SETTINGS_ROW){
                settings_box.open();
            } else if(request == SAMPLE){
                if(file_dialog_open()){
                    show_status("A file dialog is already open", false);
                } else if(!file_dialog_start(SAMPLE, false,
                                             "Choose a sound for button " + std::to_string(sample_slot + 1),
                                             sample_start(button_vec[sample_slot]),
                                             "Sounds | *.wav *.WAV *.ogg *.mp3 *.flac")){
                    show_status("Can't open a file dialog", false);
                }
            } else {
                bool save = (request == SAVE);
                if(file_dialog_open()){
                    show_status("A file dialog is already open", false);
                } else if(!file_dialog_start(request, save,
                                             save ? "Save sound board layout" : "Load sound board layout",
                                             dialog_start(save), "Sound board layouts (*.json) | *.json")){
                    show_status("Can't open a file dialog", false);
                }
            }
        }

        // The JACK server went away
        if(audio_update(audio_message, audio_ok)){
            show_status(audio_message, audio_ok);
        }

        // The mic.  It's connected the first time it's turned on
        master_strip.has_mic = audio_has_mic();
        if(!master_strip.has_mic){
            master_strip.mute_mic();
            if(mic_box.is_open()){
                mic_box.close();
            }
        }
        if(master_strip.mic_live() && !mic_was_live){
            std::string input = audio_mic_open(settings.mic_input);
            if(input.empty()){
                master_strip.mute_mic();
                show_status("There's no microphone to turn on", false);
            } else {
                show_status("The mic is on: " + input, true);
            }
        }
        mic_was_live = master_strip.mic_live();
        audio_set_mic(mic_was_live, powf(10.0f, settings.mic_boost / 20.0f), master_strip.mic_gain(), settings.mic_hear);
        audio_set_voice(settings.voice);
        mic_box.update();

        master_strip.update();
        // Off while a window is open: it's in front of the buttons
        if(settings_box.is_open()){
            // Circle over the buttons left of the box, to show the settings
            float turn = SDL_GetTicks() / 700.0f;
            mouse_light.update(175 + (int)(110 * cosf(turn)), 240 + (int)(80 * sinf(turn)), true);
        } else {
            mouse_light.update(x, y, mouse_here && !esc_button && !button_window &&
                                     !name_box.is_open() && !fader_box.is_open() && !color_box.is_open() && !mic_box.is_open());
        }

        // Save the settings once they've stopped changing for a second
        settings.master = master_strip.value();
        settings.mic_level = master_strip.mic_value();
        if(!(settings == last_settings)){
            last_settings = settings;
            settings_changed = SDL_GetTicks();
        } else if(!(settings == saved_settings) && SDL_TICKS_PASSED(SDL_GetTicks(), settings_changed + 1000)){
            save_settings(settings);
            saved_settings = settings;  // even if it failed: don't try every frame
        }

        // deluminate playing button after finished
        if(data.finished){
            button_vec[data.clearID].handleEvent(data.finished);
            data.clearID = 0;
            data.finished = false;            
        }

        //Render quad
        if(gRenderQuad)
        {
            // pass projection matrix to shader (note that in this case it could change every frame)
            
            //Set Back Ground Color and Clear set depth buffer bit
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // also clear the depth buffer now!
            glEnable(GL_DEPTH_TEST);
            
            background.draw(mouse_light, settings.background_light);
            mouse_light.apply(ourShader);
            for(int i = 0; i < 60; i++){
                button_vec[i].draw_button();            
            }
            //glDisable(GL_CULL_FACE);
            glDisable(GL_DEPTH_TEST);
            // The color box goes in the same place, unless it's for this text
            if(!color_box.is_open() || color_box.use() == BOARD_TEXT_COLOR){
                master_strip.draw(mouse_light);
            }
            if(esc_button){
                esc_window.draw_window();
            }
            if(button_window){
                button_vec[button_win_ID].Button_Window->draw_window();
            }
            if(name_box.is_open()){
                name_box.draw();
            }
            if(color_box.is_open()){
                color_box.draw();
            }
            if(settings_box.is_open()){
                settings_box.draw(settings);
            }
            if(mic_box.is_open()){
                mic_box.draw(settings);
            }
            // Last: it can be opened with the mic's box open
            if(fader_box.is_open()){
                fader_box.draw();
            }
            //test.draw_window();
            ourShader.use();

            char mouse_info[256];

            sprintf(mouse_info, "x-pos: %d y-pos: %d", x, y);
           
            if(settings.show_info) RenderOutlined(&shader, mouse_info, 25.0f, 25.0f, 0.25f, settings.text_color);
            char time_str[256];
            SDL_LockMutex(data.counterLock);
            sprintf(time_str, "Time Elapsed:\n %d:%02d::%02d", data.minutes, data.seconds, data.Hundredths);
            SDL_UnlockMutex(data.counterLock);
            if(settings.show_info) RenderOutlined(&shader, time_str, 1080.0f, 14.0f, 0.125f, settings.text_color);
            if(!status_text.empty() && !SDL_TICKS_PASSED(SDL_GetTicks(), status_until)){
                RenderOutlined(&shader, status_text, 400.0f, 14.0f, 0.15f, status_ok ? settings.text_color : glm::vec3(1.0f, 0.5f, 0.3f));
            }


            gRenderQuad = false;
        }
        //render();

        //Update screen
        SDL_GL_SwapWindow( gWindow );
    }
    if(!(settings == saved_settings)){
        save_settings(settings);
    }
    //FT_Done_Face(face);
    //Close a layout dialog left open
    file_dialog_close();
    //Destroy the mutex
    SDL_WaitThread(threadID, NULL);
    //SDL_WaitThread(txtThreadID, NULL);
    SDL_DestroyMutex( data.counterLock );
    data.counterLock = NULL;

    //Disable text input
    SDL_StopTextInput();
	}
    
	//Free resources and close SDL
	close();

	return 0;
}

bool init()
{
	//Initialization flag
	bool success = true;

	//Initialize SDL
	if( SDL_Init( SDL_INIT_VIDEO ) < 0 )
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
		defaultWindowSize( 0, &winW, &winH );
		printf( "Requested window size: %dx%d\n", winW, winH );
		gWindow = SDL_CreateWindow( "Open Sound Board", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, winW, winH,
		                            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI );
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
                    return -1;
                }

                //Fit the scene to the window
                updateViewport( gWindow );

				//Use Vsync
				if( SDL_GL_SetSwapInterval( 1 ) < 0 )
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

void handleKeys( unsigned char key, int x, int y )
{
	//Toggle quad
	if( key == 'q' )
	{
		gRenderQuad = !gRenderQuad;
	}
    if(key == SDLK_ESCAPE){
       esc_button = !esc_button;
    }
}

void update()
{
	//No per frame update needed
}

void render()
{
	//Clear color buffer
	//glClear( GL_COLOR_BUFFER_BIT );
	
	//Render quad
	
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

void printProgramLog( GLuint program )
{
	//Make sure name is shader
	if( glIsProgram( program ) )
	{
		//Program log length
		int infoLogLength = 0;
		int maxLength = infoLogLength;
		
		//Get info string length
		glGetProgramiv( program, GL_INFO_LOG_LENGTH, &maxLength );
		
		//Allocate string
		char* infoLog = new char[ maxLength ];
		
		//Get info log
		glGetProgramInfoLog( program, maxLength, &infoLogLength, infoLog );
		if( infoLogLength > 0 )
		{
			//Print Log
			printf( "%s\n", infoLog );
		}
		
		//Deallocate string
		delete[] infoLog;
	}
	else
	{
		printf( "Name %d is not a program\n", program );
	}
}

void printShaderLog( GLuint shader )
{
	//Make sure name is shader
	if( glIsShader( shader ) )
	{
		//Shader log length
		int infoLogLength = 0;
		int maxLength = infoLogLength;
		
		//Get info string length
		glGetShaderiv( shader, GL_INFO_LOG_LENGTH, &maxLength );
		
		//Allocate string
		char* infoLog = new char[ maxLength ];
		
		//Get info log
		glGetShaderInfoLog( shader, maxLength, &infoLogLength, infoLog );
		if( infoLogLength > 0 )
		{
			//Print Log
			printf( "%s\n", infoLog );
		}

		//Deallocate string
		delete[] infoLog;
	}
	else
	{
		printf( "Name %d is not a shader\n", shader );
	}
}

// render line of text
// -------------------

void RenderText(Shader *shader, std::string text, float x, float y, float scale, glm::vec3 color)
{
    // activate corresponding render state	
    //printf("%s\n", text.c_str());
    // Get those buffers all buff: once, on the first call, then reuse them.
    // (Making new ones every call leaked two GL objects per string per frame.)
    if(VAO == 0){
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, NULL, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    shader->use();
    glUniform3f(glGetUniformLocation(shader->ID, "textColor"), color.x, color.y, color.z);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(VAO);

    // iterate through all characters
    std::string::const_iterator c;
    for (c = text.begin(); c != text.end(); c++) 
    {
        Character ch = Characters[*c];

        float xpos = x + ch.Bearing.x * scale;
        float ypos = y - (ch.Size.y - ch.Bearing.y) * scale;

        float w = ch.Size.x * scale;
        float h = ch.Size.y * scale;
        // update VBO for each character
        float vertices[6][4] = {
            { xpos,     ypos + h,   0.0f, 0.0f },            
            { xpos,     ypos,       0.0f, 1.0f },
            { xpos + w, ypos,       1.0f, 1.0f },

            { xpos,     ypos + h,   0.0f, 0.0f },
            { xpos + w, ypos,       1.0f, 1.0f },
            { xpos + w, ypos + h,   1.0f, 0.0f }           
        };
        // render glyph texture over quad
        glBindTexture(GL_TEXTURE_2D, ch.TextureID);
        // update content of VBO memory
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices); // be sure to use glBufferSubData and not glBufferData

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        // render quad
        glDrawArrays(GL_TRIANGLES, 0, 6);
        // now advance cursors for next glyph (note that advance is number of 1/64 pixels)
        x += (ch.Advance >> 6) * scale; // bitshift by 6 to get value in pixels (2^6 = 64 (divide amount of 1/64th pixels by 64 to get amount of pixels))
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void render_text(Shader &shader, const char *text, float x, float y, float sx, float sy) {
    struct point {
        GLfloat x;
        GLfloat y;
        GLfloat s;
        GLfloat t;
    } coords[6 * strlen(text)];
    


    
    int n = 0;

  for(const char *p = text; *p; p++) { 
    float x2 =  x + c[*p].bl * sx;
    float y2 = -y - c[*p].bt * sy;
    float w = c[*p].bw * sx;
    float h = c[*p].bh * sy;

    /* Advance the cursor to the start of the next character */
    x += c[*p].ax * sx;
    y += c[*p].ay * sy;

    /* Skip glyphs that have no pixels */
    if(!w || !h)
      continue;

    coords[n++] = (point){x2,     -y2    , c[*p].tx,                                            0};
    coords[n++] = (point){x2 + w, -y2    , c[*p].tx + c[*p].bw / atlas_width,   0};
    coords[n++] = (point){x2,     -y2 - h, c[*p].tx,                                          c[*p].bh / atlas_height}; //remember: each glyph occupies a different amount of vertical space
    coords[n++] = (point){x2 + w, -y2    , c[*p].tx + c[*p].bw / atlas_width,   0};
    coords[n++] = (point){x2,     -y2 - h, c[*p].tx,                                          c[*p].bh / atlas_height};
    coords[n++] = (point){x2 + w, -y2 - h, c[*p].tx + c[*p].bw / atlas_width,                 c[*p].bh / atlas_height};
  }
    shader.use();
    glUniform3f(glGetUniformLocation(shader.ID, "textColor"), 1.0f, 1.0f, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(VAO);
  
  glBindTexture(GL_TEXTURE_2D, texture2);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, sizeof coords, coords, GL_DYNAMIC_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, n);
}

int counting_thread(void* data){
    CountThreadData* thd_data = (CountThreadData*)data;
    //unsigned int ticks = 0;
    while(!*(thd_data->quit)){
        usleep(TEN_MS); //Sleeps for 1/100th of a second  For counting
        SDL_LockMutex(thd_data->counterLock);
            thd_data->Hundredths++;
            if(thd_data->Hundredths == 100){
                thd_data->seconds++;
                thd_data->Hundredths = 0;
            }
            if(thd_data->seconds == 60){
                thd_data->minutes++;
                thd_data->seconds = 0;
            }
            if(thd_data->ButtonID->size()){
                //for(auto it = thd_data->ButtonID->begin();it != thd_data->ButtonID->end() ; it++)
                for(std::size_t i = 0; i < thd_data->ButtonID->size(); i++){
                     auto it = thd_data->ButtonID->begin() + i;
                     //printf("timeRemain: ;%f\n", *it->timeRemain);
                     *it->timeRemain -= TEN_MS_F;
                     if(*it->timeRemain < 0.01f){
                         *it->timeRemain = 0.0f;
                         thd_data->clearID = *it->ID;
                         thd_data->ButtonID->erase(it);
                         thd_data->finished = true;
                         //gRenderQuad = true;
                     }
                }
            }
        SDL_UnlockMutex(thd_data->counterLock);
        if(thd_data->Hundredths % 5 == 0){
           gRenderQuad = true;
        }
    }
    std::cout << "Exiting count thread" << std::endl;
    return 0;
}

