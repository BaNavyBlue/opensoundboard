/*
    System file dialogs (Open and Save As), shown by running zenity.

    The dialog runs on its own thread, so the board keeps drawing and playing
    while it is open.  When the dialog closes, an SDL event of type
    file_dialog_event() arrives in the main loop with a FileDialogResult in
    user.data1; whoever handles the event deletes the result.
*/

#ifndef FILE_DIALOG_H
#define FILE_DIALOG_H

#include <SDL2/SDL.h>
#include <string>

struct FileDialogResult {
    int purpose = 0;      // what the dialog was opened for (the caller's own code)
    bool chosen = false;  // false: closed without choosing a file, or it failed
    std::string path;     // the file chosen
    std::string error;    // why the dialog couldn't be shown, if it couldn't
};

// The SDL event type the results arrive as.
Uint32 file_dialog_event();

// Is a dialog open now?  Only one can be open at a time.
bool file_dialog_open();

// Open a dialog.  save picks Save As (otherwise Open).  start_path is the
// folder to start in (ending in '/') or a file to suggest.  filter is a
// zenity filter like "Layouts (*.json) | *.json"; an "All files" choice is
// added after it.  Returns false if a dialog is already open or the thread
// can't be started; a missing zenity is reported through the result event.
bool file_dialog_start(int purpose, bool save, const std::string &title,
                       const std::string &start_path, const std::string &filter);

// Close an open dialog without a result and wait for its thread.  Call before
// quitting so no dialog outlives the board.
void file_dialog_close();

#endif // FILE_DIALOG_H
