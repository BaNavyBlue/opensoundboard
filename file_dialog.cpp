#include "file_dialog.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char **environ;

namespace {

struct DialogJob {
    int purpose;
    bool save;
    std::string title;
    std::string start_path;
    std::string filter;
};

Uint32 event_type = 0;          // 0 = not registered yet
SDL_Thread *thread = NULL;      // the current or last dialog's thread
SDL_AtomicInt busy = {0};       // 1 while a dialog is open
SDL_AtomicInt closing = {0};    // 1 when file_dialog_close() wants the dialog gone

// Wait for zenity to exit and return its wait status.  If the dialog is
// being closed, ask zenity to quit, and after a second make it.
int wait_for_child(pid_t pid)
{
    int status = 0;
    bool asked = false, forced = false;
    Uint64 asked_at = 0;
    for(;;){
        pid_t done = waitpid(pid, &status, WNOHANG);
        if(done == pid || (done < 0 && errno != EINTR)){
            return status;
        }
        if(SDL_GetAtomicInt(&closing)){
            if(!asked){
                kill(pid, SIGTERM);
                asked = true;
                asked_at = SDL_GetTicks();
            } else if(!forced && SDL_GetTicks() - asked_at > 1000){
                kill(pid, SIGKILL);
                forced = true;
            }
        }
        SDL_Delay(20);
    }
}

// Runs zenity, waits for it to exit and posts what it said as an SDL event.
int dialog_thread(void *data)
{
    DialogJob *job = (DialogJob*)data;
    FileDialogResult *result = new FileDialogResult;
    result->purpose = job->purpose;

    std::vector<std::string> args = {
        "zenity", "--file-selection",
        "--title=" + job->title,
        "--filename=" + job->start_path
    };
    if(job->save){
        args.push_back("--save");   // zenity asks before overwriting a file
    }
    if(!job->filter.empty()){
        args.push_back("--file-filter=" + job->filter);
        args.push_back("--file-filter=All files | *");
    }
    std::vector<char*> argv;
    for(std::string &arg : args){
        argv.push_back(&arg[0]);
    }
    argv.push_back(NULL);

    // zenity prints the chosen path on stdout: read it through a pipe.
    // Running it directly (not through a shell) means paths need no quoting.
    int fds[2];
    if(pipe2(fds, O_CLOEXEC) != 0){
        result->error = std::string("Can't run the file dialog: ") + strerror(errno);
    } else {
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
        pid_t pid = 0;
        int err = SDL_GetAtomicInt(&closing) ? ECANCELED
                : posix_spawnp(&pid, "zenity", &actions, NULL, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        close(fds[1]);

        if(err == ENOENT){
            result->error = "No file dialog: zenity isn't installed";
        } else if(err != 0 && err != ECANCELED){
            result->error = std::string("Can't run zenity: ") + strerror(err);
        } else if(err == 0){
            // Read until zenity closes its end, checking every 100 ms
            // whether file_dialog_close() wants the dialog gone.
            std::string out;
            while(!SDL_GetAtomicInt(&closing)){
                struct pollfd ready = { fds[0], POLLIN, 0 };
                int n = poll(&ready, 1, 100);
                if(n == 0 || (n < 0 && errno == EINTR)){
                    continue;
                }
                if(n < 0){
                    break;
                }
                char buf[4096];
                ssize_t got = read(fds[0], buf, sizeof(buf));
                if(got > 0){
                    out.append(buf, got);
                } else if(got < 0 && errno == EINTR){
                    continue;
                } else {
                    break;   // zenity closed its end: it's done
                }
            }
            int status = wait_for_child(pid);

            if(SDL_GetAtomicInt(&closing)){
                // Closed by file_dialog_close(): nothing to report.
            } else if(WIFEXITED(status) && WEXITSTATUS(status) == 0){
                if(!out.empty() && out.back() == '\n'){
                    out.pop_back();
                }
                if(!out.empty()){
                    result->chosen = true;
                    result->path = out;
                }
            } else if(WIFEXITED(status) && WEXITSTATUS(status) == 1){
                // Cancel, or the dialog's window was closed: nothing chosen.
            } else if(WIFEXITED(status)){
                result->error = "The file dialog failed (zenity exit code " + std::to_string(WEXITSTATUS(status)) + ")";
            } else {
                result->error = "The file dialog crashed";
            }
        }
        close(fds[0]);
    }

    bool drop = SDL_GetAtomicInt(&closing) != 0;
    SDL_SetAtomicInt(&busy, 0);
    if(drop){
        delete result;
    } else {
        SDL_Event e;
        SDL_zero(e);
        e.type = event_type;
        e.user.code = job->purpose;
        e.user.data1 = result;
        if(!SDL_PushEvent(&e)){
            printf("File dialog: couldn't post its result: %s\n", SDL_GetError());
            delete result;
        }
    }
    delete job;
    return 0;
}

} // namespace

Uint32 file_dialog_event()
{
    if(event_type == 0){
        event_type = SDL_RegisterEvents(1);
    }
    return event_type;
}

bool file_dialog_open()
{
    return SDL_GetAtomicInt(&busy) != 0;
}

bool file_dialog_start(int purpose, bool save, const std::string &title,
                       const std::string &start_path, const std::string &filter)
{
    if(file_dialog_open()){
        return false;
    }
    if(file_dialog_event() == 0){     // there are none left
        return false;
    }
    // The last dialog's thread has finished (busy is 0): collect it.
    if(thread != NULL){
        SDL_WaitThread(thread, NULL);
        thread = NULL;
    }

    SDL_SetAtomicInt(&closing, 0);
    DialogJob *job = new DialogJob{purpose, save, title, start_path, filter};
    SDL_SetAtomicInt(&busy, 1);
    thread = SDL_CreateThread(dialog_thread, "FileDialog", job);
    if(thread == NULL){
        SDL_SetAtomicInt(&busy, 0);
        delete job;
        return false;
    }
    return true;
}

void file_dialog_close()
{
    if(thread == NULL){
        return;
    }
    SDL_SetAtomicInt(&closing, 1);
    SDL_WaitThread(thread, NULL);
    thread = NULL;
}
