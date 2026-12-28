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
    padding: theme.metrics.spaceXs
    Material.roundedScale: theme.radius
    background: Rectangle {
        radius: theme.metrics.radiusSmall
        color: control.active ? theme.accent : theme.colors.panelRaised
        border.color: control.activeFocus ? theme.accent : control.active ? theme.accent : theme.colors.rule
        border.width: control.activeFocus ? 2 : 1
    }
    contentItem: Label {
        text: control.text
        color: control.active ? theme.accentForeground : theme.foreground
        font.pixelSize: Math.round(11 * theme.textSize / 10)
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
