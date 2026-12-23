// SPDX-License-Identifier: GPL-3.0-or-later
#include "BarCorona.h"

#include <KConfigGroup>
#include <KConfigLoader>
#include <Plasma/Applet>
#include <Plasma/Containment>

#include <QAction>
#include <QDebug>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>

#include <algorithm>

namespace ArchDock::Bars
{
namespace
{
// Where a containment keeps which bar it is.
constexpr const char *BarIdKey = "archDockBar";
// Where a widget keeps the key its bar's record knows it by.
constexpr const char *WidgetKeyEntry = "archDockWidget";
// Where the layout keeps what the bars taken away held, a group for each bar
// by its id, and there the bars' ids, the last taken away last.
constexpr const char *KeptBarsGroup = "KeptBars";
constexpr const char *KeptBarsList = "Bars";
// How many of them are kept: more than the profiles and the removed panels
// of one user hold.
constexpr int KeptBarsLimit = 100;

Plasma::Types::Location location(const QString &edge)
{
    if (edge == QStringLiteral("top"))
        return Plasma::Types::TopEdge;
    if (edge == QStringLiteral("left"))
        return Plasma::Types::LeftEdge;
    if (edge == QStringLiteral("right"))
        return Plasma::Types::RightEdge;
    return Plasma::Types::BottomEdge;
}

Plasma::Applet *dockApplet(const Plasma::Containment *containment)
{
    const QList<Plasma::Applet *> applets = containment->applets();
    for (Plasma::Applet *applet : applets)
        if (applet->pluginName() == QLatin1String(BarCorona::DockPlugin) && !applet->destroyed())
            return applet;
    return nullptr;
}

void hideAction(QAction *action)
{
    if (action)
        action->setVisible(false);
}

// Sets one of an applet's own settings as its settings page would, so that
// its QML follows; whether it changed (and is still to be saved).
bool changeSetting(KConfigLoader *settings, const QString &name, const QString &value)
{
    KConfigSkeletonItem *item = settings ? settings->findItemByName(name) : nullptr;
    if (!item || item->property().toString() == value)
        return false;
    item->setProperty(value);
    return true;
}

QStringList listSetting(const Plasma::Containment *containment, const QString &name)
{
    KConfigLoader *settings = containment->configScheme();
    const KConfigSkeletonItem *item = settings ? settings->findItemByName(name) : nullptr;
    return item ? item->property().toString().split(QLatin1Char(';'), Qt::SkipEmptyParts) : QStringList{};
}

BarArrangement arrangementOf(const Plasma::Containment *containment)
{
    return {listSetting(containment, QStringLiteral("AppletOrder")),
            listSetting(containment, QStringLiteral("Arrangement")),
            listSetting(containment, QStringLiteral("AppletGaps"))};
}

void setArrangement(Plasma::Containment *containment, const BarArrangement &arrangement)
{
    KConfigLoader *settings = containment->configScheme();
    const auto change = [settings](const QString &name, const QStringList &list)
    { return changeSetting(settings, name, list.join(QLatin1Char(';'))); };
    const bool order = change(QStringLiteral("AppletOrder"), arrangement.order);
    const bool places = change(QStringLiteral("Arrangement"), arrangement.places);
    const bool gaps = change(QStringLiteral("AppletGaps"), arrangement.gaps);
    if (order || places || gaps)
        settings->save();
}

// A widget moved to a bar from a Plasma panel keeps its settings: each one
// written as Plasma kept it, then read again by the widget's own settings.
void giveSettings(Plasma::Applet *applet, const QVariantMap &groups)
{
    if (groups.isEmpty())
        return;
    for (auto group = groups.cbegin(); group != groups.cend(); ++group)
    {
        KConfigGroup target = applet->config();
        for (const QString &name : group.key().split(QLatin1Char('/'), Qt::SkipEmptyParts))
            target = target.group(name);
        const QVariantMap entries = group.value().toMap();
        for (auto entry = entries.cbegin(); entry != entries.cend(); ++entry)
        {
            if (entry.value().typeId() == QMetaType::QVariantList)
                target.writeEntry(entry.key(), entry.value().toStringList());
            else
                target.writeEntry(entry.key(), entry.value().toString());
        }
    }
    if (KConfigLoader *settings = applet->configScheme())
        settings->load();
}

KConfigGroup keptBars(const Plasma::Corona *corona)
{
    return KConfigGroup(corona->config(), QString::fromLatin1(KeptBarsGroup));
}

// The settings a bar's widget had when its bar was taken away.
KConfigGroup keptWidget(const Plasma::Corona *corona, const QString &bar, const QString &key)
{
    return keptBars(corona).group(bar).group(QStringLiteral("Widgets")).group(key);
}

void forgetKeptBar(const Plasma::Corona *corona, const QString &bar)
{
    KConfigGroup all = keptBars(corona);
    QStringList bars = all.readEntry(KeptBarsList, QStringList());
    if (!bars.removeOne(bar))
        return;
    all.group(bar).deleteGroup();
    all.writeEntry(KeptBarsList, bars);
}

void keepBar(const Plasma::Corona *corona, const Plasma::Containment *containment)
{
    const QString bar = BarCorona::barId(containment);
    forgetKeptBar(corona, bar);
    bool widgets = false;
    QHash<QString, QString> keys;
    const QList<Plasma::Applet *> applets = containment->applets();
    for (const Plasma::Applet *applet : applets)
    {
        if (applet->destroyed())
            continue;
        const bool dock = applet->pluginName() == QLatin1String(BarCorona::DockPlugin);
        const QString key = dock ? BarWidget::dockKey() : applet->config().readEntry(WidgetKeyEntry, QString());
        if (key.isEmpty())
            continue;
        keys.insert(QString::number(applet->id()), key);
        // A widget holding a containment of its own (the system tray) keeps
        // its choices there and names it by its id, which goes with the bar;
        // the bar's next one starts anew.
        if (dock || !applet->pluginMetaData().value(QStringLiteral("X-Plasma-ContainmentType")).isEmpty())
            continue;
        KConfigGroup kept = keptWidget(corona, bar, key);
        applet->config().copyTo(&kept);
        widgets = true;
    }
    const BarArrangement arrangement = renamedArrangement(arrangementOf(containment), keys);
    if (!widgets && arrangement.places.isEmpty())
        return;
    KConfigGroup all = keptBars(corona);
    KConfigGroup kept = all.group(bar);
    kept.writeEntry("Order", arrangement.order);
    kept.writeEntry("Places", arrangement.places);
    kept.writeEntry("Gaps", arrangement.gaps);
    QStringList bars = all.readEntry(KeptBarsList, QStringList());
    bars.append(bar);
    while (bars.size() > KeptBarsLimit)
        all.group(bars.takeFirst()).deleteGroup();
    all.writeEntry(KeptBarsList, bars);
}

// The id under which what a bar about to be made held was kept: its own; for
// a removed bar brought back, which has a new id, the one it had, or that of
// the bar last taken away that held one of its widgets. Empty when nothing
// was kept.
QString keptBarFor(const Plasma::Corona *corona, const BarRecord &record)
{
    const KConfigGroup all = keptBars(corona);
    const QStringList bars = all.readEntry(KeptBarsList, QStringList());
    if (bars.contains(record.id))
        return record.id;
    if (!record.formerId.isEmpty() && bars.contains(record.formerId))
        return record.formerId;
    for (auto bar = bars.crbegin(); bar != bars.crend(); ++bar)
    {
        const QStringList order = all.group(*bar).readEntry("Order", QStringList());
        const bool held = std::any_of(record.widgets.cbegin(), record.widgets.cend(), [&](const BarWidget &widget)
        {
            return !widget.dock() && (order.contains(widget.key) || keptWidget(corona, *bar, widget.key).exists());
        });
        if (held)
            return *bar;
    }
    return {};
}

// How a bar now made again was arranged when it was taken away, by the applet
// ids its widgets (given by key) have now. Nothing when the bar was not kept
// or its record lists other widgets than it held: it then follows the record.
BarArrangement keptArrangement(const Plasma::Corona *corona, const QString &bar, const QHash<QString, QString> &ids)
{
    const KConfigGroup kept = keptBars(corona).group(bar);
    const BarArrangement away{kept.readEntry("Order", QStringList()), kept.readEntry("Places", QStringList()),
                              kept.readEntry("Gaps", QStringList())};
    const BarArrangement back = renamedArrangement(away, ids);
    return back.order.size() == away.order.size() && back.order.size() == ids.size() ? back : BarArrangement{};
}

// The dock widget learns which panel it draws from its own settings, the
// same two the backend writes when it puts the dock in a Plasma panel.
void configureDock(Plasma::Applet *applet, const BarRecord &record)
{
    KConfigLoader *settings = applet->configScheme();
    const bool panel = changeSetting(settings, QStringLiteral("panelId"), record.id);
    const bool type = changeSetting(settings, QStringLiteral("panelType"), record.type);
    if (panel || type)
        settings->save();
}
}

BarCorona::BarCorona(QObject *parent)
    : Plasma::Corona(parent)
{
    const auto screensChanged = [this]
    {
        for (uint id = 0; id < numScreens(); ++id)
            Q_EMIT screenGeometryChanged(id);
    };
    connect(qGuiApp, &QGuiApplication::screenAdded, this, screensChanged);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, screensChanged);

