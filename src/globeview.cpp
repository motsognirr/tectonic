#include "globeview.h"

#include "climate.h"
#include "geodata.h"

#include <QFile>
#include <QHash>
#include <QMatrix4x4>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLFunctions_3_3_Core>
#include <QQuickWindow>
#include <QtMath>
#include <cmath>

namespace {

const GeoData *g_data = nullptr;
const Climate *g_climate = nullptr;

constexpr double kFovY = 35.0;
constexpr double kMinAltitude = 0.0004;  // about 2.5 km
constexpr double kMaxAltitude = 6.0;
constexpr float kNoBegin = 1.0e7f;  // lines that always exist

double smoothstep(double e0, double e1, double x) {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

QVector3D unit(double latDeg, double lonDeg) {
    const double la = qDegreesToRadians(latDeg), lo = qDegreesToRadians(lonDeg);
    return QVector3D(float(std::cos(la) * std::cos(lo)), float(std::cos(la) * std::sin(lo)), float(std::sin(la)));
}

QQuaternion rotationBetween(const QVector3D &from, const QVector3D &to) {
    return QQuaternion::rotationTo(from.normalized(), to.normalized());
}

}  // namespace

// ------------------------------------------------------------------ camera

QVector3D GlobeView::Camera::position() const {
    return unit(lat, lon) * float(1.0 + altitude);
}

QMatrix4x4 GlobeView::Camera::viewProjection(double aspect) const {
    QMatrix4x4 projection;
    const double distance = 1.0 + altitude;
    projection.perspective(float(kFovY), float(aspect), float(std::max(altitude * 0.25, 1e-6)), float(distance + 1.5));
    QMatrix4x4 view;
    view.lookAt(position(), QVector3D(0, 0, 0), QVector3D(0, 0, 1));
    return projection * view;
}

// ------------------------------------------------------------------ renderer

class GlobeRenderer : public QQuickFramebufferObject::Renderer, protected QOpenGLFunctions_3_3_Core {
public:
    GlobeRenderer() = default;
    ~GlobeRenderer() override;

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        QOpenGLFramebufferObjectFormat format;
        format.setSamples(4);
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject *item) override {
        auto *view = static_cast<GlobeView *>(item);
        m_time = view->time();
        m_camera = view->camera();
        m_boundaries = view->showBoundaries();
        m_coastlines = view->showCoastlines();
        m_grid = view->showGrid();
        m_ice = view->showIce();
        m_seaLevelOn = view->showSeaLevel();
        m_relief = view->showRelief();
        m_dpr = item->window() ? item->window()->effectiveDevicePixelRatio() : 1.0;
    }

    void render() override;

private:
    struct GpuMesh {
        GLuint vao = 0, vbo = 0, ibo = 0;
        const Mesh *mesh = nullptr;
        GLsizei indexCount = 0;
    };
    struct GpuLines {
        GLuint vao = 0, vbo = 0, ibo = 0;
        GLsizei count = 0;
    };

    bool initialize();
    GLuint program(const QStringList &stages);
    void setupVertexLayout();
    GpuMesh upload(const Mesh &mesh);
    GpuLines upload(const std::vector<float> &vertices, const std::vector<quint32> &indices, GpuLines lines);
    GpuLines upload(const std::vector<float> &vertices, const std::vector<quint32> &indices) { return upload(vertices, indices, GpuLines()); }
    void drawMesh(const GpuMesh &mesh, const QVector3D &camDir, double footprint);
    void rebuildBoundaries(const std::vector<Boundaries::Strip> *strips, double toothSize);
    void setCommonUniforms(GLuint prog);
    GLint loc(GLuint prog, const char *name);

    bool m_ready = false, m_failed = false;
    GLuint m_globeProgram = 0, m_surfaceProgram = 0, m_lineProgram = 0, m_flatProgram = 0;
    GLuint m_emptyVao = 0, m_rotationTexture = 0, m_reliefTexture = 0;
    GpuMesh m_crust, m_landLow, m_landHigh, m_lakes;
    GpuLines m_coastLow, m_coastHigh, m_gridLines, m_boundaryLines, m_teeth;
    const void *m_boundarySnapshot = nullptr;
    double m_toothSize = 0;
    QHash<QPair<GLuint, QByteArray>, GLint> m_locations;

