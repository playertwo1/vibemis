TEMPLATE = app
TARGET = tst_allyprofile

QT += core qml testlib
QT -= gui
CONFIG += console testcase c++17
CONFIG -= app_bundle
DEFINES += SDL_MAIN_HANDLED

INCLUDEPATH += $$PWD/../../app

HEADERS += \
    $$PWD/../../app/settings/streamingpreferences.h \
    $$PWD/../../app/settings/vibemissettings.h \
    $$PWD/../../app/streaming/vrrratepolicy.h

SOURCES += \
    $$PWD/tst_allyprofile.cpp \
    $$PWD/../../app/settings/streamingpreferences.cpp \
    $$PWD/../../app/settings/vibemissettings.cpp \
    $$PWD/../../app/streaming/vrrratepolicy.cpp \
    $$PWD/../../app/wm.cpp

win32 {
    contains(QT_ARCH, x86_64) {
        INCLUDEPATH += $$PWD/../../libs/windows/include/x64 \
                       $$PWD/../../libs/windows/include/x64/SDL2
        LIBS += -L$$PWD/../../libs/windows/lib/x64 -lSDL2
    }
    contains(QT_ARCH, arm64) {
        INCLUDEPATH += $$PWD/../../libs/windows/include/arm64 \
                       $$PWD/../../libs/windows/include/arm64/SDL2
        LIBS += -L$$PWD/../../libs/windows/lib/arm64 -lSDL2
    }
}

macx {
    !disable-prebuilts {
        INCLUDEPATH += $$PWD/../../libs/mac/include \
                       $$PWD/../../libs/mac/include/SDL2
        LIBS += -L$$PWD/../../libs/mac/lib -lSDL2
    } else {
        CONFIG += link_pkgconfig
        PKGCONFIG += sdl2
    }
}

unix:!macx {
    CONFIG += link_pkgconfig
    PKGCONFIG += sdl2
}
