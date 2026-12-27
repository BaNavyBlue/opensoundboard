#include "text_box.h"
#include "layout.h"
#include "viewport.h"

extern bool gRenderQuad;

namespace {

// Where things are, in logical screen coordinates (y down, like the mouse)
const Rect BOX     = { 400, 255, 480, 210 };
const Rect FIELD   = { 420, 310, 440,  60 };
const Rect CONFIRM = { 420, 395, 210,  50 };
const Rect CANCEL  = { 650, 395, 210,  50 };
const float TEXT_X = FIELD.x + 15;
const float TEXT_SCALE = 0.42f;

} // namespace

TEXT_BOX::TEXT_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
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
        if(panel.width(longer) > max_width){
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
    if(e->type == SDL_EVENT_TEXT_INPUT){
        insert(utf8_to_latin1(e->text.text));
    } else if(e->type == SDL_EVENT_KEY_DOWN){
        bool ctrl = (e->key.mod & SDL_KMOD_CTRL) != 0;
        switch(e->key.key){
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
            case SDLK_A:
                if(ctrl){
                    all_selected = !text.empty();
                    edited();
                }
                break;
            case SDLK_V:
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
    } else if(e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN){
        getLogicalMouseState(&x, &y);
        int over = PANEL::inside(CONFIRM, x, y) ? 1 : PANEL::inside(CANCEL, x, y) ? 2 : 0;
        if(over != hover){
            hover = over;
            gRenderQuad = true;
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT){
            if(over == 1){
                result = BOX_CONFIRMED;
            } else if(over == 2){
                result = BOX_CANCELLED;
            } else if(PANEL::inside(FIELD, x, y)){
                // Put the caret at the gap between characters nearest the click
                float at = (x - TEXT_X) / TEXT_SCALE;
                caret = 0;
                while(caret < text.size() &&
                      (panel.width(text.substr(0, caret)) + panel.width(text.substr(0, caret + 1))) / 2.0f < at){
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
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.framed(FIELD, 2, PANEL_EDGE, glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    if(all_selected){
        panel.rect({ TEXT_X, FIELD.y + 7, panel.width(text) * TEXT_SCALE, FIELD.h - 14 }, glm::vec4(0.15f, 0.35f, 0.7f, 1.0f));
    } else if((SDL_GetTicks() - caret_time) % 1000 < 500){
        panel.rect({ TEXT_X + panel.width(text.substr(0, caret)) * TEXT_SCALE, FIELD.y + 7, 2, FIELD.h - 14 }, glm::vec4(1.0f));
    }
    panel.text(title, FIELD.x, 296, 0.2f);
    panel.text(text, TEXT_X, FIELD.y + 46, TEXT_SCALE);
    panel.button(CONFIRM, "Confirm", hover == 1);
    panel.button(CANCEL, "Cancel", hover == 2);
    panel.draw();
}