    // State copied from the item.
    double m_time = 0;
    GlobeView::Camera m_camera;
    bool m_boundaries = true, m_coastlines = true, m_grid = false, m_ice = true, m_seaLevelOn = true, m_relief = true;
    double m_dpr = 1;

    // Per-frame values.
    std::vector<QQuaternion> m_rotations;
    QMatrix4x4 m_viewProj;
    QVector3D m_camPos, m_light;
    QSize m_size;
    IceState m_iceState;
};

GlobeRenderer::~GlobeRenderer() {
    if (!m_ready)
        return;
    for (GpuMesh *m : {&m_crust, &m_landLow, &m_landHigh, &m_lakes}) {
        glDeleteVertexArrays(1, &m->vao);
        glDeleteBuffers(1, &m->vbo);
        glDeleteBuffers(1, &m->ibo);
    }
    for (GpuLines *l : {&m_coastLow, &m_coastHigh, &m_gridLines, &m_boundaryLines, &m_teeth}) {
        glDeleteVertexArrays(1, &l->vao);
        glDeleteBuffers(1, &l->vbo);
        glDeleteBuffers(1, &l->ibo);
    }
    glDeleteTextures(1, &m_rotationTexture);
    glDeleteTextures(1, &m_reliefTexture);
    glDeleteVertexArrays(1, &m_emptyVao);
    for (GLuint p : {m_globeProgram, m_surfaceProgram, m_lineProgram, m_flatProgram})
        glDeleteProgram(p);
}

GLint GlobeRenderer::loc(GLuint prog, const char *name) {
    const auto key = qMakePair(prog, QByteArray(name));
    auto it = m_locations.find(key);
    if (it == m_locations.end())
        it = m_locations.insert(key, glGetUniformLocation(prog, name));
    return it.value();
}

GLuint GlobeRenderer::program(const QStringList &stages) {
    QFile commonFile(":/shaders/common.glsl");
    if (!commonFile.open(QIODevice::ReadOnly))
        m_failed = true;
    const QByteArray common = commonFile.readAll();
    const GLuint prog = glCreateProgram();
    for (const QString &stage : stages) {
        QFile file(":/shaders/" + stage);
        if (!file.open(QIODevice::ReadOnly))
            m_failed = true;
        const GLenum type = stage.endsWith(".vert") ? GL_VERTEX_SHADER
                          : stage.endsWith(".geom") ? GL_GEOMETRY_SHADER : GL_FRAGMENT_SHADER;
        QByteArray source = "#version 330 core\n";
        if (type == GL_FRAGMENT_SHADER)
            source += "#define FRAGMENT\n";
        if (type != GL_GEOMETRY_SHADER)
            source += common;
        source += file.readAll();
        const GLuint shader = glCreateShader(type);
        const char *text = source.constData();
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[4096];
            glGetShaderInfoLog(shader, sizeof log, nullptr, log);
            qWarning("tectonic: %s failed to compile:\n%s", qPrintable(stage), log);
            m_failed = true;
        }
        glAttachShader(prog, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(prog, sizeof log, nullptr, log);
        qWarning("tectonic: %s failed to link:\n%s", qPrintable(stages.join(", ")), log);
        m_failed = true;
    }
    return prog;
}

void GlobeRenderer::setupVertexLayout() {
    const GLsizei stride = 6 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    for (int i = 1; i <= 3; ++i) {
        glEnableVertexAttribArray(GLuint(i));
        glVertexAttribPointer(GLuint(i), 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(size_t(2 + i) * sizeof(float)));
    }
}

GlobeRenderer::GpuMesh GlobeRenderer::upload(const Mesh &mesh) {
    GpuMesh g;
    g.mesh = &mesh;
    g.indexCount = GLsizei(mesh.indices.size());
    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(mesh.vertices.size() * sizeof(float)), mesh.vertices.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &g.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(mesh.indices.size() * sizeof(quint32)), mesh.indices.data(), GL_STATIC_DRAW);
    setupVertexLayout();
    glBindVertexArray(0);
    return g;
}

