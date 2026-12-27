#include "triangles.h"

#include <glad/glad.h>

void TRIANGLES::load(const float *corners, std::size_t floats, int floats_each)
{
    const bool first = layout == 0;
    if(first){
        glGenVertexArrays(1, &layout);
        glGenBuffers(1, &buffer);
    }
    glBindVertexArray(layout);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, floats * sizeof(float), corners, GL_DYNAMIC_DRAW);
    if(first){
        // The numbers are the shaders' (shaders/button.vs, shaders/flat.vs)
        const GLsizei stride = floats_each * sizeof(float);
        const float *const place = nullptr, *const color = place + 3;
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, place);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, color);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
    }
    glBindVertexArray(0);
    count = floats / floats_each;
}

void TRIANGLES::draw() const
{
    draw(count);
}

void TRIANGLES::draw(int corners) const
{
    glBindVertexArray(layout);
    glDrawArrays(GL_TRIANGLES, 0, corners);
    glBindVertexArray(0);
}
