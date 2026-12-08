#pragma once

#include <QString>

// Öffentliches Profil (Anzeigename + kurzer Status + male/female/other), gespeichert mit QSettings.
// QSettings legt die Werte dort ab, wo das Betriebssystem es vorsieht
// (macOS: ~/Library/Preferences, Windows: Registry) – überlebt also einen Neustart.
class ProfileStore
{
public:
    // instanceKey trennt mehrere Instanzen auf EINEM Rechner (wir nehmen den
    // TCP-Port). Sonst würden sie sich gegenseitig das Profil überschreiben.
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
