// Oberfläche: nur Darstellung und Weiterleitung an den ChatController.
// Keine Netzwerklogik in QML – die liegt komplett in C++.
//
// Aufbau:  Kopfzeile (Profil, eigene Adresse)
//          links: Peers (automatisch per announce)   rechts: Chatverlauf
//          unten: EIN Eingabefeld – an alle oder an den links gewählten Peer
import QtQuick
import QtQuick.Layouts
// Material-Stil fest im Code gewählt ("compile-time style selection"):
// sieht auf Windows, macOS und Linux gleich aus – wichtig für die Demo,
// weil das Team auf verschiedenen Betriebssystemen arbeitet.
import QtQuick.Controls.Material

ApplicationWindow {
    id: window

    // Wird in main.cpp über setInitialProperties gesetzt.
    // "required" = QML bricht mit Fehler ab, falls es jemand vergisst.
    required property ChatController controller

    // Gewähltes Ziel: leer = an alle (UDP), sonst senderId des Peers (TCP).
    property string targetPeerId: ""
    property string targetName: ""

    // Auswahl im Profil-Dropdown; die Werte sind zugleich die Codes im Protokoll.
    readonly property var genderOptions: ["male", "female", "other"]

    width: 1000
    height: 680
    minimumWidth: 720
    minimumHeight: 460
    visible: true
    title: qsTr("EDA P2P – %1").arg(controller.displayName)

    // Hell/Dunkel folgt dem Betriebssystem.
    Material.theme: Material.System
    Material.accent: Material.Teal
    Material.primary: "#00695C"        // dunkles Petrol: weiße Schrift gut lesbar

    // Farben für die zwei Kanäle – überall gleich, damit man sie sofort erkennt.
    readonly property color broadcastColor: Material.color(Material.Teal)
    readonly property color directColor: Material.color(Material.DeepOrange)

    // Eingabefeld nur leeren, wenn wirklich gesendet wurde.
    function send() {
        const ok = targetPeerId === ""
                 ? controller.sendBroadcast(messageInput.text)
                 : controller.sendDirect(targetPeerId, messageInput.text)
        if (ok)
            messageInput.clear()
    }

    function selectTarget(peerId, name) {
        targetPeerId = peerId
        targetName = name
        controller.setActivePeer(peerId)   // setzt das Badge dieses Peers auf 0
        messageInput.forceActiveFocus()
    }

    // --- Kopfzeile ---------------------------------------------------------
    header: ToolBar {
        Material.foreground: "white"
        padding: 8
        leftPadding: 16
        rightPadding: 16

        RowLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                text: qsTr("EDA P2P")
                font.pixelSize: 20
                font.bold: true
            }
            Item { Layout.fillWidth: true }

            Label {
                text: window.controller.status === ""
                      ? window.controller.displayName
                      : "%1 – %2".arg(window.controller.displayName).arg(window.controller.status)
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.maximumWidth: 260
            }
            Button {
                text: qsTr("Profil …")
                flat: true
                onClicked: profileDialog.open()
            }

            // Eigene Adresse: hilft bei der Fehlersuche (Firewall, falsches Netz).
            InfoChip { caption: qsTr("Meine IP"); value: window.controller.localAddresses }
            InfoChip { caption: qsTr("TCP"); value: window.controller.tcpPort }
            InfoChip { caption: qsTr("UDP"); value: window.controller.udpPort }
        }
    }

    // Kleine "Kachel" für Beschriftung + Wert in der Kopfzeile.
    component InfoChip: Rectangle {
        property string caption
        property var value
        radius: 6
        color: Qt.rgba(1, 1, 1, 0.15)
        implicitWidth: chipText.implicitWidth + 16
        implicitHeight: chipText.implicitHeight + 10
        Label {
            id: chipText
            anchors.centerIn: parent
            color: "white"
            text: "%1  <b>%2</b>".arg(parent.caption).arg(parent.value)
            textFormat: Text.StyledText   // nur unsere eigenen Daten, kein Text aus dem Netz
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // --- Linke Spalte: Peers (per announce gefunden) ------------------
        Pane {
            Layout.fillHeight: true
            Layout.preferredWidth: 280
            Material.elevation: 2
            padding: 14

            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                Label {
                    text: qsTr("Peers im LAN (%1)").arg(peerList.count)
                    font.bold: true
                    font.pixelSize: 15
                }

                // Zurück zum Broadcast.
                ItemDelegate {
                    Layout.fillWidth: true
                    text: qsTr("An alle (Broadcast)")
                    highlighted: window.targetPeerId === ""
                    onClicked: window.selectTarget("", "")
                }

                MenuSeparator { Layout.fillWidth: true }

                ListView {
                    id: peerList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: window.controller.peers

                    // Klick auf einen Peer = ihn als Empfänger auswählen.
                    // Die required properties entsprechen roleNames() in PeerModel.cpp.
                    delegate: ItemDelegate {
                        id: peerRow
                        required property string peerId
                        required property string name
                        required property string status
                        required property string address
                        required property int tcpPort
                        required property bool online
                        required property string gender
                        required property int unread

                        width: ListView.view.width
                        highlighted: window.targetPeerId === peerId
                        onClicked: window.selectTarget(peerId, name)

                        contentItem: RowLayout {
                            spacing: 10
                            // Online-Punkt: grün = meldet sich, grau = offline.
                            Rectangle {
                                width: 10
                                height: 10
                                radius: 5
                                color: peerRow.online ? "#2E7D32" : "#9E9E9E"
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Label {
                                        Layout.fillWidth: true
                                        text: peerRow.name
                                        textFormat: Text.PlainText   // Text aus dem Netz
                                        elide: Text.ElideRight
                                        opacity: peerRow.online ? 1 : 0.5
                                    }
                                    // Kleine Kapsel mit der gewählten Angabe (male / female / other).
                                    Rectangle {
                                        visible: peerRow.gender !== ""
                                        radius: 8
                                        color: "transparent"
                                        border.width: 1
                                        border.color: Qt.rgba(0.5, 0.5, 0.5, 0.7)
                                        opacity: peerRow.online ? 1 : 0.5
                                        implicitWidth: genderText.implicitWidth + 12
                                        implicitHeight: genderText.implicitHeight + 2
                                        Label {
                                            id: genderText
                                            anchors.centerIn: parent
                                            text: peerRow.gender
                                            textFormat: Text.PlainText
                                            font.pixelSize: 10
                                        }
                                    }
                                    // Badge: Anzahl ungelesener Direktnachrichten (orange wie DMs).
                                    Rectangle {
                                        visible: peerRow.unread > 0
                                        radius: height / 2
                                        color: window.directColor
                                        implicitHeight: unreadText.implicitHeight + 4
                                        implicitWidth: Math.max(implicitHeight, unreadText.implicitWidth + 10)
                                        Label {
                                            id: unreadText
                                            anchors.centerIn: parent
                                            text: peerRow.unread > 99 ? "99+" : peerRow.unread
                                            color: "white"
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: peerRow.status !== "" ? peerRow.status
                                                                : "%1:%2".arg(peerRow.address).arg(peerRow.tcpPort)
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: 11
                                    opacity: 0.6
                                }
                            }
                        }
                    }

                    Label {
                        anchors.fill: parent
                        visible: peerList.count === 0
                        wrapMode: Text.Wrap
                        opacity: 0.6
                        font.italic: true
                        text: qsTr("Noch niemand gefunden. Andere Instanzen erscheinen hier automatisch.")
                    }
                }
            }
        }

        // --- Rechte Seite: Verlauf + Eingabe ---------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ListView {
                id: chatView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                topMargin: 12
                bottomMargin: 12
                model: window.controller.chatLog
                ScrollBar.vertical: ScrollBar {}

                // Neue Nachricht -> ans Ende scrollen.
                onCountChanged: Qt.callLater(chatView.positionViewAtEnd)

                // Ein Delegate pro Zeile. Die "required property"-Namen
                // entsprechen den roleNames() aus ChatLogModel.cpp.
                delegate: Item {
                    id: row
                    required property string time
                    required property string senderName
                    required property string messageText
                    required property string channel
                    required property bool outgoing
                    required property string delivery   // "", "wird gesendet", "zugestellt", "nicht zugestellt"

                    readonly property bool isSystem: channel === "System"
                    readonly property color channelColor: channel === "Direkt" ? window.directColor
                                                                              : window.broadcastColor

                    width: ListView.view.width
                    height: isSystem ? systemText.implicitHeight + 4 : bubble.height

                    // Natürliche Textbreite messen (ohne Umbruch). implicitWidth des
                    // Labels taugt nicht: Sobald es umbricht, meldet es die
                    // umgebrochene Breite, und die Blase würde zu schmal.
                    TextMetrics { id: bodyMetrics; font: body.font; text: row.messageText }
                    TextMetrics { id: metaMetrics; font: meta.font; text: meta.text }

                    // Systemmeldungen: klein, grau, mittig – keine Sprechblase.
                    Label {
                        id: systemText
                        visible: row.isSystem
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(implicitWidth, parent.width - 40)
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        opacity: 0.6
                        text: "%1 · %2".arg(row.time).arg(row.messageText)
                    }

                    // Chatnachricht: eigene rechts, fremde links.
                    Rectangle {
                        id: bubble
                        visible: !row.isSystem
                        anchors.right: row.outgoing ? parent.right : undefined
                        anchors.left: row.outgoing ? undefined : parent.left
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        width: Math.min(Math.ceil(Math.max(bodyMetrics.advanceWidth,
                                                           metaMetrics.advanceWidth)) + 32,
                                        row.width * 0.7)
                        height: content.implicitHeight + 16
                        radius: 10
                        // Leicht eingefärbt nach Kanal: grün = an alle, orange = direkt.
                        color: Qt.rgba(row.channelColor.r, row.channelColor.g, row.channelColor.b,
                                       row.outgoing ? 0.28 : 0.12)
                        border.color: Qt.rgba(row.channelColor.r, row.channelColor.g, row.channelColor.b, 0.5)

                        ColumnLayout {
                            id: content
                            anchors.fill: parent
                            anchors.margins: 8
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 2

                            Label {
                                id: meta
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                color: row.channelColor
                                textFormat: Text.PlainText
                                text: "%1  ·  %2  ·  %3"
                                      .arg(row.senderName)
                                      .arg(row.channel === "Direkt" ? qsTr("direkt") : qsTr("an alle"))
                                      .arg(row.time)
                            }
                            Label {
                                visible: row.delivery !== ""
                                font.pixelSize: 11
                                font.bold: row.delivery === "nicht zugestellt"
                                color: row.delivery === "nicht zugestellt" ? Material.color(Material.Red)
                                                                          : row.channelColor
                                text: row.delivery
                            }
                            Label {
                                id: body
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText   // Text aus dem Netz nie als HTML interpretieren
                                font.pixelSize: 15
                                text: row.messageText
                            }
                        }
                    }
                }
            }

            // --- Eingabe: EIN Feld, Ziel per Auswahlliste ---------------------
            Pane {
                Layout.fillWidth: true
                Material.elevation: 4
                padding: 10

                RowLayout {
                    anchors.fill: parent
                    spacing: 8

                    Label {
                        text: window.targetPeerId === "" ? qsTr("An alle:")
                                                         : qsTr("An %1:").arg(window.targetName)
                        textFormat: Text.PlainText
                        font.bold: true
                        color: window.targetPeerId === "" ? window.broadcastColor : window.directColor
                    }
                    TextField {
                        id: messageInput
                        Layout.fillWidth: true
                        selectByMouse: true
                        placeholderText: window.targetPeerId === ""
                                         ? qsTr("Nachricht an alle im LAN …")
                                         : qsTr("Private Nachricht …")
                        onAccepted: if (sendButton.enabled) window.send()   // Enter-Taste
                    }
                    Button {
                        id: sendButton
                        text: qsTr("Senden")
                        highlighted: true
                        Material.accent: window.targetPeerId !== "" ? Material.DeepOrange : Material.Teal
                        enabled: messageInput.text.trim().length > 0
                        onClicked: window.send()
                    }
                }
            }
        }
    }

    // --- Profil-Dialog -----------------------------------------------------
    Dialog {
        id: profileDialog
        title: qsTr("Öffentliches Profil")
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Save | Dialog.Cancel

        // Beim Öffnen die aktuellen Werte eintragen (Abbrechen verwirft Änderungen).
        onAboutToShow: {
            nameEdit.text = window.controller.displayName
            statusEdit.text = window.controller.status
            // Unbekannter Wert -> letzter Eintrag ("other").
            const index = window.genderOptions.indexOf(window.controller.gender)
            genderEdit.currentIndex = index >= 0 ? index : window.genderOptions.length - 1
        }
        onAccepted: window.controller.saveProfile(nameEdit.text, statusEdit.text,
                                                  genderEdit.currentText)

        ColumnLayout {
            spacing: 8
            Label { text: qsTr("Anzeigename") }
            TextField {
                id: nameEdit
                Layout.preferredWidth: 300
                selectByMouse: true
            }
            Label { text: qsTr("Status (kurz)") }
            TextField {
                id: statusEdit
                Layout.preferredWidth: 300
                maximumLength: 80
                placeholderText: qsTr("z. B. In der Bibliothek")
                selectByMouse: true
            }
            Label { text: qsTr("Geschlecht") }
            ComboBox {
                id: genderEdit
                Layout.preferredWidth: 300
                model: window.genderOptions
            }
        }
    }

    Component.onCompleted: messageInput.forceActiveFocus()
}
