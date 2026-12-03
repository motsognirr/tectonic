// tectonic — the Earth's plates, ice ages and coastlines from 4.4 billion years ago to today.

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "climate.h"
#include "geodata.h"
#include "globeview.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // The globe is drawn with OpenGL 3.3 (geometry shaders, multi-draw), so
    // Qt Quick must render through OpenGL too.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication app(argc, argv);
    app.setApplicationName("tectonic");
    app.setOrganizationName("tectonic");
    app.setApplicationVersion("0.1.0");

    // Matches the window to tectonic.desktop, so the compositor (Wayland
    // app_id) and the launcher pick up the installed icon.
    app.setDesktopFileName("tectonic");
    app.setWindowIcon(QIcon::fromTheme("tectonic"));

    QQuickStyle::setStyle("Material");

    // `tectonic --screenshot out.png --time 250` renders one frame and exits,
    // for README images and for checking the rendering without a desktop.
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"screenshot", "Render the window to <file> and quit.", "file"});
    parser.addOption({"time", "Start at <ma> million years ago.", "ma"});
    parser.addOption({"view", "Look at <lat,lon,altitude-km>.", "view"});
    parser.addOption({"size", "Window size <width>x<height>.", "size"});
    parser.addOption({"language", "Interface language code, e.g. sv or en.", "code"});
    parser.addOption({"play", "Start playing at once."});
    parser.process(app);

    // One-off renders (screenshots, benchmarks) start from the default layers,
    // timeline and language, and leave the user's saved settings alone: they
    // read and write a throwaway settings directory.
    const bool oneOff = parser.isSet("screenshot") || qEnvironmentVariableIsSet("TECTONIC_BENCH");
    QTemporaryDir oneOffSettings;
    if (oneOff)
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, oneOffSettings.path());

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the language changes.
    Translator translator;
    app.installTranslator(&translator);

    GeoData data;
    QString dataError;
    if (!data.load(GeoData::findDirectory()))
        dataError = data.error();
    Climate climate;
    climate.setLr04(data.lr04Age, data.lr04D18O);
    GlobeView::setSources(dataError.isEmpty() ? &data : nullptr, &climate);
    qmlRegisterType<GlobeView>("Tectonic", 1, 0, "Globe");

    Theme theme(qEnvironmentVariable("TECTONIC_THEME_DIR"));
    Backend backend(dataError.isEmpty() ? &data : nullptr, &climate, dataError);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    if (parser.isSet("language"))
        translator.setLanguageOverride(parser.value("language"));
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (parser.isSet("language"))
        translator.setLanguageOverride(parser.value("language"));
    if (parser.isSet("time"))
        backend.setTime(parser.value("time").toDouble());
    if (window && parser.isSet("size")) {
        const QStringList wh = parser.value("size").split('x');
        if (wh.size() == 2)
            window->resize(wh[0].toInt(), wh[1].toInt());
    }
    if (window && parser.isSet("view")) {
        const QStringList v = parser.value("view").split(',');
        if (auto *globe = window->findChild<GlobeView *>(); globe && v.size() == 3)
            globe->lookAt(v[0].toDouble(), v[1].toDouble(), v[2].toDouble());
    }
    // TECTONIC_BENCH=1: time 30 full renders while scrubbing, then quit.
    if (window && qEnvironmentVariableIsSet("TECTONIC_BENCH")) {
        QTimer::singleShot(1500, &app, [window, &backend] {
            QElapsedTimer clock;
            clock.start();
            for (int i = 0; i < 30; ++i) {
                backend.setTime(300 - i * 3.0);
                window->grabWindow();
            }
            qInfo("tectonic: %.1f ms per frame", clock.elapsed() / 30.0);
            QCoreApplication::exit(0);
        });
    }
    if (parser.isSet("play"))
        backend.setPlaying(true);
    if (window && parser.isSet("screenshot")) {
        const QString path = parser.value("screenshot");
        QTimer::singleShot(1500, &app, [window, path] {
            const bool ok = window->grabWindow().save(path);
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }

    return app.exec();
}
