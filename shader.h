/*
    A shader program: what the graphics card runs to place something on the
    screen and color it.
*/

#ifndef SHADER_H
#define SHADER_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <functional>
#include <map>
#include <string>

class SHADER{
    public:
        // Builds shaders/<name>.vs and shaders/<name>.fs, so there must be a GL
        // context.  If it can't, it prints why, and draws nothing.
        explicit SHADER(const std::string &name);
        ~SHADER();      // while there's still a GL context
        SHADER(const SHADER &) = delete;
        SHADER &operator=(const SHADER &) = delete;

        // What's drawn next is drawn with this one
        void use() const;
        // Set one of its uniforms.  These call use() first.
        void set(const char *uniform, int value);
        void set(const char *uniform, float value);
        void set(const char *uniform, const glm::vec2 &value);
        void set(const char *uniform, const glm::vec3 &value);
        void set(const char *uniform, const glm::mat4 &value);

    private:
        GLint find(const char *uniform);
        GLuint program;
        std::map<std::string, GLint, std::less<>> found;    // the uniforms asked for so far
};

#endif // SHADER_H
