// Unit-Test für die Peer-Liste: announce legt Peers an bzw. aktualisiert sie,
// ohne announce werden sie nach dem Timeout offline. Ohne Netzwerk.
#include "PeerModel.h"

#include <QSignalSpy>
#include <QTest>

class TestPeerModel : public QObject
{
    Q_OBJECT

private slots:
    void announceAddsPeer();
    void announceUpdatesExistingPeer();
    void peerGoesOfflineAfterTimeout();
    void byeMarksOfflineAndAnnounceRevives();
    void unreadCountsUpAndClears();
    void announceKeepsUnreadCount();
    void unreadForUnknownPeerIsIgnored();
    void onlinePeersSkipsOfflinePeers();
};

namespace {
bool isOnline(const PeerModel& model, int row)
{
    return model.data(model.index(row), PeerModel::OnlineRole).toBool();
}

int unread(const PeerModel& model, int row)
{
    return model.data(model.index(row), PeerModel::UnreadRole).toInt();
}
} // namespace

void TestPeerModel::announceAddsPeer()
{
    PeerModel model;
    const QUuid id = QUuid::createUuid();

    model.upsert(id, QStringLiteral("Anna"), QStringLiteral("da"), QStringLiteral("192.168.0.10"), 50001);

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), PeerModel::NameRole).toString(), QStringLiteral("Anna"));
    QCOMPARE(model.data(model.index(0), PeerModel::TcpPortRole).toInt(), 50001);
    QVERIFY(isOnline(model, 0));
    QCOMPARE(model.peer(id).address, QStringLiteral("192.168.0.10"));
}

void TestPeerModel::announceUpdatesExistingPeer()
{
    PeerModel model;
    const QUuid id = QUuid::createUuid();
    model.upsert(id, QStringLiteral("Anna"), QString(), QStringLiteral("10.0.0.1"), 50001);

    QSignalSpy changed(&model, &PeerModel::dataChanged);
    model.upsert(id, QStringLiteral("Anna B."), QStringLiteral("in der Mensa"), QStringLiteral("10.0.0.1"), 50001, QStringLiteral("female"));

    QCOMPARE(model.rowCount(), 1);  // gleiche senderId -> keine neue Zeile
    QCOMPARE(model.data(model.index(0), PeerModel::NameRole).toString(), QStringLiteral("Anna B."));
    QCOMPARE(model.data(model.index(0), PeerModel::StatusRole).toString(), QStringLiteral("in der Mensa"));
    QCOMPARE(model.data(model.index(0), PeerModel::GenderRole).toString(), QStringLiteral("female"));
    QCOMPARE(changed.count(), 1);

    // Unverändertes announce alle 3 s löst kein unnötiges Neuzeichnen aus.
    model.upsert(id, QStringLiteral("Anna B."), QStringLiteral("in der Mensa"), QStringLiteral("10.0.0.1"), 50001, QStringLiteral("female"));
    QCOMPARE(changed.count(), 1);
}

void TestPeerModel::peerGoesOfflineAfterTimeout()
{
    PeerModel model(100);  // 100 ms statt 10 s
    model.upsert(QUuid::createUuid(), QStringLiteral("Ben"), QString(), QStringLiteral("10.0.0.2"), 50002);

    model.checkTimeouts();
    QVERIFY(isOnline(model, 0));  // gerade erst gemeldet

    QTest::qWait(150);
    model.checkTimeouts();  // direkt aufrufen statt auf den 1-s-Timer zu warten
    QVERIFY(!isOnline(model, 0));
    QCOMPARE(model.rowCount(), 1);  // bleibt in der Liste, nur offline
}

void TestPeerModel::byeMarksOfflineAndAnnounceRevives()
{
    PeerModel model;
    const QUuid id = QUuid::createUuid();
    model.upsert(id, QStringLiteral("Cem"), QString(), QStringLiteral("10.0.0.3"), 50003);

    model.setOffline(id);
    QVERIFY(!isOnline(model, 0));

    model.upsert(id, QStringLiteral("Cem"), QString(), QStringLiteral("10.0.0.3"), 50003);
    QVERIFY(isOnline(model, 0));
}

void TestPeerModel::unreadCountsUpAndClears()
{
    PeerModel model;
    const QUuid id = QUuid::createUuid();
    model.upsert(id, QStringLiteral("Ben"), QString(), QStringLiteral("10.0.0.2"), 50002);
    QCOMPARE(unread(model, 0), 0);  // neuer Peer: kein Badge

    QSignalSpy changed(&model, &PeerModel::dataChanged);
    model.addUnread(id);
    model.addUnread(id);
    model.addUnread(id);
    QCOMPARE(unread(model, 0), 3);
    QCOMPARE(changed.count(), 3);  // jede dm aktualisiert das Badge sofort

    model.clearUnread(id);  // Peer angeklickt
    QCOMPARE(unread(model, 0), 0);
    QCOMPARE(changed.count(), 4);

    model.clearUnread(id);  // schon 0: kein unnötiges Neuzeichnen
    QCOMPARE(changed.count(), 4);
}

void TestPeerModel::announceKeepsUnreadCount()
{
    // announce kommt alle 3 s – es darf das Badge nicht zurücksetzen.
    PeerModel model;
    const QUuid id = QUuid::createUuid();
    model.upsert(id, QStringLiteral("Ben"), QString(), QStringLiteral("10.0.0.2"), 50002);
    model.addUnread(id);
    model.addUnread(id);

    model.upsert(id, QStringLiteral("Ben"), QStringLiteral("neu"), QStringLiteral("10.0.0.2"), 50002);
    QCOMPARE(unread(model, 0), 2);
}

void TestPeerModel::unreadForUnknownPeerIsIgnored()
{
    PeerModel model;
    model.addUnread(QUuid::createUuid());  // dm von jemandem ohne announce
    QCOMPARE(model.rowCount(), 0);         // keine Zeile erfunden, kein Absturz
}

void TestPeerModel::onlinePeersSkipsOfflinePeers()
{
    PeerModel model;
    const QUuid anna = QUuid::createUuid();
    const QUuid ben = QUuid::createUuid();
    model.upsert(anna, QStringLiteral("Anna"), QString(), QStringLiteral("10.0.0.1"), 50001);
    model.upsert(ben, QStringLiteral("Ben"), QString(), QStringLiteral("10.0.0.2"), 50002);
    model.setOffline(anna);

    const QList<PeerModel::Peer> online = model.onlinePeers();
    QCOMPARE(online.size(), 1);
    QCOMPARE(online.constFirst().id, ben);
}

QTEST_GUILESS_MAIN(TestPeerModel)
#include "tst_peermodel.moc"
