QT += core gui qml quick quickcontrols2 opengl testlib
CONFIG += c++17 testcase
TARGET = tectonic_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/climate.h ../src/geodata.h ../src/globeview.h \
           ../src/theme.h ../src/timescale.h ../src/translator.h
SOURCES += tectonic_tests.cpp ../src/backend.cpp ../src/climate.cpp ../src/geodata.cpp \
           ../src/globeview.cpp ../src/theme.cpp ../src/timescale.cpp ../src/translator.cpp
