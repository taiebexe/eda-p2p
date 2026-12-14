#pragma once

#include <QString>

// Speichert das öffentliche Profil (Name, Status, Geschlecht) über QSettings,
// damit es einen Neustart überlebt (macOS: Preferences, Windows: Registry).
class ProfileStore
{
public:
    // instanceKey (TCP-Port) trennt mehrere Instanzen auf demselben Rechner.
    ProfileStore(const QString& defaultName, const QString& instanceKey);

    QString name() const { return m_name; }
    QString status() const { return m_status; }
    QString gender() const { return m_gender; }

    void save(const QString& name, const QString& status, const QString& gender);

private:
    QString m_group;
    QString m_name;
    QString m_status;
    QString m_gender;
};
