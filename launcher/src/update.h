// update.h - the launcher's side of tools\update.ps1: when to look for a release, the running install or rollback, and
// what a swap leaves to clean up. Nothing here draws (ui.cpp does); all network and file replacement is in the script.
#pragma once
#include <string>

struct Settings;

namespace update {
// main(), before anything reads the project: an update that was cut short is put back (update.ps1 -Repair).
// True: repaired and a new launcher started, so this one must exit.
bool repair_before_start();

// changelog_version: the installed version when there is no manifest.json
void init(const std::string &root, Settings &settings, const std::string &changelog_version, void (*log)(const std::string &));
void frame();      // once a loop, also while minimised: the script's output, the clean-up after a good start
void shutdown();   // the window is closing: a download is ended, a swap goes on without the launcher

bool busy();         // an install or a rollback is running
bool writing();      // files are being replaced: no cancel, no quit
bool cancellable();  // busy and nothing written yet
bool relaunching();  // the script waits for this launcher to close

std::string offer();        // the newer release to offer, "" when there is none
std::string rollback_to();  // the version "Roll back" returns to, "" when there is nothing to roll back
bool stale();               // an update changed overrides\ or patches\: the game must be built again before Play
std::string caption();      // above the progress bar, while busy
float progress();           // 0..1 of the download, -1 unknown

void apply();                              // installs offer()
void apply_zip(const std::string &path);   // installs a release zip that has its .sha256 beside it
void rollback();
void cancel();

// a new line for the status bar ("": none); failed: the log explains it
std::string take_message(bool &failed);
}  // namespace update
