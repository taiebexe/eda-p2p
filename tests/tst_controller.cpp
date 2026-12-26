// Integrationstest für den Bildversand im ChatController: Ein echter Controller spricht über
// localhost mit nachgestellten Peers (TcpService + ein announce per UDP).
// Mit TCP-Port 0 speichert er weder Profil noch Verlauf, Bilder liegen in einem Temp-Ordner.
#include "ChatController.h"
#include "network/TcpService.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUdpSocket>

#include <utility>

class TestController : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void imageToAllIsSentAndMarkedDelivered();
    void unreachablePeerIsNamed();
    void nothingIsSentWithoutPeerOrWithTooLargeFile();
    void receivedImageIsSavedShownAndAcknowledged();
    void invalidImageIsRejectedWithoutAck();
};

namespace {
QByteArray pngData()
{
    QImage image(40, 30, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return data;
}

QUrl writeFile(const QTemporaryDir& dir, const QByteArray& data)
{
    QFile file(dir.filePath(QStringLiteral("bild.png")));
    if (file.open(QIODevice::WriteOnly))
        file.write(data);
    return QUrl::fromLocalFile(file.fileName());
}

// Meldet dem Controller einen Peer, so wie es dessen announce im LAN täte.
void announce(const ChatController& controller, const QUuid& id, const QString& name, quint16 tcpPort)
{
    QUdpSocket socket;
    socket.writeDatagram(Message::makeAnnounce(id, name, QString(), tcpPort).toJson(),
                         QHostAddress::LocalHost, static_cast<quint16>(controller.udpPort()));
}

// Wert der letzten Chatnachricht (Systemmeldungen zählen nicht).
QVariant lastMessage(ChatController& controller, ChatLogModel::Role role)
{
    const ChatSearchModel& log = *controller.chatSearch();
    for (int row = log.rowCount() - 1; row >= 0; --row) {
        const QModelIndex index = log.index(row, 0);
        if (index.data(ChatLogModel::ChannelRole).toString() != QLatin1String("System"))
            return index.data(role);
    }
    return {};
}

bool logContains(ChatController& controller, const QString& text)
{
    const ChatSearchModel& log = *controller.chatSearch();
    for (int row = 0; row < log.rowCount(); ++row) {
        if (log.index(row, 0).data(ChatLogModel::MessageTextRole).toString().contains(text))
            return true;
    }
    return false;
}
} // namespace

void TestController::imageToAllIsSentAndMarkedDelivered()
{
    ChatController controller(QStringLiteral("Anna"), 0, 0);
    controller.start();

    TcpService ben;
    const QUuid benId = QUuid::createUuid();
    QVERIFY(ben.listen(0));
    // Wie die echte App stellt sich auch Ben mit hello vor, sobald jemand verbindet.
    connect(&ben, &TcpService::peerConnected, &ben, [&ben, benId](int connectionId) {
        ben.send(connectionId, Message::makeHello(benId, QStringLiteral("Ben")));
    });
    announce(controller, benId, QStringLiteral("Ben"), ben.serverPort());
    QTRY_COMPARE(controller.peers()->onlinePeers().size(), 1);

    QSignalSpy received(&ben, &TcpService::messageReceived);
    QSignalSpy disconnected(&ben, &TcpService::peerDisconnected);
    QTemporaryDir dir;
    QVERIFY(controller.sendImage(writeFile(dir, pngData())));
    QCOMPARE(lastMessage(controller, ChatLogModel::DeliveryRole).toString(), QStringLiteral("wird gesendet"));

    // Auf der Bild-Verbindung kommt nur das Bild an, kein hello.
    QTRY_COMPARE(received.count(), 1);
    const int imageConnection = received.at(0).at(0).toInt();
    const Message image = received.at(0).at(1).value<Message>();
    QCOMPARE(image.type, MessageType::Image);
    QCOMPARE(image.imageData(), pngData());
    QVERIFY(image.toAll());

    // Eine DM, während das Bild noch offen ist, bekommt eine eigene Verbindung.
    QTest::qWait(100);  // Bens hello ist jetzt sicher beim Controller
    controller.setActivePeer(benId.toString());
    QVERIFY(controller.sendMessage(QStringLiteral("siehst du es?")));
    QTRY_COMPARE(received.count(), 3);  // hello + dm
    QVERIFY(received.at(2).at(0).toInt() != imageConnection);
    ben.send(received.at(2).at(0).toInt(),
             Message::makeAck(benId, QStringLiteral("Ben"), received.at(2).at(1).value<Message>().messageId));
    QTRY_COMPARE(lastMessage(controller, ChatLogModel::DeliveryRole).toString(), QStringLiteral("zugestellt"));

    QVERIFY(ben.send(imageConnection, Message::makeAck(benId, QStringLiteral("Ben"), image.messageId)));
    // Nach dem Ack schließt der Absender die Bild-Verbindung.
    QTRY_COMPARE(disconnected.count(), 1);
    QCOMPARE(disconnected.at(0).at(0).toInt(), imageConnection);
    QVERIFY(!logContains(controller, QStringLiteral("nicht zugestellt an")));
}

void TestController::unreachablePeerIsNamed()
{
    ChatController controller(QStringLiteral("Anna"), 0, 0);
    controller.start();

    TcpService ben;
    const QUuid benId = QUuid::createUuid();
    QVERIFY(ben.listen(0));
    // Ben bestätigt jedes Bild sofort.
    connect(&ben, &TcpService::messageReceived, &ben, [&ben, benId](int connectionId, const Message& m) {
        ben.send(connectionId, Message::makeAck(benId, QStringLiteral("Ben"), m.messageId));
    });
    // Cem kündigt einen Port an, auf dem niemand lauscht.
    quint16 unusedPort = 0;
    {
        TcpService probe;
        QVERIFY(probe.listen(0));
        unusedPort = probe.serverPort();
    }
    announce(controller, benId, QStringLiteral("Ben"), ben.serverPort());
    announce(controller, QUuid::createUuid(), QStringLiteral("Cem"), unusedPort);
    QTRY_COMPARE(controller.peers()->onlinePeers().size(), 2);

    QTemporaryDir dir;
    QVERIFY(controller.sendImage(writeFile(dir, pngData())));
    QTRY_COMPARE_WITH_TIMEOUT(lastMessage(controller, ChatLogModel::DeliveryRole).toString(),
                              QStringLiteral("nicht zugestellt"), 10000);
    QTRY_VERIFY(logContains(controller, QStringLiteral("Bild nicht zugestellt an: Cem")));
}

void TestController::nothingIsSentWithoutPeerOrWithTooLargeFile()
{
    ChatController controller(QStringLiteral("Anna"), 0, 0);
    controller.start();
    QTemporaryDir dir;

    QVERIFY(!controller.sendImage(writeFile(dir, pngData())));  // niemand online
    QVERIFY(logContains(controller, QStringLiteral("Niemand ist online")));

    TcpService ben;
    QVERIFY(ben.listen(0));
    announce(controller, QUuid::createUuid(), QStringLiteral("Ben"), ben.serverPort());
    QTRY_COMPARE(controller.peers()->onlinePeers().size(), 1);
    QSignalSpy connected(&ben, &TcpService::peerConnected);

    QByteArray tooLarge = pngData();
    tooLarge.resize(ImageStore::MaxBytes + 1, '\0');
    QVERIFY(!controller.sendImage(writeFile(dir, tooLarge)));
    QVERIFY(logContains(controller, QStringLiteral("5 MB")));

    QTest::qWait(200);
    QCOMPARE(connected.count(), 0);
    QVERIFY(!lastMessage(controller, ChatLogModel::ImageRole).isValid());  // nichts im Verlauf
}

void TestController::receivedImageIsSavedShownAndAcknowledged()
{
    ChatController controller(QStringLiteral("Anna"), 0, 0);
    controller.start();

    TcpService ben;
    const QUuid benId = QUuid::createUuid();
    QVERIFY(ben.listen(0));
    announce(controller, benId, QStringLiteral("Ben"), ben.serverPort());
    QTRY_COMPARE(controller.peers()->onlinePeers().size(), 1);

    QSignalSpy connected(&ben, &TcpService::peerConnected);
    QSignalSpy received(&ben, &TcpService::messageReceived);
    const int id = ben.connectToPeer(QStringLiteral("127.0.0.1"), static_cast<quint16>(controller.tcpPort()));
    QVERIFY(connected.wait(3000));

    // Direktbild: erscheint mit Kanal "Direkt" und zählt als ungelesen.
    const Message image = Message::makeImage(benId, QStringLiteral("Ben"), pngData(), false);
    QVERIFY(ben.send(id, image));
    QTRY_VERIFY(!lastMessage(controller, ChatLogModel::ImageRole).toUrl().isEmpty());
    QCOMPARE(lastMessage(controller, ChatLogModel::SenderNameRole).toString(), QStringLiteral("Ben"));
    QCOMPARE(lastMessage(controller, ChatLogModel::ChannelRole).toString(), QStringLiteral("Direkt"));
    QCOMPARE(controller.peers()->onlinePeers().constFirst().unread, 1);

    QFile saved(lastMessage(controller, ChatLogModel::ImageRole).toUrl().toLocalFile());
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), pngData());

    QTRY_COMPARE(received.count(), 2);  // hello des Controllers + Ack
    const Message ack = received.at(1).at(1).value<Message>();
    QCOMPARE(ack.type, MessageType::Ack);
    QCOMPARE(ack.ackedId(), image.messageId);
}

void TestController::invalidImageIsRejectedWithoutAck()
{
    ChatController controller(QStringLiteral("Anna"), 0, 0);
    controller.start();

    TcpService ben;
    QSignalSpy connected(&ben, &TcpService::peerConnected);
    QSignalSpy received(&ben, &TcpService::messageReceived);
    QSignalSpy disconnected(&ben, &TcpService::peerDisconnected);
    const int id = ben.connectToPeer(QStringLiteral("127.0.0.1"), static_cast<quint16>(controller.tcpPort()));
    QVERIFY(connected.wait(3000));

    QVERIFY(ben.send(id, Message::makeImage(QUuid::createUuid(), QStringLiteral("Ben"),
                                            "gar kein Bild", true)));
    QVERIFY(disconnected.wait(3000));  // der Controller trennt, statt zu bestätigen
    for (const auto& arguments : std::as_const(received))
        QVERIFY(arguments.at(1).value<Message>().type != MessageType::Ack);
    QVERIFY(logContains(controller, QStringLiteral("Bild von Ben abgelehnt")));
    QVERIFY(!lastMessage(controller, ChatLogModel::ImageRole).isValid());
}

QTEST_GUILESS_MAIN(TestController)
#include "tst_controller.moc"
