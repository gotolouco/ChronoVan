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
    // Ends the process and, on Windows, every process it started (job object), then waits for the reader.
    void kill();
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
#else
    SDL_Process *proc_ = nullptr;
#endif
    std::thread thread_;
    std::mutex mu_;
    std::vector<std::string> lines_;
    std::atomic<bool> running_{false};
    std::atomic<bool> finished_{false};
    std::atomic<bool> stop_{false};
    std::atomic<int> exit_code_{-1};
};

// The command line of a tools\ script for this platform. Empty when this platform has no engine yet (Phase 2).
std::vector<std::string> engine_command(const std::string &root, const std::string &script,
                                        const std::vector<std::string> &script_args);
