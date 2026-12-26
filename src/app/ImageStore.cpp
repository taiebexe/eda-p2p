#include "ImageStore.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImageReader>

QString ImageStore::check(const QByteArray& data, QString* error)
{
    const auto reject = [error](const QString& reason) {
        *error = reason;
        return QString();
    };
    if (data.size() > MaxBytes)
        return reject(tr("Das Bild ist größer als 5 MB."));

    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    // Ohne Dateinamen erkennt QImageReader das Format allein am Inhalt.
    const QImageReader reader(&buffer);
    const QByteArray format = reader.format();

    // Nur Formate, die jede Qt-Installation ohne Zusatzmodule lesen kann.
    QString suffix;
    if (format == "png")
        suffix = QStringLiteral("png");
    else if (format == "jpeg")
        suffix = QStringLiteral("jpg");
    else if (format == "gif")
        suffix = QStringLiteral("gif");
    else if (format == "bmp")
        suffix = QStringLiteral("bmp");
    else
        return reject(tr("Nur PNG, JPEG, GIF und BMP werden unterstützt."));

    const QSize size = reader.size();  // liest nur den Dateikopf, dekodiert nicht das ganze Bild
    if (!size.isValid())
        return reject(tr("Die Bilddatei ist beschädigt."));
    if (size.width() > MaxSide || size.height() > MaxSide)
        return reject(tr("Das Bild hat mehr als %1 Pixel Kantenlänge.").arg(MaxSide));
    return suffix;
}

QString ImageStore::save(const QUuid& messageId, const QByteArray& data, QString* error) const
{
    const QString suffix = check(data, error);
    if (suffix.isEmpty())
        return {};

    QDir().mkpath(m_directory);
    // Der Dateiname entsteht nur aus der geprüften UUID: Text aus dem Netz landet nie im Pfad.
    const QString path = QDir(m_directory).filePath(messageId.toString(QUuid::WithoutBraces)
                                                    + QLatin1Char('.') + suffix);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        if (file.write(data) == data.size() && file.flush())
            return path;
        file.remove();
    }
    *error = tr("Speichern fehlgeschlagen: %1").arg(file.errorString());
    return {};
}
