pragma ComponentBehavior: Bound
// Oberfläche: reine Darstellung + Weiterleitung an ChatController (keine Netzwerklogik).
import QtQuick
import QtQuick.Layouts
// Fester Material-Stil, damit die App auf Windows, macOS und Linux gleich aussieht.
import QtQuick.Controls.Material
import QtQuick.Dialogs

ApplicationWindow {
    id: window

    required property ChatController controller

    readonly property var genderOptions: ["male", "female", "other"]
    readonly property bool isDirect: controller.activePeerId !== ""
    readonly property bool isDark: Material.background.hslLightness < 0.5

    // Semantische Farbpalette (passt sich automatisch an Hell-/Dunkelmodus an).
    readonly property color bgCanvas:      isDark ? "#111418" : "#F8FAFC"
    readonly property color bgSidebar:     isDark ? "#171B21" : "#F1F5F9"
    readonly property color bgSurface:     isDark ? "#1E242D" : "#FFFFFF"
    readonly property color bgHover:       isDark ? "#252C37" : "#E2E8F0"
    readonly property color borderSubtle:  isDark ? "#28303D" : "#E2E8F0"
    readonly property color textPrimary:   isDark ? "#F1F5F9" : "#0F172A"
    readonly property color textMuted:     isDark ? "#94A3B8" : "#64748B"

    // Kanal-Farben: Grün/Petrol = Broadcast (UDP), Orange = Direkt (TCP).
    readonly property color broadcastColor: isDark ? "#2DD4BF" : "#0F766E"
    readonly property color directColor:    isDark ? "#FB923C" : "#EA580C"
    readonly property color activeAccent:   isDirect ? directColor : broadcastColor
    readonly property color onlineGreen:    isDark ? "#22C55E" : "#16A34A"
    readonly property color errorRed:       isDark ? "#F87171" : "#DC2626"

    width: 1020
    height: 680
    minimumWidth: 740
    minimumHeight: 480
    visible: true
    color: bgCanvas
    title: qsTr("EDA P2P – %1").arg(controller.displayName)

    Material.theme: Material.System
    Material.accent: isDirect ? Material.DeepOrange : Material.Teal

    function send() {
        if (controller.sendMessage(messageInput.text)) {
            messageInput.clear()
            searchInput.clear()  // Sonst wäre die eigene Nachricht vielleicht ausgeblendet.
        }
    }

    function selectTarget(peerId) {
        controller.setActivePeer(peerId)
        messageInput.forceActiveFocus()
    }

    function initialOf(name) {
        const s = name.trim()
        return s.length > 0 ? s.charAt(0).toUpperCase() : "?"
    }

    Shortcut {
        sequences: [StandardKey.Find]  // Strg+F bzw. Cmd+F
        onActivated: {
            searchInput.forceActiveFocus()
            searchInput.selectAll()
        }
    }

    // Kompaktes Daten-Badge für IP und Ports oben rechts.
    component NetPill: Rectangle {
        id: pill
        property string label
        property string value
        radius: 6
        color: window.bgSurface
        border.color: window.borderSubtle
        implicitWidth: Math.min(pillRow.implicitWidth + 16, 230)
        implicitHeight: 26

        RowLayout {
            id: pillRow
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            spacing: 5

            Label {
                text: pill.label
                font.pixelSize: 11
                color: window.textMuted
            }
            Label {
                Layout.fillWidth: true
                text: pill.value
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 11
                font.bold: true
                color: window.textPrimary
            }
        }
    }

    // Runder Initialen-Avatar mit Online-/Offline-Punkt.
    component Avatar: Item {
        id: avatar
        property string name: ""
        property bool online: true
        property color tint: window.broadcastColor
        property color ringColor: window.bgSidebar
        implicitWidth: 34
        implicitHeight: 34

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Qt.alpha(avatar.tint, window.isDark ? 0.22 : 0.16)
            border.color: Qt.alpha(avatar.tint, window.isDark ? 0.45 : 0.35)
            opacity: avatar.online ? 1 : 0.45

            Label {
                anchors.centerIn: parent
                text: window.initialOf(avatar.name)
                textFormat: Text.PlainText
                font.pixelSize: 14
                font.bold: true
                color: avatar.tint
            }
        }
        Rectangle {
            width: 11
            height: 11
            radius: 5.5
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            color: avatar.online ? window.onlineGreen : window.textMuted
            border.width: 2
            border.color: avatar.ringColor
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // --- Linke Spalte: App-Kopf, Kanäle, Peers, eigenes Profil ----------
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 286
            color: window.bgSidebar

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // App-Titel
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 16
                        spacing: 10

                        Rectangle {
                            implicitWidth: 34
                            implicitHeight: 34
                            radius: 9
                            color: Qt.alpha(window.broadcastColor, window.isDark ? 0.22 : 0.15)
                            border.color: Qt.alpha(window.broadcastColor, 0.5)
                            Label {
                                anchors.centerIn: parent
                                text: "P2P"
                                font.pixelSize: 11
                                font.bold: true
                                color: window.broadcastColor
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("EDA P2P")
                                font.pixelSize: 15
                                font.bold: true
                                color: window.textPrimary
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("LAN-Chat ohne Server")
                                font.pixelSize: 11
                                color: window.textMuted
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: window.borderSubtle }

                // Kanal: An alle (Broadcast)
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: 10
                    spacing: 4

                    ItemDelegate {
                        id: broadcastItem
                        Layout.fillWidth: true
                        implicitHeight: 44
                        padding: 0
                        onClicked: window.selectTarget("")

                        background: Rectangle {
                            radius: 8
                            color: !window.isDirect
                                   ? Qt.alpha(window.broadcastColor, window.isDark ? 0.18 : 0.12)
                                   : (broadcastItem.hovered ? window.bgHover : "transparent")
                            border.color: !window.isDirect ? Qt.alpha(window.broadcastColor, 0.45) : "transparent"
                        }

                        contentItem: RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            Rectangle {
                                implicitWidth: 34
                                implicitHeight: 34
                                radius: 9
                                color: Qt.alpha(window.broadcastColor, window.isDark ? 0.22 : 0.16)
                                Label {
                                    anchors.centerIn: parent
                                    text: "#"
                                    font.pixelSize: 16
                                    font.bold: true
                                    color: window.broadcastColor
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("An alle (Broadcast)")
                                    font.pixelSize: 13
                                    font.bold: !window.isDirect
                                    color: window.textPrimary
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("UDP · gesamtes LAN")
                                    font.pixelSize: 11
                                    color: window.textMuted
                                }
                            }
                        }
                    }
                }

                // Überschrift Peer-Liste
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 4
                    Layout.bottomMargin: 6

                    Label {
                        text: qsTr("Peers im LAN")
                        font.pixelSize: 12
                        font.bold: true
                        color: window.textMuted
                    }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        radius: 9
                        color: window.bgSurface
                        border.color: window.borderSubtle
                        implicitWidth: Math.max(20, countLabel.implicitWidth + 10)
                        implicitHeight: 18
                        Label {
                            id: countLabel
                            anchors.centerIn: parent
                            text: peerList.count
                            font.pixelSize: 11
                            font.bold: true
                            color: window.textMuted
                        }
                    }
                }

                // Peer-Liste (automatisch per announce)
                ListView {
                    id: peerList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    clip: true
                    spacing: 4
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

                        readonly property bool selected: window.controller.activePeerId === peerId

                        width: ListView.view.width
                        implicitHeight: 54
                        padding: 0
                        onClicked: window.selectTarget(peerId)

                        background: Rectangle {
                            radius: 8
                            color: peerRow.selected
                                   ? Qt.alpha(window.directColor, window.isDark ? 0.18 : 0.12)
                                   : (peerRow.hovered ? window.bgHover : "transparent")
                            border.color: peerRow.selected ? Qt.alpha(window.directColor, 0.45) : "transparent"
                        }

                        contentItem: RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            Avatar {
                                name: peerRow.name
                                online: peerRow.online
                                tint: peerRow.selected ? window.directColor : window.textMuted
                                ringColor: peerRow.selected
                                           ? Qt.tint(window.bgSidebar, Qt.alpha(window.directColor, window.isDark ? 0.18 : 0.12))
                                           : window.bgSidebar
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        Layout.fillWidth: true
                                        text: peerRow.name
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: 13
                                        font.bold: peerRow.selected || peerRow.unread > 0
                                        color: window.textPrimary
                                        opacity: peerRow.online ? 1 : 0.5
                                    }

                                    // Geschlecht-Kapsel (male / female / other).
                                    Rectangle {
                                        visible: peerRow.gender !== ""
                                        radius: 6
                                        color: window.bgSurface
                                        border.color: window.borderSubtle
                                        opacity: peerRow.online ? 0.9 : 0.45
                                        implicitWidth: genderText.implicitWidth + 10
                                        implicitHeight: 17
                                        Label {
                                            id: genderText
                                            anchors.centerIn: parent
                                            text: peerRow.gender
                                            textFormat: Text.PlainText
                                            font.pixelSize: 10
                                            color: window.textMuted
                                        }
                                    }

                                    // Oranges Badge für ungelesene DMs.
                                    Rectangle {
                                        visible: peerRow.unread > 0
                                        radius: 9
                                        color: window.directColor
                                        implicitHeight: 18
                                        implicitWidth: Math.max(18, unreadText.implicitWidth + 10)
                                        Label {
                                            id: unreadText
                                            anchors.centerIn: parent
                                            text: peerRow.unread > 99 ? "99+" : peerRow.unread
                                            color: "white"
                                            font.pixelSize: 10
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
                                    color: window.textMuted
                                    opacity: peerRow.online ? 0.9 : 0.5
                                }
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        width: parent.width - 24
                        visible: peerList.count === 0
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        font.pixelSize: 12
                        color: window.textMuted
                        text: qsTr("Noch niemand gefunden. Andere Instanzen im selben LAN erscheinen automatisch.")
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: window.borderSubtle }

                // Eigenes Profil am unteren Rand der Seitenleiste
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 62

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 10
                        spacing: 10

                        Avatar {
                            name: window.controller.displayName
                            online: true
                            tint: window.broadcastColor
                            ringColor: window.bgSidebar
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                Layout.fillWidth: true
                                text: window.controller.displayName
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: 13
                                font.bold: true
                                color: window.textPrimary
                            }
                            Label {
                                Layout.fillWidth: true
                                text: window.controller.status !== "" ? window.controller.status
                                                                      : qsTr("Kein Status gesetzt")
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                color: window.textMuted
                            }
                        }
                        Button {
                            text: qsTr("Profil …")
                            flat: true
                            font.pixelSize: 12
                            onClicked: profileDialog.open()
                        }
                    }
                }
            }
        }

        Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: window.borderSubtle }

        // --- Rechte Seite: Gesprächskopf, Verlauf, Eingabeleiste ------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Gesprächskopf + Netzwerk-Status (IP, TCP, UDP)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: window.bgSidebar

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 16
                    spacing: 10

                    Rectangle {
                        implicitWidth: 10
                        implicitHeight: 10
                        radius: 5
                        color: window.activeAccent
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            Layout.fillWidth: true
                            text: window.isDirect ? window.controller.activePeerName
                                                  : qsTr("An alle (Broadcast)")
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.pixelSize: 15
                            font.bold: true
                            color: window.textPrimary
                        }
                        Label {
                            Layout.fillWidth: true
                            text: window.isDirect ? qsTr("Direktnachricht per TCP mit Ack")
                                                  : qsTr("UDP-Broadcast an alle im LAN")
                            elide: Text.ElideRight
                            font.pixelSize: 11
                            color: window.textMuted
                        }
                    }

                    NetPill { label: qsTr("IP");  value: window.controller.localAddresses }
                    NetPill { label: qsTr("TCP"); value: String(window.controller.tcpPort) }
                    NetPill { label: qsTr("UDP"); value: String(window.controller.udpPort) }
                }
            }

            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: window.borderSubtle }

            // Suche im Verlauf: filtert die angezeigten Nachrichten nach Text und Absender.
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 50

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.topMargin: 10
                    anchors.bottomMargin: 6
                    radius: 8
                    color: window.bgSurface
                    border.width: searchInput.activeFocus ? 1.5 : 1
                    border.color: searchInput.activeFocus ? window.activeAccent : window.borderSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 4
                        spacing: 8

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true

                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: searchInput.text.length === 0
                                font.pixelSize: 13
                                color: window.textMuted
                                text: qsTr("Im Verlauf suchen …")
                            }
                            TextInput {
                                id: searchInput
                                anchors.fill: parent
                                verticalAlignment: TextInput.AlignVCenter
                                selectByMouse: true
                                color: window.textPrimary
                                selectionColor: Qt.alpha(window.activeAccent, 0.35)
                                selectedTextColor: window.textPrimary
                                font.pixelSize: 13
                                onTextChanged: {
                                    window.controller.chatSearch.query = text
                                    Qt.callLater(chatView.positionViewAtEnd)
                                }
                                Keys.onEscapePressed: {
                                    clear()
                                    messageInput.forceActiveFocus()
                                }
                            }
                        }
                        Label {
                            visible: searchInput.text.trim().length > 0
                            font.pixelSize: 11
                            color: window.textMuted
                            text: qsTr("%1 Treffer").arg(chatView.count)
                        }
                        ToolButton {
                            visible: searchInput.text.length > 0
                            implicitWidth: 28
                            implicitHeight: 28
                            font.pixelSize: 16
                            text: "×"
                            onClicked: searchInput.clear()
                        }
                    }
                }
            }

            // Chatverlauf
            ListView {
                id: chatView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                topMargin: 16
                bottomMargin: 16
                model: window.controller.chatSearch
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
                    required property url imageSource

                    readonly property bool isImage: imageSource.toString() !== ""
                    readonly property bool isSystem: channel === "System"
                    readonly property bool isDirectMsg: channel === "Direkt"
                    readonly property bool isFailed: delivery === "nicht zugestellt"
                    readonly property color accent: isDirectMsg ? window.directColor : window.broadcastColor
                    readonly property string deliveryBadge:
                        delivery === "zugestellt"       ? "✓ " + delivery :
                        delivery === "nicht zugestellt" ? "! " + delivery :
                        delivery !== ""                 ? "… " + delivery : ""

                    width: ListView.view.width
                    height: isSystem ? systemPill.implicitHeight + 4 : bubble.height

                    // Natürliche Textbreite vor Umbruch messen, damit Blasen nicht schrumpfen.
                    TextMetrics { id: bodyMetrics;   font: body.font;       text: row.messageText }
                    TextMetrics { id: senderMetrics; font: senderText.font; text: row.senderName }
                    TextMetrics { id: footerMetrics; font: footerText.font; text: footerText.text }

                    // Systemmeldungen: ruhige, mittige Kapsel.
                    Rectangle {
                        id: systemPill
                        visible: row.isSystem
                        anchors.horizontalCenter: parent.horizontalCenter
                        radius: 10
                        color: window.bgSurface
                        border.color: window.borderSubtle
                        implicitWidth: Math.min(systemText.implicitWidth + 20, parent.width - 48)
                        implicitHeight: systemText.implicitHeight + 8

                        Label {
                            id: systemText
                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, row.width - 68)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            color: window.textMuted
                            text: "%1  %2".arg(row.time).arg(row.messageText)
                        }
                    }

                    // Chatblase: eigene getönt rechts, fremde als ruhige Karte mit Farbstreifen links.
                    Rectangle {
                        id: bubble
                        visible: !row.isSystem
                        anchors.right: row.outgoing ? parent.right : undefined
                        anchors.left: row.outgoing ? undefined : parent.left
                        anchors.leftMargin: 20
                        anchors.rightMargin: 20
                        width: Math.min(
                                   Math.max(row.isImage ? 270 : 150,  // Platz für das Vorschaubild
                                            Math.ceil(Math.max(bodyMetrics.advanceWidth,
                                                               senderMetrics.advanceWidth + 64,
                                                               footerMetrics.advanceWidth)) + 30),
                                   Math.min(540, row.width * 0.72))
                        height: content.implicitHeight + 18
                        radius: 12
                        color: row.outgoing
                               ? Qt.tint(window.bgSurface, Qt.alpha(row.accent, window.isDark ? 0.22 : 0.16))
                               : window.bgSurface
                        border.color: row.outgoing
                                      ? Qt.alpha(row.accent, window.isDark ? 0.50 : 0.45)
                                      : window.borderSubtle

                        // Farbstreifen links bei eingehenden Nachrichten zeigt sofort UDP vs. TCP.
                        Rectangle {
                            visible: !row.outgoing
                            width: 3
                            radius: 1.5
                            anchors.left: parent.left
                            anchors.leftMargin: 1
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.topMargin: 9
                            anchors.bottomMargin: 9
                            color: row.accent
                        }

                        ColumnLayout {
                            id: content
                            anchors.fill: parent
                            anchors.topMargin: 9
                            anchors.bottomMargin: 9
                            anchors.leftMargin: row.outgoing ? 14 : 16
                            anchors.rightMargin: 14
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    id: senderText
                                    Layout.fillWidth: true
                                    text: row.senderName
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: 12
                                    font.bold: true
                                    color: row.accent
                                }
                                Rectangle {
                                    radius: 5
                                    color: Qt.alpha(row.accent, window.isDark ? 0.18 : 0.12)
                                    implicitWidth: channelTag.implicitWidth + 10
                                    implicitHeight: 17
                                    Label {
                                        id: channelTag
                                        anchors.centerIn: parent
                                        text: row.isDirectMsg ? qsTr("direkt") : qsTr("an alle")
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: row.accent
                                    }
                                }
                            }

                            // Vorschaubild mit fester Größe, damit die Liste beim Laden nicht springt.
                            Item {
                                visible: row.isImage
                                Layout.fillWidth: true
                                Layout.preferredHeight: 160

                                Image {
                                    id: thumbnail
                                    anchors.fill: parent
                                    source: row.imageSource
                                    sourceSize: Qt.size(480, 320)  // klein dekodieren spart Speicher
                                    fillMode: Image.PreserveAspectFit
                                    asynchronous: true
                                    autoTransform: true  // Handyfotos richtig drehen (EXIF)
                                }
                                Label {
                                    anchors.centerIn: parent
                                    visible: thumbnail.status === Image.Error
                                    font.pixelSize: 12
                                    color: window.textMuted
                                    text: qsTr("Bild kann nicht angezeigt werden")
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    enabled: thumbnail.status === Image.Ready
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: imageViewer.show(row.imageSource)
                                }
                            }

                            Label {
                                id: body
                                visible: !row.isImage
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText  // Text aus dem Netz nie als HTML parsen
                                font.pixelSize: 14
                                lineHeight: 1.3
                                color: window.textPrimary
                                text: row.messageText
                            }

                            Label {
                                id: footerText
                                Layout.alignment: Qt.AlignRight
                                font.pixelSize: 11
                                font.bold: row.isFailed
                                color: row.isFailed ? window.errorRed : window.textMuted
                                text: row.deliveryBadge !== ""
                                      ? "%1  %2".arg(row.time).arg(row.deliveryBadge)
                                      : row.time
                            }
                        }
                    }
                }
            }

            // --- Eingabeleiste: einheitliche abgerundete Leiste -------------
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 68

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.topMargin: 8
                    anchors.bottomMargin: 14
                    radius: 12
                    color: window.bgSurface
                    border.width: messageInput.activeFocus ? 1.5 : 1
                    border.color: messageInput.activeFocus ? window.activeAccent : window.borderSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 6
                        spacing: 8

                        // Ziel-Chip links im Eingabefeld
                        Rectangle {
                            radius: 7
                            color: Qt.alpha(window.activeAccent, window.isDark ? 0.20 : 0.14)
                            implicitWidth: Math.min(targetLabel.implicitWidth + 16, 150)
                            implicitHeight: 28
                            Label {
                                id: targetLabel
                                anchors.centerIn: parent
                                width: Math.min(implicitWidth, 134)
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                font.bold: true
                                color: window.activeAccent
                                text: window.isDirect ? qsTr("An %1").arg(window.controller.activePeerName)
                                                      : qsTr("An alle")
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true

                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.leftMargin: 4
                                visible: messageInput.text.length === 0
                                elide: Text.ElideRight
                                font.pixelSize: 14
                                color: window.textMuted
                                text: window.isDirect
                                      ? qsTr("Private Nachricht an %1 schreiben …").arg(window.controller.activePeerName)
                                      : qsTr("Nachricht an alle im LAN schreiben …")
                            }
                            TextInput {
                                id: messageInput
                                anchors.fill: parent
                                anchors.leftMargin: 4
                                anchors.rightMargin: 4
                                verticalAlignment: TextInput.AlignVCenter
                                selectByMouse: true
                                color: window.textPrimary
                                selectionColor: Qt.alpha(window.activeAccent, 0.35)
                                selectedTextColor: window.textPrimary
                                font.pixelSize: 14
                                onAccepted: if (sendButton.enabled) window.send()
                            }
                        }

                        Button {
                            text: qsTr("Bild …")
                            flat: true
                            implicitHeight: 34
                            font.pixelSize: 13
                            onClicked: imageDialog.open()
                        }

                        Button {
                            id: sendButton
                            text: qsTr("Senden")
                            enabled: messageInput.text.trim().length > 0
                            implicitHeight: 34
                            leftPadding: 16
                            rightPadding: 16
                            font.pixelSize: 13
                            font.bold: true
                            onClicked: window.send()

                            contentItem: Label {
                                text: sendButton.text
                                font: sendButton.font
                                color: sendButton.enabled ? "white" : window.textMuted
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                radius: 8
                                color: sendButton.enabled
                                       ? (sendButton.down ? Qt.darker(window.activeAccent, 1.15) : window.activeAccent)
                                       : window.bgHover
                            }
                        }
                    }
                }
            }
        }
    }

    // --- Bild auswählen und groß ansehen -----------------------------------
    FileDialog {
        id: imageDialog
        title: window.isDirect ? qsTr("Bild an %1 senden").arg(window.controller.activePeerName)
                               : qsTr("Bild an alle senden")
        nameFilters: [qsTr("Bilder (*.png *.jpg *.jpeg *.gif *.bmp)"), qsTr("Alle Dateien (*)")]
        onAccepted: {
            searchInput.clear()  // Sonst wären Bild oder Fehlermeldung vielleicht ausgeblendet.
            window.controller.sendImage(selectedFile)
        }
    }

    // Großansicht; Klick oder Esc schließt sie.
    Popup {
        id: imageViewer
        property url source

        function show(imageUrl) {
            source = imageUrl
            open()
        }

        parent: Overlay.overlay
        anchors.centerIn: parent
        width: parent.width - 48
        height: parent.height - 48
        modal: true
        focus: true  // damit Esc ankommt

        Image {
            anchors.fill: parent
            source: imageViewer.source
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            autoTransform: true

            MouseArea {
                anchors.fill: parent
                onClicked: imageViewer.close()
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
                Layout.preferredWidth: 320
                selectByMouse: true
                onTextChanged: profileDialog.updateSaveButton()
                onAccepted: profileDialog.submitIfValid()
            }
            Label { text: qsTr("Status (kurz)") }
            TextField {
                id: statusEdit
                Layout.preferredWidth: 320
                maximumLength: 80
                placeholderText: qsTr("z. B. In der Bibliothek")
                selectByMouse: true
                onAccepted: profileDialog.submitIfValid()
            }
            Label { text: qsTr("Geschlecht") }
            ComboBox {
                id: genderEdit
                Layout.preferredWidth: 320
                model: window.genderOptions
            }
        }
    }

    Component.onCompleted: messageInput.forceActiveFocus()
}
