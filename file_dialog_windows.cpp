/*
    file_dialog.h on Windows: its own Open and Save As dialogs, on a thread of
    their own like zenity's in file_dialog.cpp.
*/

#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include "file_dialog.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

struct DialogJob {
    int purpose;
    bool save;
    std::wstring title, start_path;
    std::vector<std::pair<std::wstring, std::wstring>> filters;     // a name, and patterns like "*.png;*.jpg"
};

Uint32 event_type = 0;          // 0 = not registered yet
SDL_Thread *thread = NULL;      // the current or last dialog's thread
SDL_atomic_t busy = {0};        // 1 while a dialog is open
SDL_atomic_t closing = {0};     // 1 when file_dialog_close() wants the dialog gone

std::wstring wide(const std::string &text)
{
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), NULL, 0);
    std::wstring out(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), size);
    return out;
}

std::string narrow(const wchar_t *text)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    std::string out(size > 0 ? size - 1 : 0, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), (int)out.size(), NULL, NULL);
    return out;
}

// zenity's "Pictures | *.jpg *.png" as Windows wants it.  It ignores case, so
// *.JPG after *.jpg would only show twice.
std::vector<std::pair<std::wstring, std::wstring>> read_filter(const std::string &filter)
{
    std::vector<std::pair<std::wstring, std::wstring>> filters;
    if(filter.empty()){
        return filters;
    }
    std::size_t bar = filter.find('|');
    std::string name = filter.substr(0, bar), patterns = bar == std::string::npos ? "" : filter.substr(bar + 1), out;
    name.erase(name.find_last_not_of(' ') + 1);
    for(std::size_t at = 0; at < patterns.size(); ){
        std::size_t end = std::min(patterns.find(' ', at), patterns.size());
        std::string one = patterns.substr(at, end - at);
        std::transform(one.begin(), one.end(), one.begin(), [](unsigned char c){ return c < 128 ? (char)tolower(c) : (char)c; });
        if(!one.empty() && (";" + out + ";").find(";" + one + ";") == std::string::npos){
            out += (out.empty() ? "" : ";") + one;
        }
        at = end + 1;
    }
    if(!out.empty()){
        filters.push_back({ wide(name), wide(out) });
    }
    filters.push_back({ L"All files", L"*.*" });
    return filters;
}

// Asks every window of the dialog's thread to close: the dialog, and what it
// may be asking, like whether to replace a file
BOOL CALLBACK close_window(HWND window, LPARAM)
{
    if(IsWindowVisible(window)){
        PostMessageW(window, WM_CLOSE, 0, 0);
    }
    return TRUE;
}

HRESULT show(const DialogJob &job, FileDialogResult &result)
{
    ComPtr<IFileDialog> dialog;
    HRESULT how = CoCreateInstance(job.save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if(FAILED(how)){
        return how;
    }
    // Real files only, and leave the board's own folder as it is: it finds
    // its files from there
    FILEOPENDIALOGOPTIONS options = 0;
    dialog->GetOptions(&options);
    options |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST;
    options |= job.save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST;
    dialog->SetOptions(options);
    dialog->SetTitle(job.title.c_str());

    std::vector<COMDLG_FILTERSPEC> types;
    for(const auto &filter : job.filters){
        types.push_back({ filter.first.c_str(), filter.second.c_str() });
    }
    if(!types.empty()){
        dialog->SetFileTypes((UINT)types.size(), types.data());
        // Saved without an ending, a file gets the first one: ".json"
        const std::wstring &patterns = job.filters[0].second;
        if(job.save && patterns.compare(0, 2, L"*.") == 0){
            dialog->SetDefaultExtension(patterns.substr(2, patterns.find(L';') - 2).c_str());
        }
    }

    // The folder to start in, and the file to suggest
    std::wstring folder = job.start_path, name;
    std::size_t slash = folder.find_last_of(L"/\\");
    if(slash != std::wstring::npos){
        name = folder.substr(slash + 1);
        folder.resize(slash + 1);
    } else {
        name.swap(folder);
    }
    std::replace(folder.begin(), folder.end(), L'/', L'\\');
    wchar_t full[32768];
    ComPtr<IShellItem> start;
    if(!folder.empty() && GetFullPathNameW(folder.c_str(), 32768, full, NULL) != 0 &&
       SUCCEEDED(SHCreateItemFromParsingName(full, NULL, IID_PPV_ARGS(&start)))){
        dialog->SetFolder(start.Get());
    }
    if(!name.empty()){
        dialog->SetFileName(name.c_str());
    }

    how = dialog->Show(NULL);
    if(FAILED(how)){
        return how;
    }
    ComPtr<IShellItem> item;
    PWSTR path = NULL;
    if(FAILED(how = dialog->GetResult(&item)) || FAILED(how = item->GetDisplayName(SIGDN_FILESYSPATH, &path))){
        return how;
    }
    result.chosen = true;
    result.path = narrow(path);
    std::replace(result.path.begin(), result.path.end(), '\\', '/');     // the way the board writes them
    CoTaskMemFree(path);
    return S_OK;
}

// Shows the dialog and posts what was picked as an SDL event.
int dialog_thread(void *data)
{
    DialogJob *job = (DialogJob*)data;
    FileDialogResult *result = new FileDialogResult;
    result->purpose = job->purpose;

    HRESULT how = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if(SUCCEEDED(how)){
        how = SDL_AtomicGet(&closing) ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : show(*job, *result);
        CoUninitialize();
    }
    if(FAILED(how) && how != HRESULT_FROM_WIN32(ERROR_CANCELLED)){
        char text[64];
        SDL_snprintf(text, sizeof(text), "The file dialog failed (Windows error %08lX)", (unsigned long)how);
        result->error = text;
    }

    bool drop = SDL_AtomicGet(&closing) != 0;
    SDL_AtomicSet(&busy, 0);
    if(drop){
        delete result;
    } else {
        SDL_Event e;
        SDL_zero(e);
        e.type = event_type;
        e.user.code = job->purpose;
        e.user.data1 = result;
        if(SDL_PushEvent(&e) != 1){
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
    return SDL_AtomicGet(&busy) != 0;
}

bool file_dialog_start(int purpose, bool save, const std::string &title,
                       const std::string &start_path, const std::string &filter)
{
    if(file_dialog_open()){
        return false;
    }
    if(file_dialog_event() == (Uint32)-1){
        return false;
    }
    // The last dialog's thread has finished (busy is 0): collect it.
    if(thread != NULL){
        SDL_WaitThread(thread, NULL);
        thread = NULL;
    }

    SDL_AtomicSet(&closing, 0);
    DialogJob *job = new DialogJob{purpose, save, wide(title), wide(start_path), read_filter(filter)};
    SDL_AtomicSet(&busy, 1);
    thread = SDL_CreateThread(dialog_thread, "FileDialog", job);
    if(thread == NULL){
        SDL_AtomicSet(&busy, 0);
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
    SDL_AtomicSet(&closing, 1);
    // The dialog may still be on its way up, or ask something: keep at it
    DWORD id = (DWORD)SDL_GetThreadID(thread);
    while(SDL_AtomicGet(&busy)){
        EnumThreadWindows(id, close_window, 0);
        SDL_Delay(20);
    }
    SDL_WaitThread(thread, NULL);
    thread = NULL;
}