    m_toggle.setSingleShot(true);
    m_toggle.setInterval(0);
    connect(&m_toggle, &QTimer::timeout, &m_widgetWatch, [this]
    {
        if (!m_toggling)
            return;
        const bool entering = !isEditMode();
        setEditMode(entering);
        if (entering)
            Q_EMIT studioRequested(barId(m_toggling));
    });
}

uint BarCorona::numScreens() const
{
    return uint(QGuiApplication::screens().size());
}

QRect BarCorona::screenGeometry(uint id) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    return id < uint(screens.size()) ? screens.at(int(id))->geometry() : QRect();
}

QList<Plasma::Containment *> BarCorona::barContainments() const
{
    QList<Plasma::Containment *> bars;
    const QList<Plasma::Containment *> all = containments();
    for (Plasma::Containment *containment : all)
        if (!containment->destroyed() && !barId(containment).isEmpty())
            bars.append(containment);
    return bars;
}

QString BarCorona::barId(const Plasma::Containment *containment)
{
    return containment ? containment->config().readEntry(BarIdKey, QString()) : QString();
}

Plasma::Containment *BarCorona::barContainment(const BarRecord &record)
{
    Plasma::Containment *found = nullptr;
    const QList<Plasma::Containment *> bars = barContainments();
    for (Plasma::Containment *containment : bars)
        if (barId(containment) == record.id)
            found = containment;

    const bool made = !found;
    const QString keptAs = made ? keptBarFor(this, record) : QString();
    if (made)
    {
        found = createContainment(QLatin1String(ContainmentPlugin));
        if (!found || found->pluginName() != QLatin1String(ContainmentPlugin))
        {
            qWarning() << "The Arch Dock bar containment" << ContainmentPlugin << "could not be loaded.";
            if (found)
                found->destroy();
            return nullptr;
        }
        KConfigGroup settings = found->config();
        settings.writeEntry(BarIdKey, record.id);
    }
    followRecord(found, record, keptAs);
    // A new bar is written down at once; later changes are saved by Plasma
    // as they come.
    if (made)
    {
        // What was kept under another bar's id stays: a saved profile may
        // still hold that bar, and an imported copy of the profile holds one
        // with the same widgets' keys under an id of its own.
        forgetKeptBar(this, record.id);
        requireConfigSync();
    }
    return found;
}

