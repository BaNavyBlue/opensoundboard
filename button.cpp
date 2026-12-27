#include "button.h"
#include "viewport.h"
#include "layout.h"

static int b_IDCnt = 0;

// Each corner of a part has 9 floats: x, y, z, the color, and 2 that aren't used
const int FLOATS_EACH = 9;

BUTTON::BUTTON(){

}

BUTTON::BUTTON(SHADER *Body, FONT *Font){
    // Give me all the pointers
    Button_Body = Body;
    font = Font;
    ID = b_IDCnt++;
    char name[32];
    sprintf(name, "Unused %d", ID + 1);
    label = name;
}

void BUTTON::init_button()
{
    init_back();
    init_body();
}

void BUTTON::draw_button(/*glm::mat4 position*/){
    draw_back();
    if(Solid < 1.0f){
        // On top of the glass, so the name isn't see-through too
        draw_body();
        glDisable(GL_DEPTH_TEST);
        draw_text();
        glEnable(GL_DEPTH_TEST);
    } else {
        draw_text();
        draw_body();
    }
}

float BUTTON::Solid = 1.0f;

glm::vec3 BUTTON::Label_Color = glm::vec3(0.0f);

void BUTTON::init_back(){

    // Merely for special effects with the color helps the button look jewel like
    if( Button_Color.x > 0.0f){
        r = Button_Color.x * 0.5f;
    } else {
        r = 0.0f;
    }

    if( Button_Color.y > 0.0f){
        g = Button_Color.y * 0.5f;
    } else {
        g = 0.0f;
    }

    if( Button_Color.z > 0.0f){
        b = Button_Color.z * 0.5f;
    } else {
        b = 0.0f;
    }
    
    // Defines the Back of the Button Must be drawn first
    float back[54] = {
        -0.75f, -0.25f, -0.1f + press,  Button_Color.x + playing, Button_Color.y + playing, Button_Color.z + playing, 1.0,  0.0f, 0.0f, // Back
         0.75f, -0.25f, -0.1f + press,  Button_Color.x + r + playing, Button_Color.y + g + playing, Button_Color.z + b + playing, 1.0,  0.0f, 0.0f,
         0.75f,  0.25f, -0.1f + press,  Button_Color.x + r + playing, Button_Color.y + g + playing, Button_Color.z + b + playing, 1.0,  0.0f, 0.0f,
         0.75f,  0.25f, -0.1f + press,  Button_Color.x + r + playing, Button_Color.y + g + playing, Button_Color.z + b + playing, 1.0,  0.0f, 0.0f,
        -0.75f,  0.25f, -0.1f + press,  Button_Color.x + playing, Button_Color.y + playing, Button_Color.z + playing, 1.0,  0.0f, 0.0f,
        -0.75f, -0.25f, -0.1f + press,  Button_Color.x + playing, Button_Color.y + playing, Button_Color.z + playing, 1.0,  0.0f, 0.0f,
    };

    Back.load(back, std::size(back), FLOATS_EACH);
}

// Where the button is, for its back and its body
void BUTTON::place()
{
    Button_Body->set("model", model);
    Button_Body->set("camera", projection * view);
}

void BUTTON::draw_back()
{
    place();
    Button_Body->set("inside", 1);
    // One that's playing still lights up
    Button_Body->set("solid", playing > 0.0f ? glm::max(Solid, 0.6f) : Solid);
    Back.draw();
}

void BUTTON::draw_text()
{
    // The name is drawn in the button's own units
    const glm::vec2 PIXEL(2.0f / SCREEN_WIDTH, 2.0f / SCREEN_HEIGHT);
    const glm::mat4 place = projection * view * model;

    glm::vec2 size = font->pictures(label);
    // Placement appears off center Adding two extra Characters
    size.x += font->glyph('D').width * 2;
    const glm::vec3 pen(-size.x / 2.0f * PIXEL.x, -size.y / 2.0f * PIXEL.y, -0.09f + press);

    // On a clear button the name gets a thin dark or light edge, so it can be
    // read over any picture: four passes a pixel off, then the name itself
    if(Solid < 1.0f){
        const float OFF = 0.0097f;      // a pixel of the 1280x720 board, in the button's units
        for(int i = 0; i < 4; i++){
            const glm::vec3 off(i & 1 ? OFF : -OFF, i & 2 ? OFF : -OFF, 0.0f);
            font->draw(label, pen + off, PIXEL, place, FONT::edge_color(Label_Color));
        }
    }
    font->draw(label, pen, PIXEL, place, Label_Color);
}

