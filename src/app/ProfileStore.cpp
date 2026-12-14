#include "ProfileStore.h"

#include "core/Message.h"

#include <QSettings>

ProfileStore::ProfileStore(const QString& defaultName, const QString& instanceKey)
    : m_group("profile-" + instanceKey)
{
    QSettings settings;
    settings.beginGroup(m_group);
    m_name   = settings.value("name", defaultName).toString();
    m_status = settings.value("status").toString();
    m_gender = Gender::normalize(settings.value("gender").toString());
}

void ProfileStore::save(const QString& name, const QString& status, const QString& gender)
{
    m_name   = name;
    m_status = status;
    m_gender = Gender::normalize(gender);

    QSettings settings;
    settings.beginGroup(m_group);
    settings.setValue("name", m_name);
    settings.setValue("status", m_status);
    settings.setValue("gender", m_gender);
}
