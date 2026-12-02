#pragma once

#include <QString>
#include <vector>

// The International Chronostratigraphic Chart (ICS 2024/12): eons, eras,
// periods and, for the Phanerozoic, epochs, with their official colours.
// Names are English source strings translated through tr().
struct TimeUnit {
    int level;  // 0 eon, 1 era, 2 period, 3 epoch
    const char *name;
    double start, end;  // Ma, start older than end
    const char *color;
};

// Moments and stretches of Earth history worth pointing out at a given time.
struct HistoryEvent {
    const char *text;
    double start, end;
};

class Timescale {
public:
    static constexpr double kSolidSurface = 4400;  // Ma, oldest time the app shows

    static const std::vector<TimeUnit> &units();
    static const std::vector<HistoryEvent> &events();
    // The unit of a level containing ma, or nullptr (Hadean has no eras).
    static const TimeUnit *unitAt(int level, double ma);
    // Events under way at ma; `window` widens short events so they can be
    // caught while scrubbing (in Ma, usually a fraction of the visible span).
    static std::vector<const HistoryEvent *> eventsAt(double ma, double window);
};
