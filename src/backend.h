#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include "climate.h"

class GeoData;

// The time the app shows, playback, and everything QML says about that time:
// its place in the geological timescale, glaciation, sea level and events.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(double time READ time WRITE setTime NOTIFY timeChanged)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)  // Myr per second
    Q_PROPERTY(double oldest READ oldest CONSTANT)
    Q_PROPERTY(double modelStart READ modelStart CONSTANT)
    Q_PROPERTY(QString timeText READ timeText NOTIFY infoChanged)
    Q_PROPERTY(QString timeShort READ timeShort NOTIFY infoChanged)
    // The chain and the events feed Repeaters, so they only notify when their
    // contents change, not on every frame of playback.
    Q_PROPERTY(QVariantList chain READ chain NOTIFY chainChanged)
    Q_PROPERTY(QString glaciation READ glaciation NOTIFY infoChanged)
    Q_PROPERTY(double seaLevel READ seaLevel NOTIFY infoChanged)
    Q_PROPERTY(double iceIntensity READ iceIntensity NOTIFY infoChanged)
    Q_PROPERTY(QStringList events READ events NOTIFY eventsChanged)
    Q_PROPERTY(bool schematic READ schematic NOTIFY infoChanged)
    Q_PROPERTY(double eventWindow READ eventWindow WRITE setEventWindow NOTIFY infoChanged)
    Q_PROPERTY(QVariantList units READ units NOTIFY languageChanged)
    Q_PROPERTY(QVariantList glaciations READ glaciations NOTIFY languageChanged)
    Q_PROPERTY(QString dataError READ dataError CONSTANT)
    Q_PROPERTY(QString modelName READ modelName CONSTANT)

public:
    explicit Backend(const GeoData *data, const Climate *climate, const QString &dataError, QObject *parent = nullptr);

    double time() const { return m_time; }
    void setTime(double time);
    bool playing() const { return m_playing; }
    void setPlaying(bool playing);
    double speed() const { return m_speed; }
    void setSpeed(double speed);
    double oldest() const;
    double modelStart() const;

    QString timeText() const;
    QString timeShort() const;
    QVariantList chain() const { return m_chain; }
    QString glaciation() const;
    double seaLevel() const;
    double iceIntensity() const;
    QStringList events() const { return m_events; }
    bool schematic() const;
    double eventWindow() const { return m_eventWindow; }
    void setEventWindow(double window);
    QVariantList units() const;
    QVariantList glaciations() const;
    QString dataError() const { return m_dataError; }
    QString modelName() const;

    Q_INVOKABLE QVariantList iceCurve(double from, double to, int samples) const;
    Q_INVOKABLE QString formatAge(double ma, double step) const;
    Q_INVOKABLE QString timeTextAt(double ma) const { return formatTime(ma); }
    Q_INVOKABLE void togglePlaying() { setPlaying(!m_playing); }

    static QString formatTime(double ma);

public slots:
    void retranslate();

signals:
    void timeChanged();
    void playingChanged();
    void speedChanged();
    void infoChanged();
    void chainChanged();
    void eventsChanged();
    void languageChanged();

private:
    void tick();
    void updateLists();

    const GeoData *m_data;
    const Climate *m_climate;
    QString m_dataError;
    double m_time = 0;
    bool m_playing = false;
    double m_speed = 10;
    double m_eventWindow = 10;
    QVariantList m_chain;
    QStringList m_events;
    QTimer m_timer;
    QElapsedTimer m_clock;
};
