#pragma once

#include <QJsonObject>
#include <QQuaternion>
#include <QString>
#include <QVector3D>
#include <QVector>
#include <vector>

// A triangle mesh in present-day coordinates. Every vertex carries the plate
// it rides on and the time (Ma) it first exists, so the GPU can move and hide
// it; chunks group triangles by plate and grid cell so whole regions can be
// skipped when they face away or lie outside the view.
struct Mesh {
    struct Chunk {
        quint32 plate;
        QVector3D center;
        float radius;
        quint32 first;
        quint32 count;
    };
    std::vector<float> vertices;  // x y z plate begin extra
    std::vector<quint32> indices;
    std::vector<Chunk> chunks;
    bool load(const QString &path, QString *error);
};

// Line segments (GL_LINES) with the same vertex layout as Mesh.
struct Lines {
    std::vector<float> vertices;
    std::vector<quint32> indices;
    bool load(const QString &path, QString *error);
};

// Resolved plate boundaries, one snapshot per time step.
struct Boundaries {
    struct Strip {
        quint8 kind;      // 0 other, 1 ridge, 2 subduction, 3 transform
        quint8 polarity;  // subduction: 0 unknown, 1 left, 2 right
        std::vector<QVector3D> points;
    };
    // A subduction tooth: where it sits on the trench and the trench's direction there.
    struct Tooth {
        QVector3D position, tangent;
    };
    float step = 1;
    std::vector<std::vector<Strip>> snapshots;
    bool load(const QString &path, QString *error);
    const std::vector<Strip> *at(double ma) const;
    // Teeth every `spacing` radians along a line, the first half a spacing in.
    static std::vector<Tooth> teeth(const std::vector<QVector3D> &points, double spacing);
};

// Plate rotations sampled from the plate model: a unit quaternion per plate
// per time step, taking present-day positions to where they were.
class Rotations {
public:
    bool load(const QString &path, QString *error);
    void setSamples(int plates, int times, float step, std::vector<float> data);

    int plateCount() const { return m_plates; }
    double modelStart() const { return (m_times - 1) * m_step; }
    QQuaternion at(int plate, double ma) const;
    // Before the model starts there is no reconstruction; continents keep
    // their oldest modelled positions and drift along a smooth, made-up path
    // so the deep past still reads as moving, and is labelled schematic.
    static QQuaternion schematicDrift(int group, double myrBeforeStart);
    void setPlateGroups(const std::vector<int> &groups) { m_groups = groups; }

private:
    QQuaternion sample(int plate, int index) const;

    int m_plates = 0;
    int m_times = 0;
    float m_step = 1;
    std::vector<float> m_data;
    std::vector<int> m_groups;
};

struct IceSheet {
    QString name;
    QVector3D center, east, north;  // present-day frame
    float aLgm, bLgm, aNow, bNow;   // semi-axes, degrees
    float onset;                    // ice index at which the sheet starts to grow
    int plate;
};

// Everything the app reads from the data directory, loaded once at startup.
class GeoData {
public:
    bool load(const QString &directory);
    QString error() const { return m_error; }
    static QString findDirectory();

    Mesh crust, landLow, landHigh, lakes;
    Lines coastLow, coastHigh;
    Boundaries boundaries;
    Rotations rotations;
    std::vector<qint16> relief;
    int reliefWidth = 0, reliefHeight = 0;
    float reliefScale = 0.5f;
    std::vector<IceSheet> iceSheets;
    std::vector<double> lr04Age, lr04D18O;
    std::vector<int> plateIds;
    double modelStart = 1800;
    QString modelName;

private:
    QString m_error;
};
