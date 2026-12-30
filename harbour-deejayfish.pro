TEMPLATE = app
TARGET = harbour-deejayfish
QT += core gui qml quick multimedia dbus concurrent network
CONFIG += c++11 link_pkgconfig
PKGCONFIG += sailfishapp qt5embedwidget libresource-glib
INCLUDEPATH += /usr/include/sailfishapp
SOURCES += src/main.cpp src/player.cpp src/engine.cpp src/linkbridge.cpp src/offlinestorage.cpp src/sailplaybridge.cpp src/audiofocus.cpp
HEADERS += src/player.h src/engine.h src/mpris.h src/downloadfailure.h src/queuemove.h src/relaunch.h src/linkbridge.h src/linkrouting.h src/offlinestorage.h src/sailplaybridge.h src/audiofocus.h
# Sailplay application SDK, provider side (car screen; see sailplay-sdk/README.md).
include(sailplay-sdk/sailplay-sdk.pri)
INCLUDEPATH += $$PWD/build/core
LIBS += $$PWD/build/core/libdeezercore.a -lasound -lpthread -ldl -lm
target.path = /usr/bin
qml.files = qml
qml.path = /usr/share/$$TARGET
audio.files = audio/diagnostic.wav
audio.path = /usr/share/$$TARGET/audio
desktop.files = harbour-deejayfish.desktop
desktop.path = /usr/share/applications
INSTALLS += target qml audio desktop
ICON_SIZES = 86 108 128 172
for(size, ICON_SIZES) {
    item = icon$${size}
    eval($${item}.files = icons/$${size}x$${size}/harbour-deejayfish.png)
    eval($${item}.path = /usr/share/icons/hicolor/$${size}x$${size}/apps)
    INSTALLS += $$item
}

linkprofiles.files = packaging/harbour-deejayfish.profile
linkprofiles.path = /etc/sailjail/permissions
INSTALLS += linkprofiles
