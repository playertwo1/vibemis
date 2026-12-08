TEMPLATE = app
TARGET = tst_quickmenuhittest

QT += testlib
QT -= gui
CONFIG += console testcase c++17
CONFIG -= app_bundle

DEFINES += QUICKMENU_PURE_COORDS_ONLY

SOURCES += \
    $$PWD/tst_quickmenuhittest.cpp
