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
    property bool helpVisible: false
    property int navidromePeriod: 0
    readonly property real sidePanelWidth: Math.max(390, Math.min(520, 390 + (win.width - 1600) * 0.13))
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
    Shortcut { sequence: "Space"; onActivated: backend.toggleAudio() }
    Shortcut { sequence: "M"; onActivated: backend.toggleAudio() }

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
            anchors.margins: 15
            spacing: 9

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 43
                color: "transparent"

                RowLayout {
                    anchors.fill: parent
                    spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        radius: 17
                        color: theme.accent
                        Label { anchors.centerIn: parent; text: "◎"; color: theme.accentForeground; font.pixelSize: Math.round(22 * theme.textSize / 10); font.bold: true }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label { text: qsTr("OMARCHY CONTROL ROOM"); color: theme.foreground; font.pixelSize: Math.round(16 * theme.textSize / 10); font.weight: Font.Black; font.letterSpacing: 1.4 }
                        Label { text: qsTr("PERSONAL SITUATION BOARD  /  ROMANIA · BRAȘOV"); color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10); font.letterSpacing: 1.2 }
                    }
                    Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 28; color: theme.colors.selection }
                    Rectangle {
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        radius: 4
                        color: backend.previewMode ? theme.colors.yellow : theme.colors.muted
                    }
                    Label {
                        text: backend.previewMode ? qsTr("ANTEPRIMA · DATI NON REALI") : qsTr("FONTI INDIPENDENTI · STATO PER PANNELLO")
                        color: backend.previewMode ? theme.colors.yellow : theme.colors.muted
                        font.pixelSize: Math.round(10 * theme.textSize / 10)
                        font.weight: Font.DemiBold
                        font.letterSpacing: 0.55
                    }
                    Label { text: "?"; color: theme.accent; font.pixelSize: Math.round(16 * theme.textSize / 10); font.bold: true; padding: 8 }
                }
            }

            RowLayout {
                id: mainContent
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                ColumnLayout {
                    Layout.preferredWidth: win.sidePanelWidth
                    Layout.maximumWidth: win.sidePanelWidth
                    Layout.minimumWidth: win.sidePanelWidth
                    Layout.fillHeight: true
                    spacing: 10

                    PanelFrame {
                        id: newsPanel
                        title: qsTr("NOTIZIE RSS")
                        status: backend.previewMode ? qsTr("RSS · FEED DI PROVA") : backend.newsStatus
                        statusColor: backend.previewMode ? theme.colors.yellow
                            : backend.newsStatus.startsWith(qsTr("RSS aggiornati")) ? theme.colors.green
                            : backend.newsStatus.startsWith(qsTr("RSS non disponibile")) ? theme.colors.red : theme.colors.yellow
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 7

                        ListView {
                            id: newsList
                            objectName: "newsList"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 2
                            model: backend.previewMode ? win.previewNews : backend.newsItems
                            ScrollBar.vertical: ScrollBar {
                                policy: ScrollBar.AsNeeded
                                Material.roundedScale: theme.radius
                            }
                            delegate: Item {
                                required property var modelData
                                width: ListView.view.width
                                height: 77
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 2
                                    spacing: 10
                                    Rectangle {
                                        Layout.preferredWidth: 78
                                        Layout.fillHeight: true
                                        radius: Math.min(theme.radius, 6)
                                        color: theme.colors.selection
                                        clip: true
                                        visible: newsImage.status !== Image.Ready
                                        Label {
                                            anchors.centerIn: parent
                                            text: newsImage.status === Image.Loading ? "…" : qsTr("IMG")
                                            color: theme.colors.muted
                                            font.pixelSize: Math.round(9 * theme.textSize / 10)
                                            font.bold: true
                                        }
                                    }
                                    Image {
                                        id: newsImage
                                        Layout.preferredWidth: 78
                                        Layout.fillHeight: true
                                        visible: status === Image.Ready
                                        source: modelData.imageUrl || ""
                                        asynchronous: true
                                        cache: true
                                        fillMode: Image.PreserveAspectCrop
                                        sourceSize.width: 156
                                        sourceSize.height: 154
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        spacing: 3
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label { text: modelData.source; color: theme.accent; font.pixelSize: Math.round(9 * theme.textSize / 10); font.weight: Font.Bold; elide: Text.ElideRight }
                                            Item { Layout.fillWidth: true }
                                            Label { text: modelData.time || qsTr("Data N/D"); color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10); font.family: "monospace" }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            text: modelData.title
                                            color: theme.foreground
                                            font.pixelSize: Math.round(12 * theme.textSize / 10)
                                            wrapMode: Text.WordWrap
                                            elide: Text.ElideRight
                                            maximumLineCount: 2
                                        }
                                    }
                                }
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.colors.selection; opacity: 0.55 }
                                HoverHandler {
                                    cursorShape: modelData.link ? Qt.PointingHandCursor : Qt.ArrowCursor
                                }
                                TapHandler {
                                    acceptedButtons: Qt.LeftButton
                                    onTapped: if (modelData.link) backend.openArticle(modelData.link)
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            visible: !backend.previewMode && newsList.count === 0
                            text: backend.newsStatus
                            color: theme.colors.muted
                            font.pixelSize: Math.round(12 * theme.textSize / 10)
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.WordWrap
                        }
                    }

                    PanelFrame {
                        id: tvPanel
                        title: qsTr("LIVE NEWS TV")
                        status: tvPlayer.status
                        statusColor: tvPlayer.pageFailed ? theme.colors.red : tvPlayer.webcamActive ? theme.accent : theme.colors.yellow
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
                            Layout.preferredHeight: 32
                            spacing: 7
                            ComboBox {
                                id: channelSelector
                                Layout.fillWidth: true
                                Layout.preferredHeight: 31
                                model: ["Digi24", "Rai News 24", "BBC News", "Euronews"]
                                currentIndex: 0
                                font.pixelSize: Math.round(11 * theme.textSize / 10)
                                Material.roundedScale: theme.radius
                                onActivated: win.selectedChannel = currentText
                            }
                            Button {
                                visible: tvPlayer.webcamActive
                                Layout.preferredWidth: 90
                                Layout.preferredHeight: 31
                                text: qsTr("TORNA TV")
                                font.pixelSize: Math.round(10 * theme.textSize / 10)
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                onClicked: tvPlayer.returnToChannel()
                            }
                            Button {
                                id: audioButton
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 31
                                text: backend.audioMuted ? qsTr("AUDIO OFF") : qsTr("AUDIO ON")
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                onClicked: backend.toggleAudio()
                            }
                        }
                    }
                }

                MapPreview {
                    id: mapPanel
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                }

                ColumnLayout {
                    Layout.preferredWidth: win.sidePanelWidth
                    Layout.maximumWidth: win.sidePanelWidth
                    Layout.minimumWidth: win.sidePanelWidth
                    Layout.fillHeight: true
                    spacing: 10

                    PanelFrame {
                        title: qsTr("CODEX · CONSUMI")
                        status: backend.previewMode ? qsTr("ESEMPIO") : backend.codexStatus
                        statusColor: backend.previewMode ? theme.colors.yellow : backend.codexStale ? theme.colors.yellow : theme.colors.green
                        compact: true
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 3

                        Label {
                            visible: backend.previewMode
                            text: backend.previewMode ? qsTr("Valori dimostrativi · record locale Omarchy") : backend.codexStatus
                            color: backend.codexStale && !backend.previewMode ? theme.colors.yellow : theme.colors.muted
                            font.pixelSize: Math.round(10 * theme.textSize / 10)
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Repeater {
                            model: backend.previewMode ? win.previewCodexLimits : backend.codexLimits
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4
                                RowLayout {
                                    Layout.fillWidth: true
                                    Label { Layout.fillWidth: true; text: modelData.label; color: theme.foreground; font.pixelSize: Math.round(11 * theme.textSize / 10); elide: Text.ElideRight }
                                    Label { text: modelData.percent >= 0 ? Math.round(modelData.percent) + " %" : "—"; color: theme.accent; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace"; font.bold: true }
                                }
                                ProgressBar { Layout.fillWidth: true; visible: modelData.percent >= 0; value: Math.max(0, Math.min(1, modelData.percent / 100)); from: 0; to: 1; Material.accent: theme.accent; Material.roundedScale: theme.radius }
                                Label { text: win.formatCodexReset(modelData.resetsAt); color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                            }
                        }
                        Label {
                            visible: !backend.previewMode && backend.codexLimits.length === 0
                            text: backend.codexStatus
                            color: theme.colors.muted
                            font.pixelSize: Math.round(10 * theme.textSize / 10)
                            Layout.fillWidth: true
                        }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.selection; opacity: 0.6 }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { Layout.fillWidth: true; text: qsTr("Prompt · oggi"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: win.formatCodexCount(backend.previewMode ? 42 : backend.codexTodayPrompts); color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace" }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { Layout.fillWidth: true; text: qsTr("Token · oggi"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: win.formatCodexCount(backend.previewMode ? 123456 : backend.codexTodayTokens); color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace" }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { Layout.fillWidth: true; text: qsTr("Sessioni · oggi"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: win.formatCodexCount(backend.previewMode ? 8 : backend.codexTodaySessions); color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace" }
                        }
                    }

                    PanelFrame {
                        title: qsTr("NAVIDROME · LISTENING")
                        status: backend.previewMode ? qsTr("DEMO") : backend.navidromeHistoryStatus
                        statusColor: backend.previewMode ? theme.colors.green : backend.navidromeHistoryStale ? theme.colors.yellow : theme.colors.green
                        compact: true
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 4

                        Label {
                            Layout.fillWidth: true
                            text: backend.navidromePlaybackStatus
                            color: backend.previewMode ? theme.colors.green
                                : backend.navidromePlaybackStale ? theme.colors.yellow
                                : backend.navidromeNowPlaying.length > 0 ? theme.colors.green : theme.colors.muted
                            font.pixelSize: Math.round(9 * theme.textSize / 10)
                            elide: Text.ElideRight
                        }
                        ListView {
                            id: nowPlayingList
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(backend.navidromeNowPlaying.length, 2) * 42
                                + Math.max(0, Math.min(backend.navidromeNowPlaying.length, 2) - 1) * 3
                            visible: backend.navidromeNowPlaying.length > 0
                            interactive: backend.navidromeNowPlaying.length > 2
                            clip: true
                            spacing: 3
                            model: backend.navidromeNowPlaying
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 5
                                color: theme.colors.selection
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    spacing: 8
                                    Label { text: "♪"; color: theme.accent; font.pixelSize: Math.round(19 * theme.textSize / 10) }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        Label {
                                            Layout.fillWidth: true
                                            text: modelData.title || qsTr("Brano senza titolo")
                                            color: theme.foreground
                                            font.pixelSize: Math.round(10 * theme.textSize / 10)
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: [modelData.artist, modelData.album, modelData.playerName,
                                                  modelData.minutesAgo >= 0 ? qsTr("%1 min fa").arg(modelData.minutesAgo) : ""]
                                                  .filter(function (value) { return value && value.length > 0 }).join(" · ")
                                            color: theme.colors.muted
                                            font.pixelSize: Math.round(9 * theme.textSize / 10)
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
                            font.pixelSize: Math.round(10 * theme.textSize / 10)
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Repeater {
                                model: [qsTr("OGGI"), qsTr("7 GIORNI"), qsTr("30 GIORNI")]
                                delegate: Button {
                                    required property string modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 26
                                    text: modelData
                                    font.pixelSize: Math.round(9 * theme.textSize / 10)
                                    focusPolicy: Qt.NoFocus
                                    Material.roundedScale: theme.radius
                                    highlighted: win.navidromePeriod === index
                                    onClicked: win.navidromePeriod = index
                                }
                            }
                            Button {
                                Layout.preferredWidth: 35
                                Layout.preferredHeight: 26
                                text: "↻"
                                font.pixelSize: Math.round(15 * theme.textSize / 10)
                                focusPolicy: Qt.NoFocus
                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Aggiorna Navidrome")
                                onClicked: { backend.refreshNavidromeHistory(); backend.refreshNavidromePlayback() }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { Layout.fillWidth: true; text: qsTr("Ascolti registrati"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: win.navidromeCount(win.navidromePeriodKey(false)); color: theme.foreground; font.pixelSize: Math.round(16 * theme.textSize / 10); font.family: "monospace"; font.bold: true }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { Layout.fillWidth: true; text: qsTr("Brani distinti"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
                            Label { text: win.navidromeCount(win.navidromePeriodKey(true)); color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); font.family: "monospace" }
                        }
                        Item {
                            id: activityStrip
                            visible: backend.previewMode || backend.navidromeStats.activityAvailable === true
                            Layout.fillWidth: true
                            Layout.preferredHeight: 34
                            property int peak: win.navidromeActivityMax()
                            RowLayout {
                                anchors.fill: parent
                                spacing: 6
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
                                            radius: 2
                                            color: Number(modelData.count) > 0 ? theme.accent : theme.colors.selection
                                            HoverHandler { id: barHover }
                                            ToolTip.visible: barHover.hovered
                                            ToolTip.text: modelData.hour + ":00 · " + modelData.count + qsTr(" ascolti")
                                        }
                                    }
                                }
                                Label { text: qsTr("24H"); color: theme.colors.muted; font.pixelSize: Math.round(8 * theme.textSize / 10) }
                            }
                        }
                        Label {
                            visible: !backend.previewMode && backend.navidromeStats.activityAvailable !== true
                            Layout.fillWidth: true
                            text: qsTr("Attività 24h non disponibile")
                            color: theme.colors.muted
                            font.pixelSize: Math.round(9 * theme.textSize / 10)
                        }
                    }

                    PanelFrame {
                        title: qsTr("MERCATI · EUR")
                        status: backend.previewMode ? qsTr("ESEMPIO") : backend.marketStatus
                        statusColor: backend.previewMode ? theme.colors.yellow : backend.marketStatus.startsWith(qsTr("Crypto aggiornate")) ? theme.colors.green : theme.colors.yellow
                        compact: true
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 5

                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("CRYPTO · 24H"); color: theme.accent; font.pixelSize: Math.round(9 * theme.textSize / 10); font.bold: true }
                            Item { Layout.fillWidth: true }
                            Label { text: qsTr("AZIONI · SEDUTA"); color: theme.colors.muted; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                        }
                        Repeater {
                            model: backend.markets
                            delegate: RowLayout {
                                required property var modelData
                                required property int index
                                HoverHandler { id: marketHover }
                                ToolTip.visible: marketHover.hovered
                                ToolTip.text: win.marketTooltip(modelData)
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 32
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 4; Layout.preferredHeight: 19; radius: 2; color: modelData.stale ? theme.colors.yellow : modelData.crypto ? theme.accent : theme.colors.green }
                                Label { Layout.preferredWidth: 42; text: modelData.id; color: theme.foreground; font.pixelSize: Math.round(12 * theme.textSize / 10); font.bold: true; font.family: "monospace" }
                                Sparkline { Layout.fillWidth: true; Layout.preferredWidth: 80; color: modelData.crypto ? theme.accent : theme.colors.green; values: modelData.sparkline; preview: backend.previewMode }
                                Label { Layout.preferredWidth: 72; text: win.formatMarketPrice(modelData.price); color: theme.foreground; font.pixelSize: Math.round(10 * theme.textSize / 10); horizontalAlignment: Text.AlignRight; font.family: "monospace" }
                                Label { Layout.preferredWidth: 54; text: win.formatMarketChange(modelData.change); color: modelData.change <= -999 ? theme.colors.muted : modelData.change > 0 ? theme.colors.green : modelData.change < 0 ? theme.colors.red : theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10); horizontalAlignment: Text.AlignRight; font.family: "monospace" }
                            }
                        }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.selection; opacity: 0.65 }
                        Label { Layout.fillWidth: true; text: backend.stockStatus; color: backend.stockStatus.startsWith(qsTr("Azioni aggiornate")) ? theme.colors.green : theme.colors.yellow; font.pixelSize: Math.round(9 * theme.textSize / 10); wrapMode: Text.WordWrap; elide: Text.ElideRight }
                    }
                }
            }

            ClockStrip {
                Layout.fillWidth: true
                Layout.preferredHeight: 134
                Layout.minimumHeight: 134
                Layout.maximumHeight: 134
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 20
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        ColumnLayout {
            spacing: 9
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Label { text: qsTr("SCORCIATOIE"); color: theme.accent; font.pixelSize: Math.round(13 * theme.textSize / 10); font.bold: true; Layout.bottomMargin: 4 }
            Repeater {
                model: [
                    { keys: "Space / M", action: qsTr("Attiva o disattiva audio") },
                    { keys: "?", action: qsTr("Mostra o nasconde le scorciatoie") },
                    { keys: "Q", action: qsTr("Chiudi control room") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 18
                    Label { Layout.preferredWidth: 90; text: modelData.keys; color: theme.accent; font.bold: true; font.family: "monospace" }
                    Label { text: modelData.action; color: theme.foreground }
                }
            }
        }
    }
}

