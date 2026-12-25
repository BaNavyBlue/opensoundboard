#include "background.h"

#include <stb_image.h>          // built in sb.cpp

BACKGROUND::BACKGROUND(Shader *background_shader)
{
    shader = background_shader;
}

bool BACKGROUND::set(const std::string &choice, std::string &message)
{
    unsigned int made = 0;
    if(choice != BACKGROUND_NONE){
        std::string path = choice == BACKGROUND_PIPES ? "backgrounds/pipes.jpg" : choice;
        std::string name = path.substr(path.find_last_of('/') + 1);
        int width, height, channels, most;
        unsigned char *pixels = stbi_load(path.c_str(), &width, &height, &channels, 3);
        if(pixels == NULL){
            message = "Can't load " + name + " as a picture: " + stbi_failure_reason();
            return false;
        }
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
        if(width > most || height > most){
            stbi_image_free(pixels);
            message = name + " is too big: the most is " + std::to_string(most) + " pixels a side";
            return false;
        }
        glGenTextures(1, &made);
        glBindTexture(GL_TEXTURE_2D, made);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(pixels);
        shape = (float)width / height;
        message = "Background: " + name;
    } else {
        message = "No background";
    }
    glDeleteTextures(1, &texture);      // does nothing for 0
    texture = made;
    return true;
}

void BACKGROUND::draw(const MOUSE_LIGHT &light, float brightness)
{
    if(texture == 0){
        return;
    }
    if(VAO == 0){
        glGenVertexArrays(1, &VAO);     // empty: the shader makes the corners
    }
    light.apply(*shader);
    shader->setFloat("brightness", brightness);
    // The part of the board it covers: all the way up and down if it's narrower
    // than the board, or all the way across if it's wider
    float across = shape / SXTN_X_NINE;
    glUniform2f(glGetUniformLocation(shader->ID, "part"), glm::min(across, 1.0f), glm::min(1.0f / across, 1.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindVertexArray(VAO);
    glDisable(GL_DEPTH_TEST);           // everything else goes in front
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}
