import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    implicitHeight: theme.metrics.clockStripHeight
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false
    color: theme.colors.panel
    border.color: theme.colors.rule
    border.width: 1
    radius: theme.metrics.radiusLarge
    clip: true
    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr("Orologi e meteo")

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: theme.metrics.panelPadding
        spacing: theme.metrics.spaceSm

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Repeater {
                model: backend.clocks
                delegate: Item {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 132
                    Accessible.role: Accessible.Grouping
                    Accessible.name: modelData.name + ", " + modelData.time

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.leftMargin: theme.metrics.spaceSm
                        anchors.rightMargin: theme.metrics.spaceSm
                        anchors.topMargin: theme.metrics.spaceXs
                        anchors.bottomMargin: theme.metrics.spaceXs
                        spacing: theme.metrics.spaceHairline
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
                                color: theme.colors.muted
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
                            spacing: theme.metrics.spaceXs
                            Label { text: modelData.temperature; color: modelData.weatherAvailable ? theme.foreground : theme.colors.muted; font.pixelSize: Math.round(11 * theme.textSize / 10) }
                            Item { Layout.fillWidth: true }
                            Label { text: "↑ " + modelData.sunrise; color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: "↓ " + modelData.sunset; color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                        }
                    }
                    Rectangle {
                        visible: index < backend.clocks.length - 1
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.rightMargin: 0
                        width: theme.metrics.spaceHairline
                        color: theme.colors.ruleSubtle
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.preferredHeight: theme.metrics.statusLineHeight
            text: backend.previewMode ? qsTr("Meteo in anteprima") : backend.weatherStatus
            color: backend.previewMode ? theme.colors.muted
                : backend.weatherStatus.startsWith(qsTr("Meteo aggiornato")) ? theme.colors.green : theme.colors.yellow
            font.pixelSize: Math.round(11 * theme.textSize / 10)
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
        }
    }
}
