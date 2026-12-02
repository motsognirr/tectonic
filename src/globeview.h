#pragma once

#include <QMatrix4x4>
#include <QPointF>
#include <QQuickFramebufferObject>
#include <QVector3D>

class GeoData;
class Climate;

// The globe: a Qt Quick item drawn with OpenGL. It reconstructs the Earth at
// `time` (millions of years ago), and owns the camera: drag to turn the
// globe, scroll to zoom towards the pointer.
class GlobeView : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(double time READ time WRITE setTime NOTIFY timeChanged)
    Q_PROPERTY(bool showBoundaries MEMBER m_showBoundaries NOTIFY layersChanged)
    Q_PROPERTY(bool showCoastlines MEMBER m_showCoastlines NOTIFY layersChanged)
    Q_PROPERTY(bool showGrid MEMBER m_showGrid NOTIFY layersChanged)
    Q_PROPERTY(bool showIce MEMBER m_showIce NOTIFY layersChanged)
    Q_PROPERTY(bool showSeaLevel MEMBER m_showSeaLevel NOTIFY layersChanged)
    Q_PROPERTY(bool showRelief MEMBER m_showRelief NOTIFY layersChanged)
    Q_PROPERTY(double altitudeKm READ altitudeKm NOTIFY cameraChanged)
    Q_PROPERTY(QString pointerText READ pointerText NOTIFY pointerChanged)

public:
    explicit GlobeView(QQuickItem *parent = nullptr);

    // The data and climate model every globe draws from; set before QML loads.
    static void setSources(const GeoData *data, const Climate *climate);
    static const GeoData *data();
    static const Climate *climate();

    Renderer *createRenderer() const override;

    double time() const { return m_time; }
    void setTime(double time);
    double altitudeKm() const { return m_camera.altitude * 6371.0; }
    QString pointerText() const { return m_pointerText; }

    Q_INVOKABLE void resetView();
    Q_INVOKABLE void zoomBy(double factor);
    Q_INVOKABLE void pan(double dx, double dy);
    Q_INVOKABLE void lookAt(double lat, double lon, double altitudeKm);

    struct Camera {
        double lat = 25, lon = 15, altitude = 2.2;
        QVector3D position() const;
        QMatrix4x4 viewProjection(double aspect) const;
    };
    Camera camera() const { return m_camera; }
    bool showBoundaries() const { return m_showBoundaries; }
    bool showCoastlines() const { return m_showCoastlines; }
    bool showGrid() const { return m_showGrid; }
    bool showIce() const { return m_showIce; }
    bool showSeaLevel() const { return m_showSeaLevel; }
    bool showRelief() const { return m_showRelief; }

signals:
    void timeChanged();
    void layersChanged();
    void cameraChanged();
    void pointerChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;

private:
    bool hit(QPointF pos, QVector3D *out) const;
    void turnCamera(const QVector3D &from, const QVector3D &to);
    void zoomAt(QPointF pos, double factor);
    void updatePointer(QPointF pos);
    void setDirection(const QVector3D &dir);

    double m_time = 0;
    Camera m_camera;
    bool m_showBoundaries = true, m_showCoastlines = true, m_showGrid = false;
    bool m_showIce = true, m_showSeaLevel = true, m_showRelief = true;
    bool m_dragging = false;
    QVector3D m_grab;
    QPointF m_lastPos;
    QString m_pointerText;
};
