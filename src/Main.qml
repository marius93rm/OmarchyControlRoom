import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    objectName: "controlRoomWindow"
    width: 2560
    height: 1392
    minimumWidth: 1600
    minimumHeight: 900
    visible: true
    visibility: Window.Maximized
    title: qsTr("Omarchy Control Room")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    // qmllint disable missing-property
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    // qmllint enable missing-property
    property string selectedChannel: "Digi24"
    property bool playerFullscreen: false
    property int selectedPlayerSource: 0
    property int navidromePeriod: 0
    readonly property real sidePanelWidth: Math.max(360, Math.min(460, 360 + (win.width - 1600) * 0.105))
    readonly property var playerSources: [
        { label: qsTr("Diretta Digi24"), channel: "Digi24" },
        { label: qsTr("Diretta Rai News 24"), channel: "Rai News 24" },
        { label: qsTr("Diretta BBC News"), channel: "BBC News" },
        { label: qsTr("Diretta Euronews"), channel: "Euronews" }
    ].concat(backend.webcams.map(function(webcam) {
        return { label: qsTr("Webcam %1").arg(webcam.name), webcamId: webcam.id }
    }))
    readonly property var previewCodexLimits: [
        { label: qsTr("Finestra breve"), percent: 38, resetsAt: "" },
        { label: qsTr("Finestra settimanale"), percent: 61, resetsAt: "" }
    ]
    readonly property var previewNews: [
        { source: "BBC WORLD", time: "09:42", title: qsTr("Notizia di prova: il feed RSS mostrerà titolo, fonte e data."), link: "", imageUrl: "" },
        { source: "AL JAZEERA", time: "09:31", title: qsTr("Anteprima del secondo elemento con immagine opzionale."), link: "", imageUrl: "" },
        { source: "BBC WORLD", time: "09:18", title: qsTr("Le notizie definitive verranno scelte successivamente."), link: "", imageUrl: "" },
        { source: "AL JAZEERA", time: "08:56", title: qsTr("Se il feed non contiene immagini, la riga resta ordinata."), link: "", imageUrl: "" },
        { source: "BBC WORLD", time: "08:34", title: qsTr("Cliccando una voce si aprirà l'articolo originale."), link: "", imageUrl: "" },
        { source: "AL JAZEERA", time: "08:11", title: qsTr("Esempio di elemento aggiuntivo nella lista scorrevole."), link: "", imageUrl: "" }
    ]

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "M"; onActivated: backend.toggleAudio() }
    Shortcut { sequence: "F11"; onActivated: win.playerFullscreen = !win.playerFullscreen }
    Shortcut { sequence: "Escape"; enabled: win.playerFullscreen; onActivated: win.playerFullscreen = false }

    function formatCodexReset(value) {
        if (!value)
            return qsTr("Reset non indicato")
        const date = new Date(value)
        if (isNaN(date.getTime()))
            return qsTr("Reset") + ": " + value
        return qsTr("Reset") + ": " + Qt.formatDateTime(date, "dd/MM HH:mm")
    }

    function formatCodexCount(value) {
        return value < 0 ? "—" : Number(value).toLocaleString(Qt.locale())
    }

    function newsMonogram(source) {
        const words = String(source || qsTr("Notizie")).trim().split(/\s+/)
        if (words.length > 1)
            return words.map(function(word) { return word.charAt(0) }).join("").slice(0, 2).toUpperCase()
        return words[0].slice(0, 3).toUpperCase()
    }

    function formatMarketPrice(value) {
        return value < 0 ? "— €" : Number(value).toLocaleString(Qt.locale("it_IT"), "f", 2) + " €"
    }

    function formatMarketChange(value) {
        if (value <= -999)
            return "— %"
        const sign = value > 0 ? "+" : ""
        return sign + Number(value).toLocaleString(Qt.locale("it_IT"), "f", 2) + " %"
    }

    function marketTooltip(item) {
        let text = item.updatedAt ? qsTr("Ultimo dato: %1").arg(item.updatedAt)
            : item.available ? qsTr("Orario sorgente non disponibile")
            : item.crypto ? backend.marketStatus : backend.stockStatus
        if (item.priceStale)
            text += " · " + qsTr("Prezzo non aggiornato")
        if (item.fxStale && !item.crypto)
            text += " · " + (item.fxAvailable ? qsTr("Cambio USD/EUR non aggiornato") : qsTr("Cambio USD/EUR non disponibile"))
        if (item.sparklineStale)
            text += " · " + qsTr("Grafico basato su dati precedenti")
        if (!item.crypto) {
            text += " · " + qsTr("Conversione USD/EUR")
            if (item.fxUpdatedAt)
                text += " · " + qsTr("Cambio USD/EUR: %1").arg(item.fxUpdatedAt)
            if (item.marketOpenAvailable)
                text += item.marketOpen ? qsTr(" · Nasdaq aperto") : qsTr(" · Nasdaq chiuso")
        }
        return text
    }

    function navidromePeriodKey(unique) {
        const period = navidromePeriod === 0 ? "today" : navidromePeriod === 1 ? "week" : "month"
        return unique ? "unique" + period.charAt(0).toUpperCase() + period.slice(1) : period
    }

    function navidromeCount(key) {
        const value = backend.navidromeStats[key]
        return value === undefined ? "—" : Number(value).toLocaleString(Qt.locale("it_IT"), "f", 0)
    }

    function navidromeActivityMax() {
        let maximum = 0
        const activity = backend.navidromeStats.activity || []
        for (let index = 0; index < activity.length; ++index)
            maximum = Math.max(maximum, Number(activity[index].count || 0))
        return maximum
    }

    Item {
        id: mirroredContent
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: theme.metrics.outerMargin
            spacing: theme.metrics.panelGap

            RowLayout {
                id: mainContent
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: theme.metrics.panelGap

                PanelSurface {
                    accessibleName: qsTr("Dirette e notizie")
                    Layout.fillWidth: win.playerFullscreen
                    Layout.preferredWidth: win.playerFullscreen ? mainContent.width : win.sidePanelWidth
                    Layout.maximumWidth: win.playerFullscreen ? mainContent.width : win.sidePanelWidth
                    Layout.minimumWidth: win.playerFullscreen ? mainContent.width : win.sidePanelWidth
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        PanelFrame {
                            id: newsPanel
                            accessibleName: qsTr("Notizie RSS")
                            embedded: true
                            visible: !win.playerFullscreen
                            status: backend.previewMode ? qsTr("Feed RSS di prova") : backend.newsStatus
                            statusColor: backend.previewMode ? theme.colors.muted
                                : backend.newsStatus.startsWith(qsTr("RSS aggiornati")) ? theme.colors.green
                                : backend.newsStatus.startsWith(qsTr("RSS non disponibile")) ? theme.colors.red : theme.colors.yellow
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 7

                            Flow {
                                visible: !backend.previewMode && backend.newsFeedStatuses.length > 0
                                Layout.fillWidth: true
                                Layout.preferredHeight: implicitHeight
                                spacing: theme.metrics.spaceXs
                                Repeater {
                                    model: backend.newsFeedStatuses
                                    delegate: Label {
                                        required property var modelData
                                        text: modelData.name + " · "
                                            + (modelData.state === "ok" ? qsTr("OK")
                                                : modelData.state === "error" ? qsTr("ERRORE") : qsTr("IN ATTESA"))
                                            + " · " + modelData.updatedAt
                                        color: modelData.state === "ok" ? theme.colors.green
                                            : modelData.state === "error" ? theme.colors.red : theme.colors.yellow
                                        font.pixelSize: Math.round(10 * theme.textSize / 10)
                                        font.weight: Font.Medium
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            ListView {
                                id: newsList
                                objectName: "newsList"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: theme.metrics.spaceXs
                                model: backend.previewMode ? win.previewNews : backend.newsItems
                                ScrollBar.vertical: ScrollBar {
                                    policy: ScrollBar.AsNeeded
                                    Material.roundedScale: theme.radius
                                }
                                delegate: Item {
                                    id: newsItemDelegate
                                    required property var modelData
                                    width: ListView.view.width
                                    height: theme.metrics.newsRowHeight
                                    activeFocusOnTab: !!modelData.link
                                    Accessible.role: Accessible.Link
                                    Accessible.name: modelData.title
                                    Accessible.description: [modelData.source, modelData.time || qsTr("Data N/D")].join(" · ")
                                    Accessible.focusable: !!modelData.link
                                    Accessible.ignored: !modelData.link
                                    Accessible.onPressAction: if (modelData.link) backend.openArticle(modelData.link)
                                    Keys.onPressed: function(event) {
                                        if (modelData.link && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space)) {
                                            backend.openArticle(modelData.link)
                                            event.accepted = true
                                        }
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: theme.metrics.spaceXs
                                        spacing: theme.metrics.spaceSm
                                        Rectangle {
                                            id: newsThumbnail
                                            Layout.preferredWidth: theme.metrics.newsThumbnailWidth
                                            Layout.fillHeight: true
                                            radius: theme.metrics.radiusSmall
                                        color: theme.colors.panelRaised
                                            clip: true
                                            Component.onCompleted: backend.requestNewsImage(modelData.imageUrl || "", modelData.link || "")
                                            Label {
                                                anchors.centerIn: parent
                                                text: modelData.imageUrl && !backend.newsImageFailures[modelData.imageUrl]
                                                    ? "…" : win.newsMonogram(modelData.source)
                                                color: theme.colors.muted
                                                font.pixelSize: Math.round(14 * theme.textSize / 10)
                                                font.weight: Font.Medium
                                            }
                                            Image {
                                                id: newsImage
                                                anchors.fill: parent
                                                opacity: status === Image.Ready ? 1 : 0
                                                source: backend.newsImageSources[modelData.imageUrl] ||
                                                    (backend.newsImageFailures[modelData.imageUrl] ? modelData.imageUrl : "")
                                                asynchronous: true
                                                cache: true
                                                fillMode: Image.PreserveAspectCrop
                                                sourceSize.width: theme.metrics.newsThumbnailWidth * 2
                                                sourceSize.height: theme.metrics.newsThumbnailWidth * 2
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            spacing: theme.metrics.spaceXs
                                            RowLayout {
                                                Layout.fillWidth: true
                                                Label { text: modelData.source; color: theme.colors.muted; font.pixelSize: Math.round(11 * theme.textSize / 10); font.weight: Font.Medium; elide: Text.ElideRight }
                                                Item { Layout.fillWidth: true }
                                                Label { text: modelData.time || qsTr("Data N/D"); color: theme.colors.muted; font.pixelSize: Math.round(11 * theme.textSize / 10); font.family: "monospace" }
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                Layout.fillHeight: true
                                                text: modelData.title
                                                color: theme.foreground
                                                font.pixelSize: Math.round(14 * theme.textSize / 10)
                                                wrapMode: Text.WordWrap
                                                elide: Text.ElideRight
                                                maximumLineCount: 2
                                            }
                                        }
                                    }
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.colors.ruleSubtle }
                                    Rectangle {
                                        anchors.fill: parent
                                        visible: newsItemDelegate.activeFocus
                                        color: "transparent"
                                        border.color: theme.accent
                                        border.width: 2
                                        radius: theme.metrics.radiusSmall
                                    }
                                    HoverHandler {
                                        cursorShape: modelData.link ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    }
                                    TapHandler {
                                        acceptedButtons: Qt.LeftButton
                                        onTapped: if (modelData.link) backend.openArticle(modelData.link)
                                    }
                                    Connections {
                                        target: backend
                                        function onNewsChanged() {
                                            backend.requestNewsImage(newsItemDelegate.modelData.imageUrl || "",
                                                                     newsItemDelegate.modelData.link || "")
                                        }
                                    }
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: !backend.previewMode && newsList.count === 0
                                text: backend.newsStatus
                                color: theme.colors.muted
                                font.pixelSize: Math.round(13 * theme.textSize / 10)
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.WordWrap
                            }
                        }

                        Rectangle {
                            visible: !win.playerFullscreen
                            Layout.fillWidth: true
                            Layout.preferredHeight: theme.metrics.spaceHairline
                            color: theme.colors.ruleSubtle
                        }

                        PanelFrame {
                            id: tvPanel
                            accessibleName: qsTr("Dirette, TV e webcam")
                            embedded: true
                            status: tvPlayer.status
                            statusColor: backend.previewMode ? theme.colors.muted : tvPlayer.pageFailed ? theme.colors.red : tvPlayer.webcamActive ? theme.accent : theme.colors.yellow
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 4

                            TvPlayer {
                                id: tvPlayer
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                channel: win.selectedChannel
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.preferredHeight: theme.metrics.controlHeight
                                spacing: theme.metrics.spaceSm
                                ComboBox {
                                    id: channelSelector
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: theme.metrics.controlHeight
                                    model: win.playerSources
                                    textRole: "label"
                                    currentIndex: win.selectedPlayerSource
                                    font.pixelSize: Math.round(12 * theme.textSize / 10)
                                    Material.roundedScale: theme.radius
                                    onActivated: function(index) {
                                        win.selectedPlayerSource = index
                                        const source = win.playerSources[index]
                                        if (source.webcamId) {
                                            backend.selectWebcam(source.webcamId)
                                        } else {
                                            win.selectedChannel = source.channel
                                            tvPlayer.returnToChannel()
                                        }
                                    }
                                }
                                Button {
                                    id: audioButton
                                    Layout.preferredWidth: 108
                                    Layout.preferredHeight: theme.metrics.controlHeight
                                    text: backend.audioMuted ? qsTr("Muto") : qsTr("Sonoro")
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: backend.audioMuted ? qsTr("Muto") : qsTr("Sonoro")
                                    Material.roundedScale: theme.radius
                                    background: Rectangle {
                                        radius: theme.metrics.radiusSmall
                                        color: audioButton.down ? theme.colors.panel : theme.colors.panelRaised
                                        border.color: audioButton.activeFocus ? theme.accent : theme.colors.rule
                                        border.width: audioButton.activeFocus ? 2 : 1
                                    }
                                    ToolTip.visible: hovered || activeFocus
                                    ToolTip.text: backend.audioMuted ? qsTr("Attiva l'audio") : qsTr("Disattiva l'audio")
                                    onClicked: backend.toggleAudio()
                                }
                                ToolButton {
                                    id: fullscreenButton
                                    Layout.preferredWidth: theme.metrics.controlHeight
                                    Layout.preferredHeight: theme.metrics.controlHeight
                                    text: win.playerFullscreen ? "⤢" : "⛶"
                                    font.pixelSize: Math.round(17 * theme.textSize / 10)
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: win.playerFullscreen ? qsTr("Esci dallo schermo intero") : qsTr("Schermo intero video")
                                    ToolTip.visible: hovered || activeFocus
                                    ToolTip.text: win.playerFullscreen ? qsTr("Esci dallo schermo intero") : qsTr("Schermo intero video")
                                    background: Rectangle {
                                        radius: theme.metrics.radiusSmall
                                        color: fullscreenButton.hovered || fullscreenButton.activeFocus ? theme.colors.panelRaised : "transparent"
                                        border.color: fullscreenButton.activeFocus ? theme.accent : "transparent"
                                        border.width: fullscreenButton.activeFocus ? 2 : 0
                                    }
                                    onClicked: win.playerFullscreen = !win.playerFullscreen
                                }
                            }
                        }
                    }
                }

                MapPreview {
                    id: mapPanel
                    visible: !win.playerFullscreen
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                }

                PanelSurface {
                    accessibleName: qsTr("Dati e mercati")
                    visible: !win.playerFullscreen
                    Layout.preferredWidth: win.sidePanelWidth
                    Layout.maximumWidth: win.sidePanelWidth
                    Layout.minimumWidth: win.sidePanelWidth
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        PanelFrame {
                            accessibleName: qsTr("Consumi Codex")
                            embedded: true
                            status: backend.previewMode ? qsTr("Anteprima") : backend.codexStatus
                            statusColor: backend.previewMode ? theme.colors.muted : backend.codexStale ? theme.colors.yellow : theme.colors.green
                            compact: true
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: win.height <= 1000 ? 4 : 3

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: theme.metrics.spaceXs
                                ToolButton {
                                    id: codexRefreshButton
                                    visible: !backend.previewMode
                                    enabled: !backend.codexRefreshing
                                    Layout.preferredWidth: theme.metrics.controlHeightCompact
                                    Layout.preferredHeight: theme.metrics.controlHeightCompact
                                    text: "↻"
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: qsTr("Aggiorna consumi Codex")
                                    ToolTip.visible: hovered || activeFocus
                                    ToolTip.text: qsTr("Aggiorna consumi Codex")
                                    background: Rectangle {
                                        radius: theme.metrics.radiusSmall
                                        color: codexRefreshButton.hovered || codexRefreshButton.activeFocus ? theme.colors.panelRaised : "transparent"
                                        border.color: codexRefreshButton.activeFocus ? theme.accent : "transparent"
                                        border.width: codexRefreshButton.activeFocus ? 2 : 0
                                    }
                                    onClicked: backend.refreshCodex()
                                }
                                Item { Layout.fillWidth: true }
                                ToolButton {
                                    id: helpButton
                                    Layout.preferredWidth: theme.metrics.controlHeightCompact
                                    Layout.preferredHeight: theme.metrics.controlHeightCompact
                                    text: "?"
                                    font.pixelSize: Math.round(15 * theme.textSize / 10)
                                    font.bold: true
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: qsTr("SCORCIATOIE")
                                    ToolTip.visible: hovered || activeFocus
                                    ToolTip.text: qsTr("Scorciatoie")
                                    background: Rectangle {
                                        radius: theme.metrics.radiusSmall
                                        color: helpButton.hovered || helpButton.activeFocus ? theme.colors.panelRaised : "transparent"
                                        border.color: helpButton.activeFocus ? theme.accent : "transparent"
                                        border.width: helpButton.activeFocus ? 2 : 0
                                    }
                                    onClicked: help.open()
                                }
                            }
                            Repeater {
                                model: backend.previewMode ? win.previewCodexLimits : backend.codexLimits
                                delegate: ColumnLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: theme.metrics.spaceXs
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Label { Layout.fillWidth: true; text: modelData.resetsAt ? modelData.label + ", " + win.formatCodexReset(modelData.resetsAt) : modelData.label; color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); elide: Text.ElideRight }
                                        Label { text: modelData.percent >= 0 ? Math.round(modelData.percent) + " %" : "—"; color: theme.accent; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace"; font.bold: true }
                                    }
                                    ProgressBar { Layout.fillWidth: true; visible: modelData.percent >= 0; value: Math.max(0, Math.min(1, modelData.percent / 100)); from: 0; to: 1; Material.accent: theme.accent; Material.roundedScale: theme.radius }
                                }
                            }
                            Label {
                                visible: !backend.previewMode && backend.codexLimits.length === 0
                                text: backend.codexStatus
                                color: theme.colors.muted
                                font.pixelSize: Math.round(11 * theme.textSize / 10)
                                Layout.fillWidth: true
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.ruleSubtle }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: theme.metrics.spaceSm
                                Repeater {
                                    model: [
                                        { label: qsTr("Prompt oggi"), value: win.formatCodexCount(backend.previewMode ? 42 : backend.codexTodayPrompts) },
                                        { label: qsTr("Token oggi"), value: win.formatCodexCount(backend.previewMode ? 123456 : backend.codexTodayTokens) },
                                        { label: qsTr("Sessioni oggi"), value: win.formatCodexCount(backend.previewMode ? 8 : backend.codexTodaySessions) }
                                    ]
                                    delegate: MetricCell {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        label: modelData.label
                                        value: modelData.value
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: theme.metrics.spaceHairline
                            color: theme.colors.ruleSubtle
                        }

                        PanelFrame {
                            accessibleName: qsTr("Ascolti Navidrome")
                            embedded: true
                            status: backend.previewMode ? qsTr("Anteprima") : backend.navidromeHistoryStatus
                            statusColor: backend.previewMode ? theme.colors.muted : backend.navidromeHistoryStale ? theme.colors.yellow : theme.colors.green
                            compact: true
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 4

                            Label {
                                Layout.fillWidth: true
                                text: backend.navidromePlaybackStatus
                                color: backend.previewMode ? theme.colors.muted
                                    : backend.navidromePlaybackStale ? theme.colors.yellow
                                    : backend.navidromeNowPlaying.length > 0 ? theme.colors.green : theme.colors.muted
                                font.pixelSize: Math.round(11 * theme.textSize / 10)
                                elide: Text.ElideRight
                            }
                            ListView {
                                id: nowPlayingList
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.min(backend.navidromeNowPlaying.length, 2) * (win.height <= 1000 ? 36 : 42)
                                    + Math.max(0, Math.min(backend.navidromeNowPlaying.length, 2) - 1) * theme.metrics.spaceXs
                                visible: backend.navidromeNowPlaying.length > 0
                                interactive: backend.navidromeNowPlaying.length > 2
                                clip: true
                                spacing: theme.metrics.spaceXs
                                model: backend.navidromeNowPlaying
                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: win.height <= 1000 ? 36 : 42
                                    radius: theme.metrics.radiusSmall
                                    color: theme.colors.panelRaised
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: theme.metrics.spaceSm
                                        spacing: theme.metrics.spaceSm
                                        Label { text: "♪"; color: theme.accent; font.pixelSize: Math.round(19 * theme.textSize / 10) }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: theme.metrics.spaceHairline
                                            Label {
                                                Layout.fillWidth: true
                                                text: modelData.title || qsTr("Brano senza titolo")
                                                color: theme.foreground
                                                font.pixelSize: Math.round(12 * theme.textSize / 10)
                                                font.bold: true
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                text: [modelData.artist, modelData.album, modelData.playerName,
                                                      modelData.minutesAgo >= 0 ? qsTr("%1 min fa").arg(modelData.minutesAgo) : ""]
                                                      .filter(function (value) { return value && value.length > 0 }).join(", ")
                                                color: theme.colors.muted
                                                font.pixelSize: Math.round(11 * theme.textSize / 10)
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }
                            Label {
                                visible: backend.navidromeNowPlaying.length === 0
                                Layout.fillWidth: true
                                text: backend.previewMode ? qsTr("Nessuna riproduzione dimostrativa")
                                    : backend.navidromePlaybackStale ? backend.navidromePlaybackStatus
                                    : qsTr("Nessun brano segnalato dal client")
                                color: backend.navidromePlaybackStale && !backend.previewMode ? theme.colors.yellow : theme.colors.muted
                                font.pixelSize: Math.round(11 * theme.textSize / 10)
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: theme.metrics.spaceXs
                                SegmentedSelector {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: win.height <= 1000
                                        ? theme.metrics.controlHeightCompact : theme.metrics.controlHeightSmall
                                    options: [qsTr("Oggi"), qsTr("7 giorni"), qsTr("30 giorni")]
                                    currentIndex: win.navidromePeriod
                                    accessibleName: qsTr("Periodo ascolti")
                                    onSelectionChanged: function(index) { win.navidromePeriod = index }
                                }
                                Button {
                                    id: navidromeRefreshButton
                                    Layout.preferredWidth: win.height <= 1000
                                        ? theme.metrics.controlHeightCompact : theme.metrics.controlHeightSmall
                                    Layout.preferredHeight: win.height <= 1000
                                        ? theme.metrics.controlHeightCompact : theme.metrics.controlHeightSmall
                                    text: "↻"
                                    padding: 0
                                    font.pixelSize: Math.round(13 * theme.textSize / 10)
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.name: qsTr("Aggiorna Navidrome")
                                    ToolTip.visible: hovered || activeFocus
                                    ToolTip.text: qsTr("Aggiorna Navidrome")
                                    background: Rectangle {
                                        radius: theme.metrics.radiusSmall
                                        color: navidromeRefreshButton.down ? theme.colors.selection : "transparent"
                                        border.color: navidromeRefreshButton.activeFocus ? theme.accent : theme.colors.selection
                                        border.width: navidromeRefreshButton.activeFocus ? 2 : 1
                                    }
                                    onClicked: { backend.refreshNavidromeHistory(); backend.refreshNavidromePlayback() }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: theme.metrics.spaceSm
                                MetricCell {
                                    Layout.fillWidth: true
                                    label: qsTr("Ascolti registrati")
                                    value: win.navidromeCount(win.navidromePeriodKey(false))
                                    valueSize: 15
                                    emphasized: true
                                }
                                MetricCell {
                                    Layout.fillWidth: true
                                    label: qsTr("Brani distinti")
                                    value: win.navidromeCount(win.navidromePeriodKey(true))
                                }
                            }
                            Item {
                                id: activityStrip
                                visible: win.height > 1000 && (backend.previewMode || backend.navidromeStats.activityAvailable === true)
                                Layout.fillWidth: true
                                Layout.preferredHeight: win.height <= 1000 ? 16 : theme.metrics.controlHeight
                                property int peak: win.navidromeActivityMax()
                                RowLayout {
                                    anchors.fill: parent
                                    spacing: theme.metrics.spaceSm
                                    Item {
                                        id: activityBars
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Repeater {
                                            model: backend.navidromeStats.activity || []
                                            delegate: Rectangle {
                                                required property var modelData
                                                required property int index
                                                property real barHeight: activityStrip.peak > 0 ? Math.max(2, (Number(modelData.count) / activityStrip.peak) * (activityBars.height - 4)) : 2
                                                width: activityBars.width > 0 ? Math.max(1, (activityBars.width - 46) / 24) : 0
                                                height: barHeight
                                                x: index * (width + 2)
                                                y: activityBars.height - height
                                                radius: theme.metrics.radiusSmall
                                                color: Number(modelData.count) > 0 ? theme.accent : theme.colors.selection
                                                HoverHandler { id: barHover }
                                                ToolTip.visible: barHover.hovered
                                                ToolTip.text: modelData.hour + ":00 · " + modelData.count + qsTr(" ascolti")
                                            }
                                        }
                                    }
                                    Label { text: qsTr("24H"); color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                                }
                            }
                            Label {
                                visible: win.height > 1000 && !backend.previewMode && backend.navidromeStats.activityAvailable !== true
                                Layout.fillWidth: true
                                text: qsTr("Attività 24h non disponibile")
                                color: theme.colors.muted
                                font.pixelSize: Math.round(10 * theme.textSize / 10)
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: theme.metrics.spaceHairline
                            color: theme.colors.ruleSubtle
                        }

                        PanelFrame {
                            accessibleName: qsTr("Mercati")
                            embedded: true
                            status: backend.previewMode ? qsTr("Anteprima") : backend.marketStatus
                            statusColor: backend.previewMode ? theme.colors.muted : backend.marketStatus.startsWith(qsTr("Crypto aggiornate")) ? theme.colors.green : theme.colors.yellow
                            compact: true
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 5

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("Cripto, 24 ore"); color: theme.foreground; font.pixelSize: Math.round(11 * theme.textSize / 10); font.weight: Font.Medium }
                                Item { Layout.fillWidth: true }
                                Label { text: qsTr("Azioni, seduta"); color: theme.colors.muted; font.pixelSize: Math.round(11 * theme.textSize / 10) }
                            }
                            ListView {
                                id: marketList
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                activeFocusOnTab: true
                                Accessible.name: qsTr("Quotazioni di mercato")
                                clip: true
                                model: backend.markets
                                spacing: theme.metrics.spaceXs
                                highlightFollowsCurrentItem: true
                                highlightMoveDuration: 120
                                highlight: Rectangle {
                                    visible: marketList.activeFocus
                                    color: "transparent"
                                    border.color: theme.accent
                                    border.width: 2
                                    radius: theme.metrics.radiusSmall
                                }
                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                                delegate: RowLayout {
                                    required property var modelData
                                    required property int index
                                    HoverHandler { id: marketHover }
                                    ToolTip.visible: marketHover.hovered || (marketList.activeFocus && index === marketList.currentIndex)
                                    ToolTip.text: win.marketTooltip(modelData)
                                    width: ListView.view.width
                                    height: win.height <= 1000 ? 27 : 32
                                    spacing: theme.metrics.spaceSm
                                    Label { Layout.preferredWidth: 42; text: modelData.id; color: theme.foreground; font.pixelSize: Math.round(13 * theme.textSize / 10); font.weight: Font.Medium; font.family: "monospace" }
                                    Sparkline { Layout.fillWidth: true; Layout.preferredWidth: 80; color: modelData.crypto ? theme.accent : theme.colors.green; values: modelData.sparkline; preview: backend.previewMode }
                                    Label { Layout.preferredWidth: 72; text: win.formatMarketPrice(modelData.price); color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); horizontalAlignment: Text.AlignRight; font.family: "monospace" }
                                    Label { Layout.preferredWidth: 54; text: win.formatMarketChange(modelData.change); color: modelData.change <= -999 ? theme.colors.muted : modelData.change > 0 ? theme.colors.green : modelData.change < 0 ? theme.colors.red : theme.colors.muted; font.pixelSize: Math.round(11 * theme.textSize / 10); horizontalAlignment: Text.AlignRight; font.family: "monospace" }
                                }
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.ruleSubtle }
                            Label { Layout.fillWidth: true; text: backend.stockStatus; color: backend.previewMode ? theme.colors.muted : backend.stockStatus.startsWith(qsTr("Azioni aggiornate")) ? theme.colors.green : theme.colors.yellow; font.pixelSize: Math.round(11 * theme.textSize / 10); wrapMode: Text.WordWrap; elide: Text.ElideRight }
                        }
                    }
                }
            }

            ClockStrip {
                visible: !win.playerFullscreen
                Layout.fillWidth: true
                Layout.preferredHeight: theme.metrics.clockStripHeight
                Layout.minimumHeight: theme.metrics.clockStripHeight
                Layout.maximumHeight: theme.metrics.clockStripHeight
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: theme.metrics.spaceLg
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.metrics.radiusLarge }
        ColumnLayout {
            spacing: theme.metrics.spaceSm
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Label { text: qsTr("Scorciatoie"); color: theme.foreground; font.pixelSize: Math.round(14 * theme.textSize / 10); font.weight: Font.Medium; Layout.bottomMargin: theme.metrics.spaceXs }
            Repeater {
                model: [
                    { keys: "M", action: qsTr("Attiva o disattiva audio") },
                    { keys: "F11", action: qsTr("Schermo intero video") },
                    { keys: "?", action: qsTr("Mostra o nasconde le scorciatoie") },
                    { keys: "Q", action: qsTr("Chiudi control room") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: theme.metrics.spaceLg
                    Label { Layout.preferredWidth: 90; text: modelData.keys; color: theme.accent; font.bold: true; font.family: "monospace" }
                    Label { text: modelData.action; color: theme.foreground }
                }
            }
        }
    }
}

