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
        : webcamActive ? qsTr("WEBCAM · VIDEO ESTERNO")
        : pageLoading ? qsTr("CARICAMENTO PLAYER")
        : pageFailed ? qsTr("PAGINA NON DISPONIBILE")
        : qsTr("PLAYER UFFICIALE · PLAY/COOKIE POSSIBILE")

    function channelUrl(name) {
        if (name === "Rai News 24") return "https://www.raiplay.it/dirette/rainews24"
        if (name === "BBC News") return "https://www.youtube.com/@BBCNews/live"
        if (name === "Euronews") return "https://www.euronews.com/live"
        return "https://www.digi24.ro/live/digi24"
    }

    function showWebcam(url, name, sourceType) {
        if (!url || !url.startsWith("https://")) return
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
        radius: Math.min(theme.radius, 7)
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
                    httpUserAgent: "OmarchyControlRoom/0.1.0 (personal desktop app)"
                }

                onLoadingChanged: function(loadRequest) {
                    if (loadRequest.status === WebEngineView.LoadStartedStatus) {
                        root.pageLoading = true
                        root.pageFailed = false
                    } else if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                        root.pageLoading = false
                        root.syncHlsAudio()
                    } else if (loadRequest.status === WebEngineView.LoadFailedStatus) {
                        root.pageLoading = false
                        root.pageFailed = true
                    }
                }
                onRenderProcessTerminated: function(terminationStatus, exitCode) {
                    root.pageLoading = false
                    root.pageFailed = true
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
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                verticalAlignment: Text.AlignVCenter
                text: root.webcamActive ? root.webcamName : root.pageLoading ? qsTr("Caricamento della pagina ufficiale…") : qsTr("Pagina non disponibile · controlla la connessione")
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
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                verticalAlignment: Text.AlignVCenter
                text: qsTr("Player ufficiale · cookie o avvio potrebbero richiedere un clic")
                color: theme.colors.muted
                font.pixelSize: Math.round(9 * theme.textSize / 10)
                elide: Text.ElideRight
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
                width: parent.width - 30
                spacing: 7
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
                    text: qsTr("RIQUADRO LIVE NEWS")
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
                anchors.margins: 8
                radius: 4
                color: theme.colors.red
                width: 42
                height: 18
                Label { anchors.centerIn: parent; text: qsTr("DEMO"); color: theme.background; font.pixelSize: Math.round(9 * theme.textSize / 10); font.bold: true }
            }
        }
    }
}
