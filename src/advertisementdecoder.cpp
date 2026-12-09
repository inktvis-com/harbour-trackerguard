#include "advertisementdecoder.h"

namespace AdvDecode {

// Apple Offline Finding / Find My manufacturer data (company 0x004C).
// References: SEEMOO OpenHaystack, AirGuard decoder, Kismet btle decoder.
//   msd[0] = 0x12 Offline Finding subtype
//   msd[1] = payload length
//     0x19 (25)  -> LONG frame: tag is separated from its owner
//     0x02       -> SHORT frame: tag is with/near its owner (ignore)
//   status byte (msd[2]) bits 4-5: 0|1 = AirTag, 2 = Find My accessory, 3 = AirPods
//   status bit 0x80: battery-low marker seen on AirTag captures
//   msd[0] = 0x07 -> unpaired AirTag proximity-pairing frame
TrackerObservation decodeApple(const QByteArray &msd)
{
    TrackerObservation o;
    if (msd.size() < 2)
        return o;

    const quint8 type = (quint8)msd.at(0);
    if (type == 0x07) {
        o.valid = true;
        o.kind = TrackerObservation::AppleUnpaired;
        o.kindName = QStringLiteral("AirTag (unpaired)");
        o.separatedFromOwner = false;
        return o;
    }
    if (type != 0x12)
        return o;

    const quint8 len = (quint8)msd.at(1);
    o.valid = true;
    o.kind = TrackerObservation::AppleFindMy;

    if (len <= 2 || msd.size() < 3) {
        // SHORT frame (e.g. "12 02 10"): with its owner, not suspicious
        o.kind = TrackerObservation::AppleFindMyNearOwner;
        o.kindName = QStringLiteral("Apple Find My device (with owner)");
        o.separatedFromOwner = false;
        if (msd.size() >= 3)
            o.payloadId = QString::number((quint8)msd.at(2), 16);
        return o;
    }

    // LONG frame: separated from its owner
    o.separatedFromOwner = true;
    const quint8 status = (quint8)msd.at(2);
    switch ((status >> 4) & 0x03) {
    case 0: case 1:
        o.kindName = (status & 0x80) ? QStringLiteral("AirTag (low battery)")
                                     : QStringLiteral("Apple AirTag");
        break;
    case 2:
        o.kindName = QStringLiteral("Find My network accessory");
        break;
    default:
        o.kindName = QStringLiteral("Apple AirPods");
        break;
    }
    o.payloadId = QString::fromLatin1(msd.mid(2).toHex());
    return o;
}

// Samsung Galaxy SmartTag / SmartTag2: service data for 16-bit UUID 0xFD5A.
// References: Kismet btle SmartTag decoder; arXiv 2210.14702.
//   sd[0] = frame id (0x01 SmartTag, 0x02 SmartTag2/UWB)
//   sd[1] = operating state: 0 near owner; 1 premature offline;
//           2 regular offline; 3 overmature offline
//   sd[2..4] = 24-bit aging counter
//   sd[5..12] = rotating 8-byte privacy ID
//   sd[13] = flags: high nibble battery, bit 0x01 UWB
TrackerObservation decodeSamsung(const QByteArray &sd)
{
    TrackerObservation o;
    if (sd.size() < 5)
        return o;
    o.valid = true;
    o.kind = TrackerObservation::SamsungSmartTag;

    const quint8 frame = (quint8)sd.at(0);
    o.kindName = (frame == 0x02) ? QStringLiteral("Samsung Galaxy SmartTag2")
                                 : QStringLiteral("Samsung Galaxy SmartTag");

    const quint8 state = (quint8)sd.at(1);
    o.separatedFromOwner = (state != 0);
    switch (state) {
    case 1:  o.kindName += QStringLiteral(" (recently offline)"); break;
    case 2:  o.kindName += QStringLiteral(" (offline)"); break;
    case 3:  o.kindName += QStringLiteral(" (offline, long)"); break;
    default: break;
    }
    if (sd.size() >= 13)
        o.payloadId = QString::fromLatin1(sd.mid(5, 8).toHex());
    if (sd.size() >= 14)
        o.batteryPercent = ((quint8)sd.at(13) >> 4) * 100 / 15;
    return o;
}

// Tile: service data for 16-bit UUID 0xFEED.
// Tiles do not advertise a separated-from-owner state; detection is by
// persistence only (handled by the sighting store).
TrackerObservation decodeTile(const QByteArray &sd)
{
    TrackerObservation o;
    o.valid = true;
    o.kind = TrackerObservation::Tile;
    o.kindName = QStringLiteral("Tile tracker");
    o.separatedFromOwner = false;
    if (sd.size() >= 8)
        o.payloadId = QString::fromLatin1(sd.mid(0, 8).toHex());
    return o;
}

TrackerObservation decodeChipolo(const QString &name)
{
    TrackerObservation o;
    if (!name.contains(QStringLiteral("chipolo"), Qt::CaseInsensitive))
        return o;
    o.valid = true;
    o.kind = TrackerObservation::Chipolo;
    o.kindName = QStringLiteral("Chipolo tracker");
    o.separatedFromOwner = false;
    return o;
}

} // namespace AdvDecode
