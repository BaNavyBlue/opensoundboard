#include "button.h"
#include "viewport.h"
#include "layout.h"

static int b_IDCnt = 0;

// Puts a button part's vertices (9 floats each: position xyz, color rgba, texture uv)
// on the GPU.  The VAO and VBO are made the first time only; after that the
// buffer is just refilled, so redrawing a button on hover or click leaks nothing.
static void upload_vertices(unsigned int &vao, unsigned int &vbo, const float *data, size_t bytes)
{
    if(vao == 0){
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        // bind the Vertex Array Object first, then bind and set vertex buffer(s), and then configure vertex attributes(s).
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, bytes, NULL, GL_DYNAMIC_DRAW);

        // position attribute
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        // color attribute
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        // texture coord attribute
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(7 * sizeof(float)));
        glEnableVertexAttribArray(2);
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, data);
}

/*float *BUTTON::verticies(){
    return &(vectors);

}*/

BUTTON::BUTTON(){

}

BUTTON::BUTTON(Shader *Body, Shader *Text, std::map<char, Character> *Font_Map){
    // Give me all the pointers
    Button_Body = Body;
    Button_Text = Text;
    Characters = Font_Map;
    ID = b_IDCnt++;
    char name[32];
    sprintf(name, "Unused %d", ID + 1);
    label = name;
}

void BUTTON::init_button()
{
    init_back();
    init_text();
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

    // Use my button Shaders
    Button_Body->use();
    unsigned int modelLoc = glGetUniformLocation(Button_Body->ID, "model");
    unsigned int viewLoc  = glGetUniformLocation(Button_Body->ID, "view");
    // pass them to the shaders (3 different ways)
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, &view[0][0]);
    // note: currently we set the projection matrix each frame, but since the projection matrix rarely changes it's often best practice to set it outside the main loop only once.
    Button_Body->setMat4("projection", projection);
    upload_vertices(VAO_BACK, VBO_BACK, back, sizeof(back));
}

void BUTTON::draw_back()
{
    // Use my button Shaders
    Button_Body->use();
    unsigned int modelLoc = glGetUniformLocation(Button_Body->ID, "model");
    unsigned int viewLoc  = glGetUniformLocation(Button_Body->ID, "view");
    // pass them to the shaders (3 different ways)
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, &view[0][0]);
    // note: currently we set the projection matrix each frame, but since the projection matrix rarely changes it's often best practice to set it outside the main loop only once.
    Button_Body->setMat4("projection", projection);
    Button_Body->setInt("inside", 1);
    // One that's playing still lights up
    Button_Body->setFloat("solid", playing > 0.0f ? glm::max(Solid, 0.6f) : Solid);
    glBindVertexArray(this->VAO_BACK);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}    

void BUTTON::init_text()
{
    // Makes the buffer draw_text() feeds the label through, one glyph quad
    // at a time.  Made the first time only.
    if(VAOTxt == 0){
        glGenVertexArrays(1, &this->VAOTxt);
        glGenBuffers(1, &VBOTxt);
        glBindVertexArray(this->VAOTxt);
        glBindBuffer(GL_ARRAY_BUFFER, VBOTxt);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 5, NULL, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), 0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }
}

