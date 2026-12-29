// PanelWindow: screens and presentation. Which screen each panel is on (kept
// across screen changes by stable screen ids), whether a panel is shown, and
// the presentation state and interaction guards the applets report, which
// decide when a panel may conceal itself.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"

#include "../PanelVisibility.h"
#include "../ScreenIdentity.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDebug>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QTimer>

#include <array>
#include <cmath>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::fitUtilityWindow;

namespace
{
QString screenResolutionReasonName(ArchDock::ScreenResolutionReason reason)
{
    switch (reason)
    {
    case ArchDock::ScreenResolutionReason::NoScreens:
        return QStringLiteral("no-screens");
    case ArchDock::ScreenResolutionReason::StableIdMatch:
        return QStringLiteral("stable-id-match");
    case ArchDock::ScreenResolutionReason::StoredIndexFallback:
        return QStringLiteral("stored-index-fallback");
    case ArchDock::ScreenResolutionReason::BoundedIndexFallback:
        return QStringLiteral("bounded-index-fallback");
    }
    return QStringLiteral("unknown");
}

// The monitors seen so far (ArchDock::MonitorsSeen), kept in the settings.
QString monitorsSeenKey() { return QStringLiteral("screens/seen"); }

ArchDock::MonitorsSeen monitorsSeen()
{
    const QJsonObject kept = QJsonDocument::fromJson(QSettings{}.value(monitorsSeenKey()).toByteArray()).object();
    ArchDock::MonitorsSeen seen;
    const QJsonObject kinds = kept.value(QStringLiteral("kinds")).toObject();
    for (auto kind = kinds.begin(); kind != kinds.end(); ++kind)
        seen.kinds.insert(kind.key(), kind.value().toString());
    for (const QJsonValue &kind : kept.value(QStringLiteral("twins")).toArray())
        seen.twins.append(kind.toString());
    return seen;
}

void keepMonitorsSeen(const ArchDock::MonitorsSeen &seen)
{
    if (seen == monitorsSeen())
        return;
    QJsonObject kinds;
    for (auto kind = seen.kinds.begin(); kind != seen.kinds.end(); ++kind)
        kinds.insert(kind.key(), kind.value());
    QSettings{}.setValue(monitorsSeenKey(), QJsonDocument(QJsonObject{
        {QStringLiteral("kinds"), kinds},
        {QStringLiteral("twins"), QJsonArray::fromStringList(seen.twins)}}).toJson(QJsonDocument::Compact));
}
}

QScreen *PanelWindow::screenForPanel(const QString &panelId) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return nullptr;
    }

    QStringList screenIds;
    screenIds.reserve(screens.size());
    for (const QScreen *screen : screens)
    {
        screenIds.append(ArchDock::persistentScreenId(screen));
    }

    const int requestedScreen = m_panelRegistry.panelValue(panelId, QStringLiteral("screen")).toInt();
    const QString requestedScreenId = m_panelRegistry.panelValue(
        panelId,
        QStringLiteral("screenId")).toString();
    return screens.at(ArchDock::resolvedScreenIndex(screenIds, requestedScreenId, requestedScreen));
}

QString PanelWindow::screenIdForIndex(int screenIndex) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return {};
    }
    return ArchDock::persistentScreenId(screens.at(qBound(0, screenIndex, screens.size() - 1)));
}

int PanelWindow::plasmaScreenNumber(int screenIndex) const
{
    return plasmaScreenNumber(screenIndex,
                              ArchDock::PlasmaPanelAdapter(
                                  [this](const QString &script)
                                  {
                                      return evaluatePlasmaScriptResultOptional(script);
                                  }));
}

int PanelWindow::plasmaScreenNumber(int screenIndex, const ArchDock::PlasmaPanelAdapter &adapter) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    // The only screen is the first in both.
    if (screens.size() < 2 || screenIndex < 0 || screenIndex >= screens.size())
    {
        return screenIndex;
    }
    return adapter.screenShowing(screens.at(screenIndex)->geometry()).value_or(screenIndex);
}

int PanelWindow::screenIndexFromPlasma(int plasmaScreen) const
{
    const int count = static_cast<int>(QGuiApplication::screens().size());
    if (count > 1)
    {
        for (int index = 0; index < count; ++index)
        {
            if (plasmaScreenNumber(index) == plasmaScreen)
            {
                return index;
            }
        }
    }
    return plasmaScreen;
}

ArchDock::NativePanelPlacement PanelWindow::onPlasmasScreen(
    ArchDock::NativePanelPlacement placement, const ArchDock::PlasmaPanelAdapter &adapter) const
{
    placement.screen.fallbackIndex = plasmaScreenNumber(placement.screen.fallbackIndex, adapter);
    return placement;
}

