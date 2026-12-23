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

    color: theme.light ? Qt.lighter(theme.background, 1.03) : Qt.lighter(theme.background, 1.10)
    border.color: theme.colors.selection
    border.width: 1
    radius: Math.min(theme.radius, 12)
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.compact ? 11 : 14
        spacing: root.compact ? 7 : 9

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            spacing: 10

            Rectangle {
                Layout.preferredWidth: 3
                Layout.preferredHeight: 17
                radius: 2
                color: theme.accent
            }
            Label {
                Layout.fillWidth: true
                text: root.title
                color: theme.foreground
                font.pixelSize: Math.round(15 * theme.textSize / 10)
                font.weight: Font.DemiBold
                font.letterSpacing: 0.6
                elide: Text.ElideRight
            }
            Label {
                visible: root.status.length > 0
                text: root.status
                color: root.statusColor
                font.pixelSize: Math.round(10 * theme.textSize / 10)
                font.letterSpacing: 0.5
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
            spacing: root.compact ? 6 : 8
        }
    }
}
