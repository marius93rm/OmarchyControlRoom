import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string label: ""
    property string value: "—"
    property int labelSize: 10
    property int valueSize: 13
    property bool emphasized: false

    spacing: theme.metrics.spaceMicro

    Label {
        Layout.fillWidth: true
        text: root.label
        color: theme.colors.muted
        font.pixelSize: Math.round(root.labelSize * theme.textSize / 10)
        elide: Text.ElideRight
    }
    Label {
        Layout.fillWidth: true
        text: root.value
        color: theme.foreground
        font.pixelSize: Math.round(root.valueSize * theme.textSize / 10)
        font.family: "monospace"
        font.weight: root.emphasized ? Font.DemiBold : Font.Medium
        elide: Text.ElideRight
    }
}
