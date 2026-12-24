#ifndef BUTTON_H
#define BUTTON_H
#include "My_Headers.h"
#include "opt_window.h"
#include "audio.h"


class BUTTON;

// The widest label that fits across a button's face, in font pixels
const unsigned int LABEL_WIDTH = 780;

// pass time data to timer thread
struct countID{
    int *ID;
    float *timeRemain;
};

//For timer thread
struct CountThreadData{
    unsigned int Hundredths = 0;
    unsigned int seconds = 0;
    unsigned int minutes = 0;
    bool* quit;
    bool finished = false;
    std::vector<countID> *ButtonID;
    SDL_mutex *counterLock;
    Shader *text_shader;
    int clearID = 0;
};

struct TextInThreadData{
    bool* quit;
};


//Render Flag
extern bool gRenderQuad;
extern bool button_window;
extern bool esc_button;
extern int button_win_ID;

class BUTTON{
    public:
        
        std::string label = "Default";
        std::string samplePath;
        Shader *Button_Body;
        Shader *Button_Text;
        glm::mat4 model;
        glm::mat4 view;
        glm::mat4 projection;
        static glm::vec3 Label_Color;   // every button's name (settings.h)
        glm::vec3 Button_Color = glm::vec3(0.3f, 0.0f, 0.3f); // Purples
        glm::vec4 Top_Left = glm::vec4(-0.75f, 0.25f, -0.1f, 1.0f);
        glm::vec4 Bottom_Right = glm::vec4(0.75f, -0.25f, -0.1f, 1.0f);
        point T_Left, B_Right; // integers bounding boxes for mouse over events
        Sound *sample = NULL;
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        float ring = 0.0f;
        float press = 0.0f;
        float playing = 0.0f;
        // GL objects, made on first use (0 = not made yet) and reused after that
        unsigned int VAO_Body = 0, VBO_Body = 0, VAO_BACK = 0, VBO_BACK = 0, VAOTxt = 0, VBOTxt = 0;
        std::vector<unsigned int> VAOVect;
        std::map<char, Character> *Characters;
        std::vector<countID> *ButtonID = NULL;
        OPT_WINDOW *Button_Window;
        bool prev_visit = false;
        int ID;
        float volume = 1.0f;    // 0 silent to 1 full; change it with set_volume()
        int pitch = 0;          // semitones, -12 to 12; change it with set_pitch()
        float sampleDuration = 0.0f;    // at that pitch
        float timeRemain = 0.0f;
        SDL_mutex *counterLock = NULL;

        // Constructor
        BUTTON();
        BUTTON(Shader *Body, Shader *Text, std::map<char, Character> *Font_Map);
        
        void init_button();
        void draw_button(/*glm::mat4 position*/);  
        void handleEvent( SDL_Event* e , int &x, int &y);
        void handleEvent(bool finished);

        // Put the sound file at path on this button, in place of (and
        // freeing) the one it had.  Returns false if it can't be loaded; the
        // path is kept anyway, so saving the layout doesn't lose it.
        // Call init_button() afterwards to redraw the button.
        bool set_sample(const std::string &path);
        // Like set_sample, for a file someone just picked: names the button
        // after the file, unless it has a name someone typed, and redraws it.  If the file can't be loaded, the
        // button keeps the sound and label it had.
        bool choose_sample(const std::string &path);
        // How loud this button's sound is, 0 to 1; one that's playing changes
        // right away.  The button keeps it when it gets another sound.
        void set_volume(float value);
        // Play it higher and faster, or lower and slower, like a tape.  Works
        // like set_volume.
        void set_pitch(int semitones);
        // Take the sound off this button, stopping it if it's playing.
        void clear_sample();

    private:
        void draw_back();
        void draw_text();
        void draw_body();
        void init_back();
        void init_text();
        void init_body();
    
};





#endif