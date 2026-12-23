import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var options: []
    property int currentIndex: 0
    property string accessibleName: ""
    signal selectionChanged(int index)

    implicitHeight: theme.metrics.controlHeightCompact

    function activate(index, focusedItem) {
        if (index < 0 || index >= options.length)
            return
        selectionChanged(index)
        if (focusedItem)
            focusedItem.forceActiveFocus()
    }

    RowLayout {
        anchors.fill: parent
        spacing: theme.metrics.spaceMicro

        Repeater {
            id: segments
            model: root.options
            delegate: Rectangle {
                id: segment
                required property string modelData
                required property int index
                property bool selected: root.currentIndex === index

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: root.height || root.implicitHeight
                radius: theme.metrics.radiusSmall
                color: selected ? theme.accent : theme.colors.selection
                border.color: activeFocus ? theme.foreground : selected ? theme.accent : theme.colors.selection
                border.width: activeFocus ? 2 : 1
                activeFocusOnTab: selected

                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData
                Accessible.description: root.accessibleName + " · "
                    + (selected ? qsTr("Periodo selezionato") : qsTr("Seleziona questo periodo"))
                Accessible.focusable: true
                Accessible.checkable: true
                Accessible.checked: selected
                Accessible.onPressAction: root.activate(index, segment)

                Label {
                    anchors.fill: parent
                    anchors.margins: theme.metrics.spaceXs
                    text: segment.modelData
                    color: segment.selected ? theme.accentForeground : theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }

                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.activate(segment.index, segment) }
                Keys.onPressed: function(event) {
                    if (root.options.length < 1)
                        return
                    if (event.key === Qt.Key_Left || event.key === Qt.Key_Up) {
                        const previous = (segment.index + root.options.length - 1) % root.options.length
                        root.activate(previous, segments.itemAt(previous))
                        event.accepted = true
                    } else if (event.key === Qt.Key_Right || event.key === Qt.Key_Down) {
                        const next = (segment.index + 1) % root.options.length
                        root.activate(next, segments.itemAt(next))
                        event.accepted = true
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                        root.activate(segment.index, segment)
                        event.accepted = true
                    }
                }
            }
        }
    }
}
