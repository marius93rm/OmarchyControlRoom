import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: control
    property bool active: false
    implicitWidth: 78
    implicitHeight: 27
    focusPolicy: Qt.NoFocus
    padding: 4
    Material.roundedScale: theme.radius
    background: Rectangle {
        radius: Math.min(7, theme.radius)
        color: control.active ? theme.accent : theme.background
        opacity: control.active ? 0.96 : 0.88
        border.color: control.active ? theme.accent : theme.colors.selection
    }
    contentItem: Label {
        text: control.text
        color: control.active ? theme.accentForeground : theme.foreground
        font.pixelSize: Math.round(9 * theme.textSize / 10)
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