void BarCorona::followRecord(Plasma::Containment *containment, const BarRecord &record, const QString &keptAs)
{
    containment->setFormFactor(record.vertical() ? Plasma::Types::Vertical : Plasma::Types::Horizontal);
    containment->setLocation(location(record.edge));
    trimMenus(containment);

    // Every bar holds its dock; an Empty bar's shows the bar's own items.
    Plasma::Applet *dock = dockApplet(containment);
    if (!dock)
    {
        m_creating = true;
        dock = containment->createApplet(QLatin1String(DockPlugin));
        m_creating = false;
    }
    if (dock)
    {
        configureDock(dock, record);
        trimMenus(dock);
    }
    followWidgets(containment, dock, record, keptAs);
}

void BarCorona::followWidgets(Plasma::Containment *containment, Plasma::Applet *dock, const BarRecord &record,
                              const QString &keptAs)
{
    watchWidgets(containment);
    // Each widget made for the bar carries the key its record knows it by;
    // one the record no longer lists, or one with no key, goes.
    QHash<QString, Plasma::Applet *> byKey;
    const QList<Plasma::Applet *> applets = containment->applets();
    for (Plasma::Applet *applet : applets)
    {
        if (applet->destroyed() || applet->pluginName() == QLatin1String(DockPlugin) || m_returning.contains(applet))
            continue;
        const QString key = applet->config().readEntry(WidgetKeyEntry, QString());
        const bool listed = std::any_of(record.widgets.cbegin(), record.widgets.cend(),
                                        [&key, applet](const BarWidget &widget)
                                        { return widget.key == key && widget.plugin == applet->pluginName(); });
        if (listed && !byKey.contains(key))
        {
            byKey.insert(key, applet);
            rememberWidget(applet, key);
            continue;
        }
        m_removing.insert(applet);
        applet->destroy();
    }

    // In the record's order: Plasma's panels keep theirs the same way, as
    // the applet ids in the containment's AppletOrder setting.
    QStringList order;
    QHash<QString, QString> ids;
    for (const BarWidget &widget : record.widgets)
    {
        Plasma::Applet *applet = widget.dock() ? dock : byKey.value(widget.key);
        if (!applet && !widget.dock())
        {
            m_creating = true;
            applet = containment->createApplet(widget.plugin);
            m_creating = false;
            if (applet)
            {
                KConfigGroup settings = applet->config();
                settings.writeEntry(WidgetKeyEntry, widget.key);
                if (!keptAs.isEmpty() && keptWidget(this, keptAs, widget.key).exists())
                {
                    keptWidget(this, keptAs, widget.key).copyTo(&settings);
                    if (KConfigLoader *scheme = applet->configScheme())
                        scheme->load();
                }
                else
                    giveSettings(applet, widget.settings);
                rememberWidget(applet, widget.key);
                requireConfigSync();
            }
            else
                qWarning() << "The Plasma widget" << widget.plugin << "could not be added to the bar" << record.id;
        }
        if (applet)
        {
            order.append(QString::number(applet->id()));
            ids.insert(widget.key, order.constLast());
            trimMenus(applet);
        }
    }

    // What was arranged by dragging on the bar agrees with the moves asked
    // for from there; an order changed anywhere else rearranges the bar.
    BarArrangement kept = arrangementOf(containment);
    if (!keptAs.isEmpty())
        kept = keptArrangement(this, keptAs, ids);
    bool ownMove = false;
    if (const auto asked = m_ownMoves.constFind(record.id); asked != m_ownMoves.cend())
    {
        const QString moved = ids.value(asked->first);
        const int index = std::min(asked->second, int(order.size()) - 1);
        ownMove = order == movedInOrder(kept.order, moved, index);
        if (order.indexOf(moved) == index || (order != kept.order && kept.order.contains(moved)))
            m_ownMoves.erase(asked);
    }
    setArrangement(containment, ownMove ? BarArrangement{order, kept.places, kept.gaps}
                                        : reorderedArrangement(kept, order, dock ? QString::number(dock->id()) : QString()));
}

