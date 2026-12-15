#pragma once

#include <QString>
#include <QUuid>

// Speichert das öffentliche Profil (Peer-ID, Name, Status, Geschlecht) über QSettings,
// damit es einen Neustart überlebt (macOS: Preferences, Windows: Registry).
class ProfileStore
{
public:
    // instanceKey (TCP-Port) trennt mehrere Instanzen auf demselben Rechner.
    // Leerer Key = nur im Speicher (z. B. bei automatischem Ausweich-Port).
    void load(const QString& defaultName, const QString& instanceKey);

    QUuid peerId() const { return m_peerId; }
    QString name() const { return m_name; }
    QString status() const { return m_status; }
    QString gender() const { return m_gender; }

    void save(const QString& name, const QString& status, const QString& gender);

private:
    QString m_group;
    QUuid m_peerId;
    QString m_name;
    QString m_status;
    QString m_gender;
};
