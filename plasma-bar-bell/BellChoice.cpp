// SPDX-License-Identifier: GPL-3.0-or-later
#include "BellChoice.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDebug>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ArchDock::Bars
{
namespace
{
const QString Notifications = u"org.freedesktop.Notifications"_s;
const QString Desktop = u"org.kde.plasmashell"_s;
constexpr int SettledMs = 15000;

const QString Remembered = u"Notifications/HeldByPlasma"_s;

QString settingsFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/arch-dock-barsrc"_s;
}

QString ownerOf(const QString &service)
{
    const QDBusReply<QString> owner = QDBusConnection::sessionBus().interface()->serviceOwner(service);
    return owner.isValid() ? owner.value() : QString();
}
}

BellChoice::Bell BellChoice::choose(const QString &holder, const QString &desktop, const QString &own, Bell last)
{
    if (holder.isEmpty())
        return last;
    return holder == desktop && holder != own ? Bell::ArchDock : Bell::Plasma;
}

BellChoice &BellChoice::self()
{
    static auto *choice = new BellChoice(QCoreApplication::instance());
    return *choice;
}

BellChoice::BellChoice(QObject *parent)
    : QObject(parent)
    , m_bell(chosenNow(QSettings(settingsFile(), QSettings::IniFormat).value(Remembered).toBool() ? Bell::ArchDock : Bell::Plasma))
    , m_watcher(Notifications, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange)
{
    m_watcher.addWatchedService(Desktop);
    m_settled.setSingleShot(true);
    m_settled.setInterval(SettledMs);
    connect(&m_settled, &QTimer::timeout, this, &BellChoice::lookAgain);
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, &m_settled, qOverload<>(&QTimer::start));
    m_settled.start();
}

BellChoice::Bell BellChoice::chosenNow(Bell last) const
{
    return choose(ownerOf(Notifications), ownerOf(Desktop), QDBusConnection::sessionBus().baseService(), last);
}

// A widget cannot be made into another one: with the wrong bell the bars
// start once more, the backend sees to that, and remember it for the next
// login.
void BellChoice::lookAgain()
{
    // (With the desktop up and nobody holding them, it has no bell any more.)
    const Bell now = chosenNow(ownerOf(Desktop).isEmpty() ? m_bell : Bell::Plasma);
    QSettings settings(settingsFile(), QSettings::IniFormat);
    if (settings.value(Remembered).toBool() != (now == Bell::ArchDock))
        settings.setValue(Remembered, now == Bell::ArchDock);
    settings.sync();
    if (now == m_bell)
        return;
    qInfo() << "Notifications are" << (now == Bell::ArchDock ? "Plasma's desktop's" : "nobody else's")
            << "now: Arch Dock's bars start again with the bell for that.";
    QCoreApplication::quit();
}
}