GlobeRenderer::GpuLines GlobeRenderer::upload(const std::vector<float> &vertices, const std::vector<quint32> &indices, GpuLines g) {
    if (!g.vao) {
        glGenVertexArrays(1, &g.vao);
        glGenBuffers(1, &g.vbo);
        glGenBuffers(1, &g.ibo);
    }
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertices.size() * sizeof(float)), vertices.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(quint32)), indices.data(), GL_DYNAMIC_DRAW);
    setupVertexLayout();
    glBindVertexArray(0);
    g.count = GLsizei(indices.size());
    return g;
}

bool GlobeRenderer::initialize() {
    initializeOpenGLFunctions();
    const GeoData *data = g_data;
    if (!data)
        return false;

    m_globeProgram = program({"globe.vert", "globe.frag"});
    m_surfaceProgram = program({"surface.vert", "surface.frag"});
    m_lineProgram = program({"line.vert", "line.geom", "line.frag"});
    m_flatProgram = program({"flat.vert", "line.frag"});
    glGenVertexArrays(1, &m_emptyVao);

    m_crust = upload(data->crust);
    m_landLow = upload(data->landLow);
    m_landHigh = upload(data->landHigh);
    m_lakes = upload(data->lakes);
    m_coastLow = upload(data->coastLow.vertices, data->coastLow.indices);
    m_coastHigh = upload(data->coastHigh.vertices, data->coastHigh.indices);

    // A paleo-latitude/longitude graticule every 30 degrees, equator marked.
    std::vector<float> v;
    std::vector<quint32> idx;
    auto addLine = [&](auto point, int steps, float kind) {
        const quint32 base = quint32(v.size() / 6);
        for (int i = 0; i <= steps; ++i) {
            const QVector3D p = point(double(i) / steps);
            v.insert(v.end(), {p.x(), p.y(), p.z(), -1.0f, kNoBegin, kind});
            if (i > 0)
                idx.insert(idx.end(), {base + quint32(i) - 1, base + quint32(i)});
        }
    };
    for (int lat = -60; lat <= 60; lat += 30)
        addLine([&](double f) { return unit(lat, -180 + 360 * f); }, 360, lat == 0 ? 6.0f : 5.0f);
    for (int lon = -180; lon < 180; lon += 30)
        addLine([&](double f) { return unit(-90 + 180 * f, lon); }, 180, 5.0f);
    m_gridLines = upload(v, idx);

    glGenTextures(1, &m_rotationTexture);
    glBindTexture(GL_TEXTURE_2D, m_rotationTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, std::max(1, data->rotations.plateCount()), 1, 0, GL_RGBA, GL_FLOAT, nullptr);

    // Present-day relief, halved until it fits the GPU's texture size limit.
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    int w = data->reliefWidth, h = data->reliefHeight;
    std::vector<qint16> reduced;
    const qint16 *pixels = data->relief.data();
    while (w > maxSize) {
        std::vector<qint16> half(size_t(w / 2) * (h / 2));
        for (int y = 0; y < h / 2; ++y)
            for (int x = 0; x < w / 2; ++x)
                half[size_t(y) * (w / 2) + x] = qint16((pixels[size_t(2 * y) * w + 2 * x] + pixels[size_t(2 * y) * w + 2 * x + 1] +
                                                       pixels[size_t(2 * y + 1) * w + 2 * x] + pixels[size_t(2 * y + 1) * w + 2 * x + 1]) / 4);
        reduced.swap(half);
        pixels = reduced.data();
        w /= 2;
        h /= 2;
    }
    glGenTextures(1, &m_reliefTexture);
    glBindTexture(GL_TEXTURE_2D, m_reliefTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16_SNORM, w, h, 0, GL_RED, GL_SHORT, pixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return !m_failed;
}

void GlobeRenderer::rebuildBoundaries(const std::vector<Boundaries::Strip> *strips, double toothSize) {
    std::vector<float> v, tv;
    std::vector<quint32> idx, tidx;
    if (strips) {
        for (const auto &strip : *strips) {
            const float kind = strip.kind == 0 ? 4.0f : float(strip.kind);
            const quint32 base = quint32(v.size() / 6);
            for (size_t i = 0; i < strip.points.size(); ++i) {
                const QVector3D &p = strip.points[i];
                v.insert(v.end(), {p.x(), p.y(), p.z(), -1.0f, kNoBegin, kind});
                if (i > 0)
                    idx.insert(idx.end(), {base + quint32(i) - 1, base + quint32(i)});
            }
            if (strip.kind != 2 || strip.polarity == 0)
                continue;
            // Teeth on the overriding plate's side, spaced along the trench.
            const float side = strip.polarity == 1 ? 1.0f : -1.0f;
            const double spacing = toothSize * 2.6;
            double carried = spacing * 0.5;
            for (size_t i = 1; i < strip.points.size(); ++i) {
                const QVector3D a = strip.points[i - 1], b = strip.points[i];
                const double length = std::acos(std::clamp(double(QVector3D::dotProduct(a, b)), -1.0, 1.0));
                if (length <= 0)
                    continue;
                for (double s = carried; s < length; s += spacing) {
                    const float f = float(s / length);
                    const QVector3D p = (a * (1 - f) + b * f).normalized();
                    const QVector3D tangent = (b - a).normalized();
                    const QVector3D left = QVector3D::crossProduct(p, tangent).normalized() * side;
                    const float hw = float(toothSize * 0.45), height = float(toothSize);
                    const QVector3D corners[3] = {(p + tangent * hw).normalized(), (p - tangent * hw).normalized(),
                                                  (p + left * height).normalized()};
                    const quint32 base2 = quint32(tv.size() / 6);
                    for (const auto &c : corners)
                        tv.insert(tv.end(), {c.x(), c.y(), c.z(), -1.0f, kNoBegin, 2.0f});
                    tidx.insert(tidx.end(), {base2, base2 + 1, base2 + 2});
                    carried = s + spacing - length;
                }
                if (carried >= length)
                    carried -= length;
            }
        }
    }
    m_boundaryLines = upload(v, idx, m_boundaryLines);
    m_teeth = upload(tv, tidx, m_teeth);
}

void GlobeRenderer::setCommonUniforms(GLuint prog) {
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_rotationTexture);
    glUniform1i(loc(prog, "uRotations"), 0);
    glUniform1f(loc(prog, "uTime"), float(m_time));
    const IceState &s = m_iceState;
    glUniform4f(loc(prog, "uIceLimits"), float(s.landLimitNorth), float(s.landLimitSouth), float(s.seaLimitNorth), float(s.seaLimitSouth));
    glUniform1f(loc(prog, "uIceOn"), m_ice ? 1.0f : 0.0f);
    glUniform3f(loc(prog, "uLight"), m_light.x(), m_light.y(), m_light.z());
    glUniform1f(loc(prog, "uVegetation"), float(smoothstep(470, 370, m_time)));
    glUniformMatrix4fv(loc(prog, "uViewProj"), 1, GL_FALSE, m_viewProj.constData());
    glUniform3f(loc(prog, "uCamPos"), m_camPos.x(), m_camPos.y(), m_camPos.z());
    glUniform1f(loc(prog, "uLift"), 1.0f);

    // Quaternary ice sheets: ellipses that ride their plates and grow with
    // global ice volume.
    std::vector<float> c, e, n;
    int count = 0;
    if (g_data && s.sheetPresence > 0) {
        const double index = s.sheetIndex;
        for (const IceSheet &sheet : g_data->iceSheets) {
            double a, b;
            if (index >= 0) {
                // Each sheet starts growing at its own ice volume: the
                // Laurentide early, the British-Irish only near the maximum.
                const double f = std::pow(std::clamp((index - sheet.onset) / (1.0 - sheet.onset), 0.0, 1.0), 0.75);
                a = sheet.aNow + (sheet.aLgm - sheet.aNow) * f;
                b = sheet.bNow + (sheet.bLgm - sheet.bNow) * f;
            } else {
                const double f = std::max(0.0, 1.0 + index * 1.6);
                a = sheet.aNow * f;
                b = sheet.bNow * f;
            }
            a *= s.sheetPresence;
            b *= s.sheetPresence;
            if (a < 0.05 || b < 0.05 || count >= 16)
                continue;
            const QQuaternion q = sheet.plate < int(m_rotations.size()) ? m_rotations[size_t(sheet.plate)] : QQuaternion();
            const QVector3D cc = q.rotatedVector(sheet.center), ee = q.rotatedVector(sheet.east), nn = q.rotatedVector(sheet.north);
            c.insert(c.end(), {cc.x(), cc.y(), cc.z(), float(qDegreesToRadians(a))});
            e.insert(e.end(), {ee.x(), ee.y(), ee.z(), float(qDegreesToRadians(b))});
            n.insert(n.end(), {nn.x(), nn.y(), nn.z(), 0.0f});
            ++count;
        }
    }
    glUniform1i(loc(prog, "uSheetCount"), count);
    if (count) {
        glUniform4fv(loc(prog, "uSheetC"), count, c.data());
        glUniform4fv(loc(prog, "uSheetE"), count, e.data());
        glUniform4fv(loc(prog, "uSheetN"), count, n.data());
    }
}

