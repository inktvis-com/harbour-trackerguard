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

# Launcher icons: icons/86x86/harbour-trackerguard.png etc. -> /usr/share/icons/<size>/
icons.files = icons
icons.path = /usr/share/icons

INSTALLS += qml desktop icons
