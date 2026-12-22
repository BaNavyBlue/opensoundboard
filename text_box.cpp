#include "text_box.h"
#include "layout.h"
#include "viewport.h"

extern bool gRenderQuad;
void RenderText(Shader *shader, std::string text, float x, float y, float scale, glm::vec3 color); // sb.cpp

namespace {

// Where things are, in logical screen coordinates (y down, like the mouse)
struct Rect { float x, y, w, h; };
const Rect BOX     = { 400, 255, 480, 210 };
const Rect FIELD   = { 420, 310, 440,  60 };
const Rect CONFIRM = { 420, 395, 210,  50 };
const Rect CANCEL  = { 650, 395, 210,  50 };
const float TEXT_X = FIELD.x + 15;
const float TEXT_SCALE = 0.42f;
const float BUTTON_SCALE = 0.22f;

bool inside(const Rect &r, int x, int y)
{
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

void add_rect(std::vector<float> &v, const Rect &r, glm::vec4 color)
{
    float l = r.x, t = SCREEN_HEIGHT - r.y, right = r.x + r.w, b = t - r.h;
    const float corners[6][2] = { {l, b}, {right, b}, {right, t}, {right, t}, {l, t}, {l, b} };
    for(const float *c : corners){
        v.insert(v.end(), { c[0], c[1], 0.0f, color.r, color.g, color.b, color.a });
    }
}

// A filled rectangle with a border inside its edge
void add_panel(std::vector<float> &v, const Rect &r, float border, glm::vec4 edge, glm::vec4 fill)
{
    add_rect(v, r, edge);
    add_rect(v, { r.x + border, r.y + border, r.w - 2 * border, r.h - 2 * border }, fill);
}

} // namespace

TEXT_BOX::TEXT_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
{
    shader = win_shader;
    text_shader = text;
    Characters = Chars;
}

void TEXT_BOX::open(const std::string &box_title, const std::string &start, unsigned int widest)
{
    title = box_title;
    text = start;
    max_width = widest;
    all_selected = !text.empty();
    hover = 0;
    opened = true;
    caret = text.size();
    edited();
}

unsigned int TEXT_BOX::width(const std::string &s) const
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

void TEXT_BOX::edited()
{
    caret_time = SDL_GetTicks();
    gRenderQuad = true;
}

void TEXT_BOX::insert(const std::string &latin1)
{
    if(latin1.empty()){
        return;
    }
    if(all_selected){
        text.clear();
        caret = 0;
        all_selected = false;
    }
    for(char c : latin1){
        std::string longer = text;
        longer.insert(caret, 1, c);
        if(width(longer) > max_width){
            break;
        }
        text = longer;
        caret++;
    }
    edited();
}

// Take out the character at a position, or everything if it's selected
void TEXT_BOX::erase(std::size_t at)
{
    if(all_selected){
        text.clear();
        caret = 0;
        all_selected = false;
    } else if(at < text.size()){
        text.erase(at, 1);
        caret = at;
    }
    edited();
}

TEXT_BOX_RESULT TEXT_BOX::handleEvent(SDL_Event *e, int &x, int &y)
{
    TEXT_BOX_RESULT result = BOX_EDITING;
    if(e->type == SDL_TEXTINPUT){
        insert(utf8_to_latin1(e->text.text));
    } else if(e->type == SDL_KEYDOWN){
        bool ctrl = (e->key.keysym.mod & KMOD_CTRL) != 0;
        switch(e->key.keysym.sym){
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                result = BOX_CONFIRMED;
                break;
            case SDLK_ESCAPE:
                result = BOX_CANCELLED;
                break;
            case SDLK_BACKSPACE:
                erase(caret > 0 ? caret - 1 : text.size());
                break;
            case SDLK_DELETE:
                erase(caret);
                break;
            case SDLK_LEFT:
                caret = (all_selected || caret == 0) ? 0 : caret - 1;
                all_selected = false;
                edited();
                break;
            case SDLK_RIGHT:
                caret = (all_selected || caret == text.size()) ? text.size() : caret + 1;
                all_selected = false;
                edited();
                break;
            case SDLK_HOME:
                caret = 0;
                all_selected = false;
                edited();
                break;
            case SDLK_END:
                caret = text.size();
                all_selected = false;
                edited();
                break;
            case SDLK_a:
                if(ctrl){
                    all_selected = !text.empty();
                    edited();
                }
                break;
            case SDLK_v:
                if(ctrl){
                    char *clip = SDL_GetClipboardText();
                    if(clip != NULL){
                        std::string pasted = clip;
                        SDL_free(clip);
                        for(char &c : pasted){
                            if(c == '\n' || c == '\r' || c == '\t'){
                                c = ' ';
                            }
                        }
                        insert(utf8_to_latin1(pasted));
                    }
                }
                break;
        }
    } else if(e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEBUTTONDOWN){
        getLogicalMouseState(&x, &y);
        int over = inside(CONFIRM, x, y) ? 1 : inside(CANCEL, x, y) ? 2 : 0;
        if(over != hover){
            hover = over;
            gRenderQuad = true;
        }
        if(e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT){
            if(over == 1){
                result = BOX_CONFIRMED;
            } else if(over == 2){
                result = BOX_CANCELLED;
            } else if(inside(FIELD, x, y)){
                // Put the caret at the gap between characters nearest the click
                float at = (x - TEXT_X) / TEXT_SCALE;
                caret = 0;
                while(caret < text.size() &&
                      (width(text.substr(0, caret)) + width(text.substr(0, caret + 1))) / 2.0f < at){
                    caret++;
                }
                all_selected = false;
                edited();
            }
        }
    }
    if(result != BOX_EDITING){
        opened = false;
        gRenderQuad = true;
    }
    return result;
}

void TEXT_BOX::draw()
{
    const glm::vec4 edge(0.8f, 0.8f, 0.8f, 1.0f);
    const glm::vec4 plain(0.15f, 0.15f, 0.15f, 1.0f);
    const glm::vec4 lit(0.4f, 0.4f, 0.4f, 1.0f);
    const glm::vec3 white(1.0f);

    std::vector<float> v;
    add_panel(v, BOX, 4, edge, glm::vec4(0.1f, 0.1f, 0.1f, 0.95f));
    add_panel(v, FIELD, 2, edge, glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    add_panel(v, CONFIRM, 2, edge, hover == 1 ? lit : plain);
    add_panel(v, CANCEL, 2, edge, hover == 2 ? lit : plain);
    if(all_selected){
        add_rect(v, { TEXT_X, FIELD.y + 7, width(text) * TEXT_SCALE, FIELD.h - 14 }, glm::vec4(0.15f, 0.35f, 0.7f, 1.0f));
    } else if((SDL_GetTicks() - caret_time) % 1000 < 500){
        add_rect(v, { TEXT_X + width(text.substr(0, caret)) * TEXT_SCALE, FIELD.y + 7, 2, FIELD.h - 14 }, glm::vec4(1.0f));
    }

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
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, v.size() / 7);
    glBindVertexArray(0);

    RenderText(text_shader, title, FIELD.x, SCREEN_HEIGHT - 296.0f, 0.2f, white);
    RenderText(text_shader, text, TEXT_X, SCREEN_HEIGHT - (FIELD.y + 46), TEXT_SCALE, white);
    const struct { const Rect &r; const char *name; } buttons[] = { { CONFIRM, "Confirm" }, { CANCEL, "Cancel" } };
    for(const auto &b : buttons){
        RenderText(text_shader, b.name, b.r.x + (b.r.w - width(b.name) * BUTTON_SCALE) / 2,
                   SCREEN_HEIGHT - (b.r.y + 34), BUTTON_SCALE, white);
    }
}