void BarCorona::dropWidget(QObject *containment, const QString &plugin, int index)
{
    const QString bar = barId(qobject_cast<Plasma::Containment *>(containment));
    if (!bar.isEmpty() && !plugin.trimmed().isEmpty())
        Q_EMIT widgetDropped(bar, plugin.trimmed(), std::max(0, index));
}

void BarCorona::moveWidget(QObject *containment, QObject *applet, int index)
{
    const QString bar = barId(qobject_cast<Plasma::Containment *>(containment));
    auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (bar.isEmpty() || !widget)
        return;
    const QString key = widget->pluginName() == QLatin1String(DockPlugin) ? QStringLiteral("dock")
                                                                          : m_widgetKeys.value(widget);
    if (key.isEmpty())
        return;
    expectMove(bar, key, index);
    Q_EMIT widgetMoved(bar, key, std::max(0, index));
}

void BarCorona::expectMove(const QString &barId, const QString &key, int index)
{
    m_ownMoves.insert(barId, {key, std::max(0, index)});
}

void BarCorona::removeWidget(QObject *containment, QObject *applet)
{
    const QString bar = barId(qobject_cast<Plasma::Containment *>(containment));
    auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (bar.isEmpty() || !widget || widget->pluginName() == QLatin1String(DockPlugin))
        return;
    const QString key = m_widgetKeys.value(widget);
    if (!key.isEmpty())
        Q_EMIT widgetRemoveRequested(bar, key);
}

