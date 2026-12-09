import QtQuick 2.0
import Sailfish.Silica 1.0
import harbour.trackerguard 1.0

Page {
    id: page

    TrackerScanner {
        id: scanner
    }

    Timer {
        running: Qt.application.active && page.status === PageStatus.Active
        interval: 500
        repeat: false
        onTriggered: scanner.start()
    }

    SilListView {
        id: list
        anchors.fill: parent
        model: scanner.sightings

        header: Column {
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("TrackerGuard")
                description: scanner.hasAlerts
                             ? qsTr("A tracker may be following you")
                             : qsTr("No trackers travelling with you")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("Watching BLE adverts for AirTag, SmartTag, Tile and Chipolo devices that keep showing up near you.")
            }
        }

        delegate: ListItem {
            contentHeight: Theme.itemSizeLarge
            width: parent.width

            Rectangle {
                anchors.fill: parent
                color: modelData.alerted ? Theme.rgba(Theme.errorColor, 0.15)
                                         : "transparent"
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingSmall

                Label {
                    text: modelData.kind
                    color: modelData.alerted ? Theme.errorColor : Theme.primaryColor
                    font.pixelSize: Theme.fontSizeMedium
                }
                Label {
                    text: modelData.firstSeen + " - " + modelData.lastSeen +
                          "  |  " + modelData.windows + " windows, " +
                          modelData.count + " adverts, best RSSI " + modelData.rssi
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }

        VerticalScrollDecorator { }
    }

    PullDownMenu {
        MenuItem {
            text: scanner.scanning ? qsTr("Stop scanning") : qsTr("Scan now")
            onClicked: scanner.scanning ? scanner.stop() : scanner.start()
        }
        MenuItem {
            text: qsTr("Start background service")
            onClicked: scanner.startBackgroundService()
        }
        MenuItem {
            text: qsTr("Clear history")
            onClicked: scanner.clearHistory()
        }
    }
}
