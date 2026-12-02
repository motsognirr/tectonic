#include <QDir>
#include <QFile>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>
#include <cmath>

#include "backend.h"
#include "climate.h"
#include "geodata.h"
#include "globeview.h"
#include "theme.h"
#include "timescale.h"
#include "translator.h"

class TectonicTests : public QObject {
    Q_OBJECT

private slots:
    void timescaleFindsUnits()
    {
        QCOMPARE(QString(Timescale::unitAt(2, 150)->name), QString("Jurassic"));
        QCOMPARE(QString(Timescale::unitAt(3, 0.005)->name), QString("Holocene"));
        QCOMPARE(QString(Timescale::unitAt(3, 0)->name), QString("Holocene"));
        QCOMPARE(QString(Timescale::unitAt(1, 70)->name), QString("Mesozoic"));
        QCOMPARE(QString(Timescale::unitAt(0, 4300)->name), QString("Hadean"));
        QVERIFY(Timescale::unitAt(1, 4300) == nullptr);  // the Hadean has no eras
    }

    void timescaleUnitsTileEachLevel()
    {
        // Within each level, units follow on without gaps or overlaps.
        for (int level = 0; level <= 3; ++level) {
            double previousEnd = -1;
            for (const auto &u : Timescale::units()) {
                if (u.level != level)
                    continue;
                QVERIFY2(u.start > u.end, u.name);
                if (previousEnd >= 0)
                    QVERIFY2(qFuzzyCompare(u.start, previousEnd), u.name);
                previousEnd = u.end;
            }
            QCOMPARE(previousEnd, 0.0);
        }
    }

    void eventsAreFewAndCurrent()
    {
        const auto events = Timescale::eventsAt(66.0, 0.1);
        QVERIFY(!events.empty());
        QVERIFY(events.size() <= 5);
        bool chicxulub = false;
        for (const auto *e : events)
            chicxulub |= QString(e->text).contains("Chicxulub");
        QVERIFY(chicxulub);
    }

    void snowballEarthFreezesEverything()
    {
        Climate climate;
        const IceState s = climate.at(690);
        QVERIFY(s.seaLimitNorth <= 0);
        QVERIFY(s.landLimitSouth <= 0);
        QVERIFY(climate.glaciationName(690).contains("Sturtian"));
    }

    void greenhouseHasNoIce()
    {
        Climate climate;
        const IceState s = climate.at(90);  // mid-Cretaceous
        QCOMPARE(s.landLimitNorth, 90.0);
        QCOMPARE(s.seaLimitSouth, 90.0);
        QVERIFY(s.seaLevel > 150);
        QVERIFY(climate.glaciationName(90).isEmpty());
    }

    void antarcticaFreezesAtTheEoceneOligoceneBoundary()
    {
        Climate climate;
        QCOMPARE(climate.at(36).landLimitSouth, 90.0);
        QVERIFY(climate.at(30).landLimitSouth < 70);
    }

    void lr04DrivesIceAndSeaLevel()
    {
        Climate climate;
        climate.setLr04({0.0, 0.021, 0.125, 5.32}, {3.23, 4.95, 3.1, 3.0});
        QVERIFY(std::abs(climate.at(0).seaLevel) < 0.5);
        QVERIFY(climate.at(0.021).seaLevel < -120);
        QVERIFY(climate.at(0.021).sheetIndex > 0.95);
        QVERIFY(climate.at(0.125).seaLevel > 0);  // the last interglacial was warmer
        QVERIFY(climate.glaciationName(0.021).contains("glacial"));
    }

    void rotationsInterpolateAndDriftBeyondTheModel()
    {
        // One plate turning 10 degrees about the z axis per sample.
        std::vector<float> data;
        for (int i = 0; i < 3; ++i) {
            const QQuaternion q = QQuaternion::fromAxisAndAngle(0, 0, 1, 10.0f * i);
            data.insert(data.end(), {q.scalar(), q.x(), q.y(), q.z()});
        }
        Rotations rotations;
        rotations.setSamples(1, 3, 1.0f, data);
        QCOMPARE(rotations.modelStart(), 2.0);
        const QVector3D p = rotations.at(0, 0.5).rotatedVector(QVector3D(1, 0, 0));
        QVERIFY(std::abs(qRadiansToDegrees(std::atan2(p.y(), p.x())) - 5.0) < 1e-3);
        // Hand-over to the schematic drift is continuous.
        const QVector3D a = rotations.at(0, 2.0).rotatedVector(QVector3D(1, 0, 0));
        const QVector3D b = rotations.at(0, 2.01).rotatedVector(QVector3D(1, 0, 0));
        QVERIFY((a - b).length() < 1e-3);
    }

    void timeIsFormattedForPeople()
    {
        QLocale::setDefault(QLocale::c());
        QCOMPARE(Backend::formatTime(0), QString("Today"));
        QCOMPARE(Backend::formatTime(0.021), QString("21000 years ago"));
        QCOMPARE(Backend::formatTime(66), QString("66.0 million years ago"));
        QCOMPARE(Backend::formatTime(4300), QString("4.3 billion years ago"));
        QCOMPARE(Backend::formatTime(2450), QString("2.45 billion years ago"));
    }

    void backendPlaysTowardsToday()
    {
        Climate climate;
        Backend backend(nullptr, &climate, {});
        backend.setTime(1.0);
        backend.setSpeed(100);
        backend.setPlaying(true);
        QTRY_COMPARE(backend.time(), 0.0);
        QVERIFY(!backend.playing());
    }

    void globeZoomsTowardsThePointer()
    {
        GlobeView globe;
        globe.setSize(QSizeF(800, 600));
        globe.lookAt(0, 0, 6371);
        const double before = globe.altitudeKm();
        QWheelEvent wheel(QPointF(600, 300), QPointF(600, 300), QPoint(), QPoint(0, 120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&globe, &wheel);
        QVERIFY(globe.altitudeKm() < before);
        // The camera turned towards the pointer, which was east of centre.
        QVERIFY(globe.camera().lon > 0.5);
        QVERIFY(std::abs(globe.camera().lat) < 0.5);
    }

    void globeDragsThePointUnderThePointer()
    {
        GlobeView globe;
        globe.setSize(QSizeF(800, 600));
        globe.lookAt(0, 0, 6371);
        QMouseEvent press(QEvent::MouseButtonPress, QPointF(400, 300), QPointF(400, 300), Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&globe, &press);
        QMouseEvent move(QEvent::MouseMove, QPointF(500, 300), QPointF(500, 300), Qt::NoButton, Qt::LeftButton,
                         Qt::NoModifier);
        QCoreApplication::sendEvent(&globe, &move);
        // Dragging right brings what was to the west into view.
        QVERIFY(globe.camera().lon < -1);
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFileAndOverride()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");
        write(dir.path() + "/sv.json", R"({"Save": "Spara"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        translator.setLanguageOverride("sv");
        QCOMPARE(translator.language(), QString("sv"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Spara"));
        translator.setLanguageOverride("");
        QCOMPARE(translator.language(), QString("pt-BR"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(TectonicTests)
#include "tectonic_tests.moc"
