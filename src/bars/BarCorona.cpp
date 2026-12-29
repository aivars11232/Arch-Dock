// SPDX-License-Identifier: GPL-3.0-or-later
#include "BarCorona.h"

#include <KConfigGroup>
#include <KConfigLoader>
#include <KPackage/PackageLoader>
#include <KPluginMetaData>
#include <LayerShellQt/Window>
#include <Plasma/Applet>
#include <Plasma/Containment>

#include <QAction>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QWindow>

#include <algorithm>

namespace ArchDock::Bars
{
namespace
{
// Where a containment keeps which bar it is.
constexpr const char *BarIdKey = "archDockBar";
// Where a widget keeps the key its bar's record knows it by.
constexpr const char *WidgetKeyEntry = "archDockWidget";
// Set on Plasma's sign for a widget that is installed but cannot be shown.
constexpr const char *FoundEntry = "archDockFound";
// Where the system tray keeps that its icons were once set to grow with the bar.
constexpr const char *TrayGrowsEntry = "archDockTrayGrows";
// The group in a widget's settings that keeps the icons chosen for its buttons.
constexpr const char *OwnIconsGroup = "ArchDockIcons";
constexpr const char *ButtonColoursGroup = "ArchDockColours";
// How a bar's buttons move and the order its tray's symbols were dragged to, as
// its settings name them (its main.xml): kept with a bar taken away as its
// arrangement is.
constexpr const char *KeptSettings[] = {"ButtonHover", "ButtonClick", "ButtonOpening", "ButtonSpeed", "TrayOrder", "HeadsAway"};

// Takes a widget off its bar. For one that is not installed Plasma shows a
// sign, to which its own way of taking a widget off does nothing.
void takeOff(Plasma::Applet *applet)
{
    if (!applet->pluginName().isEmpty())
    {
        applet->destroy();
        return;
    }
    applet->config().parent().deleteGroup();
    applet->deleteLater();
}

bool installedWidget(const QString &plugin)
{
    return KPluginMetaData::findPluginById(QStringLiteral("plasma/applets"), plugin).isValid()
        || KPackage::PackageLoader::self()->loadPackage(QStringLiteral("Plasma/Applet"), plugin).isValid();
}

// A colour as the bar keeps it, "#rrggbb"; nothing for anything else.
QString keptColour(const QString &colour)
{
    static const QRegularExpression named(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    return named.match(colour).hasMatch() ? colour.toLower() : QString();
}
// Where the layout keeps what the bars taken away held, and the widgets taken
// out of bars that stay: a group for each bar by its id, and there the bars'
// ids, the last kept last. In a bar's group its widgets' settings are kept by
// their keys, which are listed there, the last kept last; only a bar taken
// away has its arrangement ("Order") there too.
constexpr const char *KeptBarsGroup = "KeptBars";
constexpr const char *KeptBarsList = "Bars";
constexpr const char *KeptWidgetsList = "Keys";
// How many of them are kept: more than the profiles and the removed panels
// of one user hold, and more widgets than one bar has.
constexpr int KeptBarsLimit = 100;
constexpr int KeptWidgetsLimit = 100;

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

// A list as a bar's settings keep it, its entries joined by ";".
QStringList listFrom(const QString &setting)
{
    return setting.split(QLatin1Char(';'), Qt::SkipEmptyParts);
}

QStringList listSetting(const Plasma::Containment *containment, const QString &name)
{
    KConfigLoader *settings = containment->configScheme();
    const KConfigSkeletonItem *item = settings ? settings->findItemByName(name) : nullptr;
    return item ? listFrom(item->property().toString()) : QStringList{};
}

BarArrangement arrangementOf(const Plasma::Containment *containment)
{
    return {listSetting(containment, QStringLiteral("AppletOrder")),
            listSetting(containment, QStringLiteral("Arrangement")),
            listSetting(containment, QStringLiteral("AppletGaps")),
            listSetting(containment, QStringLiteral("GroupOrder"))};
}

void setArrangement(Plasma::Containment *containment, const BarArrangement &arrangement)
{
    KConfigLoader *settings = containment->configScheme();
    const auto change = [settings](const QString &name, const QStringList &list)
    { return changeSetting(settings, name, list.join(QLatin1Char(';'))); };
    const bool order = change(QStringLiteral("AppletOrder"), arrangement.order);
    const bool places = change(QStringLiteral("Arrangement"), arrangement.places);
    const bool gaps = change(QStringLiteral("AppletGaps"), arrangement.gaps);
    const bool groups = change(QStringLiteral("GroupOrder"), arrangement.groups);
    if (order || places || gaps || groups)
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

// The clock is as high as its panel, but the system tray's icons are small in
// any, and stand in rows in a thick one: on a bar they grow with it too, as the
// tray's own setting has them do. Set once, so that whoever wants them small
// can set that back there. True where it was set now.
bool growTrayIcons(Plasma::Applet *applet)
{
    KConfigGroup settings = applet->config();
    if (applet->pluginName() != QLatin1String("org.kde.plasma.systemtray") || settings.readEntry(TrayGrowsEntry, false))
        return false;
    settings.writeEntry(TrayGrowsEntry, true);
    settings.group(QStringLiteral("General")).writeEntry("scaleIconsToFit", true);
    if (KConfigLoader *scheme = applet->configScheme())
        scheme->load();
    return true;
}

KConfigGroup keptBars(const Plasma::Corona *corona)
{
    return KConfigGroup(corona->config(), QString::fromLatin1(KeptBarsGroup));
}

// The settings a bar's widget had when it, or its bar, was taken away.
KConfigGroup keptWidget(const Plasma::Corona *corona, const QString &bar, const QString &key)
{
    return keptBars(corona).group(bar).group(QStringLiteral("Widgets")).group(key);
}

// The applet ids the widgets kept of a bar had, by their keys: a widget back
// on a bar that stayed takes the place and the room that id has there.
KConfigGroup keptIds(const Plasma::Corona *corona, const QString &bar)
{
    return keptBars(corona).group(bar).group(QStringLiteral("Ids"));
}

// The keyboard shortcuts the widgets kept of a bar had, by their keys: Plasma
// keeps a widget's apart from its settings.
KConfigGroup keptShortcuts(const Plasma::Corona *corona, const QString &bar)
{
    return keptBars(corona).group(bar).group(QStringLiteral("Shortcuts"));
}

// Whether a widget on any bar has this keyboard shortcut.
bool shortcutTaken(const Plasma::Corona *corona, const QKeySequence &shortcut)
{
    const QList<Plasma::Containment *> bars = corona->containments();
    for (const Plasma::Containment *bar : bars)
    {
        const QList<Plasma::Applet *> applets = bar->applets();
        if (std::any_of(applets.cbegin(), applets.cend(), [&shortcut](const Plasma::Applet *applet)
                        { return !applet->destroyed() && applet->globalShortcut() == shortcut; }))
            return true;
    }
    return false;
}

void forgetKeptWidget(const Plasma::Corona *corona, const QString &bar, const QString &key)
{
    KConfigGroup kept = keptBars(corona).group(bar);
    QStringList keys = kept.readEntry(KeptWidgetsList, QStringList());
    if (!keys.removeOne(key))
        return;
    keptWidget(corona, bar, key).deleteGroup();
    keptIds(corona, bar).deleteEntry(key);
    keptShortcuts(corona, bar).deleteEntry(key);
    kept.writeEntry(KeptWidgetsList, keys);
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

// Lets go of how a bar was arranged when it was taken away: it stands, or is
// kept anew. What is kept of widgets taken out of it stays.
void forgetKeptArrangement(const Plasma::Corona *corona, const QString &bar)
{
    KConfigGroup kept = keptBars(corona).group(bar);
    if (kept.hasKey("Order"))
    {
        for (const char *entry : {"Order", "Places", "Gaps", "Groups"})
            kept.deleteEntry(entry);
        for (const char *entry : KeptSettings)
            kept.deleteEntry(entry);
    }
    if (kept.readEntry(KeptWidgetsList, QStringList()).isEmpty())
        forgetKeptBar(corona, bar);
}

// Lists a bar as the last one kept, and lets go of the first ones past the
// limit.
void listKeptBar(const Plasma::Corona *corona, const QString &bar)
{
    KConfigGroup all = keptBars(corona);
    QStringList bars = all.readEntry(KeptBarsList, QStringList());
    bars.removeOne(bar);
    bars.append(bar);
    while (bars.size() > KeptBarsLimit)
        all.group(bars.takeFirst()).deleteGroup();
    all.writeEntry(KeptBarsList, bars);
}

// Keeps what a bar's widget is set to and its keyboard shortcut, in place of
// what was kept of it before; whether there was anything to keep.
bool keepWidget(const Plasma::Corona *corona, const QString &bar, const Plasma::Applet *applet)
{
    const QString key = applet->config().readEntry(WidgetKeyEntry, QString());
    if (bar.isEmpty() || key.isEmpty())
        return false;
    // A widget holding a containment of its own (the system tray) keeps its
    // choices there and names it by its id, which goes with the widget; the
    // next one starts anew, but for its shortcut.
    const bool ownContainment =
        !applet->pluginMetaData().value(QStringLiteral("X-Plasma-ContainmentType")).isEmpty();
    const QString shortcut = applet->globalShortcut().toString(QKeySequence::PortableText);
    forgetKeptWidget(corona, bar, key);
    if (!ownContainment)
    {
        KConfigGroup settings = keptWidget(corona, bar, key);
        applet->config().copyTo(&settings);
    }
    if (!shortcut.isEmpty())
        keptShortcuts(corona, bar).writeEntry(key, shortcut);
    keptIds(corona, bar).writeEntry(key, QString::number(applet->id()));
    KConfigGroup kept = keptBars(corona).group(bar);
    QStringList keys = kept.readEntry(KeptWidgetsList, QStringList());
    while (keys.size() >= KeptWidgetsLimit)
    {
        forgetKeptWidget(corona, bar, keys.constFirst());
        keys.removeFirst();
    }
    keys.append(key);
    kept.writeEntry(KeptWidgetsList, keys);
    listKeptBar(corona, bar);
    return true;
}

// A widget about to go lets go of its keyboard shortcut, for one made in its
// place while it is still there.
void releaseShortcut(Plasma::Applet *applet)
{
    if (!applet->globalShortcut().isEmpty())
        applet->setGlobalShortcut(QKeySequence());
}

// Gives a widget the keyboard shortcut kept under this bar and key, unless a
// widget has it: a bar kept under another id may stand itself, and two cannot
// have the same.
void giveShortcut(const Plasma::Corona *corona, const QString &bar, const QString &key, Plasma::Applet *applet)
{
    const QKeySequence shortcut = QKeySequence::fromString(keptShortcuts(corona, bar).readEntry(key, QString()),
                                                           QKeySequence::PortableText);
    if (!shortcut.isEmpty() && !shortcutTaken(corona, shortcut))
        applet->setGlobalShortcut(shortcut);
}

void keepBar(const Plasma::Corona *corona, const Plasma::Containment *containment)
{
    const QString bar = BarCorona::barId(containment);
    forgetKeptArrangement(corona, bar);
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
        if (!dock && keepWidget(corona, bar, applet))
            widgets = true;
    }
    const BarArrangement arrangement = renamedArrangement(arrangementOf(containment), keys);
    if (!widgets && arrangement.places.isEmpty())
        return;
    KConfigGroup kept = keptBars(corona).group(bar);
    kept.writeEntry("Order", arrangement.order);
    kept.writeEntry("Places", arrangement.places);
    kept.writeEntry("Gaps", arrangement.gaps);
    kept.writeEntry("Groups", arrangement.groups);
    const KConfigLoader *settings = containment->configScheme();
    for (const char *entry : KeptSettings)
        if (const KConfigSkeletonItem *item = settings ? settings->findItemByName(QLatin1String(entry)) : nullptr;
            item && !item->isDefault())
            kept.writeEntry(entry, item->property().toString());
    listKeptBar(corona, bar);
}

// What of its own settings a bar now made again had when it was taken away.
void giveSettings(const Plasma::Corona *corona, const QString &bar, const Plasma::Containment *containment)
{
    const KConfigGroup kept = keptBars(corona).group(bar);
    KConfigLoader *settings = containment->configScheme();
    bool changed = false;
    for (const char *entry : KeptSettings)
        if (kept.hasKey(entry) && changeSetting(settings, QLatin1String(entry), kept.readEntry(entry, QString())))
            changed = true;
    if (changed)
        settings->save();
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
        // One that stands has only widgets taken out of it there.
        if (!all.group(*bar).hasKey("Order"))
            continue;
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
                              kept.readEntry("Gaps", QStringList()), kept.readEntry("Groups", QStringList())};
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
        {
            Q_EMIT screenGeometryChanged(id);
            Q_EMIT availableScreenRectChanged(id);
            Q_EMIT availableScreenRegionChanged(id);
        }
    };
    const auto watch = [this, screensChanged](const QScreen *screen)
    {
        connect(screen, &QScreen::geometryChanged, this, screensChanged);
    };
    for (const QScreen *screen : QGuiApplication::screens())
        watch(screen);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [watch, screensChanged](const QScreen *screen)
    {
        watch(screen);
        screensChanged();
    });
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
        if (!keptAs.isEmpty())
            giveSettings(this, keptAs, found);
    }
    followRecord(found, record, keptAs);
    // What was kept under another bar's id stays: a saved profile may still
    // hold that bar, and an imported copy of the profile holds one with the
    // same widgets' keys under an id of its own.
    forgetKeptArrangement(this, record.id);
    // A new bar is written down at once; later changes are saved by Plasma
    // as they come.
    if (made)
        requireConfigSync();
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
        const auto listed = std::find_if(record.widgets.cbegin(), record.widgets.cend(),
                                         [&key](const BarWidget &widget) { return widget.key == key; });
        const bool known = listed != record.widgets.cend();
        // One that is not installed any more, for which Plasma shows a sign and
        // which has no plugin's name, keeps its settings and its place until it is.
        const bool sign = known && applet->pluginName().isEmpty();
        if (sign && !applet->property(FoundEntry).toBool() && installedWidget(listed->plugin))
        {
            if (keepWidget(this, record.id, applet))
                requireConfigSync();
            m_removing.insert(applet);
            releaseShortcut(applet);
            takeOff(applet);
            continue;
        }
        if (known && (sign || listed->plugin == applet->pluginName()) && !byKey.contains(key))
        {
            byKey.insert(key, applet);
            rememberWidget(applet, key);
            continue;
        }
        // Another profile, or this one again, may list it on this bar later.
        if ((!known && keepWidget(this, record.id, applet)) || applet->pluginName().isEmpty())
            requireConfigSync();
        m_removing.insert(applet);
        releaseShortcut(applet);
        takeOff(applet);
    }

    // In the record's order: Plasma's panels keep theirs the same way, as
    // the applet ids in the containment's AppletOrder setting.
    QStringList order;
    QHash<QString, QString> ids;
    // What a widget now made was kept under: the bar it comes back with, or
    // this bar, which stayed while the widget was away. There it had another
    // applet id, given here with the one it has now.
    const QString keptUnder = keptAs.isEmpty() ? record.id : keptAs;
    QHash<QString, QString> returned;
    // The ids of the ones that were kept nowhere.
    QStringList fresh;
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
                // Plasma writes down no plugin for one that is not installed, and
                // would not make it again.
                if (applet->pluginName().isEmpty())
                {
                    settings.parent().writeEntry("plugin", widget.plugin);
                    // One that is there but that Plasma cannot show is not
                    // tried again at every change.
                    applet->setProperty(FoundEntry, installedWidget(widget.plugin));
                }
                if (keptWidget(this, keptUnder, widget.key).exists())
                {
                    keptWidget(this, keptUnder, widget.key).copyTo(&settings);
                    if (KConfigLoader *scheme = applet->configScheme())
                        scheme->load();
                    // The bar that stands has taken it in already.
                    Q_EMIT widgetSettingsReturned(applet);
                }
                else
                    giveSettings(applet, widget.settings);
                giveShortcut(this, keptUnder, widget.key, applet);
                if (const QString id = keptIds(this, keptUnder).readEntry(widget.key, QString()); !id.isEmpty())
                    returned.insert(id, QString::number(applet->id()));
                else
                    fresh.append(QString::number(applet->id()));
                if (keptUnder == record.id)
                    forgetKeptWidget(this, record.id, widget.key);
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
            if (growTrayIcons(applet))
                requireConfigSync();
        }
    }

    // What was arranged by dragging on the bar agrees with the moves asked
    // for from there; an order changed anywhere else rearranges the bar.
    BarArrangement kept = arrangementOf(containment);
    if (!keptAs.isEmpty())
        kept = keptArrangement(this, keptAs, ids);
    else if (!returned.isEmpty() || !fresh.isEmpty())
        kept = arrangementWithReturned(kept, order, returned, fresh);
    bool ownMove = false;
    if (const auto asked = m_ownMoves.find(record.id); asked != m_ownMoves.end())
    {
        QList<BarMove> moves;
        for (const OwnMove &move : std::as_const(*asked))
            moves.append({ids.value(move.key), std::min(move.index, int(order.size()) - 1)});
        const qsizetype done = movesDone(kept.order, order, moves);
        ownMove = done > 0;
        asked->remove(0, done);
        moves.remove(0, done);
        for (qsizetype k = ownMove ? 0 : moves.size(); k-- > 0;)
            if (const BarMove &move = moves.at(k); order.indexOf(move.name) == move.index
                || (order != kept.order && kept.order.contains(move.name)))
                asked->removeAt(k);
        if (asked->isEmpty())
            m_ownMoves.erase(asked);
    }
    const QString dockId = dock ? QString::number(dock->id()) : QString();
    const BarArrangement followed = ownMove ? BarArrangement{order, kept.places, kept.gaps, kept.groups}
                                            : reorderedArrangement(kept, order, dockId);
    setArrangement(containment, reorderedGroups(followed, record.groups, dockId));
}

