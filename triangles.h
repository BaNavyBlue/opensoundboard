/*
    Colored triangles, kept on the graphics card: the buttons, the menus and
    the boxes are made of them.
*/

#ifndef TRIANGLES_H
#define TRIANGLES_H

#include <cstddef>

class TRIANGLES{
    public:
        // Put these in place of what it had.  Each corner is x, y, z, red,
        // green, blue and opacity; if it takes up more than those 7 floats,
        // the rest are skipped.
        void load(const float *corners, std::size_t floats, int floats_each = 7);
        // With the shader in use: all of it, or only the first so many corners
        void draw() const;
        void draw(int corners) const;

    private:
        // Made by the first load().  Copies share them, and they last as long
        // as the board does.
        unsigned int layout = 0, buffer = 0;
        int count = 0;
};

#endif // TRIANGLES_H
