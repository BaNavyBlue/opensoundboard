# OpenSoundBoard

<img src="https://github.com/BaNavyBlue/opensoundboard/blob/main/ui.png" alt="Sound Board Main Panel" width="750"/>

Code is currently only written for linux.  Will be expanded if I ever get back to it.

I learned from https://learnopengl.com/ A good place to learn about using openGL.
Also https://lazyfoo.net/ for SDL examples.

Notes on compiling:

It needs a compiler with C++20 (g++ 11 or later), for Cycfi Q (https://github.com/cycfi/q), the DSP
library the limiter is made with.  The parts of Q v1.5.5 it uses are in include/q and include/infra,
under the MIT license.

The lettering is Liberation Sans, in fonts/, under the SIL Open Font License.

Besides needing OpenGL, you will need SDL3, JACK, libsndfile and libsamplerate.
you will also need the freetype2 library, and nlohmann/json for saving layouts.
Saving and loading layouts opens a file dialog with zenity, so have that installed too
(most desktops already do).

On Arch: sudo pacman -S sdl3 pipewire-jack libsndfile libsamplerate nlohmann-json zenity


sudo apt install libglm-dev

sudo apt-get install -y libfreetype6-dev

sudo apt-get install libsdl3-dev libjack-jackd2-dev libsndfile1-dev libsamplerate0-dev

(libsdl3-dev is in Debian 13 and Ubuntu 25.04, and later.  On older ones, build SDL3 from
https://github.com/libsdl-org/SDL)

sudo apt-get install nlohmann-json3-dev zenity

Sound output:

If a JACK server is running when the board starts (on PipeWire, install pipewire-jack), the board
is a JACK client called OpenSoundBoard.  Its outputs, out_left and out_right, start out connected
to the speakers and can be connected to anything else too: plugin hosts
and so on.  With no JACK server it plays to the default output.

Microphone:

With JACK, the strip on the far right is for a mic.  It's muted when the board starts, and isn't
connected until you use it.  The button at the bottom turns it on and off, and Mic... at the top
picks the input, boosts a quiet one and lets you hear yourself.  Its meter works while it's muted,
so you can set the level first.

The mic goes to the outputs stream_left and stream_right, with the sounds: connect those to OBS's
JACK Input Client.  out_left and out_right, which go to your speakers, only have the sounds unless
Hear yourself is on.  Use headphones for that: speakers feed back into the mic.  The master fader
and the limiter work on both, and the big meter shows the stream.

Voice effects, in the Mic... box, clean the mic up.  They're off until you turn them on, and then
start with settings for talking:

- Low cut takes out rumble and thumps below that frequency.
- Noise gate silences the mic while you aren't talking.  Its slider shows the mic's level: set it
  just above what the room makes when you're quiet, so the bar is red until you talk, then green.
- Bass, Mid and Treble change the tone.
- Compress evens out quiet and loud words.  The bar on it shows how much it's turning you down.

On the left are the ones that change who you sound like.  They work with the voice effects on or off:

- Pitch makes your voice up to an octave higher or lower, in semitones, at the same speed.  It
  delays the mic by up to 20 ms while it isn't 0.
- Robot says your words on one note.  Its slider sets the note; the button turns it on and off.
  With Pitch as well, the robot sounds smaller or bigger.
- Echo and Reverb set how much of your voice goes to those.

Keys and MIDI pads:

The top four rows of buttons play from the keyboard, in the same places: 1 to 6, Q to Y, A to H and
Z to N.  With Shift the same keys play the next four rows, and with Ctrl, 1 to 6 and Q to Y play the
last two.  Space stops everything.  The keys only work while the board has the keyboard.

MIDI pads work whatever program you're in.  They need JACK (see Sound output).  Plug one in and the
board connects to it; notes 36 to 95 play buttons 1 to 60.  Any other MIDI program can be connected
to the board's midi_in too.

To change what plays a button, right click it and pick Trigger, click the key or pad there, and press
the new one.  A key or pad only plays one button, so it's taken from the one it played before.  The
same box says what pressing a button does if it's playing already:

- Stop it.  Every button starts out like this.
- Start it over.
- Carry on, which ignores the press.
- Hold to play: it plays while you hold it, and stops when you let go.

KEYS & MIDI on the Esc menu has the key and pad that stop everything, shows which MIDI devices are
connected, and has Harder is louder, for pads that can tell how hard they're hit.  The keys and pads
are kept with the settings, so they stay the same whichever layout is loaded.  What a press does is
kept with the layout.

Echo and reverb:

Every button and the mic share one kind of echo and one kind of reverb, and each has its own amount.
Right click a button and drag its Echo or Reverb row; the mic's are in the Mic... box.  Double click
one to turn it off.  EFFECTS on the Esc menu sets what they're like: the time between echoes, how
loud each repeat is, and how long the reverb lasts.  The buttons still play while that's open.  The
amounts are saved with the layout, and the rest with the settings.

Master fader and meter:

The strip right of the buttons sets how loud the whole board is.  Drag the fader or roll the mouse wheel
over the strip; double click it to go back to 0 dB, which leaves the sounds as they are.  To set an
exact level, click the number under the fader and type it (-6, +3.5, or off).  The mic's fader works
the same way.  The bottom is silent.  The meter shows the peaks after the fader and the limiter.  The red lamps above it light
when the sound went over 0 dB, which distorts: click them to put them out.

The limiter keeps the output from distorting, however many sounds play at once: it turns the sound
down just before a peak that would go over its ceiling, and back up after.  The lamp under the meter
lights while it does.  SETTINGS turns it off or sets the ceiling, which starts at -1 dB.  It delays
the sound by 1.5 ms, on or off.

Settings:

SETTINGS on the Esc menu changes the sound delay, the light that follows the mouse, how fast the
meter falls, whether the board starts with the last layout saved or loaded, and whether the mouse
position and timer show, the background and the button theme.  The sound delay is how many samples
are played at a time: fewer is quicker, but if the sound crackles pick a bigger number.  These and
the master fader are kept in ~/.config/opensoundboard/settings.json.

Background:

The board comes with a picture of metal pipes and wires.  To use your own, open SETTINGS on the Esc
menu and click Picture (.jpg, .png or .bmp); None leaves it black.  The whole picture
shows, as big as fits, with black beside it if it's tall or above and below if it's wide.
Background light sets how bright it is, and Button opacity makes the buttons see-through so more
of it shows.  backgrounds/make_pipes.py draws the picture that comes with the board.

Button themes:

A button theme is a file with a color for every button.  Two come with the board, in the themes
folder: rainbow.json, which it starts with, and pipes.json, which goes with the picture of the pipes.
Button theme in SETTINGS shows the one in use: click it to pick another file.

Match, next to it, takes the colors from the background picture instead: up to six that stand out
in it, darkened to suit the buttons.  They change with the picture.  To keep them, or to use them as
a start for your own, click Save... .

To make your own, color the buttons the way you want them (right click, Color) and click Save... next
to it.  Save it over the old file to change that theme, or under a new name.  They can also be edited
by hand: themes.h describes the format.

A button you've given a color of its own keeps it when the theme changes, until you save the board's
colors as a theme.  To put one back in the theme, pick the first color in its color box.

Text color:

Text color in SETTINGS has a color for the names on the buttons and one for the text on the
background, which gets a thin dark or light edge so it can be read over any picture.

Layouts:

Press Esc for the menu.  NEW empties the board, SAVE writes the board's labels, sounds,
colors, volumes, pitches, echo, reverb and what a press does to a .json file, and LOAD reads one back.  The file has one line per button
and can be edited by hand; layout.h describes the format.  The dialogs start in the layouts
folder, which git ignores.

Right click a button and pick Sample Select to put a sound file on it, or click its name
at the top of that window to rename it.  Color picks its color, and Remove empties the button.
Drag the Volume row to set how loud that button is; if its sound is playing you hear it change.
Drag the Pitch row to play it up to an octave higher or lower, in semitones.  It works like a tape:
higher is also faster, and lower is slower.  Double click the row to go back to 0.


License:

OpenSoundBoard is under the MIT license: see LICENSE.  The libraries in include/ and the font in
fonts/ are other people's, under their own licenses.
