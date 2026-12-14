pragma ComponentBehavior: Bound
// Oberfläche: reine Darstellung + Weiterleitung an ChatController (keine Netzwerklogik).
import QtQuick
import QtQuick.Layouts
// Fester Material-Stil, damit die App auf Windows, macOS und Linux gleich aussieht.
import QtQuick.Controls.Material

ApplicationWindow {
    id: window

    required property ChatController controller

    readonly property var genderOptions: ["male", "female", "other"]
    readonly property bool isDirect: controller.activePeerId !== ""
    readonly property color broadcastColor: Material.color(Material.Teal)
    readonly property color directColor: Material.color(Material.DeepOrange)

    width: 1000
    height: 680
    minimumWidth: 720
    minimumHeight: 460
    visible: true
    title: qsTr("EDA P2P – %1").arg(controller.displayName)

    Material.theme: Material.System
    Material.accent: Material.Teal
    Material.primary: "#00695C"

    function send() {
        if (controller.sendMessage(messageInput.text))
            messageInput.clear()
    }

    function selectTarget(peerId) {
        controller.setActivePeer(peerId)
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

            Label { text: qsTr("EDA P2P"); font.pixelSize: 20; font.bold: true }
            Item { Layout.fillWidth: true }

            Label {
                text: window.controller.status === ""
                      ? window.controller.displayName
                      : "%1 – %2".arg(window.controller.displayName).arg(window.controller.status)
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.maximumWidth: 260
            }
            Button { text: qsTr("Profil …"); flat: true; onClicked: profileDialog.open() }

            InfoChip { caption: qsTr("Meine IP"); value: window.controller.localAddresses }
            InfoChip { caption: qsTr("TCP");      value: window.controller.tcpPort }
            InfoChip { caption: qsTr("UDP");      value: window.controller.udpPort }
        }
    }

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
            textFormat: Text.StyledText  // nur eigene Daten, kein Netz-Text
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // --- Linke Spalte: automatisch gefundene Peers ---------------------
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

                ItemDelegate {
                    Layout.fillWidth: true
                    text: qsTr("An alle (Broadcast)")
                    highlighted: !window.isDirect
                    onClicked: window.selectTarget("")
                }

                MenuSeparator { Layout.fillWidth: true }

                ListView {
                    id: peerList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: window.controller.peers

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
                        highlighted: window.controller.activePeerId === peerId
                        onClicked: window.selectTarget(peerId)

                        contentItem: RowLayout {
                            spacing: 10

                            // Online-Punkt (grün = aktiv, grau = offline).
                            Rectangle {
                                implicitWidth: 10
                                implicitHeight: 10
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
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        opacity: peerRow.online ? 1 : 0.5
                                    }

                                    // Geschlecht-Kapsel (male / female / other).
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

                                    // Badge: Anzahl ungelesener DMs.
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

        // --- Rechte Seite: Verlauf + Eingabe -------------------------------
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
                onCountChanged: Qt.callLater(chatView.positionViewAtEnd)

                delegate: Item {
                    id: row
                    required property string time
                    required property string senderName
                    required property string messageText
                    required property string channel
                    required property bool outgoing
                    required property string delivery

                    readonly property bool isSystem: channel === "System"
                    readonly property bool isFailed: delivery === "nicht zugestellt"
                    readonly property color channelColor: channel === "Direkt" ? window.directColor
                                                                               : window.broadcastColor

                    width: ListView.view.width
                    height: isSystem ? systemText.implicitHeight + 4 : bubble.height

                    // Natürliche Textbreite vor Umbruch messen, damit Blasen nicht schrumpfen.
                    TextMetrics { id: bodyMetrics; font: body.font; text: row.messageText }
                    TextMetrics { id: metaMetrics; font: meta.font; text: meta.text }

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

                    // Eigene Blasen rechts, fremde links; grün = Broadcast, orange = Direkt.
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
                        color: Qt.alpha(row.channelColor, row.outgoing ? 0.28 : 0.12)
                        border.color: Qt.alpha(row.channelColor, 0.5)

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
                                font.bold: row.isFailed
                                color: row.isFailed ? Material.color(Material.Red) : row.channelColor
                                text: row.delivery
                            }
                            Label {
                                id: body
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText  // kein HTML aus dem Netz interpretieren
                                font.pixelSize: 15
                                text: row.messageText
                            }
                        }
                    }
                }
            }

            // --- Eingabe: Ziel wird links in der Peer-Liste gewählt --------
            Pane {
                Layout.fillWidth: true
                Material.elevation: 4
                padding: 10

                RowLayout {
                    anchors.fill: parent
                    spacing: 8

                    Label {
                        text: window.isDirect ? qsTr("An %1:").arg(window.controller.activePeerName)
                                              : qsTr("An alle:")
                        textFormat: Text.PlainText
                        font.bold: true
                        color: window.isDirect ? window.directColor : window.broadcastColor
                    }
                    TextField {
                        id: messageInput
                        Layout.fillWidth: true
                        selectByMouse: true
                        placeholderText: window.isDirect ? qsTr("Private Nachricht …")
                                                         : qsTr("Nachricht an alle im LAN …")
                        onAccepted: if (sendButton.enabled) window.send()
                    }
                    Button {
                        id: sendButton
                        text: qsTr("Senden")
                        highlighted: true
                        Material.accent: window.isDirect ? Material.DeepOrange : Material.Teal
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

        function updateSaveButton() {
            const btn = standardButton(Dialog.Save)
            if (btn)
                btn.enabled = nameEdit.text.trim().length > 0
        }

        function submitIfValid() {
            if (nameEdit.text.trim().length > 0)
                accept()
        }

        onAboutToShow: {
            nameEdit.text = window.controller.displayName
            statusEdit.text = window.controller.status
            const idx = window.genderOptions.indexOf(window.controller.gender)
            genderEdit.currentIndex = idx >= 0 ? idx : window.genderOptions.length - 1
            updateSaveButton()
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
                onTextChanged: profileDialog.updateSaveButton()
                onAccepted: profileDialog.submitIfValid()
            }
            Label { text: qsTr("Status (kurz)") }
            TextField {
                id: statusEdit
                Layout.preferredWidth: 300
                maximumLength: 80
                placeholderText: qsTr("z. B. In der Bibliothek")
                selectByMouse: true
                onAccepted: profileDialog.submitIfValid()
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
