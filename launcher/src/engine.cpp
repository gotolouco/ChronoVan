// engine.cpp - see engine.h.
// Windows: CreateProcessW with CREATE_NO_WINDOW. The launcher is a GUI program, so a console program it starts (such as
// powershell.exe) would get a new, visible console; -WindowStyle Hidden only hid it after it had appeared. The child runs
// in a job object, so kill() also ends what it started (python under build.ps1, the game under Play).
// Other platforms: SDL 3.4 process API (SDL_process.h, available since SDL 3.2.0).
#include "engine.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <cwchar>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <tlhelp32.h>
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
    if (helper_) { CloseHandle(static_cast<HANDLE>(helper_)); helper_ = nullptr; }
    if (process_) { CloseHandle(static_cast<HANDLE>(process_)); process_ = nullptr; }
    if (pipe_) { CloseHandle(static_cast<HANDLE>(pipe_)); pipe_ = nullptr; }
    if (group_) { CloseHandle(static_cast<HANDLE>(group_)); group_ = nullptr; }
}

// Attaching the launcher itself to the child's console and sending the event there killed the launcher too: every
// process on that console gets it (2026-12-19). The helper is a separate process, so only it and the build get it.
bool Job::interrupt() {
    if (!running_ || !process_ || helper_) return false;
    wchar_t self[1024];
    const DWORD n = GetModuleFileNameW(nullptr, self, (DWORD)(sizeof self / sizeof self[0]));
    if (n == 0 || n >= sizeof self / sizeof self[0]) return false;
    std::wstring cmd;
    append_arg(cmd, self);
    append_arg(cmd, L"--ctrl-c");
    append_arg(cmd, std::to_wstring(GetProcessId(static_cast<HANDLE>(process_))));
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    // DETACHED_PROCESS: no console of its own, so AttachConsole works; no handles inherited
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    helper_ = pi.hProcess;
    helper_code_ = -1;
    return true;
}

int Job::interrupt_result() {
    if (helper_ && WaitForSingleObject(static_cast<HANDLE>(helper_), 0) == WAIT_OBJECT_0) {   // polled once a frame
        DWORD code = 1;
        GetExitCodeProcess(static_cast<HANDLE>(helper_), &code);
        helper_code_ = (int)code;
        CloseHandle(static_cast<HANDLE>(helper_));
        helper_ = nullptr;
    }
    return helper_code_;
}

int engine_send_ctrl_c(const char *pid_text) {
    const DWORD pid = (DWORD)strtoul(pid_text ? pid_text : "", nullptr, 10);
    // only a running powershell.exe (the job's own child; its handle stays open in the launcher, so the id is not reused)
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
    if (!p) return 1;
    wchar_t image[1024];
    DWORD len = (DWORD)(sizeof image / sizeof image[0]);
    DWORD code = 0;
    const bool ok = QueryFullProcessImageNameW(p, 0, image, &len) && GetExitCodeProcess(p, &code) && code == STILL_ACTIVE;
    CloseHandle(p);
    const wchar_t *name = wcsrchr(image, L'\\');
    if (!ok || !name || _wcsicmp(name + 1, L"powershell.exe") != 0) return 1;
    if (!AttachConsole(pid)) return 1;
    SetConsoleCtrlHandler(nullptr, TRUE);   // this helper ignores the event it sends (it starts nothing that could inherit the flag)
    const BOOL sent = GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0);   // 0: every process on that console (powershell, python)
    FreeConsole();
    return sent ? 0 : 1;
}

// creation time of pid (FILETIME as a number); 0 when it cannot be read
static ULONGLONG created_at(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return 0;
    FILETIME c, e, k, u;
    const ULONGLONG t = GetProcessTimes(h, &c, &e, &k, &u) ? ((ULONGLONG)c.dwHighDateTime << 32) | c.dwLowDateTime : 0;
    CloseHandle(h);
    return t;
}

// ends pid and its descendants, children first. A child must be younger than its parent: a parent id in the snapshot
// can belong to a process that died, its id then reused.
static void kill_tree(DWORD pid, ULONGLONG born) {
    std::vector<DWORD> kids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W e;
        e.dwSize = sizeof e;
        for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e))
            if (e.th32ParentProcessID == pid && e.th32ProcessID != pid) kids.push_back(e.th32ProcessID);
        CloseHandle(snap);
    }
    for (DWORD k : kids) {
        const ULONGLONG c = created_at(k);
        if (c && c >= born) kill_tree(k, c);
    }
    if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) { TerminateProcess(h, 1); CloseHandle(h); }
}

