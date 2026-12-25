// engine.h - one background job: a hidden child process whose output is read line by line.
// Phase 1 runs the Windows PowerShell scripts in tools\; Phase 2 will run tools/chronovan.py the same way.
#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct SDL_Process;

class Job {
public:
    Job() = default;
    Job(const Job &) = delete;
    Job &operator=(const Job &) = delete;
    ~Job();

    // Starts args[0] with args[1..] in cwd (empty: the launcher's own). False if a job is running or the start failed
    // (the reason is then the job's only output line).
    bool start(const std::vector<std::string> &args, const std::string &cwd);
    bool running() const { return running_; }
    bool finished() const { return finished_; }
    int exit_code() const { return exit_code_; }
    // Moves the lines read since the last call to the end of out.
    void take_lines(std::vector<std::string> &out);
    // Asks the process to stop by itself, without waiting. Windows: starts this program again as "--ctrl-c <pid>", a
    // throwaway helper that sends Ctrl+C into the child's hidden console (PowerShell then runs its finally blocks); the
    // launcher never attaches to that console, so the event cannot reach it. Elsewhere: SIGTERM. False: nothing was
    // started (then use kill()).
    bool interrupt();
    // After interrupt(): -1 while the helper runs, 0 when it sent the event, otherwise its exit code (not sent).
    int interrupt_result();
    // Ends the process and, on Windows, every process it started (job object), then waits for the reader.
    void kill();
    // Follows a process this launcher did not start (a build an earlier launcher left running): no output, only its end
    // and exit code; interrupt() and kill() work on it (kill() ends it and every process under it). False: cannot open it.
    bool attach(unsigned long pid);
    // Stops reading and lets the process go on by itself (the game started by Play outlives the launcher).
    void release();

private:
    void reader();
    void push(const std::string &line);
    void close_handles();

#ifdef _WIN32
    // Win32 handles kept as void * so that windows.h stays out of this header
    void *process_ = nullptr;   // the child process
    void *pipe_ = nullptr;      // read end of its stdout + stderr
    void *group_ = nullptr;     // job object holding the child and everything it starts
    void *helper_ = nullptr;    // the --ctrl-c helper started by interrupt()
#else
    SDL_Process *proc_ = nullptr;
#endif
    int helper_code_ = -1;      // interrupt_result()
    std::thread thread_;
    std::mutex mu_;
    std::vector<std::string> lines_;
    std::atomic<bool> running_{false};
    std::atomic<bool> finished_{false};
    std::atomic<bool> stop_{false};
    std::atomic<int> exit_code_{-1};
};

// The --ctrl-c helper's whole work: sends Ctrl+C to the console of process pid_text if it is a running powershell.exe.
// Returns its exit code: 0 sent, 1 not sent. Called from main() before anything else.
int engine_send_ctrl_c(const char *pid_text);

// True when pid is a running powershell.exe created at started (a FILETIME, UTC; within 1 s): the build that wrote
// logs\build_running, not another process that got its id.
bool engine_build_alive(unsigned long pid, long long started);

// True when any process named exe is running: a game may have been started by jogar.bat, or by a launcher that was closed since.
bool engine_process_running(const char *exe);

// Starts a program that lives on by itself: no console, no handles of this process. False: not started.
bool engine_start(const std::string &exe, const std::string &cwd);

// The command line of a script file, given by its full path. Empty when this platform has no engine yet (Phase 2).
std::vector<std::string> engine_script(const std::string &path, const std::vector<std::string> &script_args);

// The command line of a tools\ script for this platform. Empty when this platform has no engine yet (Phase 2).
std::vector<std::string> engine_command(const std::string &root, const std::string &script,
                                        const std::vector<std::string> &script_args);