void BUTTON::draw_text()
{
    float z = -0.09f;

    float scale = 1.0f;


    unsigned int textModelLoc = glGetUniformLocation(Button_Text->ID, "model");
    unsigned int textViewLoc  = glGetUniformLocation(Button_Text->ID, "view");
   
    // pass them to the shaders (3 different ways)
    glUniformMatrix4fv(textModelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(textViewLoc, 1, GL_FALSE, &view[0][0]);

        // Use Text Shader
    Button_Text->use();
    Button_Text->setMat4("model", model);
    Button_Text->setMat4("view", view);
    Button_Text->setMat4("projection", projection);
 
    float str_height = 0.0f;
    float str_width = 0.0f;

    std::string::const_iterator c;

    //Find Bounding Box of String
    for (c = label.begin(); c != label.end(); c++) 
    {
        Character ch = (*Characters)[*c];

        str_width += ch.Size.x;
        str_height = std::max(str_height, (float)ch.Size.y);
    }
    // Placement appears off center Adding two extra Characters
    str_width += (*Characters)['D'].Size.x * 2;

    // On a clear button the name gets a thin dark or light edge, so it can be
    // read over any picture: four passes a pixel off, then the name itself
    float light = glm::dot(Label_Color, glm::vec3(0.30f, 0.59f, 0.11f));
    const glm::vec3 edge(light > 0.4f ? 0.0f : 0.85f);
    const float PIXEL = 0.0097f;    // of the 1280x720 board, in the button's units
    for(int pass = Solid < 1.0f ? 0 : 4; pass < 5; pass++){
        float x = pass == 4 ? 0.0f : pass & 1 ? PIXEL : -PIXEL;
        float y = pass == 4 ? 0.0f : pass & 2 ? PIXEL : -PIXEL;
        Button_Text->setVec3("textColor", pass == 4 ? Label_Color : edge);
        for (c = label.begin(); c != label.end(); c++) 
        {
            Character ch = (*Characters)[*c];
        
            float xpos = x + (ch.Bearing.x - (str_width / 2.0f))* scale / (SCREEN_WIDTH / 2.0f);
            float ypos = y - ((ch.Size.y - ch.Bearing.y) * scale + (str_height / 2.0f)) / (SCREEN_HEIGHT / 2.0f);

            float w = (ch.Size.x * scale) / (SCREEN_WIDTH / 2.0f);
            float h = (ch.Size.y * scale) / (SCREEN_HEIGHT / 2.0f);

            float vertices[6][5] = {
            //  x         y         z        u    v
                { xpos,     ypos + h, z + press,     0.0, 0.0 },
                { xpos + w, ypos,     z + press,     1.0, 1.0 },
                { xpos,     ypos,     z + press,     0.0, 1.0 },

                { xpos,     ypos + h, z + press,     0.0, 0.0 },
                { xpos + w, ypos + h, z + press,     1.0, 0.0 },
                { xpos + w, ypos,     z + press,     1.0, 1.0 }
            };

            // render glyph texture over quad
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, ch.TextureID);
            // update content of VBO memory
            glBindBuffer(GL_ARRAY_BUFFER, VBOTxt);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices); // be sure to use glBufferSubData and not glBufferData
            glBindVertexArray(VAOTxt);
            // render quad
            glDrawArrays(GL_TRIANGLES, 0, 6);
            // now advance cursors for next glyph (note that advance is number of 1/64 pixels)
            x += (ch.Advance >> 6) * scale/(SCREEN_WIDTH / 2.0f);
        }
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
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

    upload_vertices(VAO_Body, VBO_Body, vectors, sizeof(vectors));
}

void BUTTON::draw_body()
{
    Button_Body->use();
    unsigned int modelLoc = glGetUniformLocation(Button_Body->ID, "model");
    unsigned int viewLoc  = glGetUniformLocation(Button_Body->ID, "view");
    // pass them to the shaders (3 different ways)
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, &view[0][0]);
    // note: currently we set the projection matrix each frame, but since the projection matrix rarely changes it's often best practice to set it outside the main loop only once.
    Button_Body->setMat4("projection", projection); 

    // render
    // ------
    Button_Body->setInt("inside", 0);
    Button_Body->setFloat("solid", Solid);
    glBindVertexArray(this->VAO_Body);
    glDrawArrays(GL_TRIANGLES, 0, 54);  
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
    gRenderQuad = true;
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
static std::string fit_label(const std::string &name, const std::map<char, Character> &chars)
{
    std::string label;
    unsigned int width = 0;
    for(char c : name){
        auto it = chars.find(c);
        width += (it == chars.end()) ? 0 : it->second.Advance >> 6;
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
        return fit_label(utf8_to_latin1(name), *Characters);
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
    gRenderQuad = true;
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
        gRenderQuad = true;
    }
}

void BUTTON::handleEvent( SDL_Event* e, int &x, int &y)
{
	//If mouse event happened
	if( e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP)
	{
		//Get mouse position
		getLogicalMouseState( &x, &y );
		//Check if mouse is in button
		bool inside = true & (!esc_button) & (!button_window);

		//Mouse is left of the button
		if( x < T_Left.x )
		{
			inside = false;
		}
		//Mouse is right of the button
		else if( x > B_Right.x )
		{
			inside = false;
		}
		//Mouse above the button
		else if( y < T_Left.y )
		{
			inside = false;
		}
		//Mouse below the button
		else if( y > B_Right.y )
		{
			inside = false;
		}

		//Mouse is outside button
		if( !inside )
		{
			ring = 0.0f;
            if(prev_visit){
                gRenderQuad = true;
                prev_visit = false;
                init_button();
            }
		}
		//Mouse is inside button
		else
		{
            // light facets
            ring = 0.25f;
            // Avoid excessive re-rendering
            if(!prev_visit){
                gRenderQuad = true;
                init_button();
            }
			//Set mouse over sprite
			switch( e->type )
			{
				case SDL_EVENT_MOUSE_MOTION:
				//mCurrentSprite = BUTTON_SPRITE_MOUSE_OVER_MOTION;
				break;
			    
				case SDL_EVENT_MOUSE_BUTTON_DOWN:
	
                if(e->button.button == SDL_BUTTON_LEFT){
                    push();
                    mouse_down = true;
                }

                if(e->button.button == SDL_BUTTON_RIGHT){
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
                    gRenderQuad = true;
                }          

				break;
				
				case SDL_EVENT_MOUSE_BUTTON_UP:
				//mCurrentSprite = BUTTON_SPRITE_MOUSE_UP;
				break;
			}
            prev_visit = true;
		}
	}
}

