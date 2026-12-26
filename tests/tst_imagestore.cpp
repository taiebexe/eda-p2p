// Unit-Test für die Bildprüfung: Größenbeschränkung, erlaubte Formate und sicheres Speichern.
#include "ImageStore.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

class TestImageStore : public QObject
{
    Q_OBJECT

private slots:
    void acceptsSupportedFormats_data();
    void acceptsSupportedFormats();
    void sizeLimitIsFiveMegabytes();
    void rejectsWhatIsNoSupportedImage();
    void rejectsHugeDimensions();
    void savesUnderMessageIdAndNeverOverwrites();
};

namespace {
QByteArray encoded(const char* format, int width = 40, int height = 30)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::darkGreen);
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format);
    return data;
}
} // namespace

void TestImageStore::acceptsSupportedFormats_data()
{
    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<QString>("suffix");

    QTest::newRow("png") << encoded("PNG") << QStringLiteral("png");
    QTest::newRow("jpeg") << encoded("JPG") << QStringLiteral("jpg");
    QTest::newRow("bmp") << encoded("BMP") << QStringLiteral("bmp");
    // Qt kann GIF nur lesen, deshalb hier ein fertiges Bild mit 1 x 1 Pixel.
    QTest::newRow("gif") << QByteArray::fromHex("47494638396101000100800000000000ffffff"
                                                "21f90401000000002c00000000010001000002024401003b")
                         << QStringLiteral("gif");
}

void TestImageStore::acceptsSupportedFormats()
{
    QFETCH(QByteArray, data);
    QFETCH(QString, suffix);

    QString error;
    QCOMPARE(ImageStore::check(data, &error), suffix);
    QVERIFY(error.isEmpty());
}

void TestImageStore::sizeLimitIsFiveMegabytes()
{
    // Ein PNG darf hinter dem Bildende beliebig aufgefüllt sein -> genau an der Grenze prüfen.
    QByteArray data = encoded("PNG");
    data.resize(ImageStore::MaxBytes, '\0');
    QString error;
    QCOMPARE(ImageStore::check(data, &error), QStringLiteral("png"));

    data.append('\0');  // ein Byte zu viel
    QVERIFY(ImageStore::check(data, &error).isEmpty());
    QVERIFY(error.contains(QStringLiteral("5 MB")));
}

void TestImageStore::rejectsWhatIsNoSupportedImage()
{
    QString error;
    QVERIFY(ImageStore::check(QByteArray(), &error).isEmpty());
    QVERIFY(ImageStore::check("nur Text, kein Bild", &error).isEmpty());
    QVERIFY(ImageStore::check(encoded("PPM"), &error).isEmpty());  // Bild, aber nicht erlaubt
    QVERIFY(!error.isEmpty());
}

void TestImageStore::rejectsHugeDimensions()
{
    QString error;
    QVERIFY(ImageStore::check(encoded("PNG", ImageStore::MaxSide + 1, 1), &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

void TestImageStore::savesUnderMessageIdAndNeverOverwrites()
{
    QTemporaryDir dir;
    ImageStore store;
    store.setDirectory(dir.filePath(QStringLiteral("images")));  // wird bei Bedarf angelegt

    const QUuid id = QUuid::createUuid();
    const QByteArray data = encoded("PNG");
    QString error;
    const QString path = store.save(id, data, &error);
    QVERIFY2(!path.isEmpty(), qPrintable(error));
    QVERIFY(path.endsWith(id.toString(QUuid::WithoutBraces) + QStringLiteral(".png")));

    // Gleiche messageId noch einmal (z. B. von einem fremden Client): Datei bleibt, wie sie ist.
    QVERIFY(store.save(id, encoded("PNG", 8, 8), &error).isEmpty());
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), data);
}

QTEST_GUILESS_MAIN(TestImageStore)
#include "tst_imagestore.moc"
