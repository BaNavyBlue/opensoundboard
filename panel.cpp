#include "panel.h"

void RenderText(Shader *shader, std::string text, float x, float y, float scale, glm::vec3 color); // sb.cpp

void RenderOutlined(Shader *shader, const std::string &text, float x, float y, float scale, glm::vec3 color)
{
    float light = glm::dot(color, glm::vec3(0.30f, 0.59f, 0.11f));
    glm::vec3 edge(light > 0.4f ? 0.0f : 0.85f);
    for(int i = 0; i < 4; i++){
        RenderText(shader, text, x + (i & 1 ? 1.0f : -1.0f), y + (i & 2 ? 1.0f : -1.0f), scale, edge);
    }
    RenderText(shader, text, x, y, scale, color);
}

PANEL::PANEL(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
{
    shader = win_shader;
    text_shader = text;
    Characters = Chars;
}

bool PANEL::inside(const Rect &r, int x, int y)
{
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

void PANEL::rect(const Rect &r, glm::vec4 color)
{
    shaded(r, color, color);
}

void PANEL::shaded(const Rect &r, glm::vec4 top, glm::vec4 bottom)
{
    corners(r, top, top, bottom, bottom);
}

void PANEL::shaded_across(const Rect &r, glm::vec4 left, glm::vec4 right)
{
    corners(r, left, right, left, right);
}

void PANEL::corners(const Rect &r, glm::vec4 top_left, glm::vec4 top_right, glm::vec4 bottom_left, glm::vec4 bottom_right)
{
    float l = r.x, t = SCREEN_HEIGHT - r.y, right = r.x + r.w, b = t - r.h;
    const float corners[6][2] = { {l, b}, {right, b}, {right, t}, {right, t}, {l, t}, {l, b} };
    for(const float *c : corners){
        const glm::vec4 &color = c[1] == t ? (c[0] == l ? top_left : top_right) : (c[0] == l ? bottom_left : bottom_right);
        vertices.insert(vertices.end(), { c[0], c[1], 0.0f, color.r, color.g, color.b, color.a });
    }
}

void PANEL::framed(const Rect &r, float border, glm::vec4 edge, glm::vec4 fill)
{
    rect(r, edge);
    rect({ r.x + border, r.y + border, r.w - 2 * border, r.h - 2 * border }, fill);
}

void PANEL::button(const Rect &r, const char *name, bool lit)
{
    // Smaller if the name would touch the edges
    float scale = glm::min(0.22f, (r.w - 24) / width(name));
    float shade = lit ? 0.4f : 0.15f;
    framed(r, 2, PANEL_EDGE, glm::vec4(shade, shade, shade, 1.0f));
    text(name, r.x + (r.w - width(name) * scale) / 2, r.y + r.h / 2 + 41 * scale, scale);
}

void PANEL::text(const std::string &s, float x, float y, float scale)
{
    lines.push_back({ s, x, y, scale });
}

unsigned int PANEL::width(const std::string &s) const
{
    unsigned int total = 0;
    for(char c : s){
        auto it = Characters->find(c);
        if(it != Characters->end()){
            total += it->second.Advance >> 6;
        }
    }
    return total;
}

void PANEL::draw()
{
    if(VAO == 0){
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
    shader->use();
    shader->setMat4("model", glm::mat4(1.0f));
    shader->setMat4("projection", glm::ortho(0.0f, (float)SCREEN_WIDTH, 0.0f, (float)SCREEN_HEIGHT));
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 7);
    glBindVertexArray(0);
    vertices.clear();

    for(const Line &line : lines){
        if(outlined){
            RenderOutlined(text_shader, line.s, line.x, SCREEN_HEIGHT - line.y, line.scale, text_color);
        } else {
            RenderText(text_shader, line.s, line.x, SCREEN_HEIGHT - line.y, line.scale, text_color);
        }
    }
    lines.clear();
}
