QT += widgets network
CONFIG += c++17 release
QMAKE_CXXFLAGS += /utf-8
TARGET = QtTextEditor
TEMPLATE = app

HEADERS += mainwindow.h markdownviewer.h
SOURCES += main.cpp mainwindow.cpp markdownviewer.cpp