void BUTTON::init_body(){
    // This renders the Boddy of the button Sides Facets and Face
    float vectors[486] = {
        // Coord                 //color                 //texture

        -0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f, // SIDES
        -0.75f,  0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
        -0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
        -0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
        -0.75f, -0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
        -0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,

         0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
         0.75f,  0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f, -0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
         0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,

        -0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f, -0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
         0.75f, -0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
        -0.75f, -0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
        -0.75f, -0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,

        -0.75f,  0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f,  0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,
         0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
         0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
        -0.75f,  0.25f,  0.0f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.4f,  0.0f, 0.0f,
        -0.75f,  0.25f, -0.1f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.9f,  0.0f, 0.0f,

        -0.65f,  0.15f,  0.05f + press,  Button_Color.x + r + ring , Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f, // SLANT
        -0.75f,  0.25f,   0.0f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,
        -0.75f, -0.25f,   0.0f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,
        -0.75f, -0.25f,   0.0f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,
        -0.65f, -0.15f,  0.05f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,
        -0.65f,  0.15f,  0.05f + press,  Button_Color.x + r  + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f,

         0.65f,  0.15f,  0.05f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,
         0.75f,  0.25f,   0.0f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,
         0.75f, -0.25f,   0.0f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,
         0.75f, -0.25f,   0.0f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,
         0.65f, -0.15f,  0.05f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f,
         0.65f,  0.15f,  0.05f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,

        -0.75f, -0.25f,   0.0f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,
         0.75f, -0.25f,   0.0f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,
         0.65f, -0.15f,  0.05f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,
         0.65f, -0.15f,  0.05f + press,  Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,
        -0.65f, -0.15f,  0.05f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f,
        -0.75f, -0.25f,   0.0f + press,  Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,

        -0.75f,  0.25f,  0.0f + press,   Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,
         0.75f,  0.25f,  0.0f + press,   Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.4f,   0.0f, 0.0f,
         0.65f,  0.15f, 0.05f + press,   Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f,
         0.65f,  0.15f, 0.05f + press,   Button_Color.x + r + ring, Button_Color.y + g + ring, Button_Color.z + b + ring, 0.35f,  0.0f, 0.0f,
        -0.65f,  0.15f, 0.05f + press,   Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.35f,  0.0f, 0.0f,
        -0.75f,  0.25f,  0.0f + press,   Button_Color.x + ring, Button_Color.y + ring, Button_Color.z + ring, 0.4f,   0.0f, 0.0f,

        -0.65f, -0.15f,  0.05f + press,  Button_Color.x + r, Button_Color.y + g, Button_Color.z + b, 0.3f,  0.0f, 0.0f, // Front
         0.65f, -0.15f,  0.05f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.3f,  0.0f, 0.0f,
         0.65f,  0.15f,  0.05f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.3f,  0.0f, 0.0f,
         0.65f,  0.15f,  0.05f + press,  Button_Color.x, Button_Color.y, Button_Color.z, 0.3f,  0.0f, 0.0f,
        -0.65f,  0.15f,  0.05f + press,  Button_Color.x + r, Button_Color.y + g, Button_Color.z + b, 0.3f,  0.0f, 0.0f,
        -0.65f, -0.15f,  0.05f + press,  Button_Color.x + r, Button_Color.y + g, Button_Color.z + b, 0.3f,  0.0f, 0.0f        
    };

    Body.load(vectors, std::size(vectors), FLOATS_EACH);
}

void BUTTON::draw_body()
{
    place();
    Button_Body->set("inside", 0);
    Button_Body->set("solid", Solid);
    Body.draw();
}

bool BUTTON::set_sample(const std::string &path)
{
    clear_sample();
    samplePath = path;
    if(path.empty()){
        return true;
    }
    std::string error;
    sample = sound_load(path, error);
    if(sample == NULL){
        printf("Can't load sample %s: %s\n", path.c_str(), error.c_str());
        return false;
    }
    set_volume(volume);     // a new sound starts at full volume
    set_pitch(pitch);       // and at its own pitch
    set_sends(echo, reverb);
    set_press_mode(press_mode);
    return true;
}

void BUTTON::set_volume(float value)
{
    volume = glm::clamp(value, 0.0f, 1.0f);
    if(sample != NULL){
        sound_set_gain(sample, volume);
    }
}

void BUTTON::set_pitch(int semitones)
{
    pitch = glm::clamp(semitones, -12, 12);
    if(sample == NULL){
        return;
    }
    sound_set_speed(sample, std::pow(2.0f, pitch / 12.0f));
}

void BUTTON::set_sends(float to_echo, float to_reverb)
{
    echo = glm::clamp(to_echo, 0.0f, 1.0f);
    reverb = glm::clamp(to_reverb, 0.0f, 1.0f);
    if(sample != NULL){
        sound_set_sends(sample, echo, reverb);
    }
}

void BUTTON::set_press_mode(PRESS_MODE mode)
{
    press_mode = mode;
    if(sample != NULL){
        sound_set_press(sample, mode);
    }
}

void BUTTON::push()
{
    if(sample != NULL){
        sound_press(sample);
    }
    show_pushed(true);
}

void BUTTON::let_go()
{
    if(sample != NULL){
        sound_release(sample);
    }
    mouse_down = false;
    show_pushed(false);
}

void BUTTON::show_pushed(bool pushed)
{
    press = pushed ? -0.05f : 0.0f;
    init_button();
    needs_redraw = true;
}