void GlobeRenderer::drawMesh(const GpuMesh &mesh, const QVector3D &camDir, double footprint) {
    static thread_local std::vector<GLsizei> counts;
    static thread_local std::vector<const void *> offsets;
    counts.clear();
    offsets.clear();
    quint32 end = 0;
    for (const Mesh::Chunk &chunk : mesh.mesh->chunks) {
        const QVector3D center = chunk.plate < m_rotations.size() ? m_rotations[chunk.plate].rotatedVector(chunk.center) : chunk.center;
        const double angle = std::acos(std::clamp(double(QVector3D::dotProduct(center, camDir)), -1.0, 1.0));
        if (angle - chunk.radius > footprint)
            continue;
        if (!counts.empty() && end == chunk.first) {
            counts.back() += GLsizei(chunk.count);  // merge neighbours into one range
        } else {
            counts.push_back(GLsizei(chunk.count));
            offsets.push_back(reinterpret_cast<const void *>(size_t(chunk.first) * sizeof(quint32)));
        }
        end = chunk.first + chunk.count;
    }
    if (counts.empty())
        return;
    glBindVertexArray(mesh.vao);
    glMultiDrawElements(GL_TRIANGLES, counts.data(), GL_UNSIGNED_INT, offsets.data(), GLsizei(counts.size()));
}

