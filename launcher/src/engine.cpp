// engine.cpp - see engine.h.
// Windows: CreateProcessW with CREATE_NO_WINDOW. The launcher is a GUI program, so a console program it starts (such as
// powershell.exe) would get a new, visible console; -WindowStyle Hidden only hid it after it had appeared. The child runs
// in a job object, so kill() also ends what it started (python under build.ps1, the game under Play).
// Other platforms: SDL 3.4 process API (SDL_process.h, available since SDL 3.2.0).
#include "engine.h"

#include <SDL3/SDL.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

Job::~Job() { kill(); }

void Job::push(const std::string &line) {
    std::lock_guard<std::mutex> lock(mu_);
    lines_.push_back(line);
}

void Job::take_lines(std::vector<std::string> &out) {
    std::lock_guard<std::mutex> lock(mu_);
    out.insert(out.end(), lines_.begin(), lines_.end());
    lines_.clear();
}

// splits the bytes read so far into lines; CRLF and LF both end a line
static void split_lines(std::string &pending, Job *job, void (Job::*push)(const std::string &)) {
    size_t nl;
    while ((nl = pending.find('\n')) != std::string::npos) {
        std::string line = pending.substr(0, nl);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        (job->*push)(line);
        pending.erase(0, nl + 1);
    }
}

#ifdef _WIN32

static std::wstring widen(const std::string &s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

// one argument quoted the way CommandLineToArgvW and the C runtime split it back
static void append_arg(std::wstring &cmd, const std::wstring &arg) {
    if (!cmd.empty()) cmd += L' ';
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) { cmd += arg; return; }
    cmd += L'"';
    for (size_t i = 0;; ++i) {
        size_t slashes = 0;
        while (i < arg.size() && arg[i] == L'\\') { ++slashes; ++i; }
        if (i == arg.size()) { cmd.append(slashes * 2, L'\\'); break; }   // before the closing quote
        if (arg[i] == L'"') { cmd.append(slashes * 2 + 1, L'\\'); cmd += L'"'; }
        else { cmd.append(slashes, L'\\'); cmd += arg[i]; }
    }
    cmd += L'"';
}

static std::string last_error(const char *what) {
    return std::string(what) + " failed (Windows error " + std::to_string(GetLastError()) + ")";
}

bool Job::start(const std::vector<std::string> &args, const std::string &cwd) {
    if (running_ || args.empty()) return false;
    kill();   // joins and frees a finished job
    finished_ = false;
    stop_ = false;
    exit_code_ = -1;

    std::wstring cmd;
    for (const std::string &a : args) append_arg(cmd, widen(a));
    std::wstring dir = widen(cwd);

    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { push(last_error("CreatePipe")); finished_ = true; return false; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);   // only the write end goes to the child
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

    // no limits: kill() ends the group with TerminateJobObject, release() closes it and the processes go on
    HANDLE group = CreateJobObjectW(nullptr, nullptr);

    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul != INVALID_HANDLE_VALUE ? nul : nullptr;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi = {};
    BOOL ok = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, nullptr,
                             dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    DWORD err = GetLastError();
    CloseHandle(wr);   // the child holds its own copy: the pipe ends when every writer is gone
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!ok) {
        CloseHandle(rd);
        if (group) CloseHandle(group);
        push("could not start " + args[0] + " (Windows error " + std::to_string(err) + ")");
        finished_ = true;
        return false;
    }
    if (group && !AssignProcessToJobObject(group, pi.hProcess)) { CloseHandle(group); group = nullptr; }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    process_ = pi.hProcess;
    pipe_ = rd;
    group_ = group;
    running_ = true;
    thread_ = std::thread(&Job::reader, this);
    return true;
}

void Job::reader() {
    HANDLE pipe = static_cast<HANDLE>(pipe_);
    std::string pending;
    char buf[4096];
    while (!stop_) {
        DWORD avail = 0;
        if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &avail, nullptr)) break;   // broken pipe: every writer exited
        if (avail == 0) { Sleep(15); continue; }
        DWORD n = 0;
        if (!ReadFile(pipe, buf, avail < sizeof buf ? avail : (DWORD)sizeof buf, &n, nullptr) || n == 0) break;
        pending.append(buf, n);
        split_lines(pending, this, &Job::push);
    }
    if (!pending.empty()) push(pending);
    if (!stop_) {
        DWORD code = (DWORD)-1;
        WaitForSingleObject(static_cast<HANDLE>(process_), INFINITE);
        GetExitCodeProcess(static_cast<HANDLE>(process_), &code);
        exit_code_ = (int)code;
    }
    finished_ = true;
    running_ = false;
}

void Job::close_handles() {
    if (process_) { CloseHandle(static_cast<HANDLE>(process_)); process_ = nullptr; }
    if (pipe_) { CloseHandle(static_cast<HANDLE>(pipe_)); pipe_ = nullptr; }
    if (group_) { CloseHandle(static_cast<HANDLE>(group_)); group_ = nullptr; }
}

void Job::kill() {
    if (running_) {
        if (group_) TerminateJobObject(static_cast<HANDLE>(group_), 1);
        else if (process_) TerminateProcess(static_cast<HANDLE>(process_), 1);
    }
    if (thread_.joinable()) thread_.join();   // the pipe breaks once the processes are gone
    close_handles();
    running_ = false;
}

void Job::release() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    close_handles();   // no KILL_ON_JOB_CLOSE: closing the job object leaves its processes running
    running_ = false;
}

#else   // SDL process API

bool Job::start(const std::vector<std::string> &args, const std::string &cwd) {
    if (running_ || args.empty()) return false;
    kill();   // joins and frees a finished job
    finished_ = false;
    stop_ = false;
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
    while (out && !stop_) {
        size_t n = SDL_ReadIO(out, buf, sizeof buf);
        if (n == 0) {
            if (SDL_GetIOStatus(out) == SDL_IO_STATUS_NOT_READY) { SDL_Delay(15); continue; }
            break;   // EOF or error: the process closed its output
        }
        pending.append(buf, n);
        split_lines(pending, this, &Job::push);
    }
    if (!pending.empty()) push(pending);
    if (!stop_) {
        int code = -1;
        SDL_WaitProcess(proc_, true, &code);
        exit_code_ = code;
    }
    finished_ = true;
    running_ = false;
}

void Job::close_handles() {
    if (proc_) { SDL_DestroyProcess(proc_); proc_ = nullptr; }   // frees the handle; does not end the process
}

void Job::kill() {
    if (proc_ && running_) SDL_KillProcess(proc_, true);
    if (thread_.joinable()) thread_.join();
    close_handles();
    running_ = false;
}

void Job::release() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    close_handles();
    running_ = false;
}

#endif

std::vector<std::string> engine_command(const std::string &root, const std::string &script,
                                        const std::vector<std::string> &script_args) {
#ifdef _WIN32
    // Phase 1: Windows PowerShell 5.1, the same entry point as the documented CLI flow (no window: CREATE_NO_WINDOW)
    std::vector<std::string> cmd = {"powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                    "-File", root + "tools\\" + script};
    cmd.insert(cmd.end(), script_args.begin(), script_args.end());
    return cmd;
#else
    (void)root; (void)script; (void)script_args;
    return {};   // Phase 2: tools/chronovan.py
#endif
}