void BUTTON::show_sliders()
{
    Button_Window->row(VOLUME)->set_level(volume);
    Button_Window->row(PITCH)->set_semitones(pitch);
    Button_Window->row(ECHO_SEND)->set_level(echo);
    Button_Window->row(REVERB_SEND)->set_level(reverb);
    for(OPT_FIELD &field : Button_Window->fields){
        field.dragging = false;
    }
}

void BUTTON::read_sliders()
{
    // Only one that moved: the sliders round to whole percents, and a layout
    // written by hand can have values between them
    auto moved = [](const OPT_FIELD *field, float value){ return std::fabs(field->level - value) > 0.0051f; };
    OPT_FIELD *level = Button_Window->row(VOLUME), *semitones = Button_Window->row(PITCH);
    OPT_FIELD *to_echo = Button_Window->row(ECHO_SEND), *to_reverb = Button_Window->row(REVERB_SEND);
    if(level->dragging || moved(level, volume)){
        set_volume(level->level);
    }
    if(semitones->semitones() != pitch){
        set_pitch(semitones->semitones());
    }
    if(to_echo->dragging || moved(to_echo, echo)){
        set_sends(to_echo->level, reverb);
    }
    if(to_reverb->dragging || moved(to_reverb, reverb)){
        set_sends(echo, to_reverb->level);
    }
}

// As much of a file or button name as fits across the button's face.
static std::string fit_label(const std::string &name, const FONT &font)
{
    std::string label;
    unsigned int width = 0;
    for(char c : name){
        width += font.glyph(c).step;
        if(width > LABEL_WIDTH){
            break;
        }
        label += c;
    }
    return label;
}

bool BUTTON::choose_sample(const std::string &path)
{
    // The label a sound file gives: its name without the folder, and
    // without the extension too unless asked to keep it.
    auto label_from = [this](const std::string &file, bool keep_extension){
        std::string name = file.substr(file.find_last_of('/') + 1);
        size_t dot = name.find_last_of('.');
        if(!keep_extension && dot != std::string::npos && dot > 0){
            name = name.substr(0, dot);
        }
        return fit_label(utf8_to_latin1(name), *font);
    };

    std::string old_path = samplePath;
    // Only replace a label nobody typed: "Unused N", or the old sound's name
    // (the starting sounds have the extension in theirs).
    bool automatic = label == default_button_label(ID) ||
                     (!old_path.empty() && (label == label_from(old_path, false) ||
                                            label == label_from(old_path, true)));
    bool ok = set_sample(path);
    if(!ok){
        set_sample(old_path);
    } else if(automatic){
        label = label_from(path, false);
    }
    init_button();
    needs_redraw = true;
    return ok;
}

void BUTTON::clear_sample()
{
    playing = 0.0f;
    if(sample != NULL){
        sound_free(sample);   // also stops it if it's playing
        sample = NULL;
    }
    samplePath.clear();
}

void BUTTON::update()
{
    bool now = sample != NULL && sound_playing(sample);
    if(now != (playing > 0.0f)){
        playing = now ? 0.3f : 0.0f;
        init_button();
        needs_redraw = true;
    }
}

void BUTTON::handleEvent(SDL_Event *e, int &x, int &y)
{
    const bool clicked = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if(!clicked && e->type != SDL_EVENT_MOUSE_MOTION && e->type != SDL_EVENT_MOUSE_BUTTON_UP){
        return;
    }
    getLogicalMouseState(&x, &y);

    // It lights up under the mouse, unless a menu is in front
    const bool lit = !esc_button && !button_window && in_box(x, y, T_Left, B_Right);
    ring = lit ? 0.25f : 0.0f;
    if(lit != prev_visit){
        prev_visit = lit;
        init_button();
        needs_redraw = true;
    }

    if(lit && clicked && e->button.button == SDL_BUTTON_LEFT){
        push();
        mouse_down = true;
    } else if(lit && clicked && e->button.button == SDL_BUTTON_RIGHT){
        open_window(x, y);
    }
}

// Its own window, with the corner at the mouse
void BUTTON::open_window(int x, int y)
{
    button_win_ID = ID;
    float xt = (((x-8)*2/((float)SCREEN_WIDTH)) - 1)*SXTN_X_NINE*TAN_35DEG -(-0.5)*SCALE_OPT_WIN;
    float yt = -(((y-8)*2/((float)SCREEN_HEIGHT)) - 1)*TAN_35DEG - 1*SCALE_OPT_WIN;
    //printf("xt: %f yt: %f\n", xt, yt);

    // Prevent opt_window from going through bottom of render window.
    if(y > 208){
        yt = -0.20435681720035f;    
    }
    
    Button_Window->model = glm::mat4(1.0);
    Button_Window->model = glm::translate(Button_Window->model,glm::vec3(xt, yt, -1.0f));
    Button_Window->model = glm::scale(Button_Window->model, glm::vec3(SCALE_OPT_WIN));
    Button_Window->calc_bound_box();
    Button_Window->fields[0].label = label;
    show_sliders();
    Button_Window->set_field_values();
    button_window = true;
    needs_redraw = true;
}