void GlobeRenderer::render() {
    if (!m_ready && !m_failed)
        m_ready = initialize();
    glClearColor(0.03f, 0.035f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!m_ready || !g_data)
        return;

    const GeoData &data = *g_data;
    m_size = framebufferObject()->size();
    const double aspect = double(m_size.width()) / std::max(1, m_size.height());
    m_viewProj = m_camera.viewProjection(aspect);
    m_camPos = m_camera.position();
    const QVector3D camDir = m_camPos.normalized();
    const QVector3D east = QVector3D::crossProduct(QVector3D(0, 0, 1), camDir).normalized();
    const QVector3D up = QVector3D::crossProduct(camDir, east);
    m_light = (camDir * 1.0f + up * 0.55f - east * 0.6f).normalized();
    m_iceState = g_climate ? g_climate->at(m_time) : IceState();

    // Plate rotations for this moment, one texel per plate.
    const int plates = data.rotations.plateCount();
    m_rotations.resize(size_t(plates));
    std::vector<float> texels(size_t(plates) * 4);
    for (int i = 0; i < plates; ++i) {
        const QQuaternion q = data.rotations.at(i, m_time);
        m_rotations[size_t(i)] = q;
        texels[size_t(i) * 4 + 0] = q.scalar();
        texels[size_t(i) * 4 + 1] = q.x();
        texels[size_t(i) * 4 + 2] = q.y();
        texels[size_t(i) * 4 + 3] = q.z();
    }
    glBindTexture(GL_TEXTURE_2D, m_rotationTexture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, plates, 1, GL_RGBA, GL_FLOAT, texels.data());

    // How much of the sphere can be seen: up to the horizon, or less when
    // zoomed in so close that the view cone fits inside it.
    const double distance = 1.0 + m_camera.altitude;
    const double horizon = std::acos(1.0 / distance);
    const double halfDiagonal = std::atan(std::tan(qDegreesToRadians(kFovY / 2)) * std::sqrt(1 + aspect * aspect));
    double footprint = horizon;
    if (distance * std::sin(halfDiagonal) < 1.0)
        footprint = std::min(horizon, std::asin(distance * std::sin(halfDiagonal)) - halfDiagonal);
    footprint += 0.03;

    const double start = data.modelStart;
    const double deep = smoothstep(start, start + 120, m_time);
    const double archean = smoothstep(2300, 2500, m_time);

    glViewport(0, 0, m_size.width(), m_size.height());
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // Ocean and atmosphere.
    setCommonUniforms(m_globeProgram);
    glUniformMatrix4fv(loc(m_globeProgram, "uInvViewProj"), 1, GL_FALSE, m_viewProj.inverted().constData());
    const QVector3D ocean = QVector3D(0.055f, 0.17f, 0.33f) * float(1 - archean) + QVector3D(0.06f, 0.21f, 0.22f) * float(archean);
    const QVector3D air = QVector3D(0.42f, 0.62f, 1.0f) * float(1 - 0.8 * archean) + QVector3D(0.95f, 0.6f, 0.32f) * float(0.8 * archean);
    glUniform3f(loc(m_globeProgram, "uOceanColor"), ocean.x(), ocean.y(), ocean.z());
    glUniform3f(loc(m_globeProgram, "uAirColor"), air.x(), air.y(), air.z());
    glUniform1f(loc(m_globeProgram, "uHadean"), float(smoothstep(3850, 4150, m_time)));
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Crust, land and lakes: back-face culling hides the far side.
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    setCommonUniforms(m_surfaceProgram);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_reliefTexture);
    glUniform1i(loc(m_surfaceProgram, "uRelief"), 1);
    glUniform2f(loc(m_surfaceProgram, "uReliefSize"), float(data.reliefWidth), float(data.reliefHeight));
    glUniform1f(loc(m_surfaceProgram, "uReliefMetres"), 32767.0f * data.reliefScale);
    const double reliefWeight = m_relief ? 1.0 - 0.6 * smoothstep(150, 900, m_time) : 0.0;
    glUniform1f(loc(m_surfaceProgram, "uReliefWeight"), float(reliefWeight));
    glUniform1f(loc(m_surfaceProgram, "uSeaLevel"), float(m_iceState.seaLevel));
    glUniform1f(loc(m_surfaceProgram, "uSeaLevelOn"), m_seaLevelOn ? 1.0f : 0.0f);
    glUniform1f(loc(m_surfaceProgram, "uDeepTime"), float(deep));
    glUniform1f(loc(m_surfaceProgram, "uExaggeration"), float(std::clamp(2.5 + 9.0 * std::sqrt(m_camera.altitude), 2.5, 20.0)));

    glUniform1i(loc(m_surfaceProgram, "uMode"), 0);
    glUniform1f(loc(m_surfaceProgram, "uLayerAlpha"), 1.0f);
    drawMesh(m_crust, camDir, footprint);

    const bool detailed = m_camera.altitude < 0.35;
    glUniform1i(loc(m_surfaceProgram, "uMode"), 1);
    glUniform1f(loc(m_surfaceProgram, "uLayerAlpha"), float(1 - deep));
    if (deep < 1)
        drawMesh(detailed ? m_landHigh : m_landLow, camDir, footprint);

    const double lakeAlpha = 1 - smoothstep(1.0, 3.0, m_time);
    if (lakeAlpha > 0) {
        glUniform1i(loc(m_surfaceProgram, "uMode"), 2);
        glUniform1f(loc(m_surfaceProgram, "uLayerAlpha"), float(lakeAlpha));
        drawMesh(m_lakes, camDir, footprint);
    }
    glDisable(GL_CULL_FACE);

    // Lines.
    const float px = float(m_dpr);
    const float widths[8] = {1.0f * px, 2.4f * px, 2.6f * px, 1.9f * px, 1.4f * px, 1.0f * px, 1.5f * px, 1.0f * px};
    const float colors[32] = {
        0.06f, 0.09f, 0.10f, 0.55f,  // coast
        1.00f, 0.36f, 0.24f, 0.95f,  // ridge
        0.42f, 0.62f, 1.00f, 0.95f,  // subduction
        0.35f, 0.92f, 0.50f, 0.90f,  // transform
        0.92f, 0.90f, 0.85f, 0.55f,  // other boundary
        1.00f, 1.00f, 1.00f, 0.13f,  // graticule
        1.00f, 0.86f, 0.45f, 0.35f,  // equator
        1.00f, 1.00f, 1.00f, 1.00f,
    };
    setCommonUniforms(m_lineProgram);
    glUniform2f(loc(m_lineProgram, "uViewport"), float(m_size.width()), float(m_size.height()));
    glUniform1fv(loc(m_lineProgram, "uWidths"), 8, widths);
    glUniform4fv(loc(m_lineProgram, "uColors"), 8, colors);

    if (m_coastlines && deep < 1) {
        const double alpha = smoothstep(1.4, 0.25, m_camera.altitude) * (1 - deep);
        if (alpha > 0) {
            glUniform1f(loc(m_lineProgram, "uAlpha"), float(alpha));
            const GpuLines &coast = detailed ? m_coastHigh : m_coastLow;
            glBindVertexArray(coast.vao);
            glDrawElements(GL_LINES, coast.count, GL_UNSIGNED_INT, nullptr);
        }
    }
    if (m_grid) {
        glUniform1f(loc(m_lineProgram, "uAlpha"), 1.0f);
        glBindVertexArray(m_gridLines.vao);
        glDrawElements(GL_LINES, m_gridLines.count, GL_UNSIGNED_INT, nullptr);
    }
    if (m_boundaries && m_time <= start) {
        const auto *snapshot = data.boundaries.at(m_time);
        const double toothSize = std::exp2(std::round(std::log2(std::clamp(m_camera.altitude * 0.011, 0.0002, 0.012)) * 2) / 2);
        if (snapshot != m_boundarySnapshot || toothSize != m_toothSize) {
            rebuildBoundaries(snapshot, toothSize);
            m_boundarySnapshot = snapshot;
            m_toothSize = toothSize;
        }
        glUniform1f(loc(m_lineProgram, "uAlpha"), 1.0f);
        glBindVertexArray(m_boundaryLines.vao);
        glDrawElements(GL_LINES, m_boundaryLines.count, GL_UNSIGNED_INT, nullptr);

        setCommonUniforms(m_flatProgram);
        glUniform4fv(loc(m_flatProgram, "uColors"), 8, colors);
        glUniform1f(loc(m_flatProgram, "uAlpha"), 1.0f);
        glBindVertexArray(m_teeth.vao);
        glDrawElements(GL_TRIANGLES, m_teeth.count, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
}

// ------------------------------------------------------------------ item

GlobeView::GlobeView(QQuickItem *parent) : QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    connect(this, &GlobeView::layersChanged, this, &QQuickItem::update);
}