bool BarCorona::keepRestoredWidget(const QString &barId, Plasma::Applet *applet, const QString &key)
{
    m_returning.remove(applet);
    if (key.isEmpty())
        return false;
    if (!applet || applet->destroyed())
    {
        // Removed again before the answer came.
        Q_EMIT widgetRemovedByUser(barId, key);
        return false;
    }
    KConfigGroup settings = applet->config();
    settings.writeEntry(WidgetKeyEntry, key);
    rememberWidget(applet, key);
    requireConfigSync();
    return true;
}

QUrl BarCorona::widgetExplorerUrl() const
{
    return QUrl::fromLocalFile(QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("plasma/shells/org.kde.plasma.desktop/contents/explorer/WidgetExplorer.qml")));
}

void BarCorona::setWidgetWindow(const QRect &area)
{
    // Plasma's widget explorer page, as it closes, asks the bar it was
    // opened for to show its settings, as a panel's would; a bar's would
    // leave edit mode. That ask comes just before the window closes, and
    // is dropped.
    if (area.isEmpty())
        m_toggle.stop();
    if (m_widgetWindow == area)
        return;
    m_widgetWindow = area;
    Q_EMIT widgetWindowChanged(area);
}

void BarCorona::trimMenus(Plasma::Applet *applet)
{
    // A bar's widgets are its record's: what Plasma's menus offer that the
    // record would not keep stays out of them: a widget's alternatives (an
    // analog clock for the digital one, a widget the bar's record does not
    // hold, which the bar host would take out again), and Remove on the
    // dock, which goes with its bar. Edit mode stays, as on Plasma's own
    // panels, and Add Widgets opens the bar's widget window (the bar's own
    // page does), to drag widgets onto the bar. Plasma makes these actions
    // after a widget starts and may show them again, so they are hidden as
    // each menu opens.
    const auto trim = [applet]
    {
        if (!applet->isContainment())
            hideAction(applet->internalAction(QStringLiteral("alternatives")));
        if (applet->pluginName() == QLatin1String(DockPlugin))
            hideAction(applet->internalAction(QStringLiteral("remove")));
    };
    trim();
    if (m_trimmed.contains(applet))
        return;
    m_trimmed.insert(applet);
    // A bar's "Enter Edit Mode" is its own configure action, as on Plasma's
    // panels: it enters edit mode (and leaves it), never a settings window.
    if (auto *bar = qobject_cast<Plasma::Containment *>(applet))
        if (QAction *configure = bar->internalAction(QStringLiteral("configure")))
        {
            QObject::disconnect(configure, &QAction::triggered, nullptr, nullptr);
            connect(configure, &QAction::triggered, &m_widgetWatch, [this, bar]
            {
                m_toggling = bar;
                m_toggle.start();
            });
        }
    connect(applet, &Plasma::Applet::contextualActionsAboutToShow, &m_widgetWatch, trim);
    connect(applet, &QObject::destroyed, &m_widgetWatch, [this, applet] { m_trimmed.remove(applet); });
}

