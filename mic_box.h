/*
    The box MIC, over the mic's fader, opens: which input the mic is, how much
    to boost it, whether you hear yourself, the voice effects (voice.h), and the
    pitch, robot, echo and reverb (voice_changer.h, echo_reverb.h).  It sits left of the faders, which still
    work while it's open.  Close, Enter or Esc closes it.
*/

#ifndef MIC_BOX_H
#define MIC_BOX_H

#include "panel.h"
#include "settings.h"

class MIC_BOX{
    public:
        MIC_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        // inputs are the names of the inputs there are, and current the one in use
        void open(const std::vector<std::string> &inputs, const std::string &current);
        void close();
        bool is_open() const { return opened; }
        // Give every key and mouse event here while the box is open.  It
        // changes the mic's settings right away; connecting to
        // settings.mic_input is up to the caller.
        void handleEvent(SDL_Event *e, int &x, int &y, SETTINGS &settings);
        // Call this every frame: it moves the gate's and compressor's meters
        void update();
        void draw(const SETTINGS &settings);
    private:
        PANEL panel;
        bool opened = false;
        std::vector<std::string> inputs;
        std::string current;
        int dragging = -1;      // which slider, or -1
        bool hover = false;     // over Close
        float gate_level = -100.0f, squeezed = 0.0f;    // dB
        bool gate_open = false;
        Uint32 last_update = 0;
};

#endif // MIC_BOX_H
