#include "ProfileStore.h"

#include "core/Message.h"

#include <QSettings>

ProfileStore::ProfileStore(const QString& defaultName, const QString& instanceKey)
    : m_group(QStringLiteral("profile-%1").arg(instanceKey))
{
    // QSettings ohne Argumente nutzt Organisations- und App-Namen aus main.cpp.
    QSettings settings;
    settings.beginGroup(m_group);
    // Beim ersten Start gibt es noch nichts Gespeichertes -> Standardname.
    m_name = settings.value(QStringLiteral("name"), defaultName).toString();
    m_status = settings.value(QStringLiteral("status")).toString();
    // Noch nichts gespeichert (oder ungültiger Wert) -> "other".
    m_gender = Gender::normalize(settings.value(QStringLiteral("gender")).toString());
}

void ProfileStore::save(const QString& name, const QString& status, const QString& gender)
{
    m_name = name;
    m_status = status;
    m_gender = Gender::normalize(gender);

    QSettings settings;
    settings.beginGroup(m_group);
    settings.setValue(QStringLiteral("name"), m_name);
    settings.setValue(QStringLiteral("status"), m_status);
    settings.setValue(QStringLiteral("gender"), m_gender);
}
