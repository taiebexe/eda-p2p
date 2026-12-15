#include "ProfileStore.h"

#include "core/Message.h"

#include <QSettings>

void ProfileStore::load(const QString& defaultName, const QString& instanceKey)
{
    if (instanceKey.isEmpty()) {
        m_group.clear();
        m_peerId = QUuid::createUuid();
        m_name   = defaultName;
        m_status.clear();
        m_gender = Gender::Other;
        return;
    }

    m_group = "profile-" + instanceKey;
    QSettings settings;
    settings.beginGroup(m_group);
    m_peerId = QUuid::fromString(settings.value("peerId").toString());
    if (m_peerId.isNull()) {
        // Einmal erzeugen und sofort merken -> nach Neustart derselbe Eintrag beim Gegenüber.
        m_peerId = QUuid::createUuid();
        settings.setValue("peerId", m_peerId.toString(QUuid::WithoutBraces));
    }
    m_name   = settings.value("name", defaultName).toString();
    m_status = settings.value("status").toString();
    m_gender = Gender::normalize(settings.value("gender").toString());
}

void ProfileStore::save(const QString& name, const QString& status, const QString& gender)
{
    m_name   = name;
    m_status = status;
    m_gender = Gender::normalize(gender);

    if (m_group.isEmpty())
        return;

    QSettings settings;
    settings.beginGroup(m_group);
    settings.setValue("name", m_name);
    settings.setValue("status", m_status);
    settings.setValue("gender", m_gender);
}
