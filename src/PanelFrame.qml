import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    default property alias contentData: body.data
    property string title: ""
    property string status: ""
    property color statusColor: theme.colors.muted
    property bool compact: false

    color: theme.light ? Qt.lighter(theme.background, 1.035) : Qt.lighter(theme.background, 1.12)
    border.color: theme.colors.selection
    border.width: 1
    radius: theme.metrics.radiusLarge
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: theme.metrics.panelPadding
        spacing: theme.metrics.spaceSm

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: theme.metrics.panelHeaderHeight
            spacing: theme.metrics.spaceSm

            Rectangle {
                Layout.preferredWidth: 3
                Layout.preferredHeight: 20
                radius: theme.metrics.spaceMicro
                color: theme.accent
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                color: theme.foreground
                font.pixelSize: Math.round(16 * theme.textSize / 10)
                font.weight: Font.DemiBold
                font.letterSpacing: 0.25
                elide: Text.ElideRight
            }
            Rectangle {
                visible: root.status.length > 0
                Layout.preferredWidth: theme.metrics.spaceXs
                Layout.preferredHeight: theme.metrics.spaceXs
                radius: theme.metrics.spaceXs
                color: root.statusColor
            }
            Label {
                visible: root.status.length > 0
                text: root.status
                color: root.statusColor
                font.pixelSize: Math.round(11 * theme.textSize / 10)
                font.letterSpacing: 0.15
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: theme.colors.selection
            opacity: 0.72
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.compact ? theme.metrics.spaceXs : theme.metrics.spaceSm
        }
    }
}
