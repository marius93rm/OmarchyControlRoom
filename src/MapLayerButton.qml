import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: control
    property bool active: false
    implicitWidth: 84
    implicitHeight: theme.metrics.controlHeightSmall
    focusPolicy: Qt.StrongFocus
    checkable: true
    checked: active
    Accessible.name: text
    Accessible.description: active ? qsTr("Livello attivo") : qsTr("Livello inattivo")
    Accessible.checkable: true
    Accessible.checked: active
    padding: 4
    Material.roundedScale: theme.radius
    background: Rectangle {
        radius: theme.metrics.radiusSmall
        color: control.active ? theme.accent : theme.background
        opacity: control.active ? 0.96 : 0.88
        border.color: control.activeFocus ? theme.foreground : control.active ? theme.accent : theme.colors.selection
        border.width: control.activeFocus ? 2 : 1
    }
    contentItem: Label {
        text: control.text
        color: control.active ? theme.accentForeground : theme.foreground
        font.pixelSize: Math.round(10 * theme.textSize / 10)
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