bool engine_process_running(const char *exe) {
    wchar_t want[MAX_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, exe, -1, want, MAX_PATH)) return false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e;
    e.dwSize = sizeof e;
    bool found = false;
    for (BOOL ok = Process32FirstW(snap, &e); ok && !found; ok = Process32NextW(snap, &e)) found = _wcsicmp(e.szExeFile, want) == 0;
    CloseHandle(snap);
    return found;
}

bool engine_build_alive(unsigned long pid, long long started) {
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid) : nullptr;
    if (!p) return false;
    wchar_t image[1024];
    DWORD len = (DWORD)(sizeof image / sizeof image[0]), code = 0;
    FILETIME c, e, k, u;
    const bool ok = QueryFullProcessImageNameW(p, 0, image, &len) && GetExitCodeProcess(p, &code) && code == STILL_ACTIVE &&
                    GetProcessTimes(p, &c, &e, &k, &u);
    CloseHandle(p);
    const wchar_t *name = ok ? wcsrchr(image, L'\\') : nullptr;
    if (!name || _wcsicmp(name + 1, L"powershell.exe") != 0) return false;
    const long long born = (long long)(((ULONGLONG)c.dwHighDateTime << 32) | c.dwLowDateTime);
    return (born > started ? born - started : started - born) < 10000000;   // 1 s in 100 ns units
}

bool Job::attach(unsigned long pid) {
    if (running_) return false;
    kill();   // joins and frees a finished job
    HANDLE p = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, (DWORD)pid);
    if (!p) return false;
    finished_ = false;
    stop_ = false;
    exit_code_ = -1;
    process_ = p;
    running_ = true;
    thread_ = std::thread([this] {   // no pipe to read: wait for the end
        HANDLE h = static_cast<HANDLE>(process_);
        while (!stop_ && WaitForSingleObject(h, 100) == WAIT_TIMEOUT) {}
        if (!stop_) {
            DWORD code = (DWORD)-1;
            GetExitCodeProcess(h, &code);
            exit_code_ = (int)code;
        }
        finished_ = true;
        running_ = false;
    });
    return true;
}

void Job::kill() {
    if (running_) {
        if (group_) TerminateJobObject(static_cast<HANDLE>(group_), 1);
        else if (process_ && !pipe_) {   // attached: not in a job object of ours
            const DWORD pid = GetProcessId(static_cast<HANDLE>(process_));
            kill_tree(pid, created_at(pid));
        } else if (process_) TerminateProcess(static_cast<HANDLE>(process_), 1);
    }
    if (thread_.joinable()) thread_.join();   // the pipe breaks once the processes are gone
    close_handles();
    running_ = false;
}

bool engine_start(const std::string &exe, const std::string &cwd) {
    std::wstring cmd, dir = widen(cwd);
    append_arg(cmd, widen(exe));
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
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

bool Job::interrupt() {
    helper_code_ = proc_ && running_ && SDL_KillProcess(proc_, false) ? 0 : 1;   // false: SIGTERM, the process may clean up
    return helper_code_ == 0;
}

int Job::interrupt_result() { return helper_code_; }

int engine_send_ctrl_c(const char *) { return 1; }

bool engine_build_alive(unsigned long, long long) { return false; }   // shortcut: Windows only, Phase 2 has its own engine
bool engine_process_running(const char *) { return false; }           // shortcut: the same

bool Job::attach(unsigned long) { return false; }

bool engine_start(const std::string &, const std::string &) { return false; }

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

std::vector<std::string> engine_script(const std::string &path, const std::vector<std::string> &script_args) {
#ifdef _WIN32
    // Phase 1: Windows PowerShell 5.1, the same entry point as the documented CLI flow (no window: CREATE_NO_WINDOW)
    std::vector<std::string> cmd = {"powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
                                    "-File", path};
    cmd.insert(cmd.end(), script_args.begin(), script_args.end());
    return cmd;
#else
    (void)path; (void)script_args;
    return {};   // Phase 2: tools/chronovan.py
#endif
}

std::vector<std::string> engine_command(const std::string &root, const std::string &script,
                                        const std::vector<std::string> &script_args) {
    return engine_script(root + "tools\\" + script, script_args);
}
