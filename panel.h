/*
    Shared drawing for the small boxes (text_box.h, color_box.h): flat
    rectangles and lines of text, placed in logical screen coordinates with y
    going down, like the mouse.
*/

#ifndef PANEL_H
#define PANEL_H

#include "My_Headers.h"

// Text with a thin edge, dark around a light color and light around a dark
// one.  y goes up here, as in RenderText (sb.cpp).
void RenderOutlined(Shader *shader, const std::string &text, float x, float y, float scale, glm::vec3 color);

struct Rect { float x, y, w, h; };

class PANEL{
    public:
        // win_shader draws the rectangles, text the text (in screen pixels)
        PANEL(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        static bool inside(const Rect &r, int x, int y);
        void rect(const Rect &r, glm::vec4 color);
        // Shaded from one color at the top to another at the bottom
        void shaded(const Rect &r, glm::vec4 top, glm::vec4 bottom);
        // Shaded from one color at the left to another at the right
        void shaded_across(const Rect &r, glm::vec4 left, glm::vec4 right);
        // A filled rectangle with a border inside its edge
        void framed(const Rect &r, float border, glm::vec4 edge, glm::vec4 fill);
        // A button with its name in the middle, lit when the mouse is over it
        void button(const Rect &r, const char *name, bool lit);
        // y is the line the letters stand on
        void text(const std::string &s, float x, float y, float scale);
        // Width in font pixels: multiply by the scale it's drawn at
        unsigned int width(const std::string &s) const;
        // For all the text.  Outlined text can be read over a picture.
        glm::vec3 text_color = glm::vec3(1.0f);
        bool outlined = false;
        // Draw everything added since the last draw(), the text on top
        void draw();
    private:
        void corners(const Rect &r, glm::vec4 top_left, glm::vec4 top_right, glm::vec4 bottom_left, glm::vec4 bottom_right);
        struct Line { std::string s; float x, y, scale; };
        Shader *shader;
        Shader *text_shader;
        std::map<char, Character> *Characters;
        unsigned int VAO = 0, VBO = 0; // made on first use
        std::vector<float> vertices;
        std::vector<Line> lines;
};

const glm::vec4 PANEL_EDGE(0.8f, 0.8f, 0.8f, 1.0f);
const glm::vec4 PANEL_BACK(0.1f, 0.1f, 0.1f, 0.95f);

#endif // PANEL_H
