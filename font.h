/*
    The lettering.  Every letter is drawn once, by FreeType, into one big
    picture on the graphics card, and a line of text is cut out of that.
*/

#ifndef FONT_H
#define FONT_H

#include "shader.h"

#include <array>
#include <string>
#include <vector>

// Sizes are in font pixels: the ones the letters were drawn at
struct GLYPH{
    int width = 0, height = 0;      // of the letter's picture
    int left = 0;                   // how far right of the pen that starts
    int top = 0;                    // how far above the line it reaches
    int step = 0;                   // how far the pen moves for the next letter
    glm::vec2 cut_from, cut_to;     // its top left and bottom right in the big picture, 0 to 1
};

class FONT{
    public:
        FONT();
        // Needs a GL context.  Prints why and returns false if it can't.
        bool load(const char *file, int pixels);

        // By Latin-1 code.  One the font can't draw is blank, with no width.
        const GLYPH &glyph(char c) const { return glyphs[(unsigned char)c]; }
        // How far the pen moves for all of it
        int width(const std::string &text) const;
        // The letters' pictures side by side: how wide, and the tallest
        glm::vec2 pictures(const std::string &text) const;

        // Draw a line of text.  The pen starts at `pen`, a font pixel is
        // `pixel` wide and high, and `place` puts all that on the screen.
        void draw(const std::string &text, glm::vec3 pen, glm::vec2 pixel, const glm::mat4 &place, glm::vec3 color);
        // The same on the 1280x720 board, with y going up
        void draw(const std::string &text, float x, float y, float scale, glm::vec3 color);
        // With a thin edge, dark around a light color and light around a dark one
        void draw_outlined(const std::string &text, float x, float y, float scale, glm::vec3 color);
        static glm::vec3 edge_color(glm::vec3 color);

    private:
        SHADER shader{"letters"};
        std::array<GLYPH, 256> glyphs;
        unsigned int picture = 0, layout = 0, buffer = 0;
        std::vector<float> corners;     // only here so it isn't made anew for every line
};

#endif // FONT_H
