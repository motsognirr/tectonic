#include "geodata.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtMath>
#include <cmath>
#include <cstring>

namespace {

// Reads a whole binary file and walks it with bounds checks, so a truncated
// or foreign file is reported instead of crashing the app.
class Reader {
public:
    bool open(const QString &path, QString *error) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            *error = QCoreApplication::translate("GeoData", "Cannot open %1").arg(path);
            return false;
        }
        m_data = file.readAll();
        m_path = path;
        return true;
    }
    bool magic(const char *tag, QString *error) {
        if (m_data.size() < 4 || std::memcmp(m_data.constData(), tag, 4) != 0) {
            *error = QCoreApplication::translate("GeoData", "%1 is not a tectonic data file").arg(m_path);
            return false;
        }
        m_pos = 4;
        return true;
    }
    template <typename T> bool read(T *out, size_t count, QString *error) {
        const size_t bytes = sizeof(T) * count;
        if (m_pos + bytes > size_t(m_data.size())) {
            *error = QCoreApplication::translate("GeoData", "%1 is truncated").arg(m_path);
            return false;
        }
        std::memcpy(out, m_data.constData() + m_pos, bytes);
        m_pos += bytes;
        return true;
    }

private:
    QByteArray m_data;
    QString m_path;
    size_t m_pos = 0;
};

QVector3D unitFromLatLon(double lat, double lon) {
    const double la = qDegreesToRadians(lat), lo = qDegreesToRadians(lon);
    return QVector3D(std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la));
}

}  // namespace

bool Mesh::load(const QString &path, QString *error) {
    Reader r;
    quint32 header[3];
    if (!r.open(path, error) || !r.magic("TMSH", error) || !r.read(header, 3, error))
        return false;
    vertices.resize(size_t(header[0]) * 6);
    indices.resize(header[1]);
    if (!r.read(vertices.data(), vertices.size(), error) || !r.read(indices.data(), indices.size(), error))
        return false;
    chunks.resize(header[2]);
    for (auto &c : chunks) {
        quint32 plate, first, count;
        float f[4];
        if (!r.read(&plate, 1, error) || !r.read(f, 4, error) || !r.read(&first, 1, error) || !r.read(&count, 1, error))
            return false;
        c = {plate, QVector3D(f[0], f[1], f[2]), f[3], first, count};
    }
    return true;
}

bool Lines::load(const QString &path, QString *error) {
    Reader r;
    quint32 header[2];
    if (!r.open(path, error) || !r.magic("TLIN", error) || !r.read(header, 2, error))
        return false;
    vertices.resize(size_t(header[0]) * 6);
    indices.resize(header[1]);
    return r.read(vertices.data(), vertices.size(), error) && r.read(indices.data(), indices.size(), error);
}

bool Boundaries::load(const QString &path, QString *error) {
    Reader r;
    quint32 count;
    if (!r.open(path, error) || !r.magic("TBND", error) || !r.read(&count, 1, error) || !r.read(&step, 1, error))
        return false;
    snapshots.resize(count);
    std::vector<qint16> buffer;
    for (auto &snapshot : snapshots) {
        quint32 strips;
        if (!r.read(&strips, 1, error))
            return false;
        snapshot.resize(strips);
        for (auto &strip : snapshot) {
            quint16 n;
            if (!r.read(&strip.kind, 1, error) || !r.read(&strip.polarity, 1, error) || !r.read(&n, 1, error))
                return false;
            buffer.resize(size_t(n) * 2);
            if (!r.read(buffer.data(), buffer.size(), error))
                return false;
            strip.points.resize(n);
            for (int i = 0; i < n; ++i)
                strip.points[i] = unitFromLatLon(buffer[2 * i] / 100.0, buffer[2 * i + 1] / 100.0);
        }
    }
    return true;
}

const std::vector<Boundaries::Strip> *Boundaries::at(double ma) const {
    if (snapshots.empty() || ma < 0)
        return nullptr;
    const long index = std::lround(ma / step);
    if (index >= long(snapshots.size()))
        return nullptr;
    return &snapshots[size_t(index)];
}

bool Rotations::load(const QString &path, QString *error) {
    Reader r;
    quint32 header[2];
    float step;
    if (!r.open(path, error) || !r.magic("TROT", error) || !r.read(header, 2, error) || !r.read(&step, 1, error))
        return false;
    std::vector<qint32> ids(header[0]);
    std::vector<float> data(size_t(header[0]) * header[1] * 4);
    if (!r.read(ids.data(), ids.size(), error) || !r.read(data.data(), data.size(), error))
        return false;
    setSamples(int(header[0]), int(header[1]), step, std::move(data));
    return true;
}

void Rotations::setSamples(int plates, int times, float step, std::vector<float> data) {
    m_plates = plates;
    m_times = times;
    m_step = step;
    m_data = std::move(data);
}

QQuaternion Rotations::sample(int plate, int index) const {
    const float *q = &m_data[(size_t(plate) * m_times + index) * 4];
    return QQuaternion(q[0], q[1], q[2], q[3]);
}

QQuaternion Rotations::at(int plate, double ma) const {
    if (plate < 0 || plate >= m_plates || m_times == 0)
        return QQuaternion();
    if (ma <= 0)
        return sample(plate, 0);
    const double start = modelStart();
    if (ma >= start) {
        const int group = plate < int(m_groups.size()) ? m_groups[plate] : 0;
        return (schematicDrift(group, ma - start) * sample(plate, m_times - 1)).normalized();
    }
    const double position = ma / m_step;
    const int index = std::min(int(position), m_times - 2);
    const float fraction = float(position - index);
    return QQuaternion::slerp(sample(plate, index), sample(plate, index + 1), fraction);
}

