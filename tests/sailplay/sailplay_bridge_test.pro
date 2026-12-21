# SPDX-License-Identifier: AGPL-3.0-only
# Host test of the Sailplay bridge against a test double of the Engine: the
# pages and the queue it hands to the car, checked with the SDK's own
# validators. No Go engine, no display, no D-Bus daemon needed.
TEMPLATE = app
TARGET = sailplay-bridge-test
QT += core gui dbus
CONFIG += c++11 console
CONFIG -= app_bundle
# The bridge is compiled against the test double in this directory.
DEFINES += SAILPLAY_BRIDGE_TEST
INCLUDEPATH += $$PWD $$PWD/../../src
include(../../sailplay-sdk/sailplay-sdk.pri)
SOURCES += sailplay_bridge_test.cpp ../../src/sailplaybridge.cpp
HEADERS += engine.h ../../src/sailplaybridge.h
