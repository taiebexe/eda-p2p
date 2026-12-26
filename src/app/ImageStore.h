#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QString>
#include <QUuid>

// Prüft Bilder und speichert sie als Dateien: Die Oberfläche lädt sie von dort, und der
// Verlauf merkt sich nur den Pfad. Daten aus dem Netz werden erst nach der Prüfung geschrieben.
class ImageStore
{
    Q_DECLARE_TR_FUNCTIONS(ImageStore)

public:
    static constexpr qsizetype MaxBytes = 5 * 1024 * 1024;  // Größenbeschränkung: 5 MB
    // Auch eine kleine Datei kann riesig viele Pixel haben und den Speicher füllen.
    static constexpr int MaxSide = 8000;

    // Dateiendung passend zum Inhalt ("png", "jpg", …). Leer = abgelehnt, Grund in error.
    static QString check(const QByteArray& data, QString* error);

    void setDirectory(const QString& path) { m_directory = path; }
    // Prüft und speichert unter "<messageId>.<Endung>". Liefert den Pfad, bei Fehler leer.
    // Eine vorhandene Datei wird nie überschrieben.
    QString save(const QUuid& messageId, const QByteArray& data, QString* error) const;

private:
    QString m_directory;
};
