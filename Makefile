#OBJS specifies which files to compile as part of the project
MAIN = sb.cpp
SRC = ./src/glad.c button.cpp opt_window.cpp opt_field.cpp layout.cpp file_dialog.cpp text_box.cpp color_box.cpp panel.cpp viewport.cpp audio.cpp master_strip.cpp mouse_light.cpp settings.cpp settings_box.cpp background.cpp limiter.cpp mic_box.cpp voice.cpp


OBJS = $(MAIN) $(SRC)
INCL = -I ./include -I ./include/learnopengl -I/usr/include/freetype2 -I/usr/include/SDL2

#CC specifies which compiler we're using
CC = g++

#COMPILER_FLAGS specifies the additional compilation options we're using
# -w suppresses all warnings
# Cycfi Q (include/q) needs C++20, and -fno-strict-aliasing once optimized
COMPILER_FLAGS = -std=c++20 -O2 -fno-strict-aliasing -Wall

#LINKER_FLAGS specifies the libraries we're linking against
LINKER_FLAGS = -lSDL2 -ljack -lsndfile -lsamplerate -lGLU -lGL -ldl -lfreetype -lstdc++fs

#OBJ_NAME specifies the name of our exectuable
OBJ_NAME = button

#This is the target that compiles our executable
all : $(OBJS)
	$(CC) $(INCL) $(OBJS) $(COMPILER_FLAGS) $(LINKER_FLAGS) -o $(OBJ_NAME)

