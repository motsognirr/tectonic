#pragma once

#include <QString>
#include <vector>

// Where ice reaches and how high the sea stands at a given time.
//
// Ice limits are latitudes in degrees: land or sea poleward of them is
// ice-covered (90 means no ice; 0 or below means pole to equator, a Snowball
// Earth). For the last 5.3 million years the global ice volume comes from the
// LR04 benthic d18O stack and drives both sea level and the size of the
// Quaternary ice sheets; before that it follows a table of the known
// glaciations.
struct IceState {
    double landLimitNorth = 90, landLimitSouth = 90;
    double seaLimitNorth = 90, seaLimitSouth = 90;
    double sheetIndex = 0;   // 0 today, 1 at the Last Glacial Maximum, <0 warmer
    double sheetPresence = 0;  // 0..1, fades the Quaternary ice sheets in
    double seaLevel = 0;     // metres relative to today
    double intensity = 0;    // 0..1, how glaciated the Earth is, for the timeline
};

struct Glaciation {
    const char *name;  // English, translated through tr()
    double start, end; // Ma, start older than end
    double landLimit, seaLimit;  // at peak
    bool snowball;
};

class Climate {
public:
    void setLr04(std::vector<double> age, std::vector<double> d18o);

    IceState at(double ma) const;
    // Name of the glaciation at this time, or empty.
    QString glaciationName(double ma) const;
    static const std::vector<Glaciation> &glaciations();
    double lr04End() const { return m_age.empty() ? 0 : m_age.back(); }
    double d18oAt(double ma) const;
    static double longTermSeaLevel(double ma);

private:
    static double envelope(const Glaciation &g, double ma);

    std::vector<double> m_age, m_d18o;
};