QQuaternion Rotations::schematicDrift(int group, double myr) {
    // A slow rotation of the whole surface (as true polar wander would) plus
    // a gentle sway per continental group, both starting from rest at the
    // model's oldest time so the hand-over is seamless.
    const double ease = myr < 150 ? (myr / 150) * (myr / 150) * (3 - 2 * myr / 150) : 1.0;
    const double wander = 0.035 * myr;
    const QVector3D axis = QVector3D(std::cos(myr * 0.0011), std::sin(myr * 0.0011), 0.45).normalized();
    QQuaternion global = QQuaternion::fromAxisAndAngle(axis, float(wander * ease));
    if (group <= 0)
        return global;
    const double seed = group * 12.9898;
    const QVector3D local = QVector3D(std::sin(seed), std::cos(seed * 1.7), std::sin(seed * 2.3)).normalized();
    const double sway = 9.0 * std::sin(myr / (260.0 + 40 * std::fmod(seed, 3.0)) + seed) * ease;
    return global * QQuaternion::fromAxisAndAngle(local, float(sway));
}

QString GeoData::findDirectory() {
    QStringList candidates;
    const QString env = qEnvironmentVariable("TECTONIC_DATA");
    if (!env.isEmpty())
        candidates << env;
    const QString app = QCoreApplication::applicationDirPath();
    candidates << app + "/../data" << app + "/data" << app + "/../share/tectonic" << "/usr/share/tectonic";
    for (const auto &c : candidates)
        if (QFileInfo::exists(c + "/meta.json"))
            return QDir(c).canonicalPath();
    return {};
}

bool GeoData::load(const QString &directory) {
    if (directory.isEmpty()) {
        m_error = QCoreApplication::translate("GeoData",
            "The data files are missing. Run bin/prepare-data in the source folder, or reinstall the package.");
        return false;
    }
    QFile metaFile(directory + "/meta.json");
    if (!metaFile.open(QIODevice::ReadOnly)) {
        m_error = QCoreApplication::translate("GeoData", "Cannot open %1").arg(metaFile.fileName());
        return false;
    }
    const QJsonObject meta = QJsonDocument::fromJson(metaFile.readAll()).object();
    modelStart = meta.value("model_start").toDouble(1800);
    modelName = meta.value("model").toString();
    for (const auto &v : meta.value("plates").toArray())
        plateIds.push_back(v.toInt());
    const QJsonObject reliefMeta = meta.value("relief").toObject();
    reliefWidth = reliefMeta.value("width").toInt();
    reliefHeight = reliefMeta.value("height").toInt();
    reliefScale = float(reliefMeta.value("scale").toDouble(0.5));
    for (const auto &v : meta.value("ice_sheets").toArray()) {
        const QJsonObject o = v.toObject();
        IceSheet s;
        s.name = o.value("name").toString();
        const double lat = o.value("lat").toDouble(), lon = o.value("lon").toDouble();
        s.center = unitFromLatLon(lat, lon);
        const double lo = qDegreesToRadians(lon), la = qDegreesToRadians(lat);
        s.east = QVector3D(-std::sin(lo), std::cos(lo), 0);
        s.north = QVector3D(-std::sin(la) * std::cos(lo), -std::sin(la) * std::sin(lo), std::cos(la));
        s.aLgm = float(o.value("a_lgm").toDouble());
        s.bLgm = float(o.value("b_lgm").toDouble());
        s.aNow = float(o.value("a_now").toDouble());
        s.bNow = float(o.value("b_now").toDouble());
        s.onset = float(o.value("onset").toDouble(0.05));
        s.plate = o.value("plate").toInt();
        iceSheets.push_back(s);
    }

    if (!rotations.load(directory + "/rotations.bin", &m_error))
        return false;
    // Continental groups for the schematic deep-time drift: plate ids share
    // their hundreds with the continent they belong to (1xx North America,
    // 3xx Europe, 7xx Africa, ...).
    std::vector<int> groups;
    for (int id : plateIds)
        groups.push_back(id / 100);
    rotations.setPlateGroups(groups);

    if (!crust.load(directory + "/crust.mesh", &m_error) || !landLow.load(directory + "/land_i.mesh", &m_error) ||
        !landHigh.load(directory + "/land_h.mesh", &m_error) || !lakes.load(directory + "/lakes.mesh", &m_error) ||
        !coastLow.load(directory + "/coast_i.lines", &m_error) || !coastHigh.load(directory + "/coast_h.lines", &m_error) ||
        !boundaries.load(directory + "/boundaries.bin", &m_error))
        return false;

    QFile reliefFile(directory + "/relief.i16");
    if (!reliefFile.open(QIODevice::ReadOnly) || reliefFile.size() != qint64(reliefWidth) * reliefHeight * 2) {
        m_error = QCoreApplication::translate("GeoData", "Cannot read %1").arg(reliefFile.fileName());
        return false;
    }
    relief.resize(size_t(reliefWidth) * reliefHeight);
    reliefFile.read(reinterpret_cast<char *>(relief.data()), reliefFile.size());

    QFile lr04(directory + "/lr04.json");
    if (lr04.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(lr04.readAll()).object();
        for (const auto &v : o.value("age_ma").toArray())
            lr04Age.push_back(v.toDouble());
        for (const auto &v : o.value("d18o").toArray())
            lr04D18O.push_back(v.toDouble());
    }
    return true;
}
