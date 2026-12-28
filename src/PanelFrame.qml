import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    default property alias contentData: body.data
    property string accessibleName: ""
    property string status: ""
    property color statusColor: theme.colors.muted
    property bool compact: false
    property bool embedded: false

    color: embedded ? "transparent" : theme.colors.panel
    border.color: embedded ? "transparent" : theme.colors.rule
    border.width: embedded ? 0 : 1
    radius: embedded ? 0 : theme.metrics.radiusLarge
    clip: true
    Accessible.role: Accessible.Grouping
    Accessible.name: root.accessibleName

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: theme.metrics.panelPadding
        spacing: theme.metrics.spaceSm

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.compact ? theme.metrics.spaceXs : theme.metrics.spaceSm
        }

        RowLayout {
            visible: root.status.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: theme.metrics.statusLineHeight
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: root.status.replace(/\s·\s/g, " / ")
                color: root.statusColor
                font.pixelSize: Math.round(11 * theme.textSize / 10)
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }
    }
}