void BarCorona::dropWidget(QObject *containment, const QString &plugin, int index)
{
    const QString bar = barId(qobject_cast<Plasma::Containment *>(containment));
    if (!bar.isEmpty() && !plugin.trimmed().isEmpty())
        Q_EMIT widgetDropped(bar, plugin.trimmed(), std::max(0, index));
}

void BarCorona::moveWidget(QObject *containment, QObject *applet, int index, const QString &placesBefore,
                           const QString &gapsBefore, const QString &awayBefore)
{
    const auto *holder = qobject_cast<Plasma::Containment *>(containment);
    const QString bar = barId(holder);
    auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (bar.isEmpty() || !widget)
        return;
    const QString key = widget->pluginName() == QLatin1String(DockPlugin) ? QStringLiteral("dock")
                                                                          : m_widgetKeys.value(widget);
    if (key.isEmpty())
        return;
    const BarArrangement dragged = arrangementOf(holder);
    m_ownMoves[bar].append({key, std::max(0, index),
                            {dragged.order, listFrom(placesBefore), listFrom(gapsBefore), dragged.groups}, dragged,
                            awayBefore});
    Q_EMIT widgetMoved(bar, key, std::max(0, index));
}

void BarCorona::expectMove(const QString &barId, const QString &key, int index)
{
    m_ownMoves[barId].append({key, std::max(0, index)});
}

