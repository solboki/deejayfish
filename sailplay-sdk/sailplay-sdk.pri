# SPDX-License-Identifier: GPL-3.0-or-later
#
# Sailplay application SDK v1, provider side only (see README.md). The files
# are copied unchanged from Sailplay, so DeejayFish builds without Sailplay
# being installed in the builder.

QT += dbus
INCLUDEPATH += $$PWD

HEADERS += $$PWD/sailplayprovider.h \
    $$PWD/sailplaycontent.h
SOURCES += $$PWD/sailplayprovider.cpp \
    $$PWD/sailplaycontent.cpp

# The provider reads its D-Bus contracts from :/sailplay-sdk/interfaces and
# loads the resource by this file name (Q_INIT_RESOURCE).
RESOURCES += $$PWD/qmake_sailplay_contracts.qrc

# As in Sailplay's own build: its finite-value checks need exact float math.
QMAKE_CXXFLAGS += -fno-fast-math
