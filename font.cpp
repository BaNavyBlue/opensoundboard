#include "font.h"
#include "My_Headers.h"

#include <ft2build.h>
#include FT_FREETYPE_H

const int PICTURE_WIDTH = 2048;
const int FLOATS_PER_CORNER = 5;    // x, y, z, and where in the picture

FONT::FONT()
{
    glGenTextures(1, &picture);
    glGenVertexArrays(1, &layout);
    glGenBuffers(1, &buffer);

    glBindVertexArray(layout);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    const GLsizei stride = FLOATS_PER_CORNER * sizeof(float);
    const float *const place = nullptr, *const cut = place + 3;
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, place);     // the numbers in shaders/letters.vs
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, cut);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

bool FONT::load(const char *file, int pixels)
{
    FT_Library freetype;
    FT_Error error = FT_Init_FreeType(&freetype);
    if(error != 0){
        printf("Can't start FreeType: error %d\n", error);
        return false;
    }
    FT_Face face;
    error = FT_New_Face(freetype, file, 0, &face);
    if(error != 0){
        printf("Can't load the font %s: FreeType error %d\n", file, error);
        FT_Done_FreeType(freetype);
        return false;
    }
    FT_Set_Pixel_Sizes(face, 0, pixels);

    // Fill the picture in rows, left to right.  Each letter gets a border a
    // pixel wide that repeats its edge: the graphics card blends neighboring
    // pixels, and mustn't blend in the letter next door.
    std::vector<unsigned char> sheet;
    int x = 0, y = 0, row_height = 0;
    std::array<glm::ivec2, 256> corner{};
    for(int code = ' '; code < 256; code++){
        if(FT_Load_Char(face, code, FT_LOAD_RENDER) != 0){
            printf("The font can't draw letter %d\n", code);
            continue;
        }
        const FT_GlyphSlot slot = face->glyph;
        const FT_Bitmap &drawn = slot->bitmap;
        GLYPH &glyph = glyphs[code];
        glyph.width = drawn.width;
        glyph.height = drawn.rows;
        glyph.left = slot->bitmap_left;
        glyph.top = slot->bitmap_top;
        glyph.step = slot->advance.x / 64;      // FreeType counts these in 64ths
        if(glyph.width == 0 || glyph.height == 0){
            continue;                           // a space
        }

        const int across = glyph.width + 2, down = glyph.height + 2;
        if(x + across > PICTURE_WIDTH){
            x = 0;
            y += row_height;
            row_height = 0;
        }
        row_height = std::max(row_height, down);
        sheet.resize((std::size_t)PICTURE_WIDTH * (y + row_height), 0);
        for(int to_y = 0; to_y < down; to_y++){
            const unsigned char *from = drawn.buffer + std::clamp(to_y - 1, 0, glyph.height - 1) * drawn.pitch;
            unsigned char *to = &sheet[(std::size_t)PICTURE_WIDTH * (y + to_y) + x];
            to[0] = from[0];
            std::copy(from, from + glyph.width, to + 1);
            to[across - 1] = from[glyph.width - 1];
        }
        corner[code] = glm::ivec2(x + 1, y + 1);
        x += across;
    }
    FT_Done_Face(face);
    FT_Done_FreeType(freetype);

    const int picture_height = y + row_height;
    const glm::vec2 whole(PICTURE_WIDTH, picture_height);
    for(std::size_t i = 0; i < glyphs.size(); i++){
        glyphs[i].cut_from = glm::vec2(corner[i]) / whole;
        glyphs[i].cut_to = glm::vec2(corner[i] + glm::ivec2(glyphs[i].width, glyphs[i].height)) / whole;
    }

    glBindTexture(GL_TEXTURE_2D, picture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, PICTURE_WIDTH, picture_height, 0, GL_RED, GL_UNSIGNED_BYTE, sheet.data());
    // No smaller copies of the picture, which the usual filter would want
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

int FONT::width(const std::string &text) const
{
    int total = 0;
    for(char c : text){
        total += glyph(c).step;
    }
    return total;
}

glm::vec2 FONT::pictures(const std::string &text) const
{
    glm::vec2 size(0.0f);
    for(char c : text){
        size.x += glyph(c).width;
        size.y = std::max(size.y, (float)glyph(c).height);
    }
    return size;
}

void FONT::draw(const std::string &text, glm::vec3 pen, glm::vec2 pixel, const glm::mat4 &place, glm::vec3 color)
{
    corners.clear();
    for(char c : text){
        const GLYPH &g = glyph(c);
        const float left = pen.x + g.left * pixel.x, right = left + g.width * pixel.x;
        const float bottom = pen.y - (g.height - g.top) * pixel.y, top = bottom + g.height * pixel.y;
        const float quad[4][FLOATS_PER_CORNER] = {
            { left,  top,    pen.z, g.cut_from.x, g.cut_from.y },
            { right, top,    pen.z, g.cut_to.x,   g.cut_from.y },
            { left,  bottom, pen.z, g.cut_from.x, g.cut_to.y },
            { right, bottom, pen.z, g.cut_to.x,   g.cut_to.y },
        };
        for(int i : { 0, 2, 1, 1, 2, 3 }){
            corners.insert(corners.end(), std::begin(quad[i]), std::end(quad[i]));
        }
        pen.x += g.step * pixel.x;
    }
    if(corners.empty()){
        return;
    }

    shader.set("place", place);
    shader.set("ink", color);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, picture);
    glBindVertexArray(layout);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, corners.size() * sizeof(float), corners.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, corners.size() / FLOATS_PER_CORNER);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void FONT::draw(const std::string &text, float x, float y, float scale, glm::vec3 color)
{
    static const glm::mat4 board = glm::ortho(0.0f, (float)SCREEN_WIDTH, 0.0f, (float)SCREEN_HEIGHT);
    draw(text, glm::vec3(x, y, 0.0f), glm::vec2(scale), board, color);
}

void FONT::draw_outlined(const std::string &text, float x, float y, float scale, glm::vec3 color)
{
    for(int i = 0; i < 4; i++){
        draw(text, x + (i & 1 ? 1.0f : -1.0f), y + (i & 2 ? 1.0f : -1.0f), scale, edge_color(color));
    }
    draw(text, x, y, scale, color);
}

glm::vec3 FONT::edge_color(glm::vec3 color)
{
    float light = glm::dot(color, glm::vec3(0.30f, 0.59f, 0.11f));
    return glm::vec3(light > 0.4f ? 0.0f : 0.85f);
}