QVariantList PanelWindow::availableScreens() const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    QVariantList entries;
    entries.reserve(screens.size());
    for (int index = 0; index < screens.size(); ++index)
    {
        const QScreen *screen = screens.at(index);
        const QString outputName = screen->name().trimmed();
        const QString manufacturer = screen->manufacturer().trimmed();
        const QString model = screen->model().trimmed();
        const QString deviceName = (manufacturer + QLatin1Char(' ') + model).trimmed();
        const QString label = outputName.isEmpty()
            ? tr("Display %1").arg(index + 1)
            : deviceName.isEmpty() || deviceName == outputName
                ? outputName
                : tr("%1 (%2)").arg(outputName, deviceName);
        entries.append(QVariant::fromValue(QVariantMap{
            {QStringLiteral("index"), index},
            {QStringLiteral("id"), ArchDock::persistentScreenId(screen)},
            {QStringLiteral("label"), label}}));
    }
    return entries;
}

int PanelWindow::screenIndexForPanel(const QString &panelId) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return -1;
    }

    QStringList screenIds;
    screenIds.reserve(screens.size());
    for (const QScreen *screen : screens)
    {
        screenIds.append(ArchDock::persistentScreenId(screen));
    }
    return ArchDock::resolvedScreenIndex(
        screenIds,
        m_panelRegistry.panelValue(panelId, QStringLiteral("screenId")).toString(),
        m_panelRegistry.panelValue(panelId, QStringLiteral("screen")).toInt());
}

void PanelWindow::setPanelScreen(const QString &panelId, int screenIndex)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return;
    if (profileBusy()) return;

    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return;
    }

    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return;
    }

    const int boundedIndex = qBound(0, screenIndex, screens.size() - 1);
    const QVariantMap values{
        {QStringLiteral("screen"), boundedIndex},
        {QStringLiteral("screenId"), ArchDock::persistentScreenId(screens.at(boundedIndex))},
    };
    if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
        QStringLiteral("free"))
    {
        m_panelRegistry.updatePanel(panelId, values);
        return;
    }

    const QVariantMap result = applyNativePanelPlacementDraft(
        panelId,
        {{QStringLiteral("screen"), boundedIndex}});
    if (!result.value(QStringLiteral("success")).toBool())
    {
        qWarning() << "Native Plasma panel screen transaction failed for" << panelId
                   << "status" << result.value(QStringLiteral("status")).toString()
                   << "error" << result.value(QStringLiteral("errorCode")).toString();
    }
}

bool PanelWindow::setPanelVisible(const QString &panelId, bool visible)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy()) return false;

    if (!m_panelRegistry.panelIds().contains(panelId) ||
        m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
            QStringLiteral("free"))
    {
        return false;
    }
    if (const auto refusal = plasmasPanelRefusal(
            panelId, m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString(),
            screenIndexForPanel(panelId), visible))
    {
        qWarning().noquote() << "Panel" << panelId << "stays switched off:" << *refusal;
        return false;
    }

    return synchronizeNativePanelVisibility(
        panelId,
        visible,
        true,
        std::nullopt,
        {{QStringLiteral("visible"), visible}});
}

void PanelWindow::setPanelVisibilityMode(const QString &panelId, const QString &visibilityMode)
{
    if (ArchDock::Updates::UpdateHold::held())
        return;
    const QVariantMap result = applyNativePanelVisibilityMode(panelId, visibilityMode);
    if (!result.value(QStringLiteral("success")).toBool() ||
        panelId != QStringLiteral("bottom"))
    {
        return;
    }

    const bool autoHide = m_panelRegistry.panelValue(
        panelId,
        QStringLiteral("visibilityMode")).toString() == QStringLiteral("auto-hide");
    if (m_settings.autoHide() != autoHide)
    {
        m_settings.setAutoHide(autoHide);
    }
}

bool PanelWindow::reportPanelInteractionGuards(const QString &panelId,
                                              const QVariantMap &guards)
{
    if (!runtimePanelDefinition(panelId) || reportedByPanelCopy(panelId, guards))
    {
        return false;
    }

    // A widget put back for one Plasma deleted is heard from.
    if (const auto edit = m_plasmaPanelEdits.find(panelId); edit != m_plasmaPanelEdits.end())
    {
        edit->widgetAwaited = 0;
    }

    ArchDock::PanelVisibilityLocks locks;
    locks.pointerInside = guards.value(QStringLiteral("pointerInside")).toBool();
    locks.revealZoneActive =
        guards.value(QStringLiteral("revealZoneActive")).toBool();
    locks.popupOpen = guards.value(QStringLiteral("popupOpen")).toBool();
    locks.dragActive = guards.value(QStringLiteral("dragActive")).toBool();
    locks.keyboardFocus = guards.value(QStringLiteral("keyboardFocus")).toBool();
    locks.editMode = guards.value(QStringLiteral("editMode")).toBool();

    const auto existing = m_panelInteractionGuards.constFind(panelId);
    if (existing != m_panelInteractionGuards.cend() && *existing == locks)
    {
        return true;
    }
    m_panelInteractionGuards.insert(panelId, locks);
    notePlasmaPanelEditing(panelId, locks.editMode);
    // A guard that has just been raised or cleared can change whether the host
    // should be showing the panel, so the change is announced rather than
    // waiting for the next unrelated one, and a panel left alone (nothing held
    // any more) is decided again as a change of the windows decides it, after
    // a short pause and outside this call. That panel only: reporting a guard
    // never starts a recovery sweep.
    ++m_visibilityRevision;
    emit visibilityRevisionChanged();
    if (locks == ArchDock::PanelVisibilityLocks{})
    {
        panelLeftAlone(panelId);
    }
    return true;
}

