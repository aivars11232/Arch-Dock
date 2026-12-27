// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusServiceWatcher>
#include <QObject>
#include <QString>
#include <QTimer>

namespace ArchDock::Bars
{
// Which bell the bars show. Notifications go to one program only, the one
// that holds org.freedesktop.Notifications: Plasma's desktop, once a tray or
// a bell of Plasma's is on it. Plasma's own bell in any other program is
// dead then, so Arch Dock's bell, which listens in on Plasma's, takes its
// place. With no bell of Plasma's anywhere the bars' own is the one that
// receives and shows them, and that has to be Plasma's.
class BellChoice final : public QObject
{
    Q_OBJECT

public:
    enum class Bell { Plasma, ArchDock };

    // Who holds the notifications, Plasma's desktop and the bars, as their
    // unique names on the bus, empty for none. With nobody holding them it
    // is as it was the last time, as at login, before Plasma's desktop is up.
    [[nodiscard]] static Bell choose(const QString &holder, const QString &desktop, const QString &own, Bell last);

    static BellChoice &self();
    [[nodiscard]] Bell bell() const { return m_bell; }

private:
    explicit BellChoice(QObject *parent);
    [[nodiscard]] Bell chosenNow(Bell last) const;
    void lookAgain();

    Bell m_bell;
    QDBusServiceWatcher m_watcher;
    // A restart of Plasma's desktop lets go of the notifications for a while.
    QTimer m_settled;
};
}
