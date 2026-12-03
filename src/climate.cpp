#include "climate.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>

namespace {

double smoothstep(double edge0, double edge1, double x) {
    const double t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// Intensity shapes inside a glaciation: a base level with a stronger peak
// window, from the literature on each ice age (the Hirnantian peak of the
// Andean-Saharan glaciation, the Pennsylvanian peak of the Late Paleozoic Ice
// Age, the last and largest Huronian glaciation).
struct Shape {
    double peakStart, peakEnd, base;
};

Shape shapeOf(const Glaciation &g) {
    const QString name = QString::fromLatin1(g.name);
    if (name.startsWith("Huronian"))
        return {2310, 2220, 0.55};
    if (name.startsWith("Andean"))
        return {445.6, 443.4, 0.45};
    if (name.startsWith("Late Paleozoic"))
        return {335, 290, 0.45};
    return {g.start, g.end, 1.0};
}

// Glacio-eustatic d18O to ice volume: 3.23 per mil is the LR04 value for today, about
// 4.95 the Last Glacial Maximum in the LR04 stack.
constexpr double kHoloceneD18O = 3.23;
constexpr double kLgmD18O = 4.95;
constexpr double kLgmSeaLevel = -125.0;
// Myr beyond the oldest LR04 sample over which the ice state blends into the
// pre-LR04 model.
constexpr double kIceHandover = 0.5;

}  // namespace

const std::vector<Glaciation> &Climate::glaciations() {
    static const std::vector<Glaciation> table = {
        {QT_TRANSLATE_NOOP("Climate", "Pongola glaciation"), 2950, 2900, 55, 66, false},
        {QT_TRANSLATE_NOOP("Climate", "Huronian glaciation"), 2450, 2220, 8, 10, true},
        {QT_TRANSLATE_NOOP("Climate", "Sturtian glaciation (Snowball Earth)"), 717, 660, -6, -6, true},
        {QT_TRANSLATE_NOOP("Climate", "Marinoan glaciation (Snowball Earth)"), 650, 635, -6, -6, true},
        {QT_TRANSLATE_NOOP("Climate", "Gaskiers glaciation"), 580.9, 579.6, 45, 60, false},
        {QT_TRANSLATE_NOOP("Climate", "Andean-Saharan glaciation"), 460, 420, 48, 58, false},
        {QT_TRANSLATE_NOOP("Climate", "Late Paleozoic Ice Age (Karoo)"), 360, 255, 38, 52, false},
        {QT_TRANSLATE_NOOP("Climate", "Late Cenozoic Ice Age"), 34, 0, 62, 64, false},
    };
    return table;
}

void Climate::setLr04(std::vector<double> age, std::vector<double> d18o) {
    m_age = std::move(age);
    m_d18o = std::move(d18o);
}

double Climate::d18oAt(double ma) const {
    if (m_age.empty())
        return kHoloceneD18O;
    if (ma <= m_age.front())
        return m_d18o.front();
    if (ma >= m_age.back())
        return m_d18o.back();
    const auto it = std::upper_bound(m_age.begin(), m_age.end(), ma);
    const size_t i = size_t(it - m_age.begin());
    const double f = (ma - m_age[i - 1]) / (m_age[i] - m_age[i - 1]);
    return m_d18o[i - 1] + f * (m_d18o[i] - m_d18o[i - 1]);
}

double Climate::envelope(const Glaciation &g, double ma) {
    if (ma > g.start || ma < g.end)
        return 0;
    const double length = g.start - g.end;
    const double ramp = std::min(length * 0.15, 4.0);
    // An ice age that lasts to the present (the Late Cenozoic) does not fade out.
    double e = smoothstep(g.start, g.start - ramp, ma) * (g.end <= 0 ? 1.0 : smoothstep(g.end, g.end + ramp, ma));
    const Shape s = shapeOf(g);
    if (s.base < 1) {
        const double pr = std::min((s.peakStart - s.peakEnd) * 0.3, 3.0);
        const double peak = smoothstep(s.peakStart + pr, s.peakStart, ma) * smoothstep(s.peakEnd - pr, s.peakEnd, ma);
        e *= s.base + (1 - s.base) * peak;
    }
    return e;
}

// Long-term (tectonic) eustatic sea level, metres above today, from the
// Phanerozoic curves of Haq & Al-Qahtani (2005), Haq & Schutter (2008) and
// Miller et al. (2005), smoothed. Precambrian sea level is unknown and kept at
// today's.
double Climate::longTermSeaLevel(double ma) {
    static const double table[][2] = {
        {0, 0},      {5.3, 12},   {10, 20},    {15, 35},   {23, 40},   {30, 30},   {34, 45},
        {40, 75},    {50, 100},   {60, 85},    {66, 100},  {70, 150},  {80, 180},  {90, 235},
        {95, 250},   {100, 220},  {120, 150},  {140, 100}, {150, 130}, {170, 80},  {190, 50},
        {200, 30},   {220, 40},   {240, 30},   {252, 0},   {260, 20},  {280, 40},  {300, 70},
        {330, 90},   {350, 100},  {370, 140},  {390, 120}, {410, 80},  {430, 140}, {445, 120},
        {455, 210},  {470, 170},  {490, 120},  {510, 90},  {530, 50},  {541, 30},  {600, 0},
    };
    const int n = int(sizeof(table) / sizeof(table[0]));
    if (ma >= table[n - 1][0])
        return 0;
    for (int i = 1; i < n; ++i) {
        if (ma <= table[i][0]) {
            const double f = (ma - table[i - 1][0]) / (table[i][0] - table[i - 1][0]);
            return table[i - 1][1] + f * (table[i][1] - table[i - 1][1]);
        }
    }
    return 0;
}

IceState Climate::at(double ma) const {
    IceState s;
    ma = std::max(0.0, ma);
    double glacioEustatic = 0;

    for (const auto &g : glaciations()) {
        if (g.start == 34)
            continue;  // the Late Cenozoic is modelled below
        const double e = envelope(g, ma);
        if (e <= 0)
            continue;
        const double land = 90 - (90 - g.landLimit) * e;
        const double sea = 90 - (90 - g.seaLimit) * e;
        s.landLimitNorth = std::min(s.landLimitNorth, land);
        s.landLimitSouth = std::min(s.landLimitSouth, land);
        s.seaLimitNorth = std::min(s.seaLimitNorth, sea);
        s.seaLimitSouth = std::min(s.seaLimitSouth, sea);
        s.intensity = std::max(s.intensity, g.snowball ? e : 0.75 * e);
        // Snowball oceans freeze over rather than draining into ice sheets.
        if (!g.snowball)
            glacioEustatic = std::min(glacioEustatic, -90 * e);
    }

    // Late Cenozoic: the Antarctic ice sheet appears at the Eocene-Oligocene
    // boundary, shrinks in the Miocene Climatic Optimum, and Arctic sea ice
    // becomes perennial from the middle Miocene.
    if (ma < 35) {
        const double onset = smoothstep(34.4, 33.6, ma);
        const double optimum = smoothstep(17.5, 16.5, ma) * smoothstep(14.0, 15.0, ma);
        s.landLimitSouth = std::min(s.landLimitSouth, 90 - (90 - 63) * onset * (1 - 0.45 * optimum));
        s.seaLimitSouth = std::min(s.seaLimitSouth, 90 - (90 - 67) * onset * (1 - 0.6 * optimum));
        s.seaLimitNorth = std::min(s.seaLimitNorth, 90 - (90 - 83) * smoothstep(15, 12, ma));
        s.intensity = std::max(s.intensity, 0.25 * onset * (1 - 0.5 * optimum));
        s.sheetIndex = -0.45;
        s.sheetPresence = smoothstep(9, 5, ma);
    }

    const double lr04 = lr04End();
    if (lr04 > 0 && ma <= lr04 + kIceHandover) {
        // Ice follows LR04 inside the record and blends from its oldest value
        // into the state above over kIceHandover beyond it, so the ice sheets
        // do not jump where the record ends.
        const double index = (d18oAt(std::min(ma, lr04)) - kHoloceneD18O) / (kLgmD18O - kHoloceneD18O);
        const double w = smoothstep(lr04, lr04 + kIceHandover, ma);
        auto blend = [w](double record, double before) { return (1 - w) * record + w * before; };
        s.sheetIndex = blend(index, s.sheetIndex);
        s.sheetPresence = blend(1, s.sheetPresence);
        s.seaLimitSouth = blend(64 - 10 * index, s.seaLimitSouth);
        s.seaLimitNorth = blend(81 - 22 * std::max(index, -0.2), s.seaLimitNorth);
        s.intensity = blend(std::clamp(0.3 + 0.7 * index, 0.25, 1.0), s.intensity);
    }
    if (lr04 > 0 && ma <= lr04) {
        const double index = (d18oAt(ma) - kHoloceneD18O) / (kLgmD18O - kHoloceneD18O);
        const double eustatic = index > 0 ? kLgmSeaLevel * index : -60 * index;
        // Blend into the long-term curve over the oldest 0.3 Myr of LR04 so
        // the hand-over is continuous.
        const double w = smoothstep(lr04 - 0.3, lr04, ma);
        s.seaLevel = (1 - w) * eustatic + w * longTermSeaLevel(ma);
    } else {
        s.seaLevel = longTermSeaLevel(ma) + glacioEustatic;
    }
    return s;
}

QString Climate::glaciationName(double ma) const {
    for (const auto &g : glaciations()) {
        if (ma <= g.start && ma >= g.end && envelope(g, ma) > 0.05) {
            QString name = QCoreApplication::translate("Climate", g.name);
            if (g.start == 34 && ma <= lr04End()) {
                const IceState s = at(ma);
                if (s.sheetIndex > 0.55)
                    name += " · " + QCoreApplication::translate("Climate", "glacial");
                else if (s.sheetIndex < 0.3)
                    name += " · " + QCoreApplication::translate("Climate", "interglacial");
            }
            return name;
        }
    }
    return {};
}