void GlobeView::setSources(const GeoData *data, const Climate *climate) {
    g_data = data;
    g_climate = climate;
}

const GeoData *GlobeView::data() { return g_data; }
const Climate *GlobeView::climate() { return g_climate; }

QQuickFramebufferObject::Renderer *GlobeView::createRenderer() const {
    return new GlobeRenderer();
}

void GlobeView::setTime(double time) {
    time = std::clamp(time, 0.0, 4567.0);
    if (time == m_time)
        return;
    m_time = time;
    emit timeChanged();
    updatePointer(m_lastPos);
    update();
}

void GlobeView::setDirection(const QVector3D &dir) {
    const QVector3D d = dir.normalized();
    m_camera.lat = std::clamp(qRadiansToDegrees(std::asin(std::clamp(double(d.z()), -1.0, 1.0))), -89.0, 89.0);
    m_camera.lon = qRadiansToDegrees(std::atan2(double(d.y()), double(d.x())));
    emit cameraChanged();
    update();
}

void GlobeView::resetView() {
    m_camera = Camera();
    emit cameraChanged();
    update();
}

void GlobeView::lookAt(double lat, double lon, double altitudeKm) {
    m_camera.lat = std::clamp(lat, -89.0, 89.0);
    m_camera.lon = lon;
    m_camera.altitude = std::clamp(altitudeKm / 6371.0, kMinAltitude, kMaxAltitude);
    emit cameraChanged();
    update();
}

