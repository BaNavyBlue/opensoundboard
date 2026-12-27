#OBJS specifies which files to compile as part of the project
MAIN = sb.cpp
SRC = ./src/glad.c board.cpp shader.cpp font.cpp triangles.cpp button.cpp opt_window.cpp opt_field.cpp layout.cpp themes.cpp picture_theme.cpp triggers.cpp trigger_box.cpp file_dialog.cpp text_box.cpp color_box.cpp panel.cpp viewport.cpp audio.cpp master_strip.cpp mouse_light.cpp settings.cpp settings_box.cpp background.cpp limiter.cpp mic_box.cpp voice.cpp voice_changer.cpp echo_reverb.cpp effects_box.cpp

# Each source file is compiled to its own object here, so a change only
# recompiles what uses it
BUILD = build
OBJS = $(addprefix $(BUILD)/,$(addsuffix .o,$(notdir $(MAIN) $(SRC))))
INCL = -I ./include -I/usr/include/freetype2

#CC specifies which compiler we're using
CC = g++

#COMPILER_FLAGS specifies the additional compilation options we're using
# -w suppresses all warnings
# Cycfi Q (include/q) needs C++20, and -fno-strict-aliasing once optimized
# -MMD -MP writes down which headers each file uses
COMPILER_FLAGS = -std=c++20 -O2 -fno-strict-aliasing -Wall -MMD -MP

#LINKER_FLAGS specifies the libraries we're linking against
LINKER_FLAGS = -lSDL3 -ljack -lsndfile -lsamplerate -lGLU -lGL -ldl -lfreetype

#OBJ_NAME specifies the name of our exectuable
OBJ_NAME = button

# Compile on every core
MAKEFLAGS += -j$(shell nproc)

#This is the target that compiles our executable
all : $(OBJ_NAME)

$(OBJ_NAME) : $(OBJS)
	$(CC) $(OBJS) $(LINKER_FLAGS) -o $@

# The Makefile too: its flags may have changed
$(BUILD)/%.cpp.o : %.cpp Makefile | $(BUILD)
	$(CC) $(INCL) $(COMPILER_FLAGS) -c $< -o $@

$(BUILD)/%.c.o : src/%.c Makefile | $(BUILD)
	$(CC) $(INCL) $(COMPILER_FLAGS) -c $< -o $@

$(BUILD) :
	mkdir -p $@

clean :
	rm -rf $(BUILD) $(OBJ_NAME)

.PHONY : all clean

-include $(OBJS:.o=.d)