void PanelWindow::putBackLostWidget(const QString &panelId)
{
    // Plasma's edit mode may still be open: the panel stays left to Plasma
    // until the new widget reports whether it is, and holds meanwhile only
    // the edit mode of what the old widget held. The wait begins before the
    // widget is put in, as its first report can come while Plasma puts it
    // in (inside a recovery pass, other calls are answered meanwhile).
    quint64 awaited = 0;
    if (const auto edit = m_plasmaPanelEdits.find(panelId);
        edit != m_plasmaPanelEdits.end() && !edit->ended)
    {
        awaited = ++m_widgetPutBacks;
        edit->widgetAwaited = awaited;
        ArchDock::PanelVisibilityLocks editing;
        editing.editMode = true;
        if (m_panelInteractionGuards.value(panelId) != editing)
        {
            m_panelInteractionGuards.insert(panelId, editing);
            ++m_visibilityRevision;
            emit visibilityRevisionChanged();
        }
    }
    else
    {
        // Nothing to wait for: what the old widget reported goes before
        // the new one can report.
        endLostWidgetReport(panelId);
    }
    // Put back at once, as the last recovery pass would put it back.
    const bool putBack = attachVerifiedNativeDockApplet(
        panelId, nativePanelId(panelId),
        m_panelRegistry.panelValue(panelId, QStringLiteral("type")).toString());
    const auto edit = m_plasmaPanelEdits.find(panelId);
    if (!putBack)
    {
        if (edit != m_plasmaPanelEdits.end())
        {
            // The recovery passes leave the panel alone until its editing
            // is taken: one asked for then puts the widget back.
            edit->widgetLost = true;
            edit->widgetAwaited = 0;
        }
        endLostWidgetReport(panelId);
        return;
    }
    if (awaited == 0 || edit == m_plasmaPanelEdits.end() || edit->widgetAwaited != awaited)
    {
        // Nothing waited for, or the new widget has reported already.
        return;
    }
    // A new widget that does not report in time ends the editing as one
    // that could not be put back does.
    constexpr int widgetReportWaitMs = 10000;
    QTimer::singleShot(widgetReportWaitMs, this, [this, panelId, awaited]
    {
        const auto waited = m_plasmaPanelEdits.find(panelId);
        if (waited != m_plasmaPanelEdits.end() && waited->widgetAwaited == awaited)
        {
            waited->widgetAwaited = 0;
            endLostWidgetReport(panelId);
        }
    });
}

void PanelWindow::endLostWidgetReport(const QString &panelId)
{
    // An editing in Plasma it reported is over as far as Arch Dock can
    // know: what it changed is taken (the widget put back reports any
    // editing still open as a new one).
    notePlasmaPanelEditing(panelId, false);
    // What it held holds nothing any more, as when a report clears it.
    if (m_panelInteractionGuards.remove(panelId))
    {
        ++m_visibilityRevision;
        emit visibilityRevisionChanged();
        panelLeftAlone(panelId);
    }
}

bool PanelWindow::panelReportsGuards(const QString &panelId) const
{
    const auto definition = runtimePanelDefinition(panelId);
    return definition && (definition->host.kind != ArchDock::PanelHostKind::NativeEdge
        || definition->visibility.visible
        || (definition->host.edgeHost != QLatin1String("bar") && definition->host.nativePanelId >= 0));
}

void PanelWindow::forgetPanelInteraction(const QString &panelId)
{
    // Nor can it end an editing in Plasma: nothing of that is taken. What a
    // panel listed after it waited for it with is taken now.
    if (m_plasmaPanelEdits.remove(panelId))
    {
        resumePlasmaPanelEdits();
    }
    if (!m_panelInteractionGuards.remove(panelId))
    {
        return;
    }
    // Announced as a cleared report is.
    ++m_visibilityRevision;
    emit visibilityRevisionChanged();
}

