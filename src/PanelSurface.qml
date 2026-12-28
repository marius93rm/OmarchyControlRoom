import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    default property alias contentData: content.data
    property string accessibleName: ""

    color: theme.colors.panel
    border.color: theme.colors.rule
    border.width: 1
    radius: theme.metrics.radiusLarge
    clip: true
    Accessible.role: Accessible.Grouping
    Accessible.name: root.accessibleName

    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 0
    }
}