void GlobeView::zoomBy(double factor) {
    zoomAt(QPointF(width() / 2, height() / 2), factor);
}

void GlobeView::pan(double dx, double dy) {
    // Turn by a fraction of the visible span, so panning feels the same at
    // every zoom level.
    const double step = std::min(30.0, qRadiansToDegrees(m_camera.altitude) * 0.35);
    const QVector3D dir = unit(m_camera.lat, m_camera.lon);
    const QVector3D east = QVector3D::crossProduct(QVector3D(0, 0, 1), dir).normalized();
    const QVector3D north = QVector3D::crossProduct(dir, east);
    const QVector3D target = (dir + (east * float(dx) + north * float(dy)) * float(qDegreesToRadians(step))).normalized();
    setDirection(target);
}

bool GlobeView::hit(QPointF pos, QVector3D *out) const {
    if (width() <= 0 || height() <= 0)
        return false;
    const QMatrix4x4 inv = m_camera.viewProjection(width() / height()).inverted();
    const float x = float(2 * pos.x() / width() - 1), y = float(1 - 2 * pos.y() / height());
    const QVector4D a4 = inv * QVector4D(x, y, -1, 1), b4 = inv * QVector4D(x, y, 1, 1);
    const QVector3D a = a4.toVector3DAffine(), b = b4.toVector3DAffine();
    const QVector3D origin = m_camera.position();
    const QVector3D dir = (b - a).normalized();
    const double bq = QVector3D::dotProduct(origin, dir);
    const double c = QVector3D::dotProduct(origin, origin) - 1;
    const double disc = bq * bq - c;
    if (disc < 0 || bq > 0)
        return false;
    *out = (origin + dir * float(-bq - std::sqrt(disc))).normalized();
    return true;
}