bool PanelWindow::reportFreePanelArea(const QString &panelId, double x, double y,
                                      double width, double height, double room)
{
    if (!m_panelRegistry.panelIds().contains(panelId) ||
        m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() != QStringLiteral("free"))
    {
        return false;
    }
    // Without a size: no screen shows the panel, and nothing keeps clear of it.
    if (width == 0 && height == 0)
    {
        m_freePanelAreas.remove(panelId);
        return true;
    }
    const auto sane = [](double value, double limit) { return std::isfinite(value) && std::abs(value) <= limit; };
    if (!sane(x, 1000000) || !sane(y, 1000000) || !sane(width, 100000) || !sane(height, 100000) ||
        width <= 0 || height <= 0 || !sane(room, 10000) || room < 0)
    {
        return false;
    }
    // Seen on another screen than the one it is recorded on, as when another
    // was made the main one: looked for there.
    const QPoint middle(qRound(x + width / 2), qRound(y + height / 2));
    const QVariantMap before = m_freePanelAreas.value(panelId);
    const QScreen *screen = QGuiApplication::screenAt(middle);
    if (screen && screen != screenForPanel(panelId) &&
        (before.value(QStringLiteral("x")) != x || before.value(QStringLiteral("y")) != y))
    {
        QTimer::singleShot(0, this, [this, panelId]
        {
            if (!freePanelInHand(panelId) && !profileBusy() && !ArchDock::Updates::UpdateHold::held())
                followFreePanel(panelId);
        });
    }
    m_freePanelAreas.insert(panelId, {{QStringLiteral("panelId"), panelId},
                                      {QStringLiteral("x"), x},
                                      {QStringLiteral("y"), y},
                                      {QStringLiteral("width"), width},
                                      {QStringLiteral("height"), height},
                                      {QStringLiteral("room"), room}});
    if (m_placesOutOfSight.remove(panelId))
        savePlaceOfNewFreePanel(panelId);
    return true;
}

bool PanelWindow::reportPanelSeenRoom(const QString &panelId, double factor)
{
    if (!m_panelRegistry.panelIds().contains(panelId) ||
        m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() != QStringLiteral("free") ||
        !std::isfinite(factor) || factor < 0.05 || factor > 1.5)
    {
        return false;
    }
    m_panelSeenRoom.insert(panelId, factor);
    return true;
}

double PanelWindow::seenRoomFactor(const ArchDock::PanelDefinition &definition) const
{
    // Only a free panel drawn in 3D is seen tilted; any other is drawn at
    // its own size.
    if (definition.host.kind != ArchDock::PanelHostKind::FreeDesktop ||
        m_panelRegistry.resolvePanelCapabilities(definition).renderer.effectiveTier != ArchDock::RendererTier::True3D)
    {
        return 1.0;
    }
    return m_panelSeenRoom.value(definition.identity.id, 1.0);
}

double PanelWindow::predictedSeenRoom(const ArchDock::PanelDefinition &candidate,
                                      const ArchDock::PanelDefinition *measured) const
{
    // A 3D panel's platform does not grow quite in step with its radius
    // (2-3 % between sizes, measured), so what another size will leave its
    // icons is taken a little short.
    const double seen = seenRoomFactor(candidate);
    const bool same = measured && measured->layout.radius == candidate.layout.radius
        && measured->iconStyle.size == candidate.iconStyle.size
        && measured->layout.pathType == candidate.layout.pathType
        && measured->surface.parameters3D.value(QStringLiteral("scaleX")) == candidate.surface.parameters3D.value(QStringLiteral("scaleX"))
        && measured->surface.parameters3D.value(QStringLiteral("scaleY")) == candidate.surface.parameters3D.value(QStringLiteral("scaleY"));
    return m_panelSeenRoom.contains(candidate.identity.id) && seen < 1.0 && !same ? seen * 0.97 : seen;
}

QVariantList PanelWindow::freePanelAreas(const QString &exceptPanelId) const
{
    QVariantList areas;
    for (auto it = m_freePanelAreas.cbegin(); it != m_freePanelAreas.cend(); ++it)
    {
        // Only free panels that are still there.
        if (it.key() == exceptPanelId || !m_panelRegistry.panelIds().contains(it.key()) ||
            m_panelRegistry.panelValue(it.key(), QStringLiteral("edge")).toString() != QStringLiteral("free"))
        {
            continue;
        }
        areas.append(it.value());
    }
    return areas;
}

qulonglong PanelWindow::coverRevision() const
{
    return m_coverRevision;
}

bool PanelWindow::panelAreaCovered(const QVariantMap &area, bool underWindows) const
{
    bool numbers = true;
    const auto number = [&area, &numbers](const QString &key)
    {
        bool ok = false;
        const double value = area.value(key).toDouble(&ok);
        numbers = numbers && ok && std::isfinite(value) && std::abs(value) <= 1000000;
        return value;
    };
    const double x = number(QStringLiteral("x"));
    const double y = number(QStringLiteral("y"));
    const double width = number(QStringLiteral("width"));
    const double height = number(QStringLiteral("height"));
    return numbers && (m_sessionLocked || (!m_showingDesktop
        && windowsCoverArea(m_windowModel.windows(), QRectF(x, y, width, height), underWindows,
                            m_windowWatcher.shownNativePanels())));
}

void PanelWindow::kwinShowingDesktopChanged(bool showing)
{
    setShowingDesktop(showing);
}

