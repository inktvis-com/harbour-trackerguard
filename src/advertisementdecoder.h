#ifndef ADVERTISEMENTDECODER_H
#define ADVERTISEMENTDECODER_H

#include <QByteArray>
#include <QString>
#include <QMetaType>

struct TrackerObservation {
    enum Kind { Unknown = 0, AppleFindMy, AppleFindMyNearOwner,
                AppleUnpaired, SamsungSmartTag, Tile, Chipolo };
    Kind kind = Unknown;
    QString kindName;
    bool separatedFromOwner = false;
    QString payloadId;
    int batteryPercent = -1;
    bool valid = false;
};
Q_DECLARE_METATYPE(TrackerObservation)

namespace AdvDecode {
TrackerObservation decodeApple(const QByteArray &msd);
TrackerObservation decodeSamsung(const QByteArray &serviceData);
TrackerObservation decodeTile(const QByteArray &serviceData);
TrackerObservation decodeChipolo(const QString &name);
}

#endif
