# TrackerGuard (harbour-trackerguard)

A native **Sailfish OS** app + background service that watches BLE advertisements
for tracking tags — **Apple AirTag / Find My, Samsung Galaxy SmartTag, Tile,
Chipolo** — and warns you when one that is separated from its owner keeps
travelling with you.

## How detection works

The scanner uses only the standard BlueZ D-Bus API (LE discovery +
`ManufacturerData` / `ServiceData` / `RSSI` on `org.bluez.Device1`). No root, no
kernel hacks.

| Tag | Advert signature | "Following you" signal |
|---|---|---|
| AirTag / Find My | Manufacturer data, Apple ID `0x004C`, subtype `0x12` | The **long `12 19` frame** is only sent when separated from the owner; near-owner devices send the short `12 02` form. Status byte bits 4–5 give the device type; `0x07` is an unpaired AirTag. |
| Samsung SmartTag | Service data, 16-bit UUID `0xFD5A` | State byte: 0 = near owner; 1/2/3 = premature / regular / overmature offline. |
| Tile / Chipolo | Service data, 16-bit UUID `0xFEED` (Tile) | No separated state in the advert — detected purely by persistence over time / location change. |

**Anti-stalking rule:** LE discovery runs 25 s every 5 minutes. Every tracker
observed is stored (timestamp, RSSI, optional GeoClue position). An alert is
raised when a *separated* Find My / SmartTag is seen in 2+ scan windows spanning
15+ minutes, or any tracker is seen at 2+ location clusters 100 m+ apart over
30+ minutes. Notifications go through `org.freedesktop.Notifications` with the
`x-nemo-desktop-entry` hint, so tapping the banner opens the app.

Known caveat: AirTags rotate their MAC address daily, so history is pruned
after 48 hours and a stalker's tag looks "new" each morning.

## Layout

```
harbour-trackerguard/
├── rpm/harbour-trackerguard.spec
├── harbour-trackerguard.pro
├── src/            C++ (Qt5/QtDBus): decoder, sighting store, scanner engine
├── qml/            Silica UI (main page + cover)
├── systemd/        user unit for the background daemon
└── desktop/        launcher entry
```

## Build & install (Sailfish Platform SDK)

```bash
cd harbour-trackerguard
qmake
make -j4

# RPM build:
rpmbuild -bb rpm/harbour-trackerguard.spec --define "sourcedir $PWD"
```

Install the RPM on the device (`pkcon install-local`), then enable the
background service (runs as the nemo user, no root):

```bash
systemctl --user enable --now harbour-trackerguard.service
```

## Status

Proof-of-concept quality: compiles against Qt 5 / Sailfish Silica, but has not
been tested on hardware yet. Treat advert-format assumptions as
best-effort-based on public reverse engineering (OpenHaystack/SEEMOO, AirGuard,
Kismet btle decoders).

## Icons

Launcher icons live in `icons/<W>x<W>/harbour-trackerguard.png` (86x86, 108x108,
128x128, 172x172, 256x256) and are installed to `/usr/share/icons/<size>/` by
qmake + the spec file. The SVG source is
`icons/harbour-trackerguard.svg`; re-render all sizes from it if you change
the design.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