void PanelWindow::askShowingDesktop()
{
    QDBusMessage ask = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    ask << QStringLiteral("org.kde.KWin") << QStringLiteral("showingDesktop");
    auto *answer = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(ask), this);
    connect(answer, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        const QDBusPendingReply<QDBusVariant> reply = *call;
        if (reply.isValid())
            setShowingDesktop(reply.value().variant().toBool());
        call->deleteLater();
    });
}

void PanelWindow::sessionLockedChanged(bool locked)
{
    if (m_sessionLocked == locked)
    {
        return;
    }
    m_sessionLocked = locked;
    scheduleCoverCheck();
}

void PanelWindow::askSessionLocked()
{
    QDBusMessage ask = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.ScreenSaver"),
        QStringLiteral("/ScreenSaver"), QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("GetActive"));
    // Only who locks the screen now: nothing is started for the answer.
    ask.setAutoStartService(false);
    auto *answer = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(ask), this);
    connect(answer, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        const QDBusPendingReply<bool> reply = *call;
        if (reply.isValid())
            sessionLockedChanged(reply.value());
        call->deleteLater();
    });
}

void PanelWindow::setShowingDesktop(bool showing)
{
    if (m_showingDesktop == showing)
    {
        return;
    }
    m_showingDesktop = showing;
    scheduleCoverCheck();
    scheduleBarWindowsUpdate();
}

void PanelWindow::scheduleCoverCheck()
{
    // 200 ms after a change, and at most that often while windows keep
    // changing (one being dragged); the last change is always included.
    if (!m_coverTimer.isActive())
    {
        m_coverTimer.start();
    }
}

void PanelWindow::checkCover()
{
    // Plasma's own panels as shown are part of what may cover a free panel.
    size_t panels = 0;
    for (const QRect &panel : m_windowWatcher.shownNativePanels())
    {
        panels = qHashMulti(panels, panel.x(), panel.y(), panel.width(), panel.height());
    }
    const size_t signature = qHashMulti(windowCoverSignature(m_windowModel.windows()), m_showingDesktop,
                                         m_sessionLocked, panels);
    if (signature == m_coverSignature)
    {
        return;
    }
    m_coverSignature = signature;
    ++m_coverRevision;
    emit coverRevisionChanged();

    announceRevisions({{QStringLiteral("coverRevision"), m_coverRevision}});
}

QVariantMap PanelWindow::panelInteractionGuards(const QString &panelId) const
{
    const ArchDock::PanelVisibilityLocks locks =
        m_panelInteractionGuards.value(panelId);
    return {
        {QStringLiteral("pointerInside"), locks.pointerInside},
        {QStringLiteral("revealZoneActive"), locks.revealZoneActive},
        {QStringLiteral("popupOpen"), locks.popupOpen},
        {QStringLiteral("dragActive"), locks.dragActive},
        {QStringLiteral("keyboardFocus"), locks.keyboardFocus},
        {QStringLiteral("editMode"), locks.editMode},
    };
}

bool PanelWindow::reportPanelPresentationState(const QString &panelId,
                                              const QVariantMap &state)
{
    if (!m_panelRegistry.panelIds().contains(panelId) || reportedByPanelCopy(panelId, state))
    {
        return false;
    }

    static const QSet<QString> surfaceStates{
        QStringLiteral("open"), QStringLiteral("collapsed")};
    static const QSet<QString> transitionStates{
        QStringLiteral("idle"), QStringLiteral("opening"), QStringLiteral("closing")};
    static const QSet<QString> hostPhases{
        QStringLiteral("revealed"), QStringLiteral("concealing"),
        QStringLiteral("concealed"), QStringLiteral("revealing")};

    const QString surfaceState = state.value(
        QStringLiteral("surfaceState")).toString().trimmed().toLower();
    const QString transitionState = state.value(
        QStringLiteral("transitionState"),
        QStringLiteral("idle")).toString().trimmed().toLower();
    const QString hostPhase = state.value(
        QStringLiteral("hostPhase"),
        QStringLiteral("revealed")).toString().trimmed().toLower();
    if (!surfaceStates.contains(surfaceState) ||
        !transitionStates.contains(transitionState) ||
        !hostPhases.contains(hostPhase))
    {
        return false;
    }

    const QVariantMap normalized{
        {QStringLiteral("reported"), true},
        {QStringLiteral("surfaceState"), surfaceState},
        {QStringLiteral("transitionState"), transitionState},
        {QStringLiteral("hostPhase"), hostPhase},
    };
    const auto existing = m_panelPresentationStates.constFind(panelId);
    if (existing != m_panelPresentationStates.cend() && *existing == normalized)
    {
        return true;
    }
    m_panelPresentationStates.insert(panelId, normalized);
    updateContentDemand();
    return true;
}

QVariantMap PanelWindow::panelPresentationState(const QString &panelId) const
{
    const auto existing = m_panelPresentationStates.constFind(panelId);
    if (existing != m_panelPresentationStates.cend())
    {
        return *existing;
    }
    return {
        {QStringLiteral("reported"), false},
        {QStringLiteral("surfaceState"), QString{}},
        {QStringLiteral("transitionState"), QString{}},
        {QStringLiteral("hostPhase"), QString{}},
    };
}

