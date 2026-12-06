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
};

namespace {
bool isOnline(const PeerModel& model, int row)
{
    return model.data(model.index(row), PeerModel::OnlineRole).toBool();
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
    model.upsert(id, QStringLiteral("Anna B."), QStringLiteral("in der Mensa"), QStringLiteral("10.0.0.1"), 50001);

    QCOMPARE(model.rowCount(), 1);  // gleiche senderId -> keine neue Zeile
    QCOMPARE(model.data(model.index(0), PeerModel::NameRole).toString(), QStringLiteral("Anna B."));
    QCOMPARE(model.data(model.index(0), PeerModel::StatusRole).toString(), QStringLiteral("in der Mensa"));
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

QTEST_GUILESS_MAIN(TestPeerModel)
#include "tst_peermodel.moc"