void BarCorona::rememberWidget(Plasma::Applet *applet, const QString &key)
{
    if (!m_widgetKeys.contains(applet))
    {
        // The containment tells of a removal from the widget's own destroyed
        // signal, connected before this one: the key is still here then.
        connect(applet, &QObject::destroyed, &m_widgetWatch, [this, applet]
        {
            m_widgetKeys.remove(applet);
            m_removing.remove(applet);
            m_returning.remove(applet);
        });
    }
    m_widgetKeys.insert(applet, key);
}

void BarCorona::watchWidgets(Plasma::Containment *containment)
{
    if (m_watched.contains(containment))
        return;
    m_watched.insert(containment);
    // A widget the user removed and brought back (Plasma's Undo) still has
    // its key, and goes back into the bar's record. A bar's widget window adds
    // a widget straight into the bar (a double click, or Enter): Arch Dock
    // takes it out and adds it to the bar's record instead, at the bar's end,
    // from where the bar then holds it.
    connect(containment, &Plasma::Containment::appletAdded, &m_widgetWatch, [this, containment](Plasma::Applet *applet)
    {
        if (m_creating || m_widgetKeys.contains(applet) || applet->pluginName() == QLatin1String(DockPlugin))
            return;
        if (const QString key = applet->config().readEntry(WidgetKeyEntry, QString()); !key.isEmpty())
        {
            m_returning.insert(applet);
            Q_EMIT widgetRestoredByUser(barId(containment), key, applet);
            return;
        }
        if (m_widgetWindow.isEmpty())
            return;
        const QString plugin = applet->pluginName();
        m_removing.insert(applet);
        QTimer::singleShot(0, applet, [applet] { applet->destroy(); });
        Q_EMIT widgetDropped(barId(containment), plugin, int(containment->applets().size()));
    });
    connect(containment, &QObject::destroyed, &m_widgetWatch, [this, containment] { m_watched.remove(containment); });
    connect(containment, &Plasma::Containment::appletRemoved, &m_widgetWatch, [this, containment](Plasma::Applet *applet)
    {
        const QString key = m_widgetKeys.take(applet);
        if (m_removing.remove(applet) || key.isEmpty())
            return;
        Q_EMIT widgetRemovedByUser(barId(containment), key);
    });
}

void BarCorona::keepForLater(const Plasma::Containment *containment)
{
    if (containment)
        keepBar(this, containment);
}

void BarCorona::removeBar(Plasma::Containment *containment)
{
    if (!containment)
        return;
    m_ownMoves.remove(barId(containment));
    // Its widgets go with it, by no one's own removal.
    const QList<Plasma::Applet *> applets = containment->applets();
    for (Plasma::Applet *applet : applets)
        m_removing.insert(applet);
    // Plasma deletes a containment a moment after it is destroyed, and only
    // then is it gone from the layout: the layout is written once it is.
    connect(containment, &QObject::destroyed, this, [this] { requireConfigSync(); });
    containment->destroy();
}
}