bool PanelWindow::requestPanelPresentation(const QString &panelId,
                                          const QString &request)
{
    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return false;
    }
    const QString normalized = request.trimmed().toLower();
    if (normalized != QStringLiteral("open") &&
        normalized != QStringLiteral("collapse"))
    {
        return false;
    }

    m_pendingPresentationRequests.insert(panelId, normalized);
    ++m_presentationRequestRevision;
    emit presentationRequestRevisionChanged();

    announceRevisions({{QStringLiteral("presentationRequestRevision"), m_presentationRequestRevision}});
    return true;
}

QVariantMap PanelWindow::takePanelPresentationRequest(const QString &panelId, int appletId)
{
    // Panel Studio's request is for the panel, not for a copy of it.
    if (reportedByPanelCopy(panelId, {{QStringLiteral("appletId"), appletId}}))
        return {{QStringLiteral("pending"), false}};
    const QString request = m_pendingPresentationRequests.take(panelId);
    return {
        {QStringLiteral("pending"), !request.isEmpty()},
        {QStringLiteral("request"), request},
    };
}

bool PanelWindow::shouldConcealPanel(const QString &panelId) const
{
    const std::optional<ArchDock::PanelVisibilityMode> mode =
        ArchDock::normalizedPanelVisibilityMode(
            m_panelRegistry.panelValue(
                panelId, QStringLiteral("visibilityMode")).toString());
    if (!mode.has_value())
    {
        return false;
    }
    return nativePanelVisibilityDecision(
               panelId,
               *mode,
               m_panelRegistry.panelValue(
                   panelId, QStringLiteral("visible")).toBool()) ==
        ArchDock::PanelVisibilityDecision::Conceal;
}

QHash<QString, QString> PanelWindow::monitorsMoved(const QStringList &named)
{
    return ArchDock::monitorsMoved(monitorsSeen(), ArchDock::monitorsPresent(QGuiApplication::screens()), named);
}

// The monitors have been the same for a while: each panel belongs where it is.
void PanelWindow::settleMonitors()
{
    keepMonitorsSeen(ArchDock::withMonitorsSeen(monitorsSeen(), ArchDock::monitorsPresent(QGuiApplication::screens())));
}

void PanelWindow::synchronizeScreenAssignments()
{
    if (profileBusy()) return;

    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return;
    }

    QStringList screenIds;
    screenIds.reserve(screens.size());
    for (const QScreen *screen : screens)
    {
        screenIds.append(ArchDock::persistentScreenId(screen));
    }
    const QList<ArchDock::Monitor> monitors = ArchDock::monitorsPresent(screens);
    ArchDock::MonitorsSeen seen = monitorsSeen();
    QStringList there;
    for (const ArchDock::Monitor &monitor : monitors)
        there.append(monitor.id + QLatin1Char('\n') + monitor.kind);
    if (there != m_monitorsThere)
    {
        m_monitorsThere = there;
        m_monitorsSettledTimer.start();
    }

    const auto isOnTrial = [this](const QString &panelId)
    { return m_presetAudition && m_presetAudition->previewDefinition(panelId); };
    QStringList named, stay;
    ArchDock::MonitorsSeen movable = seen;
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        named.append(m_panelRegistry.panelValue(panelId, QStringLiteral("screenId")).toString());
        // (A panel a preset is tried on stays: a change would end the trial.)
        if (isOnTrial(panelId))
            movable.kinds.remove(named.last());
    }
    const QHash<QString, QString> moved = ArchDock::monitorsMoved(movable, monitors, named);
    for (const QString &id : std::as_const(named))
        if (!moved.contains(id))
            stay.append(id);
    // What stood where a panel stays is kept while its own monitor may still
    // come: those at a docking station come one after another.
    keepMonitorsSeen(ArchDock::withMonitorsSeen(seen, monitors, ArchDock::withAnotherMonitor(seen, monitors, stay)));

    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        const bool onTrial = isOnTrial(panelId);
        const int storedIndex = m_panelRegistry.panelValue(panelId, QStringLiteral("screen")).toInt();
        QString storedId = m_panelRegistry.panelValue(panelId, QStringLiteral("screenId")).toString();
        // Its monitor is at another connector now: the panel is that one's still.
        const QString sameMonitor = moved.value(storedId);
        if (!sameMonitor.isEmpty())
        {
            storedId = sameMonitor;
        }
        const ArchDock::ScreenResolution resolution = ArchDock::resolveScreen(
            screenIds, storedId, storedIndex);
        const int resolvedIndex = resolution.index;
        if (resolution.usedFallback)
        {
            qInfo() << "Arch Dock screen fallback for" << panelId
                    << "requested stable id" << storedId
                    << "requested index" << storedIndex
                    << "resolved stable id" << screenIds.at(resolvedIndex)
                    << "resolved index" << resolvedIndex
                    << "reason" << screenResolutionReasonName(resolution.reason);
        }
        QVariantMap updates;
        if (!sameMonitor.isEmpty())
        {
            updates.insert(QStringLiteral("screenId"), sameMonitor);
        }
        if (storedIndex != resolvedIndex)
        {
            updates.insert(QStringLiteral("screen"), resolvedIndex);
        }
        // A new panel's settings do not name its screen yet. Naming it while a
        // preset is tried on the panel would end the trial, though the panel
        // stays where it is: it is named at the next change or start.
        if (storedId.isEmpty() && !screenIds.at(resolvedIndex).isEmpty() && !onTrial)
        {
            updates.insert(QStringLiteral("screenId"), screenIds.at(resolvedIndex));
        }
        if (!updates.isEmpty())
        {
            m_panelRegistry.updatePanel(panelId, updates);
        }
    }
}

