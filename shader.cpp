#include "shader.h"

#include <cstdio>
#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <iterator>
#include <string_view>

// One half of a program.  If it can't be built, linking the program fails too.
static GLuint build(GLenum kind, const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    if(!file){
        printf("Can't read %s\n", path.c_str());
    }
    const std::string source{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const GLchar *text = source.data();
    const GLint length = source.size();

    GLuint half = glCreateShader(kind);
    glShaderSource(half, 1, &text, &length);
    glCompileShader(half);

    GLint built = GL_FALSE, log_size = 0;
    glGetShaderiv(half, GL_COMPILE_STATUS, &built);
    if(built == GL_FALSE){
        glGetShaderiv(half, GL_INFO_LOG_LENGTH, &log_size);
        std::string log(log_size, '\0');
        glGetShaderInfoLog(half, log_size, NULL, log.data());
        printf("Can't build %s: %s\n", path.c_str(), log.c_str());
    }
    return half;
}

SHADER::SHADER(const std::string &name) : program(glCreateProgram())
{
    const GLuint halves[] = { build(GL_VERTEX_SHADER, "shaders/" + name + ".vs"),
                              build(GL_FRAGMENT_SHADER, "shaders/" + name + ".fs") };
    for(GLuint half : halves){
        glAttachShader(program, half);
    }
    glLinkProgram(program);
    for(GLuint half : halves){
        glDetachShader(program, half);
        glDeleteShader(half);
    }

    GLint linked = GL_FALSE, log_size = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if(linked == GL_FALSE){
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &log_size);
        std::string log(log_size, '\0');
        glGetProgramInfoLog(program, log_size, NULL, log.data());
        printf("Can't put the %s shaders together: %s\n", name.c_str(), log.c_str());
    }
}

SHADER::~SHADER()
{
    glDeleteProgram(program);
}

void SHADER::use() const
{
    glUseProgram(program);
}

// Asking the driver every time would be slow.  It says -1 for one that isn't
// there, and setting that does nothing.
GLint SHADER::find(const char *uniform)
{
    auto it = found.find(std::string_view(uniform));
    if(it == found.end()){
        it = found.emplace(uniform, glGetUniformLocation(program, uniform)).first;
    }
    return it->second;
}

void SHADER::set(const char *uniform, int value)
{
    use();
    glUniform1i(find(uniform), value);
}

void SHADER::set(const char *uniform, float value)
{
    use();
    glUniform1f(find(uniform), value);
}

void SHADER::set(const char *uniform, const glm::vec2 &value)
{
    use();
    glUniform2f(find(uniform), value.x, value.y);
}

void SHADER::set(const char *uniform, const glm::vec3 &value)
{
    use();
    glUniform3f(find(uniform), value.x, value.y, value.z);
}

void SHADER::set(const char *uniform, const glm::mat4 &value)
{
    use();
    glUniformMatrix4fv(find(uniform), 1, GL_FALSE, glm::value_ptr(value));
}
