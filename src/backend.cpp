#include "backend.h"

#include "geodata.h"
#include "timescale.h"

#include <QCoreApplication>
#include <QLocale>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

Backend::Backend(const GeoData *data, const Climate *climate, const QString &dataError, QObject *parent)
    : QObject(parent), m_data(data), m_climate(climate), m_dataError(dataError) {
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Backend::tick);
    updateLists();
}

double Backend::oldest() const { return Timescale::kSolidSurface; }
double Backend::modelStart() const { return m_data ? m_data->modelStart : 1800; }
QString Backend::modelName() const { return m_data ? m_data->modelName : QString(); }

void Backend::setTime(double time) {
    time = std::clamp(time, 0.0, oldest());
    if (time == m_time)
        return;
    m_time = time;
    emit timeChanged();
    emit infoChanged();
    updateLists();
}

void Backend::setPlaying(bool playing) {
    if (playing == m_playing)
        return;
    m_playing = playing;
    if (playing) {
        m_clock.start();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit playingChanged();
}

void Backend::setSpeed(double speed) {
    speed = std::clamp(speed, 1e-6, 2000.0);
    if (speed == m_speed)
        return;
    m_speed = speed;
    emit speedChanged();
}

void Backend::setEventWindow(double window) {
    if (window == m_eventWindow)
        return;
    m_eventWindow = window;
    emit infoChanged();
    updateLists();
}

void Backend::retranslate() {
    emit languageChanged();
    emit infoChanged();
    updateLists();
}

void Backend::tick() {
    // Time runs towards the present, by wall-clock so a slow frame does not
    // slow the Earth down.
    const double seconds = m_clock.restart() / 1000.0;
    const double next = m_time - m_speed * std::min(seconds, 0.1);
    if (next <= 0) {
        setTime(0);
        setPlaying(false);
        return;
    }
    setTime(next);
}

QString Backend::formatTime(double ma) {
    const QLocale locale;
    if (ma <= 0.0)
        return QCoreApplication::translate("Backend", "Today");
    if (ma < 0.001)
        return QCoreApplication::translate("Backend", "%1 years ago").arg(locale.toString(qint64(std::llround(ma * 1e6))));
    if (ma < 1.0) {
        const qint64 years = std::llround(ma * 1e6 / 10.0) * 10;
        return QCoreApplication::translate("Backend", "%1 years ago").arg(locale.toString(years));
    }
    if (ma < 1000.0) {
        const int decimals = ma < 10 ? 2 : ma < 100 ? 1 : 0;
        return QCoreApplication::translate("Backend", "%1 million years ago").arg(locale.toString(ma, 'f', decimals));
    }
    // Billions with up to three decimals, trailing zeros dropped (4.3, 2.45).
    QString value = locale.toString(ma / 1000.0, 'f', 3);
    while (value.endsWith('0'))
        value.chop(1);
    if (value.endsWith(locale.decimalPoint()))
        value.chop(locale.decimalPoint().size());
    return QCoreApplication::translate("Backend", "%1 billion years ago").arg(value);
}

QString Backend::timeText() const { return formatTime(m_time); }

QString Backend::timeShort() const {
    const QLocale locale;
    if (m_time <= 0)
        return {};
    if (m_time >= 1)
        return locale.toString(m_time, 'f', m_time < 10 ? 3 : m_time < 1000 ? 2 : 1) + " Ma";
    return locale.toString(m_time * 1000.0, 'f', m_time < 0.01 ? 3 : 2) + " ka";
}

void Backend::updateLists() {
    QVariantList chain;
    for (int level = 0; level <= 3; ++level) {
        if (const TimeUnit *u = Timescale::unitAt(level, m_time)) {
            QVariantMap m;
            m["level"] = level;
            m["name"] = QCoreApplication::translate("Timescale", u->name);
            m["color"] = QString::fromLatin1(u->color);
            m["start"] = u->start;
            m["end"] = u->end;
            chain << m;
        }
    }
    if (chain != m_chain) {
        m_chain = chain;
        emit chainChanged();
    }

    QStringList events;
    for (const HistoryEvent *e : Timescale::eventsAt(m_time, m_eventWindow))
        events << QCoreApplication::translate("Timescale", e->text);
    if (events != m_events) {
        m_events = events;
        emit eventsChanged();
    }
}

QString Backend::glaciation() const {
    return m_climate ? m_climate->glaciationName(m_time) : QString();
}

double Backend::seaLevel() const {
    return m_climate ? m_climate->at(m_time).seaLevel : 0.0;
}

double Backend::iceIntensity() const {
    return m_climate ? m_climate->at(m_time).intensity : 0.0;
}

bool Backend::schematic() const { return m_time > modelStart(); }

QVariantList Backend::units() const {
    QVariantList list;
    for (const TimeUnit &u : Timescale::units()) {
        QVariantMap m;
        m["level"] = u.level;
        m["name"] = QCoreApplication::translate("Timescale", u.name);
        m["start"] = u.start;
        m["end"] = u.end;
        m["color"] = QString::fromLatin1(u.color);
        list << m;
    }
    return list;
}

QVariantList Backend::glaciations() const {
    QVariantList list;
    for (const Glaciation &g : Climate::glaciations()) {
        QVariantMap m;
        m["name"] = QCoreApplication::translate("Climate", g.name);
        m["start"] = g.start;
        m["end"] = g.end;
        list << m;
    }
    return list;
}

QVariantList Backend::iceCurve(double from, double to, int samples) const {
    QVariantList list;
    if (!m_climate || samples < 2)
        return list;
    // Each sample takes the strongest glaciation inside its slice, so short
    // ice ages stay visible when zoomed out.
    const double slice = (to - from) / samples;
    for (int i = 0; i < samples; ++i) {
        double strongest = 0;
        for (int k = 0; k < 4; ++k) {
            const double t = from + slice * (i + (k + 0.5) / 4.0);
            if (t >= 0)
                strongest = std::max(strongest, m_climate->at(t).intensity);
        }
        list << strongest;
    }
    return list;
}

QString Backend::formatAge(double ma, double step) const {
    const QLocale locale;
    if (step >= 1.0 || ma >= 1.0) {
        const int decimals = step >= 1 ? 0 : step >= 0.1 ? 1 : 2;
        return locale.toString(ma, 'f', decimals) + " Ma";
    }
    if (step >= 0.001 || ma >= 0.001)
        return locale.toString(ma * 1000.0, 'f', step >= 0.001 ? 0 : 1) + " ka";
    return locale.toString(ma * 1e6, 'f', 0) + " " + QCoreApplication::translate("Backend", "yr");
}