void PanelWindow::watchScreen(QScreen *screen)
{
    if (!screen) return;
    const auto schedule = [this] {
        m_screenChangePending = true;
        m_screenChangeTimer.start();
    };
    connect(screen, &QScreen::geometryChanged, this, schedule);
    connect(screen, &QScreen::availableGeometryChanged, this, schedule);
    connect(screen, &QScreen::logicalDotsPerInchChanged, this, schedule);
    connect(screen, &QScreen::physicalDotsPerInchChanged, this, schedule);
}

void PanelWindow::handleScreensChanged()
{
    if (m_presetAudition && m_presetAudition->active())
    {
        const auto preview = m_presetAudition->previewDefinition(
            m_presetAudition->status().value(QStringLiteral("panelId")).toString());
        const auto screens = QGuiApplication::screens();
        if (preview && !preview->host.screenId.isEmpty() &&
            std::none_of(screens.cbegin(), screens.cend(), [&preview](const QScreen *screen) {
                return ArchDock::persistentScreenId(screen) == preview->host.screenId;
            }))
        {
            const auto cancelled = m_presetAudition->cancel();
            if (!cancelled.value(QStringLiteral("success")).toBool())
                qWarning() << "Could not recover preset audition after output removal:"
                           << cancelled.value(QStringLiteral("errorCode")).toString();
        }
    }
    // Kept by the screens' numbers, which may be other screens' now.
    m_plasmasOwnPanelEdges.clear();
    if (profileBusy()) return;
    m_screenChangePending = false;

    // A trial is kept or taken back only on the settings its panel had when
    // it began. Where the panel's screen has another number now, those
    // change, and the trial ends: the panel goes back to its own settings.
    const QString onTrial = m_presetAudition && m_presetAudition->active()
        ? m_presetAudition->status().value(QStringLiteral("panelId")).toString() : QString{};
    const auto triedOn = m_panelRegistry.panelDefinition(onTrial);
    synchronizeScreenAssignments();
    if (triedOn && m_panelRegistry.panelDefinition(onTrial) != triedOn && !endPresetTrialOf(onTrial))
    {
        qWarning() << "The preset tried on" << onTrial << "could not be ended after its screen got another number:"
                   << m_presetAudition->status().value(QStringLiteral("errorCode")).toString();
    }
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        // A panel Plasma's own settings are changing is left to Plasma (its
        // move or new thickness changes the screen's free area itself).
        if (nativePanelId(panelId) >= 0 && !m_plasmaPanelEdits.contains(panelId) &&
            !synchronizeNativePanelPlacement(panelId))
        {
            qWarning() << "Could not update the native Plasma panel placement for" << panelId;
        }
    }
    ++m_screenRevision;
    emit screenRevisionChanged();
    fitUtilityWindow(m_settingsWindow);
    fitUtilityWindow(m_iconPropertiesWindow);
    updateDesktopSuite();
}

void PanelWindow::scheduleNativePanelRecovery()
{
    const int generation = ++m_nativePanelRecoveryGeneration;
    m_nativePanelRecoveryDue = true;
    m_nativePanelRecoveryClock.start();
    constexpr std::array<int, 3> recoveryDelays{500, 2000, 5000};
    for (int index = 0; index < static_cast<int>(recoveryDelays.size()); ++index)
    {
        QTimer::singleShot(
            recoveryDelays.at(index),
            this,
            [this, generation, finalAttempt = index == static_cast<int>(recoveryDelays.size()) - 1]
            {
                attemptNativePanelRecovery(generation, finalAttempt);
            });
    }
}

