QT += core gui qml quick quickcontrols2 opengl

CONFIG += c++17 release
TARGET = tectonic
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/climate.h \
    src/geodata.h \
    src/globeview.h \
    src/theme.h \
    src/timescale.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/climate.cpp \
    src/geodata.cpp \
    src/globeview.cpp \
    src/theme.cpp \
    src/timescale.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
