// engine.cpp - see engine.h. SDL 3.4 process API (SDL_process.h, available since SDL 3.2.0).
#include "engine.h"

#include <SDL3/SDL.h>

Job::~Job() { kill(); }

void Job::push(const std::string &line) {
    std::lock_guard<std::mutex> lock(mu_);
    lines_.push_back(line);
}

bool Job::start(const std::vector<std::string> &args, const std::string &cwd) {
    if (running_ || args.empty()) return false;
    kill();   // joins and frees a finished job
    finished_ = false;
    exit_code_ = -1;

    std::vector<const char *> argv;
    for (const std::string &a : args) argv.push_back(a.c_str());
    argv.push_back(nullptr);

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)argv.data());
    if (!cwd.empty()) SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, cwd.c_str());
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    // not SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN: a background process has no output and its exit code is always 0
    proc_ = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc_) {
        push(std::string("could not start ") + args[0] + ": " + SDL_GetError());
        finished_ = true;
        return false;
    }
    running_ = true;
    thread_ = std::thread(&Job::reader, this);
    return true;
}

void Job::reader() {
    SDL_IOStream *out = SDL_GetProcessOutput(proc_);
    std::string pending;
    char buf[4096];
    while (out) {
        size_t n = SDL_ReadIO(out, buf, sizeof buf);
        if (n == 0) {
            if (SDL_GetIOStatus(out) == SDL_IO_STATUS_NOT_READY) { SDL_Delay(15); continue; }
            break;   // EOF or error: the process closed its output
        }
        pending.append(buf, n);
        size_t nl;
        while ((nl = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, nl);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            push(line);
            pending.erase(0, nl + 1);
        }
    }
    if (!pending.empty()) push(pending);
    int code = -1;
    SDL_WaitProcess(proc_, true, &code);
    exit_code_ = code;
    finished_ = true;
    running_ = false;
}

void Job::take_lines(std::vector<std::string> &out) {
    std::lock_guard<std::mutex> lock(mu_);
    out.insert(out.end(), lines_.begin(), lines_.end());
    lines_.clear();
}

void Job::kill() {
    if (proc_ && running_) SDL_KillProcess(proc_, true);
    if (thread_.joinable()) thread_.join();
    if (proc_) { SDL_DestroyProcess(proc_); proc_ = nullptr; }
    running_ = false;
}

std::vector<std::string> engine_command(const std::string &root, const std::string &script,
                                        const std::vector<std::string> &script_args) {
#ifdef _WIN32
    // Phase 1: Windows PowerShell 5.1, the same entry point as the documented CLI flow
    std::vector<std::string> cmd = {"powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                    "-WindowStyle", "Hidden", "-File", root + "tools\\" + script};
    cmd.insert(cmd.end(), script_args.begin(), script_args.end());
    return cmd;
#else
    (void)root; (void)script; (void)script_args;
    return {};   // Phase 2: tools/chronovan.py
#endif
}
