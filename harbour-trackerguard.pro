TARGET = harbour-trackerguard
CONFIG += sailfishapp sailfishapp_i18n
CONFIG += c++11

QT += dbus quick

SOURCES += src/main.cpp \
           src/advertisementdecoder.cpp \
           src/sightingstore.cpp \
           src/trackerscanner.cpp

HEADERS += src/advertisementdecoder.h \
           src/sightingstore.h \
           src/trackerscanner.h

TRANSLATIONS += translations/harbour-trackerguard.ts

qml.files = qml
qml.path = /usr/share/harbour-trackerguard

desktop.files = desktop/harbour-trackerguard.desktop
desktop.path = /usr/share/applications

INSTALLS += qml desktop