void GlobeView::turnCamera(const QVector3D &from, const QVector3D &to) {
    // Moving the camera by the rotation that takes `from` to `to` brings the
    // point now under the pointer (`from`) to where `to` was.
    const QQuaternion r = rotationBetween(from, to);
    setDirection(r.rotatedVector(unit(m_camera.lat, m_camera.lon)));
}

void GlobeView::zoomAt(QPointF pos, double factor) {
    QVector3D before, after;
    const bool hadHit = hit(pos, &before);
    m_camera.altitude = std::clamp(m_camera.altitude * factor, kMinAltitude, kMaxAltitude);
    if (hadHit && hit(pos, &after))
        turnCamera(after, before);
    emit cameraChanged();
    update();
}

void GlobeView::mousePressEvent(QMouseEvent *event) {
    m_dragging = hit(event->position(), &m_grab);
    m_lastPos = event->position();
    forceActiveFocus();
    event->accept();
}

void GlobeView::mouseMoveEvent(QMouseEvent *event) {
    QVector3D now;
    if (m_dragging && hit(event->position(), &now)) {
        turnCamera(now, m_grab);
    } else {
        // Off the globe: turn by the pointer's movement instead.
        const QPointF d = event->position() - m_lastPos;
        const double step = std::min(30.0, qRadiansToDegrees(m_camera.altitude) * 0.35);
        const double degreesPerPixel = qRadiansToDegrees(m_camera.altitude) * 0.9 / std::max(1.0, height());
        pan(-d.x() * degreesPerPixel / step, d.y() * degreesPerPixel / step);
    }
    m_lastPos = event->position();
    updatePointer(event->position());
    event->accept();
}

void GlobeView::mouseReleaseEvent(QMouseEvent *event) {
    m_dragging = false;
    event->accept();
}

void GlobeView::mouseDoubleClickEvent(QMouseEvent *event) {
    zoomAt(event->position(), event->button() == Qt::RightButton ? 2.0 : 0.5);
    event->accept();
}

void GlobeView::wheelEvent(QWheelEvent *event) {
    const double steps = event->angleDelta().y() / 120.0;
    zoomAt(event->position(), std::pow(0.85, steps));
    updatePointer(event->position());
    event->accept();
}

void GlobeView::hoverMoveEvent(QHoverEvent *event) {
    m_lastPos = event->position();
    updatePointer(event->position());
}

void GlobeView::updatePointer(QPointF pos) {
    QVector3D p;
    QString text;
    if (hit(pos, &p)) {
        const double lat = qRadiansToDegrees(std::asin(std::clamp(double(p.z()), -1.0, 1.0)));
        const double lon = qRadiansToDegrees(std::atan2(double(p.y()), double(p.x())));
        const QLocale locale;
        text = tr("Paleolatitude %1, paleolongitude %2")
                   .arg(locale.toString(std::abs(lat), 'f', 1) + "° " + (lat >= 0 ? tr("N") : tr("S")),
                        locale.toString(std::abs(lon), 'f', 1) + "° " + (lon >= 0 ? tr("E") : tr("W")));
    }
    if (text != m_pointerText) {
        m_pointerText = text;
        emit pointerChanged();
    }
}
