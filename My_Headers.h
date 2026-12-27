#ifndef MY_HEADERS_H
#define MY_HEADERS_H

#include <SDL3/SDL.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <glad/glad.h>
#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <string.h>
#include <iostream>
#include <istream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <map>
#include <vector>
#include <string>
#include <filesystem>
#include <stdlib.h>
#include <algorithm>

#define TAN_35DEG 0.70020753820969f
#define SXTN_X_NINE 1.7777777777778f

const float SCALE_OPT_WIN = 0.5f;

struct point{
    int x;
    int y;
};

// Whether a point is in a box, edges and all
inline bool in_box(int x, int y, point top_left, point bottom_right)
{
    return x >= top_left.x && x <= bottom_right.x && y >= top_left.y && y <= bottom_right.y;
}

enum WINDOW_TYPE{
    ESC_WIN = 0,
    BUTTON_WIN,
    MENU_WIN
};

enum FIELD_TYPE{
    NEW = 0,
    SAVE,
    LOAD,
    SETTINGS_ROW,
    EFFECTS_ROW,
    KEYS_ROW,
    EXIT,
    LABEL,
    SAMPLE,
    COLOR,
    TRIGGER,
    REMOVE,
    VOLUME,
    PITCH,
    ECHO_SEND,
    REVERB_SEND,
    PICTURE,
    THEME_LOAD,
    THEME_SAVE,
    ARROW_UP,
    ARROW_DN,
    NONE
};

// The board is laid out in these units, whatever size the window is (viewport.h)
const int SCREEN_WIDTH = 1280;
const int SCREEN_HEIGHT = 720;



#endif
