import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelFrame {
    id: root
    title: qsTr("WORLD CLOCKS · WEATHER · SUN")
    status: backend.previewMode ? qsTr("METEO DEMO") : backend.weatherStatus
    statusColor: backend.previewMode ? theme.accent : backend.weatherStatus.startsWith(qsTr("Meteo aggiornato")) ? theme.colors.green : theme.colors.yellow
    compact: true
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 7

        Repeater {
            model: backend.clocks
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 170
                color: theme.light ? Qt.lighter(theme.background, 1.06) : Qt.darker(theme.background, 1.04)
                border.color: theme.colors.selection
                border.width: 1
                radius: Math.min(theme.radius, 7)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 9
                    spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: theme.foreground
                            font.pixelSize: Math.round(12 * theme.textSize / 10)
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Label {
                            text: modelData.weatherAvailable
                                ? modelData.cloudCover >= 0 ? modelData.cloudCover + "%" : "—"
                                : "◌"
                            color: modelData.weatherAvailable && modelData.cloudCover < 0 ? theme.colors.muted : theme.accent
                            font.pixelSize: Math.round(10 * theme.textSize / 10)
                            font.family: "monospace"
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.time
                        color: theme.foreground
                        font.pixelSize: Math.round(21 * theme.textSize / 10)
                        font.weight: Font.DemiBold
                        font.family: "monospace"
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.date
                        color: theme.colors.muted
                        font.pixelSize: Math.round(10 * theme.textSize / 10)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        Label { text: modelData.temperature; color: modelData.weatherAvailable ? theme.foreground : theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                        Item { Layout.fillWidth: true }
                        Label { text: "↑ " + modelData.sunrise; color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                        Label { text: "↓ " + modelData.sunset; color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                    }
                }
            }
        }
    }
}