void BarCorona::takeBackMove(const QString &bar, const QString &key, int index)
{
    QList<OwnMove> asked = m_ownMoves.value(bar);
    const auto refused = std::find_if(asked.cbegin(), asked.cend(),
                                      [&](const OwnMove &move) { return move.key == key && move.index == index; });
    if (refused == asked.cend())
        return;
    const OwnMove move = *refused;
    asked.erase(refused);
    if (asked.isEmpty())
        m_ownMoves.remove(bar);
    else
        m_ownMoves.insert(bar, asked);
    const QList<Plasma::Containment *> bars = barContainments();
    for (Plasma::Containment *containment : bars)
    {
        if (barId(containment) != bar)
            continue;
        const BarArrangement now = arrangementOf(containment), without = arrangementWithoutMove(now, move.before, move.dragged);
        if (without.places != now.places)
            changeSetting(containment->configScheme(), QStringLiteral("HeadsAway"), move.awayBefore);
        setArrangement(containment, without);
    }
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

QVariantMap BarCorona::ownIcons(QObject *applet) const
{
    QVariantMap icons;
    const auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (!widget)
        return icons;
    const KConfigGroup kept = widget->config().group(QString::fromLatin1(OwnIconsGroup));
    const QStringList buttons = kept.keyList();
    for (const QString &button : buttons)
        if (const QString icon = kept.readEntry(button, QString()); !icon.isEmpty()
            && (!icon.startsWith(QLatin1Char('/')) || QFileInfo::exists(icon)))
            icons.insert(button, icon);
    return icons;
}

void BarCorona::setOwnIcon(QObject *applet, const QString &button, const QString &icon)
{
    const auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (!widget || button.isEmpty())
        return;
    KConfigGroup kept = widget->config().group(QString::fromLatin1(OwnIconsGroup));
    if (icon.isEmpty())
        kept.deleteEntry(button);
    else
        kept.writeEntry(button, icon);
    requireConfigSync();
}

QVariantMap BarCorona::buttonColours(QObject *applet) const
{
    QVariantMap colours;
    const auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (!widget)
        return colours;
    const KConfigGroup kept = widget->config().group(QString::fromLatin1(ButtonColoursGroup));
    const QStringList keys = kept.keyList();
    for (const QString &key : keys)
    {
        const QStringList chosen = kept.readEntry(key, QStringList());
        const QString button = keptColour(chosen.value(0)), symbol = keptColour(chosen.value(1));
        if (!button.isEmpty() || !symbol.isEmpty())
            colours.insert(key, QVariantMap{{QStringLiteral("button"), button}, {QStringLiteral("symbol"), symbol}});
    }
    return colours;
}

void BarCorona::setButtonColours(QObject *applet, const QString &key, const QString &button, const QString &symbol)
{
    const auto *widget = qobject_cast<Plasma::Applet *>(applet);
    if (!widget || key.isEmpty())
        return;
    KConfigGroup kept = widget->config().group(QString::fromLatin1(ButtonColoursGroup));
    const QStringList chosen{keptColour(button), keptColour(symbol)};
    if (chosen.first().isEmpty() && chosen.last().isEmpty())
        kept.deleteEntry(key);
    else
        kept.writeEntry(key, chosen);
    requireConfigSync();
}

QUrl BarCorona::widgetExplorerUrl() const
{
    return QUrl::fromLocalFile(QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("plasma/shells/org.kde.plasma.desktop/contents/explorer/WidgetExplorer.qml")));
}

