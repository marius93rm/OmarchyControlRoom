import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtWebEngine
import QtWebChannel

PanelFrame {
    id: root
    title: qsTr("ROMANIA CENTRALE · BRAȘOV / CODLEA")
    status: root.mapRendererReady ? backend.flightsStatus : qsTr("OPENFREEMAP · OPENSTREETMAP")
    statusColor: root.mapRendererReady && backend.flightsStatus.startsWith(qsTr("Voli aggiornati")) ? theme.colors.green : theme.accent

    property bool weatherOn: true
    property bool flightsOn: true
    property bool webcamsOn: true
    property bool pageLoaded: false
    property bool mapRendererReady: false
    property string pageStatus: qsTr("INIZIALIZZAZIONE MAPPA")
    property string weatherFrameStatus: qsTr("METEO · IN ATTESA")
    property bool flightDetailsVisible: false
    property var selectedFlight: ({})

    Connections {
        target: backend
        function onFlightSelected(details) {
            root.selectedFlight = details
            root.flightDetailsVisible = true
        }
        function onFlightsChanged() { root.syncMap() }
        function onWebcamsChanged() { root.syncMap() }
        function onWeatherGridChanged() { root.syncMap() }
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.pageLoaded && root.mapRendererReady
        onTriggered: {
            if (!mapLoader.item) return
            // Loader.item is declared as QObject by Qt; the loaded component is a WebEngineView.
            // qmllint disable missing-property
            mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.weatherStatus()", function(result) {
                if (result) root.weatherFrameStatus = String(result)
            })
            // qmllint enable missing-property
        }
    }

    // Loader.item is declared QObject by Qt; the loaded component is a WebEngineView.
    // qmllint disable missing-property
    function syncMap() {
        if (!pageLoaded || !mapLoader.item) return
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setPreviewMode(" + backend.previewMode + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setLayer('weather', " + weatherOn + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setLayer('flights', " + flightsOn + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setLayer('webcams', " + webcamsOn + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setWebcams(" + JSON.stringify(backend.webcams) + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setFlights(" + JSON.stringify(backend.flights) + ")")
        mapLoader.item.runJavaScript("window.controlRoomMap && window.controlRoomMap.setWeatherGrid(" + JSON.stringify(backend.weatherGrid) + "," + JSON.stringify(backend.weatherTimes) + ")")
    }

    function probeMap() {
        if (!pageLoaded || !mapLoader.item) return
        mapLoader.item.runJavaScript("({ready: !!window.controlRoomMap && window.controlRoomMap.ready(), status: document.getElementById('map-status') ? document.getElementById('map-status').textContent : 'MapLibre in caricamento'})", function(result) {
            if (!result) return
            root.mapRendererReady = Boolean(result.ready)
            root.pageStatus = String(result.status || qsTr("MapLibre in caricamento"))
            if (root.mapRendererReady) root.syncMap()
        })
    }
    // qmllint enable missing-property

    Item {
        id: mapSurface
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        Rectangle {
            anchors.fill: parent
            color: theme.light ? "#dce5e1" : "#1c2a30"
            radius: Math.min(theme.radius, 8)
        }

        Loader {
            id: mapLoader
            anchors.fill: parent
            active: backend.networkEnabled
            asynchronous: true
            sourceComponent: mapComponent
            onLoaded: root.syncMap()
        }

        Component {
            id: mapComponent
            WebEngineView {
                id: mapView
                anchors.fill: parent
                url: "qrc:/map/openmap.html"
                webChannel: WebChannel { registeredObjects: [mapBridge] }
                profile: WebEngineProfile {
                    httpUserAgent: "OmarchyControlRoom/0.1.0 (personal desktop app)"
                    persistentCookiesPolicy: WebEngineProfile.NoPersistentCookies
                }
                settings.localContentCanAccessRemoteUrls: true
                settings.webGLEnabled: true
                settings.javascriptCanOpenWindows: false
                backgroundColor: theme.light ? "#f6f5f0" : "#19272d"

                onLoadingChanged: function(loadRequest) {
                    if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                        root.pageLoaded = true
                        root.mapRendererReady = false
                        root.pageStatus = qsTr("PAGINA MAPPA CARICATA")
                        root.syncMap()
                    } else if (loadRequest.status === WebEngineView.LoadFailedStatus) {
                        root.pageLoaded = false
                        root.pageStatus = qsTr("ERRORE MAPPA · ") + loadRequest.errorString
                    } else if (loadRequest.status === WebEngineView.LoadStartedStatus) {
                        root.pageStatus = qsTr("CARICAMENTO MAPPA")
                    }
                }
                onJavaScriptConsoleMessage: function(level, message, lineNumber, sourceID) {
                    root.pageStatus = qsTr("MAPLIBRE · ") + message
                }
            }
        }

        Timer {
            interval: 800
            repeat: true
            running: root.pageLoaded && !root.mapRendererReady
            onTriggered: root.probeMap()
        }

        Rectangle {
            anchors.centerIn: parent
            visible: !backend.networkEnabled || mapLoader.status === Loader.Error
            width: Math.min(parent.width - 80, 460)
            height: 82
            radius: Math.min(theme.radius, 10)
            color: theme.background
            border.color: theme.colors.selection
            Column {
                anchors.centerIn: parent
                spacing: 7
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: !backend.networkEnabled ? qsTr("MAPPA OFFLINE") : qsTr("MAPPA NON DISPONIBILE")
                    color: theme.foreground
                    font.pixelSize: Math.round(14 * theme.textSize / 10)
                    font.bold: true
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: !backend.networkEnabled ? qsTr("La rete è disabilitata per questa sessione.") : qsTr("Controlla la rete e riprova.")
                    color: theme.colors.muted
                    font.pixelSize: Math.round(11 * theme.textSize / 10)
                }
            }
        }

        Rectangle {
            anchors.centerIn: parent
            visible: backend.networkEnabled && (!root.pageLoaded || !root.mapRendererReady)
            width: Math.min(parent.width - 80, 460)
            height: 82
            radius: Math.min(theme.radius, 10)
            color: theme.background
            border.color: theme.colors.selection
            Column {
                anchors.centerIn: parent
                spacing: 7
                Label { anchors.horizontalCenter: parent.horizontalCenter; text: root.pageStatus; color: theme.foreground; font.pixelSize: Math.round(13 * theme.textSize / 10); font.bold: true }
                Label { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("OpenFreeMap · caricamento dati cartografici"); color: theme.colors.muted; font.pixelSize: Math.round(10 * theme.textSize / 10) }
            }
        }

        RowLayout {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 12
            spacing: 8
            Rectangle {
                radius: 7
                color: theme.background
                opacity: 0.9
                Layout.preferredWidth: mapBadge.implicitWidth + 18
                Layout.preferredHeight: 29
                Label {
                    id: mapBadge
                    anchors.centerIn: parent
                    text: backend.previewMode ? qsTr("MAPPA LIVE · OVERLAY DEMO") : qsTr("MAPPA LIVE · BRAȘOV")
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.5
                }
            }
            Label {
                text: backend.previewMode ? qsTr("SIMULAZIONE · voli fittizi") : backend.flightsStatus
                color: theme.foreground
                font.pixelSize: Math.round(10 * theme.textSize / 10)
                opacity: 0.9
                style: Text.Outline
                styleColor: theme.background
            }
        }

        Column {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 12
            spacing: 6
            MapLayerButton {
                text: qsTr("METEO")
                active: root.weatherOn
                onClicked: { root.weatherOn = !root.weatherOn; root.syncMap() }
            }
            MapLayerButton {
                text: qsTr("VOLI")
                active: root.flightsOn
                onClicked: { root.flightsOn = !root.flightsOn; root.syncMap() }
            }
            MapLayerButton {
                text: qsTr("WEBCAM")
                active: root.webcamsOn
                onClicked: { root.webcamsOn = !root.webcamsOn; root.syncMap() }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.topMargin: 54
            anchors.leftMargin: 12
            visible: root.flightDetailsVisible
            width: Math.min(parent.width - 24, 320)
            height: 282
            radius: Math.min(theme.radius, 8)
            color: theme.background
            border.color: theme.colors.selection
            opacity: 0.96
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: (root.selectedFlight.callsign || root.selectedFlight.hex || qsTr("Velivolo")) + " · " + root.selectedFlight.hex
                        color: theme.accent
                        font.pixelSize: Math.round(13 * theme.textSize / 10)
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Button {
                        text: "×"
                        Layout.preferredWidth: 29
                        Layout.preferredHeight: 27
                        padding: 0
                        focusPolicy: Qt.NoFocus
                        onClicked: root.flightDetailsVisible = false
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Tipo: %1 · Registrazione: %2").arg(root.selectedFlight.model || qsTr("non disponibile"), root.selectedFlight.registration || qsTr("non disponibile"))
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Quota barometrica: %1 · geometrica: %2").arg(root.selectedFlight.altitudeText || "—", root.selectedFlight.geometricAltitudeText || "—")
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Velocità: %1 · rotta: %2").arg(root.selectedFlight.speedText || "—", root.selectedFlight.trackText || "—")
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Categoria: %1 · Squawk: %2").arg(root.selectedFlight.category || qsTr("N/D"), root.selectedFlight.squawk || qsTr("N/D"))
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Emergenza: %1 · Ultima posizione: %2").arg(root.selectedFlight.emergency || qsTr("N/D"), root.selectedFlight.seenText || "—")
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Posizione: %1, %2").arg(Number(root.selectedFlight.latitude).toFixed(3), Number(root.selectedFlight.longitude).toFixed(3))
                    color: theme.foreground
                    font.pixelSize: Math.round(10 * theme.textSize / 10)
                }
                Label {
                    Layout.fillWidth: true
                    text: root.selectedFlight.militaryClassificationAvailable
                        ? (root.selectedFlight.military ? qsTr("Classificazione: militare") : qsTr("Classificazione: civile"))
                        : qsTr("Classificazione militare non fornita dalla fonte")
                    color: theme.colors.muted
                    font.pixelSize: Math.round(9 * theme.textSize / 10)
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: qsTr("Partenza e destinazione non trasmesse dal feed ADS-B.")
                    color: theme.colors.muted
                    font.pixelSize: Math.round(9 * theme.textSize / 10)
                    wrapMode: Text.WordWrap
                    verticalAlignment: Text.AlignBottom
                }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 12
            width: legend.implicitWidth + 20
            height: 31
            radius: 7
            color: theme.background
            opacity: 0.9
            visible: backend.previewMode
            RowLayout {
                id: legend
                anchors.centerIn: parent
                spacing: 12
                Label { text: qsTr("NUVOLE"); color: theme.foreground; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                Label { text: qsTr("VOLI DEMO"); color: theme.accent; font.pixelSize: Math.round(9 * theme.textSize / 10) }
                Label { text: qsTr("WEBCAM DEMO"); color: theme.colors.red; font.pixelSize: Math.round(9 * theme.textSize / 10) }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: 12
            anchors.bottomMargin: 43
            visible: !backend.previewMode
            width: weatherStatusLabel.implicitWidth + 18
            height: 25
            radius: 6
            color: theme.background
            opacity: 0.9
            Label {
                id: weatherStatusLabel
                anchors.centerIn: parent
                text: root.weatherFrameStatus
                color: theme.foreground
                font.pixelSize: Math.round(9 * theme.textSize / 10)
                font.bold: true
            }
        }
    }
}
