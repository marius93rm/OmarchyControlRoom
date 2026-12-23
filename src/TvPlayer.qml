import QtQuick
import QtQuick.Controls
import QtWebEngine

Item {
    id: root

    property string channel: "Digi24"
    property string webcamUrl: ""
    property string webcamName: ""
    property string webcamSourceType: "page"
    property bool webcamActive: false
    property bool pageLoading: false
    property bool pageFailed: false
    readonly property string sourceUrl: webcamActive
        ? webcamSourceType === "hls" ? "qrc:/player/hls.html?url=" + encodeURIComponent(webcamUrl) : webcamUrl
        : channelUrl(channel)
    readonly property string status: backend.previewMode ? qsTr("ANTEPRIMA")
        : pageFailed ? (webcamActive ? qsTr("WEBCAM NON DISPONIBILE") : qsTr("PAGINA NON DISPONIBILE"))
        : pageLoading ? (webcamActive ? qsTr("CARICAMENTO WEBCAM") : qsTr("CARICAMENTO PLAYER"))
        : webcamActive ? qsTr("WEBCAM · %1").arg(webcamName)
        : qsTr("PLAYER UFFICIALE · PLAY/COOKIE POSSIBILE")

    function channelUrl(name) {
        if (name === "Rai News 24") return "https://www.raiplay.it/dirette/rainews24"
        if (name === "BBC News") return "https://www.youtube.com/@BBCNews/live"
        if (name === "Euronews") return "https://www.youtube.com/c/euronews/live"
        return "https://www.digi24.ro/live/digi24"
    }

    function showWebcam(url, name, sourceType) {
        if (!url || !url.startsWith("https://")) return
        if (sourceType && sourceType !== "page" && sourceType !== "hls") return
        webcamUrl = url
        webcamName = name || qsTr("Webcam")
        webcamSourceType = sourceType || "page"
        webcamActive = true
        pageFailed = false
    }

    function returnToChannel() {
        webcamActive = false
        webcamUrl = ""
        webcamName = ""
        webcamSourceType = "page"
        pageFailed = false
    }

    function retry() {
        pageFailed = false
        pageLoading = true
        if (!playerLoader.item) return
        // Loader.item is declared as QObject by Qt; the loaded component is a WebEngineView.
        // qmllint disable missing-property
        playerLoader.item.reload()
        // qmllint enable missing-property
    }

    function openInBrowser() {
        backend.openArticle(webcamActive ? webcamUrl : channelUrl(channel))
    }

    function applyCookiePreference() {
        if (webcamActive || backend.previewMode || !playerLoader.item) return
        const script = "(() => {"
            + "const host = location.hostname.toLowerCase();"
            + "const allowed = ['digi24.ro','raiplay.it','youtube.com','youtube-nocookie.com','google.com','euronews.com'];"
            + "if (!allowed.some(domain => host === domain || host.endsWith('.' + domain))) return false;"
            + "const normalize = value => String(value || '').toLowerCase().normalize('NFD').replace(/[\\u0300-\\u036f]/g,'').replace(/\\s+/g,' ').trim();"
            + "const reject = new Set(['reject all','reject all cookies','reject all optional cookies','reject optional cookies','reject non-essential cookies','only necessary cookies','accept necessary cookies only','continue without accepting','decline all','refuse all','refuse all cookies','refuse optional cookies','rifiuta tutto','rifiuta tutti','rifiuta tutti i cookie','rifiuta tutti i cookie facoltativi','rifiuta i cookie opzionali','rifiuta i cookie non necessari','solo cookie necessari','solo cookie tecnici','accetta solo i cookie necessari','accetta solo cookie tecnici','continua senza accettare','refuza toate','refuza toate cookie-urile','respinge toate','respinge toate cookie-urile','doar cookie-urile necesare','doar strict necesare','numai cookie-uri necesare']);"
            + "const findReject = () => {"
            + "for (const button of document.querySelectorAll('button,[role=button],input[type=button],input[type=submit]')) {"
            + "const label = normalize(button.innerText || button.value || button.getAttribute('aria-label'));"
            + "if (reject.has(label)) { button.click(); return true; }"
            + "} return false; };"
            + "if (findReject()) return true;"
            + "const observer = new MutationObserver(() => { if (findReject()) observer.disconnect(); });"
            + "observer.observe(document.documentElement, { childList: true, subtree: true, attributes: true, characterData: true });"
            + "setTimeout(() => observer.disconnect(), 60000); return true; })()";
        // Loader.item is declared as QObject by Qt; the loaded component is a WebEngineView.
        // qmllint disable missing-property
        playerLoader.item.runJavaScript(script)
        // qmllint enable missing-property
    }

    function syncHlsAudio() {
        if (!webcamActive || webcamSourceType !== "hls" || !playerLoader.item) return
        // Loader.item is declared as QObject by Qt; the loaded component is a WebEngineView.
        // qmllint disable missing-property
        playerLoader.item.runJavaScript("window.setMuted && window.setMuted(" + backend.audioMuted + ")")
        // qmllint enable missing-property
    }

    Connections {
        target: backend
        function onWebcamSelected(url, name, sourceType) { root.showWebcam(url, name, sourceType) }
        function onAudioMutedChanged() { root.syncHlsAudio() }
    }

    Rectangle {
        anchors.fill: parent
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.metrics.radiusSmall
        clip: true

        Loader {
            id: playerLoader
            anchors.fill: parent
            active: backend.networkEnabled && !backend.previewMode
            asynchronous: true
            sourceComponent: playerComponent
        }

        Component {
            id: playerComponent
            WebEngineView {
                id: player
                anchors.fill: parent
                url: root.sourceUrl
                audioMuted: backend.audioMuted
                backgroundColor: "#070b10"
                settings.playbackRequiresUserGesture: false
                settings.javascriptCanOpenWindows: false
                settings.fullScreenSupportEnabled: false
                settings.localContentCanAccessRemoteUrls: true
                profile: WebEngineProfile {
                    storageName: "omarchy-control-room-tv"
                    persistentCookiesPolicy: WebEngineProfile.ForcePersistentCookies
                }

                onLoadingChanged: function(loadRequest) {
                    if (loadRequest.status === WebEngineView.LoadStartedStatus) {
                        root.pageLoading = true
                        root.pageFailed = false
                    } else if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                        root.pageLoading = false
                        root.syncHlsAudio()
                        if (!root.webcamActive) root.applyCookiePreference()
                    } else if (loadRequest.status === WebEngineView.LoadFailedStatus) {
                        root.pageLoading = false
                        root.pageFailed = true
                    }
                }
                onRenderProcessTerminated: function(terminationStatus, exitCode) {
                    root.pageLoading = false
                    root.pageFailed = true
                }
                onJavaScriptConsoleMessage: function(level, message, lineNumber, sourceID) {
                    if (root.webcamActive && String(message).startsWith("OCR_HLS_FAILED")) {
                        root.pageLoading = false
                        root.pageFailed = true
                    }
                }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 24
            color: theme.background
            opacity: 0.88
            visible: !backend.previewMode && (root.webcamActive || root.pageLoading || root.pageFailed)
            Label {
                anchors.fill: parent
                anchors.leftMargin: theme.metrics.spaceSm
                anchors.rightMargin: theme.metrics.spaceSm
                verticalAlignment: Text.AlignVCenter
                text: root.pageFailed
                    ? (root.webcamActive ? qsTr("Webcam non disponibile · controlla la fonte") : qsTr("Pagina non disponibile · controlla la connessione"))
                    : root.webcamActive ? root.webcamName
                    : root.pageLoading ? qsTr("Caricamento della pagina ufficiale…") : ""
                color: root.pageFailed ? theme.colors.red : theme.foreground
                font.pixelSize: Math.round(9 * theme.textSize / 10)
                elide: Text.ElideRight
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 25
            color: theme.background
            opacity: 0.88
            visible: !backend.previewMode && !root.pageLoading
            Label {
                anchors.fill: parent
                anchors.leftMargin: theme.metrics.spaceSm
                anchors.rightMargin: theme.metrics.controlHeight + theme.metrics.spaceXs
                verticalAlignment: Text.AlignVCenter
                text: root.webcamActive ? qsTr("Webcam · fonte configurata") : qsTr("Player ufficiale · cookie o avvio potrebbero richiedere un clic")
                color: theme.colors.muted
                font.pixelSize: Math.round(9 * theme.textSize / 10)
                elide: Text.ElideRight
            }
            ToolButton {
                id: openSourceButton
                anchors.right: parent.right
                anchors.rightMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                width: theme.metrics.controlHeight
                height: theme.metrics.controlHeightCompact
                visible: !root.pageFailed
                text: "↗"
                font.pixelSize: Math.round(14 * theme.textSize / 10)
                focusPolicy: Qt.StrongFocus
                Accessible.name: qsTr("Apri la diretta nel browser")
                ToolTip.visible: hovered || activeFocus
                ToolTip.text: qsTr("Apri la diretta nel browser")
                background: Rectangle {
                    radius: theme.metrics.radiusSmall
                    color: openSourceButton.hovered || openSourceButton.activeFocus ? theme.colors.selection : "transparent"
                    border.color: openSourceButton.activeFocus ? theme.accent : "transparent"
                    border.width: openSourceButton.activeFocus ? 2 : 0
                }
                onClicked: root.openInBrowser()
            }
        }

        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 28
            height: 66
            radius: theme.metrics.radiusSmall
            color: theme.background
            border.color: theme.colors.red
            visible: !backend.previewMode && root.pageFailed
            Column {
                anchors.fill: parent
                anchors.margins: theme.metrics.spaceSm
                spacing: theme.metrics.spaceXs
                Label {
                    width: parent.width
                    text: qsTr("Sorgente non raggiungibile")
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: theme.metrics.spaceXs
                    Button {
                        height: theme.metrics.controlHeightCompact
                        text: qsTr("RIPROVA")
                        font.pixelSize: Math.round(9 * theme.textSize / 10)
                        onClicked: root.retry()
                    }
                    Button {
                        height: theme.metrics.controlHeightCompact
                        text: qsTr("APRI NEL BROWSER")
                        font.pixelSize: Math.round(9 * theme.textSize / 10)
                        onClicked: root.openInBrowser()
                    }
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            visible: backend.previewMode || !backend.networkEnabled || playerLoader.status === Loader.Error
            color: "#080d13"
            Canvas {
                anchors.fill: parent
                opacity: 0.17
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.strokeStyle = theme.accent
                    ctx.lineWidth = 1
                    for (let y = height * 0.16; y < height; y += 30) {
                        ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke()
                    }
                }
            }
            Column {
                anchors.centerIn: parent
                width: parent.width - theme.metrics.spaceLg
                spacing: theme.metrics.spaceSm
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: backend.previewMode ? qsTr("ANTEPRIMA · ") + root.channel.toUpperCase() : qsTr("PLAYER TV NON DISPONIBILE")
                    color: theme.accent
                    font.pixelSize: Math.round(11 * theme.textSize / 10)
                    font.bold: true
                    font.letterSpacing: 1.1
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("DIRETTA IN ANTEPRIMA")
                    color: theme.foreground
                    font.pixelSize: Math.round(18 * theme.textSize / 10)
                    font.weight: Font.DemiBold
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: backend.previewMode ? qsTr("Dati dimostrativi · diretta non riprodotta") : qsTr("La rete è disabilitata per questa sessione.")
                    color: theme.colors.muted
                    font.pixelSize: Math.round(9 * theme.textSize / 10)
                    wrapMode: Text.WordWrap
                }
            }
            Rectangle {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: theme.metrics.spaceSm
                radius: theme.metrics.spaceMicro
                color: theme.colors.red
                width: 42
                height: 18
                Label { anchors.centerIn: parent; text: qsTr("DEMO"); color: theme.background; font.pixelSize: Math.round(9 * theme.textSize / 10); font.bold: true }
            }
        }
    }
}