void BarCorona::putOnBarScreen(QObject *widgetWindow, QObject *barWindow)
{
    auto *window = qobject_cast<QWindow *>(widgetWindow);
    const auto *bar = qobject_cast<QWindow *>(barWindow);
    if (!window || !bar || !bar->screen())
        return;
    window->setScreen(bar->screen());
    LayerShellQt::Window::get(window)->setScreen(bar->screen());
}

void BarCorona::setWidgetWindow(QObject *containment, const QRect &area)
{
    // Plasma's widget explorer page, as it closes, asks the bar it was
    // opened for to show its settings, as a panel's would; a bar's would
    // leave edit mode. That ask comes just before the window closes, and
    // is dropped.
    if (area.isEmpty())
        m_toggle.stop();
    // One bar's window closing says nothing of another bar's.
    if (area.isEmpty() && m_widgetWindowBar && m_widgetWindowBar != containment)
        return;
    m_widgetWindowBar = area.isEmpty() ? nullptr : containment;
    if (m_widgetWindow == area)
        return;
    m_widgetWindow = area;
    Q_EMIT widgetWindowChanged(area);
}

bool BarCorona::widgetWindowIsFor(const QString &barId) const
{
    const auto *bar = qobject_cast<const Plasma::Containment *>(m_widgetWindowBar.data());
    return bar && !m_widgetWindow.isEmpty() && this->barId(bar) == barId;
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
        // Removed with Plasma's own menu, a widget still has its settings
        // here, and no more once it is out of the bar. What is kept stays when
        // Undo brings the widget back: it may have a new key in the bar's
        // record then, and a profile may list the one it had. Until Undo is no
        // longer offered the widget is still there: its shortcut goes at once,
        // for one made from what is kept, and Undo gives it back. Once: a
        // widget brought back is remembered anew.
        connect(applet, &Plasma::Applet::destroyedChanged, &m_widgetWatch, [this, applet](bool destroyed)
        {
            if (!destroyed || m_removing.contains(applet) || !keepWidget(this, barId(applet->containment()), applet))
                return;
            releaseShortcut(applet);
            requireConfigSync();
        }, Qt::SingleShotConnection);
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
            giveShortcut(this, barId(containment), key, applet);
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
    if (!containment)
        return;
    keepBar(this, containment);
    // It still stands while a bar brought back in its place is made.
    const QList<Plasma::Applet *> applets = containment->applets();
    for (Plasma::Applet *applet : applets)
        releaseShortcut(applet);
}

void BarCorona::removeBar(Plasma::Containment *containment)
{
    if (!containment)
        return;
    m_ownMoves.remove(barId(containment));
    // Its widget window goes with it, which no longer says so itself.
    if (m_widgetWindowBar == containment)
        setWidgetWindow(containment, {});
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
