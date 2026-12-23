# OpenSoundBoard

<img src="https://github.com/BaNavyBlue/opensoundboard/blob/main/ui.png" alt="Sound Board Main Panel" width="750"/>

Code is currently only written for linux.  Will be expanded if I ever get back to it.

Based some of my code off of https://learnopengl.com/ A good place to learn about using openGL.
Also https://lazyfoo.net/ for SDL examples.

Notes on compiling:

If you're using an older version of gcc/g++ to compile

**#include <filesystem>**

will need to be

**#include <experimental/filesystem>**

for calling the filesystem if you're not specifying namespace alias's
you will have to use std::experimental::filesystem to use any of the filesystem stuff.

Besides needing OpenGL, you will need SDL2_mixer, SDL2_image, SDL2_ttf.
you will also need the freetype2 library, and nlohmann/json for saving layouts.
Saving and loading layouts opens a file dialog with zenity, so have that installed too
(most desktops already do).

On Arch: sudo pacman -S nlohmann-json zenity


sudo apt install libglm-dev

sudo apt-get install -y libfreetype6-dev

sudo apt-get install -y libsdl2-mixer-dev

sudo apt-get install libsdl2-image-dev

sudo apt-get install libsdl2-ttf-dev

sudo apt-get install nlohmann-json3-dev zenity

Layouts:

Press Esc for the menu.  NEW empties the board, SAVE writes the board's labels, sounds,
colors and volumes to a .json file, and LOAD reads one back.  The file has one line per button
and can be edited by hand; layout.h describes the format.  The dialogs start in the layouts
folder, which git ignores.

Right click a button and pick Sample Select to put a sound file on it, or click its name
at the top of that window to rename it.  Color picks its color, and Remove empties the button.
Drag the Volume row to set how loud that button is; if its sound is playing you hear it change.