void PanelWindow::attemptNativePanelRecovery(int generation, bool finalAttempt)
{
    if (generation != m_nativePanelRecoveryGeneration)
    {
        return;
    }
    // Recovery's native script wait dispatches incoming backend calls so a
    // synchronous Plasma drop can finish, and timers with them: a later pass
    // must not reenter that recovery. The last one, the only one that makes
    // missing panels again, follows once the one before it is over.
    if (m_nativePanelRecoveryActive)
    {
        if (finalAttempt)
        {
            QTimer::singleShot(200, this, [this, generation] { attemptNativePanelRecovery(generation, true); });
        }
        return;
    }
    if (finalAttempt)
    {
        m_nativePanelRecoveryDue = false;
    }

    const bool carriedOut = recoverNativePanels(finalAttempt);
    if (!finalAttempt || generation != m_nativePanelRecoveryGeneration)
    {
        return;
    }
    if (!carriedOut)
    {
        // The last pass comes again until Plasma has loaded its layout and
        // every panel asked for is found: every few seconds in the first
        // minute, then once a minute. Plasma leaving the bus, or passes asked
        // for anew, end this (`generation`).
        m_nativePanelRecoveryDue = true;
        QTimer::singleShot(m_nativePanelRecoveryClock.elapsed() < 60000 ? 5000 : 60000, this,
                           [this, generation] { attemptNativePanelRecovery(generation, true); });
        return;
    }
    emit nativePanelRecoveryFinished();
}

void PanelWindow::resumeHeldPanelRecovery()
{
    if (!m_nativePanelRecoveryHeld || profileBusy() || ArchDock::Updates::UpdateHold::held())
    {
        return;
    }
    m_nativePanelRecoveryHeld = false;
    scheduleNativePanelRecovery();
}

bool PanelWindow::recoverNativePanels(bool allowMissingHostRecovery)
{
    // Made up for once the profile is settled, or the update that refuses to
    // make a missing panel has ended (resumeHeldPanelRecovery).
    if (profileBusy())
    {
        m_nativePanelRecoveryHeld = true;
        return true;
    }
    if (allowMissingHostRecovery && ArchDock::Updates::UpdateHold::held())
    {
        m_nativePanelRecoveryHeld = true;
    }

    QDBusInterface plasmaShell(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/PlasmaShell"),
        QStringLiteral("org.kde.PlasmaShell"),
        QDBusConnection::sessionBus());
    if (!plasmaShell.isValid())
    {
        return true;
    }

    // While Plasma still loads its layout it names no panels at all: none is
    // taken for lost then, and none of Plasma's own for absent. Asked before
    // the panels are looked for, as a layout loaded between the two questions
    // would make a panel not found yet look lost.
    bool layoutLoading = false;
    if (allowMissingHostRecovery)
    {
        m_nativePanelRecoveryActive = true;
        layoutLoading = !plasmaDesktopsLoaded();
        m_nativePanelRecoveryActive = false;
        allowMissingHostRecovery = !layoutLoading;
    }

    QString blockedTrial;
    if (m_presetAudition && m_presetAudition->state() == QStringLiteral("BLOCKED") &&
        !m_presetAudition->recoverInterruptedPreview().value(QStringLiteral("success")).toBool())
    {
        // The panel it names is left alone; the others are recovered. A record
        // that cannot be read names none.
        const QVariantMap trial = m_presetAudition->status();
        blockedTrial = trial.value(QStringLiteral("panelId")).toString();
        qWarning() << "Preset preview recovery remains BLOCKED:" << trial;
    }

    // The pass that makes missing panels first gives a new installation's
    // first panel an edge that is free of Plasma's own.
    if (allowMissingHostRecovery && m_panelRegistry.firstPanelAwaitsEdge())
    {
        if (const auto edges = askPlasmasOwnPanelEdges(screenIndexForPanel(QStringLiteral("bottom")));
            edges && !m_panelRegistry.settleFirstPanel(*edges))
        {
            qWarning() << "The first panel's edge could not be saved; it is chosen at the next start.";
            return true;
        }
    }

    bool unansweredCreation = false;
    m_nativePanelRecoveryActive = true;
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        if (panelId == blockedTrial || (m_presetAudition && m_presetAudition->previewDefinition(panelId))) continue;
        const QString edge = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
        // A panel being removed in Plasma is left to Plasma, never rebuilt,
        // and so is one Plasma's own settings are changing until that ends;
        // a bar of Arch Dock's own has no Plasma panel to recover.
        if (edge == QStringLiteral("free") || m_removalRequested.contains(panelId) || barHosted(panelId) ||
            m_plasmaPanelEdits.contains(panelId))
        {
            continue;
        }
        const bool visible = m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool();
        if (!synchronizeNativePanelVisibility(
                panelId, visible, allowMissingHostRecovery))
        {
            qWarning() << "Could not synchronize the native Plasma panel for" << panelId;
        }
        else if (!synchronizeNativePanelPlacement(panelId))
        {
            qWarning() << "Could not synchronize native Plasma panel placement for" << panelId;
        }
        // An ownership token without a number: Plasma was asked for the panel
        // and has not said whether it made it.
        unansweredCreation = unansweredCreation ||
            (nativePanelId(panelId) < 0 && !nativeOwnershipToken(panelId).trimmed().isEmpty());
    }
    m_nativePanelRecoveryActive = false;
    synchronizeFreePanels(blockedTrial);
    return !layoutLoading && !unansweredCreation;
}
