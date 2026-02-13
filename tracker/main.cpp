/**
 * @file main.cpp
 * @brief Entry point for the ProTracker-style sound tracker.
 *
 * Creates the TrackerApp, initializes all systems, runs the main loop,
 * and cleans up on exit. Returns 0 on success, 1 if initialization fails.
 */

#include "tracker/TrackerApp.h"

int main(int /*argc*/, char* /*argv*/[]) {
    TrackerApp app;

    if (!app.init()) {
        return 1;
    }

    app.run();
    app.shutdown();

    return 0;
}
