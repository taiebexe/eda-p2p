// Unit-Test für die Suche: Welche Zeilen des Verlaufs zeigt die Oberfläche bei einem Suchbegriff?
#include "ChatLogModel.h"
#include "ChatSearchModel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using Channel = ChatLogModel::Channel;
using Delivery = ChatLogModel::Delivery;

class TestChatSearch : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void emptyQueryShowsEverything();
    void findsTextRegardlessOfCase();
    void findsSenderAndRecipient();
    void hidesSystemMessagesWhileSearching();
    void surroundingSpacesAreIgnored();
    void newMessagesAreFilteredToo();
    void deliveryStatusReachesFilteredRow();

private:
    int add(const QString& sender, const QString& text, Channel channel = Channel::Broadcast,
            Delivery delivery = Delivery::None);
    QStringList shownTexts() const;  // was die Oberfläche gerade anzeigen würde

    ChatLogModel* m_log = nullptr;
    ChatSearchModel* m_search = nullptr;
};

void TestChatSearch::init()
{
    m_log = new ChatLogModel(this);
    m_search = new ChatSearchModel(this);
    m_search->setSourceModel(m_log);

    add(QStringLiteral("System"), QStringLiteral("UDP-Broadcast aktiv"), Channel::System);
    add(QStringLiteral("Anna"), QStringLiteral("Treffen wir uns in der Mensa?"));
    add(QStringLiteral("Ben"), QStringLiteral("Ärger mit dem Build"), Channel::Direct);
    add(QStringLiteral("Anna → Ben"), QStringLiteral("Schick mir den Log"), Channel::Direct);
}

void TestChatSearch::cleanup()
{
    delete m_search;
    delete m_log;
}

int TestChatSearch::add(const QString& sender, const QString& text, Channel channel,
                        Delivery delivery)
{
    return m_log->append({QDateTime::currentDateTimeUtc(), sender, text, channel, false, delivery});
}

QStringList TestChatSearch::shownTexts() const
{
    QStringList texts;
    for (int row = 0; row < m_search->rowCount(); ++row)
        texts << m_search->index(row, 0).data(ChatLogModel::MessageTextRole).toString();
    return texts;
}

void TestChatSearch::emptyQueryShowsEverything()
{
    QCOMPARE(m_search->rowCount(), 4);
    m_search->setQuery(QStringLiteral("mensa"));
    QCOMPARE(m_search->rowCount(), 1);
    m_search->setQuery(QString());
    QCOMPARE(m_search->rowCount(), 4);
}

void TestChatSearch::findsTextRegardlessOfCase()
{
    m_search->setQuery(QStringLiteral("MENSA"));
    QCOMPARE(shownTexts(), QStringList{QStringLiteral("Treffen wir uns in der Mensa?")});
    // Auch bei Umlauten.
    m_search->setQuery(QStringLiteral("ärger"));
    QCOMPARE(shownTexts(), QStringList{QStringLiteral("Ärger mit dem Build")});
}

void TestChatSearch::findsSenderAndRecipient()
{
    // Nachricht von Ben und Direktnachricht an Ben.
    m_search->setQuery(QStringLiteral("ben"));
    const QStringList expected{QStringLiteral("Ärger mit dem Build"),
                               QStringLiteral("Schick mir den Log")};
    QCOMPARE(shownTexts(), expected);
}

void TestChatSearch::hidesSystemMessagesWhileSearching()
{
    m_search->setQuery(QStringLiteral("udp"));
    QCOMPARE(m_search->rowCount(), 0);
}

void TestChatSearch::surroundingSpacesAreIgnored()
{
    QSignalSpy changed(m_search, &ChatSearchModel::queryChanged);
    m_search->setQuery(QStringLiteral("   "));
    QCOMPARE(changed.count(), 0);
    QCOMPARE(m_search->rowCount(), 4);
    m_search->setQuery(QStringLiteral("  mensa "));
    QCOMPARE(m_search->query(), QStringLiteral("mensa"));
    QCOMPARE(m_search->rowCount(), 1);
}

void TestChatSearch::newMessagesAreFilteredToo()
{
    // Prüft nebenbei, dass das Modell der View jede Änderung korrekt meldet.
    QAbstractItemModelTester tester(m_search, QAbstractItemModelTester::FailureReportingMode::QtTest);

    m_search->setQuery(QStringLiteral("mensa"));
    add(QStringLiteral("Cem"), QStringLiteral("Komme später"));
    QCOMPARE(m_search->rowCount(), 1);
    add(QStringLiteral("Cem"), QStringLiteral("Mensa passt"));
    QCOMPARE(m_search->rowCount(), 2);
}

void TestChatSearch::deliveryStatusReachesFilteredRow()
{
    const int row = add(QStringLiteral("Anna → Ben"), QStringLiteral("Bist du da?"),
                        Channel::Direct, Delivery::Pending);
    m_search->setQuery(QStringLiteral("bist"));
    QSignalSpy changed(m_search, &QAbstractItemModel::dataChanged);

    m_log->setDelivery(row, Delivery::Delivered);

    QCOMPARE(changed.count(), 1);
    QCOMPARE(m_search->index(0, 0).data(ChatLogModel::DeliveryRole).toString(),
             QStringLiteral("zugestellt"));
}

QTEST_GUILESS_MAIN(TestChatSearch)
#include "tst_chatsearch.moc"
