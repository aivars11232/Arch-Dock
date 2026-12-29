#pragma once

#include <QDBusContext>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QDBusMessage>
#include <QHash>
#include <QSet>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <optional>

#include "../DockModel.h"
#include "../DockSettings.h"
#include "../KWinActionBridge.h"
#include "../NativeContainmentLifecycle.h"
#include "../PanelPlacement.h"
#include "../PanelRegistry.h"
#include "../PanelVisibility.h"
#include "../SystemStatus.h"
#include "../content/OverlayModel.h"
#include "../WindowModel.h"
#include "../WindowWatcher.h"
#include "../integration/PlasmaPanelAdapter.h"
#include "../model/PanelSettingsSchema.h"
#include "../presets/PresetLibrary.h"
#include "../presets/PresetPreviewSession.h"
#include "BarHostSupervisor.h"
#include "FreeGeometrySettle.h"
#include "../bars/BarWidgets.h"
#include "FreePanelController.h"
#include "PanelContentTransaction.h"
#include "ProfileManager.h"

class QQmlApplicationEngine;
namespace ArchDock::Updates
{
class ArchDockUpdates;
}
class QScreen;
class QWindow;

// The Arch Dock backend. One object owns the panel registry, the dock and
// window models, the native and free panel hosts and Panel Studio, and is
// the D-Bus service both Plasma applets and Studio talk to: panel
// configurations and renderer projections, settings transactions, content,
// folders, icon overrides, presets and auditions, profiles, presentation
// requests and Quit. Its revisions tell consumers what changed.
//
// The implementation is split by topic:
//   PanelWindow.cpp                 construction, revisions, live content,
//                                   Quit, utility windows, legacy toggles
//   PanelWindowSettings.cpp         configuration, capabilities, the settings
//                                   editor and settings transactions
//   PanelWindowEntries.cpp          entries, icon overrides, content, folders
//   PanelWindowPresets.cpp          presets, scene edits, auditions, profiles
//   PanelWindowScreens.cpp          screens, visibility, presentation
//   PanelWindowFreePanels.cpp       free panel hosts
//   PanelWindowNativePanels.cpp     native panels and Plasma scripting
//   PanelWindowNativePlacement.cpp  native placement and visibility
class PanelWindow final : public QObject, protected QDBusContext
{
    Q_OBJECT

    Q_PROPERTY(int screenRevision READ screenRevision NOTIFY screenRevisionChanged)
    Q_PROPERTY(int visibilityRevision READ visibilityRevision NOTIFY visibilityRevisionChanged)
    Q_PROPERTY(qulonglong dockRevision READ dockRevision NOTIFY dockRevisionChanged)
    Q_PROPERTY(qulonglong contentRevision READ contentRevision NOTIFY contentRevisionChanged)
    // What applications report on their icons changed; a status reading
    // never moves it.
    Q_PROPERTY(qulonglong overlayRevision READ overlayRevision NOTIFY overlayRevisionChanged)
    Q_PROPERTY(qulonglong dockEntriesRevision READ dockEntriesRevision NOTIFY dockEntriesRevisionChanged)
    Q_PROPERTY(qulonglong nativePlacementRevision READ nativePlacementRevision NOTIFY nativePlacementRevisionChanged)
    Q_PROPERTY(qulonglong nativeVisibilityRevision READ nativeVisibilityRevision NOTIFY nativeVisibilityRevisionChanged)
    // Grows when windows changed what they may cover: panels ask again
    // whether they are covered (panelAreaCovered).
    Q_PROPERTY(qulonglong coverRevision READ coverRevision NOTIFY coverRevisionChanged)
    Q_PROPERTY(qulonglong presentationRequestRevision READ presentationRequestRevision NOTIFY presentationRequestRevisionChanged)
    // Whether Arch Dock's bars can hide with the Qt they run with. Read only:
    // /Control exports every property and slot, and only the bars answer it.
    Q_PROPERTY(bool barsCanHide READ barsCanHide NOTIFY barsCanHideChanged)

public:
    explicit PanelWindow(QQmlApplicationEngine &engine,
                         QObject *parent = nullptr);
    ~PanelWindow() override;
    [[nodiscard]] int screenRevision() const;
    [[nodiscard]] int visibilityRevision() const;
    [[nodiscard]] qulonglong dockRevision() const;
    [[nodiscard]] qulonglong dockEntriesRevision() const;
    [[nodiscard]] qulonglong contentRevision() const { return m_contentRevision; }
    [[nodiscard]] qulonglong overlayRevision() const { return m_overlayRevision; }
    [[nodiscard]] qulonglong nativePlacementRevision() const;
    [[nodiscard]] qulonglong nativeVisibilityRevision() const;
    [[nodiscard]] qulonglong coverRevision() const;
    [[nodiscard]] qulonglong presentationRequestRevision() const;
    [[nodiscard]] bool barsCanHide() const { return m_barHost.canHide(); }
    bool setDockConfiguration(const QString &panelId, const QString &key, const QVariant &value);
    // Leaves the event loop, returning any audition to the saved desktop.
    // For a Quit (any `reason` but "signal") it first records that the user
    // wants Arch Dock to stay stopped and releases the KWin watcher whose
    // window reports would start it again; a stop signal stops it for now.
    QVariantMap stopIntentionally(const QString &reason);
    // A built-in theme's values for Panel Studio to load into a panel's draft
    // (`draftValues`, its changes to the saved panel), without values for
    // fields that do not act on that panel.
    Q_INVOKABLE QVariantMap panelThemeCandidate(const QString &panelId, const QString &themeId,
                                                const QVariantMap &draftValues = {}) const;
    // Panel Studio shows status readings now (a status source's switch on
    // its Segments page, a status pill in its preview): the sources are
    // sampled while it does.
    Q_INVOKABLE void setStudioStatusShown(bool shown);
    // The desktop panel Panel Studio edits ("" while it edits none): a panel
    // or bar that hides is held shown meanwhile, so its changes can be seen.
    Q_INVOKABLE void setStudioEditedPanel(const QString &panelId);
    // Why no panel can be changed while a profile is being applied, or waits
    // to be recovered, in words ("" while neither is so).
    Q_INVOKABLE QString profileRefusal() const;
    // Opens Panel Studio on its Updates page (from an update's notice, or
    // after the restart). Not a slot, so nothing on the bus reaches it.
    void showUpdatesPage();
    // Whether Panel Studio or Icon Properties is open with changes not
    // applied yet. An update's restart waits for them.
    [[nodiscard]] bool changesNotApplied() const;
#ifdef ARCHDOCK_TESTING
    // Tests only: Studio's Updates page binds to this object instead of the
    // updater, and the bars' answer whether they can hide.
    void setUpdatesForTesting(QObject *standIn);
    void setBarsCanHideForTesting(bool canHide) { m_barHost.setCanHideForTesting(canHide); }
    // Tests only: the window watcher, to stand in for KWin's reports.
    WindowWatcher &windowWatcherForTesting() { return m_windowWatcher; }
    // Tests only: whether the edges are still to be planned again.
    bool edgePlanDueForTesting() const { return m_edgePlanTimer.isActive(); }
    // Tests only: whether an edge's room is still to be decided again.
    bool edgeRoomDueForTesting() const { return m_edgeRoomTimer.isActive(); }
    // Tests only: whether Arch Dock's routine passes over its panels after a
    // change are still to come or under way (the screen pass, a tenth of a
    // second after a screen or its free area changes, and the recovery passes
    // after it or after a change of a panel's place, size or hiding), or what
    // an editing in Plasma's own settings changed is still to be taken once
    // that editing has ended and nothing holds it up. An editing still open
    // is never waited for.
    bool panelPassesDueForTesting() const
    {
        if (m_screenChangePending || m_nativePanelRecoveryDue || m_nativePanelRecoveryActive)
        {
            return true;
        }
        if (profileBusy())
        {
            return false;
        }
        for (auto edit = m_plasmaPanelEdits.cbegin(); edit != m_plasmaPanelEdits.cend(); ++edit)
        {
            if (edit->ended && !plasmaPanelEditWaits(edit.key()))
            {
                return true;
            }
        }
        return false;
    }
#endif

public slots:
    void showSettings();
    // The supported way to stop Arch Dock: `arch-dock --quit` calls this.
    QVariantMap quit();
    void showPanelSettings(const QString &panelId);
    // The Studio's page for a new free or edge panel, where the Studio
    // opened on its own starts (a panel's own menu has no Add panel).
    void showNewPanelPage(const QString &edge = QStringLiteral("free"), const QString &problem = {});
    // The edges of the screen new panels go to where a panel already
    // stands: Arch Dock's, Plasma's own or another dock's. An edge panel is
    // only added where none does; there is one panel to an edge.
    QStringList occupiedScreenEdges() const;
    QString createNativePanel(const QString &edge, const QString &type);
    // A new edge bar of Arch Dock's own, shown by its bar host
    // (arch-dock-bars) instead of Plasma, so that it can stand beside other
    // bars on its edge. Its id, or nothing when the edge or type is unknown.
    QString createBar(const QString &edge, const QString &type);
    // A new panel with nothing on it: a bar on an edge, or a free panel for
    // "free". Panel Studio opens on it, or says why there is none.
    QVariantMap addEmptyPanel(const QString &edge);
    // The same for an edge of Plasma's Add Panel menu, whose template left a
    // Plasma panel that only carries the order: it is checked and taken away
    // before the bar comes. Asked again with the same token, it is the same
    // bar.
    QVariantMap createBarFromTemplate(int containmentId, const QString &ownershipToken, const QString &edge);
    // The bars the bar host shows, as the JSON list it reads (one object per
    // bar: its id, what it holds, its screen, edge, alignment, order,
    // thickness, length, margin, visibility and whether windows keep clear
    // of it). barHostRecordsChanged says when it changes. Nothing, not an
    // empty list, while the saved panels cannot be read.
    QString barHostRecordsJson() const;
    // Brings a hidden edge panel back: as a bar of Arch Dock's own where it
    // has never been a Plasma panel, else as the Plasma panel it was. Whether
    // the panel shows now.
    bool showEdgePanelAsBar(const QString &panelId);
    // The windows that may cover a bar, for bars that hide from them: those
    // shown on the virtual desktop in use, Panel Studio's too, as a JSON list (each one's
    // x, y, width, height, and whether it is active, maximized or full
    // screen), and Plasma's own panels; only those while the desktop is
    // shown. barHostWindowsChanged says when it changes, while there are
    // bars.
    QString barHostWindowsJson() const;
    // What a bar holds, in order along it: one map per thing with its key
    // ("dock" for Arch Dock's dock), its plugin id, name and icon. Nothing for
    // a panel that is no bar.
    QVariantList barWidgetList(const QString &panelId) const;
    // The Plasma widgets installed that a bar can hold, each with its plugin
    // id, name, icon, description and category, in name order.
    QVariantList availableBarWidgets() const;
    // While a preset is tried on a bar its widgets stay as they are: the next
    // three are refused.
    // Adds a Plasma widget at the end of a bar; the new widget's key, or
    // nothing when the panel is no bar or no such widget is installed. The
    // bar host names the key a widget had that Plasma's Undo brought back:
    // one removed in the trial still running stays, under that key.
    QString addBarWidget(const QString &panelId, const QString &plugin, const QString &returningKey = {});
    // Takes a widget out of a bar (the dock stays).
    bool removeBarWidget(const QString &panelId, const QString &key);
    // Moves a widget, or the dock, to another place along its bar.
    bool moveBarWidget(const QString &panelId, const QString &key, int index);
    // From the bar host: a widget was removed through its own menu, which a
    // preset's trial on the bar cannot refuse any more. The bar is shown
    // without it, and its record lets go of it once the trial is over.
    bool barWidgetRemoved(const QString &panelId, const QString &key);
    // Moves an edge panel Plasma holds for Arch Dock into a bar of Arch
    // Dock's own: the Plasma widgets beside its dock, in their order and with
    // their settings, go with it; the Plasma panel goes.
    // A widget that asks names its number (appletId): one in a copy of the
    // panel is refused. Answers {success, message}: the message says why the
    // panel stays as it is, and is empty where trying again may help.
    QVariantMap moveEdgePanelIntoBar(const QString &panelId, int appletId = -1);
    QVariantMap createFreePanel();
    QVariantMap createFreePanelFromTemplate(int containmentId, const QString &ownershipToken);
    QVariantMap adoptFreePanelApplet(int desktopContainmentId, int dockAppletId);
    // A panel's widget (`appletId`, Plasma's id for it) reports that its
    // owner removed it from Plasma, or the Plasma panel it sits in
    // (`removing`), or that the removal was undone. Once Plasma has deleted
    // it, the panel is removed entirely, its settings kept to bring back; a
    // built-in edge panel is hidden instead. A report from a widget that is
    // not the panel's own (a stray copy) changes nothing.
    void panelRemovalReported(const QString &panelId, bool removing, int appletId);
    // The same report from a widget of an older Arch Dock, which does not
    // name itself; it waits for the same checks.
    void panelRemovalRequested(const QString &panelId, bool removing);
    // From a free panel's widget: its owner moved it on the desktop and it
    // has come to rest. Where Plasma then holds it is saved as its place.
    void freePanelMoved(const QString &panelId);
    void saveFreePanelPosition(const QString &panelId, int x, int y);
    bool setNativePanelType(const QString &panelId, const QString &type);
    QVariantMap dockConfiguration(const QString &panelId) const;
    QVariantMap panelRendererConfiguration(const QString &panelId) const;
    // The two answers every panel asks for at every change, written out as
    // JSON: one text goes over the bus and is read by the dock many times
    // faster than nested maps.
    QString panelRendererConfigurationText(const QString &panelId) const;
    QString dockEntriesForPanelText(const QString &panelId, const QString &panelType) const;
    // Desktop 3D editing: the panel's gizmo reports a finished drag here. The
    // values join the active scene edit's draft; nothing is saved until the
    // edit is applied, and nothing is accepted outside such an edit.
    QVariantMap updateSceneEditDraft(const QString &panelId, const QVariantMap &values);
    QVariantMap contentRuntimeSnapshot(const QString &panelId) const;
    QVariantMap resolvePanelCapabilities(
        const QString &panelId,
        const QVariantMap &candidateValues = {}) const;
    QVariantList resolvedThemeDefinitions(
        const QString &panelId,
        const QVariantMap &candidateValues = {}) const;
    QVariantList iconStyleDefinitions() const;
    QVariantMap panelSettingsEditorSnapshot(const QString &panelId,
                                            const QString &consumer) const;
    // The same answer written out as JSON text, for Panel Studio. Of the
    // themes, which with their 3D meshes are ten times all the rest, it holds
    // none but the one the panel wears, where themeDefinition does not
    // describe that ("themesOnRequest"); Panel Studio asks for them where it
    // shows them.
    QString panelSettingsEditorSnapshotText(const QString &panelId, const QString &consumer) const;
    QString resolvedThemeDefinitionsText(const QString &panelId, const QVariantMap &candidateValues) const;
    QVariantMap resolvePanelSettingsEditorDraft(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        const QString &consumer) const;
    // Panel Studio's draft of the panel it edits, shown on the desktop as it
    // is edited so that every change is seen at once: the panel is drawn
    // with it, an edge panel's Plasma panel takes its size and place, and a
    // free panel moves to its position. Nothing is saved until the draft is
    // applied. Clearing it (Cancel, closing Panel Studio) shows the saved
    // panel again, where it stood. A change Apply would refuse is not shown;
    // the answer says why ("previewRefusal").
    QVariantMap previewPanelSettingsEditorDraft(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        const QString &consumer);
    // The same, answered as panelSettingsEditorSnapshotText() is.
    QString previewPanelSettingsEditorDraftText(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        const QString &consumer);
    void clearPanelSettingsPreview();
    // Panel Studio editing a panel of a saved profile: the same pages and
    // checks as a panel on the desktop, on the profile's own copy of it.
    // Its revision is the profile's. Apply saves the profile; nothing on the
    // desktop changes until the profile is applied. Shared settings belong
    // to Arch Dock, not to a profile, so none are offered.
    QVariantMap profilePanelEditorSnapshot(const QString &profileId, const QString &panelId,
                                           const QString &consumer) const;
    QVariantMap resolveProfilePanelEditorDraft(const QString &profileId, const QString &panelId,
                                               qulonglong expectedRevision, const QVariantMap &panelValues,
                                               const QString &consumer) const;
    QVariantMap applyProfilePanelSettings(const QString &profileId, const QString &panelId,
                                          qulonglong expectedRevision, const QVariantMap &panelValues);
    QVariantMap profilePanelThemeCandidate(const QString &profileId, const QString &panelId,
                                           const QString &themeId, const QVariantMap &draftValues = {}) const;
    QVariantMap applyPanelSettingsTransaction(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues = {});
    QVariantMap applyNativePanelPlacementDraft(const QString &panelId,
                                               const QVariantMap &values);
    QVariantMap nativePanelPlacementStatus(const QString &panelId) const;
    bool setDockStringConfiguration(const QString &panelId, const QString &key, const QString &value);
    bool setDockIntegerConfiguration(const QString &panelId, const QString &key, int value);
    bool setDockRealConfiguration(const QString &panelId, const QString &key, double value);
    bool setDockBooleanConfiguration(const QString &panelId, const QString &key, bool value);
    QVariantList dockEntries(const QString &panelType) const;
    QVariantList dockEntriesForPanel(const QString &panelId, const QString &panelType) const;
    QVariantMap iconOverrideSnapshot(
        const QString &panelId,
        const QVariantMap &entry) const;
    QVariantMap iconOverrideSnapshotForIdentity(
        const QString &panelId,
        const QString &entryIdentity) const;
    QVariantMap applyIconOverrideTransaction(
        const QString &panelId,
        qulonglong expectedRevision,
        const QString &entryIdentity,
        const QVariantMap &overrideValues);
    QVariantMap resetIconOverrideTransaction(
        const QString &panelId,
        qulonglong expectedRevision,
        const QString &entryIdentity);
    bool activateDockEntry(const QString &appId);
    QVariantMap activateDockEntryOutcome(const QString &appId);
    bool activateDockWindow(const QString &appId, const QString &windowId);
    bool requestDockWindowAction(const QString &appId, const QString &windowId,
                                 const QString &action);
    bool launchDockEntry(const QString &panelId, const QString &appId,
                         const QString &desktopAction);
    // Asks which application opens the entry's file or folder.
    bool openDockEntryWith(const QString &panelId, const QString &appId);
    bool minimizeDockEntry(const QString &appId);
    bool closeDockEntry(const QString &appId);
    bool closeAllDockEntry(const QString &appId);
    bool togglePinnedDockEntry(const QString &appId);
    bool moveDockEntryBefore(const QString &appId, const QString &beforeAppId);
    bool pinDockUrl(const QString &url);
    bool pinDockUrls(const QStringList &urls);
    bool pinPanelUrls(const QString &panelId, const QStringList &urls);
    bool removePanelContent(const QString &panelId, const QString &entryId);
    // Panel-specific content operations for free desktop panels. Each one is
    // committed as the panel's next settings revision through the same
    // registry transaction path as every other panel change. Items may be
    // local URLs or application ids the dock model knows; an application is
    // pinned to the panel as its desktop entry. Native panels refuse them.
    bool addPanelEntries(const QString &panelId, const QStringList &entries);
    // The icon that sits in the panel's decoration's launcher seat (a
    // raptor's head) instead of in the row: an entry by its id (empty: the
    // seat is free), or an item dropped on the seat, added to the panel if
    // it is not on it yet. A free panel too full for an icon leaving the seat
    // grows to hold it.
    bool setPanelDecorationSeat(const QString &panelId, const QString &entryId);
    // Where the viewer slid the hilt of the panel's blade of light: "start" or
    // "end", or how far along the panel as a number from 0 to 1.
    bool setPanelDecorationHandle(const QString &panelId, const QString &place);
    bool seatPanelUrl(const QString &panelId, const QString &url);
    // How many icons a panel holds: side by side on its shape, or at most on
    // an edge panel (`capacity`, -1 for a shape that grows with its icons) and how many it has (`count`), with
    // the least radius and the largest icon size its icons fit at, how
    // much of its track its icons get as drawn (`seen`), and why none of its
    // own icons can be changed now, if so (`changeRefusal`), nor any icon
    // while Arch Dock is being updated (`updateRefusal`).
    [[nodiscard]] QVariantMap panelIconRoom(const QString &panelId) const;
    bool removePanelEntry(const QString &panelId, const QString &entryId);
    bool movePanelEntryBefore(const QString &panelId,
                              const QString &entryId,
                              const QString &beforeEntryId);
    bool setPanelEntryOrder(const QString &panelId, const QStringList &entryIds);
    [[nodiscard]] QStringList panelEntryOrder(const QString &panelId) const;
    QVariantList dockFolderEntries(const QString &appId) const;
    // The panel's entry for a folder icon, or nothing.
    QVariantMap panelFolderEntry(const QString &panelId, const QString &appId) const;
    QVariantMap panelFolderSnapshot(const QString &panelId, const QString &appId) const;
    // How a folder's opening shows its contents (its icon's menu, Icons):
    // "sort" (name, type, date, size), "descending", "foldersFirst",
    // "iconSize" (tiny to huge) and "previews", kept in the folder icon's
    // own override. Only the keys given change.
    QVariantMap setPanelFolderView(const QString &panelId, const QString &appId, const QVariantMap &values);
    // Makes the thumbnails a folder's opening shows as previews, in the
    // cache; the opening asks for its contents again a moment later.
    bool requestFolderPreviews(const QString &panelId, const QString &appId);
    QVariantMap openPanelFolderChild(const QString &panelId, const QString &appId,
                                    const QString &childId);
    bool openDockUrl(const QString &url);
    // The next thing opened may come to the front (DockModel).
    void giveActivationToken(const QString &token);
    QStringList availableKdeWidgets() const;
    // Makes a panel's Plasma panel where it has none, or puts what it has in
    // order. A panel switched off gets none.
    bool createNativeKdePanel(const QString &panelId);
    bool addKdeWidget(const QString &panelId, const QString &appletId);
    bool removeNativeKdePanel(const QString &panelId);
    // A panel's Remove Panel: { success, errorCode, message }, the message in
    // plain words for the panel to show when the panel could not be removed.
    // The panel's settings are kept to bring back.
    QVariantMap removePanel(const QString &panelId);
    // Remove Panel from a panel's own widget, which names its owner token:
    // a leftover widget carrying the number of a newer panel is refused. An
    // edge panel's widget names its own number (appletId), a bar's own dock
    // none (-1): one in a copy of the panel, made with Plasma's Clone Panel,
    // is refused. What a panel Arch Dock does not have left in Plasma goes
    // too (removeLeftoverWidget).
    QVariantMap removePanelOfWidget(const QString &panelId, const QString &ownerToken, int appletId = -1);
    // Panels removed earlier whose settings are kept, newest first, for
    // Panel Studio: { key, name, kind ("free", "bar" or "edge"), edge,
    // removedAt, cause }. A built-in panel its owner removed is only hidden:
    // it comes last, without a time.
    QVariantList removedPanels() const;
    // Makes a new panel of the kept one's kind with its settings, and drops
    // the kept copy: { success, panelId, errorCode, message }.
    QVariantMap bringBackRemovedPanel(const QString &key);
    bool openKdeWidgetPreview(const QString &panelId, const QString &appletId);
    QVariantList availableScreens() const;
    int screenIndexForPanel(const QString &panelId) const;
    void setPanelScreen(const QString &panelId, int screenIndex);
    bool setPanelVisible(const QString &panelId, bool visible);
    void setPanelVisibilityMode(const QString &panelId, const QString &visibilityMode);
    QVariantMap applyNativePanelVisibilityMode(const QString &panelId,
                                               const QString &visibilityMode);
    QVariantMap nativePanelVisibilityStatus(const QString &panelId) const;
    // The dock in a Plasma panel tells where its window stands (`bounds`:
    // x, y, width and height) and, where it knows them, how long its row is
    // ("natural") against the length it has now ("slot"), along the edge.
    // Answers which KWin window that is and whether it is hidden; a panel
    // that grows with its icons is planned again when either changes.
    QVariantMap nativePanelHostState(const QString &panelId, const QVariantMap &bounds);
    bool shouldConcealPanel(const QString &panelId) const;
    // The applet reports which interaction guards it is currently holding.
    // Without this the host visibility decision runs with every lock false and
    // can conceal a panel under an open context menu.
    bool reportPanelInteractionGuards(const QString &panelId,
                                      const QVariantMap &guards);
    // Where a free panel is drawn on the screen and how much room its
    // smallest folder opening needs there, as its widget last reported:
    // other panels' folders keep clear of it, and free panels keep that far
    // apart. Nothing of it is saved.
    bool reportFreePanelArea(const QString &panelId, double x, double y,
                             double width, double height, double room);
    [[nodiscard]] QVariantList freePanelAreas(const QString &exceptPanelId) const;
    // Whether windows hide all of a panel drawn at `area` on the desktop (x,
    // y, width and height in the desktop's logical pixels), so its motion
    // may rest. Only windows shown on the desktop in use, and solid, hide
    // anything: any of them for a panel drawn under windows (a free panel's
    // `underWindows`), full-screen ones only for a panel drawn above them
    // (an edge panel or a bar).
    [[nodiscard]] bool panelAreaCovered(const QVariantMap &area, bool underWindows) const;
    // How much of its track a 3D free panel's icons get as drawn, as its
    // widget last measured it (PanelScene3D.seenTrackFactor): a tilt shortens
    // the track as seen, so the panel holds fewer. Nothing of it is saved.
    bool reportPanelSeenRoom(const QString &panelId, double factor);
    [[nodiscard]] QVariantMap panelInteractionGuards(const QString &panelId) const;
    // The applet reports the resting surface state and host phase its
    // presentation controller has reached. This is runtime state, never
    // persisted; it exists so a harness or Studio can observe the live panel
    // without injecting input into the compositor.
    bool reportPanelPresentationState(const QString &panelId,
                                      const QVariantMap &state);
    [[nodiscard]] QVariantMap panelPresentationState(const QString &panelId) const;
    // Explicit open/collapse requests. They are the producer for the `manual`
    // presentation trigger: a panel resting collapsed with that trigger opens
    // only through this channel. The applet takes the pending request once.
    bool requestPanelPresentation(const QString &panelId, const QString &request);
    QVariantMap takePanelPresentationRequest(const QString &panelId, int appletId = -1);
    void resetSettings();
    void toggleAutoHide();
    void toggleDesktopSuite();
    void toggleTopLauncher();
    void toggleSideRail();
    void toggleBottomPanel();
    void applyProfile(const QString &profileName);
    void openSystemSettings(const QString &module);
    QVariantMap showIconProperties(const QString &panelId,
                                   const QString &entryIdentity);

signals:
    void screenRevisionChanged();
    void visibilityRevisionChanged();
    void dockRevisionChanged();
    void dockEntriesRevisionChanged();
    void contentRevisionChanged();
    void overlayRevisionChanged();
    void nativePlacementRevisionChanged();
    void nativeVisibilityRevisionChanged();
    void coverRevisionChanged();
    void presentationRequestRevisionChanged();
    void barsCanHideChanged();
    void nativePanelRecoveryFinished();
    void barHostRecordsChanged();
    void barHostWindowsChanged();
    // The viewer slid the handle of a panel's blade of light, or the buttons
    // on its decoration, on the desktop itself (setPanelDecorationHandle):
    // `key` is the setting that place was saved in.
    void panelDecorationHandleSet(const QString &panelId, const QString &key);

private Q_SLOTS:
    // KWin's org.kde.KWin showingDesktopChanged.
    void kwinShowingDesktopChanged(bool showing);
    // Plasma's screen locker's org.freedesktop.ScreenSaver ActiveChanged.
    void sessionLockedChanged(bool locked);

private:
    [[nodiscard]] ArchDock::ProfileApplyTransaction::Operations profileOperations();
    [[nodiscard]] bool profileBusy() const;
    // An interrupted profile change waits for Recover Interrupted Apply on
    // the Profiles page: no waiting ends it.
    [[nodiscard]] bool profileRecoveryWaits() const;
    // Why something is refused while profileBusy(): `applying` says what to do
    // once a running change has finished.
    [[nodiscard]] QString profileBusyMessage(const QString &applying) const;
    // The answer to a change refused while profileBusy(): its code, and
    // profileRefusal() as both kinds of message its readers look for.
    [[nodiscard]] QVariantMap profileRefusedChange() const;
    [[nodiscard]] ArchDock::PresetPreviewRecord profileHostRecord(
        const ArchDock::PanelDefinition &definition) const;
    [[nodiscard]] QUrl panelFolderUrl(const QString &panelId, const QString &appId) const;
    [[nodiscard]] QUrl dockEntryUrl(const QString &panelId, const QString &appId) const;

    enum class NativePanelDiscoveryStatus
    {
        QueryFailed,
        Missing,
        Unique,
        HostConflict,
        RendererConflict,
    };

    struct NativePanelDiscoveryResult
    {
        NativePanelDiscoveryStatus status = NativePanelDiscoveryStatus::QueryFailed;
        int containmentId = -1;
        int dockAppletId = -1;
        // The dock shows another content type than the one asked for: a
        // change of the type cut short.
        bool dockShowsOtherType = false;
    };

    [[nodiscard]] std::optional<ArchDock::PanelDefinition>
    capabilityCandidateDefinition(
        const QString &panelId,
        const QVariantMap &candidateValues) const;
    // A panel of a saved profile as Panel Studio edits it there: its settings
    // as the profile has them, and the profile's edge panels, this one
    // included, as they are listed once the profile is applied.
    struct ProfilePanelContext
    {
        QVariantMap saved;
        QList<ArchDock::EdgePanel> edgePanels;
    };
    [[nodiscard]] ProfilePanelContext profilePanelContext(const QString &profileId,
                                                          const ArchDock::PanelDefinition &saved) const;
    // The fields Panel Studio offers for a candidate: panel fields, or the
    // global ones that act on this panel. savedVisibilityMode: when the
    // candidate is a draft, the Visibility of the panel it was made from.
    // inProfile: for a profile's panel; null for one on the desktop.
    [[nodiscard]] QVariantList panelSettingsEditorFields(
        const ArchDock::PanelDefinition &candidate,
        const ArchDock::CapabilityResolution &resolution,
        const QString &consumer,
        ArchDock::PanelSettingsFieldScope scope = ArchDock::PanelSettingsFieldScope::Panel,
        const QString &savedVisibilityMode = {},
        const ProfilePanelContext *inProfile = nullptr) const;
    [[nodiscard]] QVariantMap panelSettingsEditorValues(
        const ArchDock::PanelDefinition &candidate,
        const QVariantList &fields) const;
    // pastUpdateHold, sizesForNewEdge: as preparePanelSettingsDraftOn.
    [[nodiscard]] std::optional<ArchDock::PanelSettingsTransactionDraft>
    preparePanelSettingsDraft(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        ArchDock::PanelSettingsTransactionOutcome *outcome,
        bool pastUpdateHold = false,
        bool sizesForNewEdge = false) const;
    [[nodiscard]] QVariantMap commitPanelSettingsDraft(
        ArchDock::PanelSettingsTransactionDraft draft,
        ArchDock::PanelSettingsTransactionOutcome outcome);
    // applyPanelSettingsTransaction past an update's hold: what Arch Dock
    // takes of Plasma's own settings, which an update does not hold up
    // (sizesForNewEdge: as preparePanelSettingsDraftOn).
    [[nodiscard]] QVariantMap applyPanelSettingsChange(
        const QString &panelId,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        bool sizesForNewEdge = false);
    [[nodiscard]] std::optional<ArchDock::PanelDefinition> runtimePanelDefinition(
        const QString &panelId) const;
    // The editor's work on a panel definition, whether it is on the desktop
    // or a copy in a profile (takenNames: the names a new automatic name
    // must not repeat; the registry's when null; pastUpdateHold: made
    // while an update runs too, as what Arch Dock takes of Plasma's own
    // settings is; sizesForNewEdge: on a move across, the width and height
    // given are already for the edge the panel goes to, as Plasma's own
    // settings give them, so none is turned: keepThicknessAcrossEdges;
    // inProfile: as panelSettingsEditorFields).
    [[nodiscard]] std::optional<ArchDock::PanelSettingsTransactionDraft>
    preparePanelSettingsDraftOn(
        const ArchDock::PanelDefinition &current,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QVariantMap &globalValues,
        ArchDock::PanelSettingsTransactionOutcome *outcome,
        const QStringList *takenNames = nullptr,
        bool pastUpdateHold = false,
        bool sizesForNewEdge = false,
        const ProfilePanelContext *inProfile = nullptr) const;
    // Which themes an answer to Panel Studio holds: every one, or none but
    // the one the panel wears.
    enum class ThemesHeld { Every, Worn };
    [[nodiscard]] QVariantMap panelSettingsEditorSnapshotOf(
        const ArchDock::PanelDefinition &panel, const QString &consumer,
        const ProfilePanelContext *inProfile = nullptr, ThemesHeld themes = ThemesHeld::Every) const;
    [[nodiscard]] std::optional<ArchDock::PanelDefinition> capabilityCandidateDefinitionOn(
        const ArchDock::PanelDefinition &current, const QVariantMap &candidateValues) const;
    [[nodiscard]] QVariantList resolvedThemeDefinitionsOn(
        const ArchDock::PanelDefinition &current, const QVariantMap &candidateValues = {},
        const QString &onlyTheme = {}) const;
    void holdThemes(QVariantMap &answer, ThemesHeld themes, const ArchDock::PanelDefinition &current,
                    const QVariantMap &candidateValues) const;
    [[nodiscard]] QVariantMap panelSettingsEditorProjection(
        const ArchDock::PanelSettingsTransactionDraft &draft,
        qulonglong expectedRevision,
        const QVariantMap &panelValues,
        const QString &consumer,
        const ProfilePanelContext *inProfile = nullptr,
        ThemesHeld themes = ThemesHeld::Every) const;
    [[nodiscard]] QVariantMap showStudioDraft(const QString &panelId, qulonglong expectedRevision,
        const QVariantMap &panelValues, const QVariantMap &globalValues, const QString &consumer, ThemesHeld themes);
    // Whether a change leaves the panel's icons less room than they need,
    // measured against the panel as it is drawn now.
    [[nodiscard]] std::optional<QString> draftIconRoomRefusal(
        const ArchDock::PanelSettingsTransactionDraft &draft) const;
    // Whether a draft leaves the panel as it is saved. Panel Studio's draft
    // holds every setting it shows (`panelFields`), also those the panel does
    // not hold, which it shows at their defaults: written down so, they
    // change nothing.
    [[nodiscard]] bool draftKeepsPanel(const ArchDock::PanelSettingsTransactionDraft &draft,
                                       const QVariantList &panelFields) const;
    // The global values panels are drawn with: the saved ones, with Panel
    // Studio's draft of them.
    [[nodiscard]] QVariantMap drawnGlobalSettings() const;
    // A profile's copy of a panel and the draft of a change to it, checked
    // against the profile's revision.
    [[nodiscard]] std::optional<ArchDock::PanelSettingsTransactionDraft> profilePanelDraft(
        const QString &profileId, const QString &panelId, qulonglong expectedRevision,
        const QVariantMap &panelValues, ArchDock::PanelSettingsTransactionOutcome *outcome) const;
    void showStudioDraftHost();
    void restoreStudioDraftHosts();
    bool convertPresetPreviewHost(const ArchDock::PresetPreviewRecord &record,
        ArchDock::PanelDefinition &candidate, QString *errorCode) const;
    [[nodiscard]] ArchDock::PresetPreviewSession::Operations presetAuditionOperations();
    [[nodiscard]] std::optional<ArchDock::PresetPreviewSession::Prepared> preparePresetPreview(
        const QVariantMap &request, QString *errorCode) const;
    [[nodiscard]] std::optional<ArchDock::PresetPreviewSession::Prepared> prepareSceneEditPreview(
        const QVariantMap &request, QString *errorCode) const;
    [[nodiscard]] bool sceneEditActive(const QString &panelId) const;
    [[nodiscard]] QVariantMap presetResource(const QString &kind, const QString &presetId,
        bool builtInOnly = false) const;
    [[nodiscard]] QVariantMap presetEditorProjection(const ArchDock::PanelDefinition &candidate) const;
    [[nodiscard]] QVariantMap themeCandidateFor(const ArchDock::PanelDefinition &panel, const QString &themeId,
                                                const QVariantMap &draftValues = {}) const;
    // `plasmaScreen`: the screen its desktop shows on, -1 for none (another
    // activity's), -2 where Plasma does not say.
    [[nodiscard]] std::optional<QVariantMap> presetFreeHostGeometry(
        const ArchDock::PanelDefinition &definition, QString *errorCode, bool *answered = nullptr,
        int *plasmaScreen = nullptr) const;
    // `keepApart`: the widget moves on afterwards if it then stands too close
    // to another free panel, as when its owner moved it; a profile, a preview
    // or a panel put back keeps the place it is given. `size`: whether the
    // size is waited for (FreeGeometrySettle.h).
    bool setPresetFreeHostGeometry(const ArchDock::PanelDefinition &definition,
        const QVariantMap &geometry, QString *errorCode, bool keepApart = false,
        ArchDock::FreePanelSize size = ArchDock::FreePanelSize::ItsOwn) const;
    // Whether the panel's owner has removed its widget or its Plasma panel,
    // and only Plasma's last word on it is waited for (checkRequestedRemovals).
    [[nodiscard]] bool removalUnderWay(const ArchDock::PanelDefinition &panel) const;
    bool capturePresetPreviewHost(ArchDock::PresetPreviewRecord &record, QString *errorCode) const;
    bool restorePresetPreviewHost(const ArchDock::PresetPreviewRecord &record, QString *errorCode,
        bool profileTransaction = false) const;
    bool removePresetPreviewHost(const ArchDock::PresetPreviewRecord &record, QString *errorCode,
        bool profileTransaction = false) const;
    bool recoverPresetPreviewHost(const ArchDock::PresetPreviewRecord &record, QString *errorCode);
    // Whether Plasma, its layout loaded, no longer has the widget or the
    // Plasma panel a trial ran on; false when it did not answer.
    [[nodiscard]] bool presetPreviewHostGone(const ArchDock::PresetPreviewRecord &record) const;
    // Ends a preset tried on this panel, or its 3D edit on the desktop, one
    // cut short included; false while it could not be ended.
    bool endPresetTrialOf(const QString &panelId);
    bool applyPresetDefaultsToNewPanel(const QString &panelId, QString *errorCode);
    // Why the icons the panel's own settings hold cannot be changed now: a
    // trial runs on the panel. Empty when they can.
    [[nodiscard]] QString presetTrialRefusal(const QString &panelId) const;
    [[nodiscard]] QVariantMap commitIconOverrideTransaction(
        const QString &panelId,
        qulonglong expectedRevision,
        const QString &entryIdentity,
        const QVariantMap &overrideValues,
        bool reset);
    [[nodiscard]] std::optional<QVariantMap> iconEntryForIdentity(
        const QString &panelId,
        const QString &entryIdentity) const;
    bool commitPanelContentTransaction(
        const QString &panelId,
        const ArchDock::PanelContentRequest &request);
    // addPanelEntries, for the row or (`forSeat`) for the decoration's seat.
    bool addOwnEntries(const QString &panelId, const QStringList &entries, bool forSeat);
    [[nodiscard]] QVariantList freePanelEntries(
        const ArchDock::PanelDefinition &definition) const;
    // Whether a panel holding its own entries holds an application among them.
    [[nodiscard]] bool holdsOwnApplication(const ArchDock::PanelDefinition &definition) const;
    // Whether a panel holding its own entries holds a desktop file among them,
    // also one that is gone by now.
    [[nodiscard]] static bool holdsOwnDesktopFile(const ArchDock::PanelDefinition &definition);
    // What a panel's content shows before icon overrides and status pills:
    // its own folders, files and applications where it holds them (a free
    // panel, an Empty edge panel or bar), else the launchers or applications
    // edge panels share.
    [[nodiscard]] QVariantList contentEntries(const ArchDock::PanelDefinition &definition) const;
    // Panels > Segments' entries: what the content holds, with what its
    // applications report and the status sources; `available` receives the
    // whole list.
    [[nodiscard]] QVariantList studioSegmentEntries(const ArchDock::PanelDefinition &candidate,
                                                    QVariantList *available = nullptr) const;
    // Panel Studio's preview of an Empty edge panel or bar whose Segments are
    // not offered (3D, a skin): the items it holds, as `previewEntries`.
    void addStudioPreviewEntries(QVariantMap &state, const ArchDock::PanelDefinition &candidate,
                                 const QVariantList &panelFields, const QString &consumer) const;

    void updateDesktopSuite();
    void syncRegistryFromLegacySettings();
    void synchronizeScreenAssignments();
    void settleMonitors();
    // Of these ids those whose monitor is at another connector now, each with
    // the one it has there (ArchDock::monitorsMoved).
    [[nodiscard]] static QHash<QString, QString> monitorsMoved(const QStringList &named);
    void handleScreensChanged();
    void watchScreen(QScreen *screen);
    void scheduleNativePanelRecovery();
    // One of its passes, unless passes were asked for anew since
    // (`generation`); the last one waits for one still under way.
    void attemptNativePanelRecovery(int generation, bool finalAttempt);
    // Looks for every edge panel Plasma holds and brings it to its settings;
    // with allowMissingHostRecovery a panel Plasma lost is made again. False
    // when Plasma still loads its layout, so that nothing could be made again,
    // or has not said whether it made a panel asked for: the pass has to come
    // once more.
    bool recoverNativePanels(bool allowMissingHostRecovery);
    // Passes over the panels again where a busy profile or an update held
    // one up (m_nativePanelRecoveryHeld), once neither does any more.
    void resumeHeldPanelRecovery();
    // `leftAlone`: a panel whose interrupted trial could not be put back.
    void synchronizeFreePanels(const QString &leftAlone = {});
    void restoreFreePanelHost(const ArchDock::FreePanelController &controller, const QString &panelId);
    // Panel Studio's draft and a preset tried on the desktop place a panel
    // only while they are shown, and put it back themselves.
    [[nodiscard]] bool freePanelShownForNow(const QString &panelId) const;
    // The same, or its owner has it in hand: a draft of Panel Studio's is
    // shown on it, or Plasma's edit mode is on.
    [[nodiscard]] bool freePanelInHand(const QString &panelId) const;
    // Finds a free panel's widget on the screen's desktop it stands on now and
    // records both; true when they are others than before.
    bool followFreePanel(const QString &panelId);
    // The same for a change of it that was begun before: the change goes on
    // with the widget the panel has now, unless anything else in the panel's
    // settings became another. True when it does.
    bool followDraftedFreePanel(ArchDock::PanelSettingsTransactionDraft &draft);
    // Where Plasma put a new free panel, saved once the panel has grown to its
    // size and nothing else places it; asked again every 4 s until then.
    void savePlaceOfNewFreePanel(const QString &panelId);
    // Whether Plasma's edit mode is on where the panel stands. It draws the
    // whole desktop smaller, and Plasma tells a widget's place as drawn: no
    // free panel's place is read then.
    [[nodiscard]] bool editedInPlasma(const QString &panelId) const;
    // Where Plasma holds the free panel, saved as its place; false when Plasma
    // did not answer. `shown`: whether its desktop shows on a screen; on none
    // the saved place stays.
    [[nodiscard]] bool saveFreePanelPlace(const ArchDock::PanelDefinition &panel, bool *shown = nullptr);
    // The same for every free panel on the desktop.
    void saveFreePanelPlaces();
    // Moves a free panel's widget to the place and size its record holds.
    void moveFreePanelToSavedPlace(const QString &panelId);
    [[nodiscard]] ArchDock::FreePanelCreationResult createFreePanelTransaction(
        const ArchDock::FreePanelCreationRequest &request, bool withPresetDefaults = true);
    [[nodiscard]] ArchDock::FreePanelController::HostOperations freePanelHostOperations() const;
    [[nodiscard]] std::optional<int> verifiedFreeTemplateBridgeScreen(
        int containmentId,
        const QString &ownershipToken,
        const QString &action = QStringLiteral("create-circular-free-panel")) const;
    [[nodiscard]] std::optional<int> freePanelHostMatchCount(
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] std::optional<int> freePanelWidgetCount(const QString &panelId) const;
    // Before a new panel takes its number: tells the panel list the highest
    // number of this kind that Plasma still shows on an Arch Dock panel or
    // widget, read only, so a widget left behind by a removed panel never
    // shows the new one. Without an answer the panel is made all the same.
    void notePlasmaPanelNumbers(ArchDock::PanelNumberStore::Kind kind);
    // createNativePanel and createBar. `keptScreen` is empty for a new panel:
    // it starts on the first screen and gets the preset chosen for new
    // panels. For a removed panel brought back it holds the `screen` and
    // `screenId` the panel goes to, and no preset is put on it: its own
    // settings follow, and they do not name what the preset would have set
    // and the panel had not. A new bar can name its screen too
    // (`broughtBack` false); `refusal` says why there is no bar, where one of
    // Plasma's panels is the reason.
    QString addNativePanel(const QString &edge, const QString &type, const QVariantMap &keptScreen);
    QString addBar(const QString &edge, const QString &type, const QVariantMap &keptScreen,
                   bool broughtBack = true, QString *refusal = nullptr);
    QVariantMap addEmptyBar(const QString &edge, int screenIndex);
    // The refusal of a new panel while an update runs or a profile is being
    // applied, empty at any other time; the same for one of Plasma's Add Panel
    // menu, whose panel asks again until it is made: Panel Studio says why once.
    [[nodiscard]] QVariantMap refusedPanel() const;
    [[nodiscard]] QVariantMap refusedTemplate(const QString &ownershipToken, const QString &edge);
    // A built-in edge panel its owner removed: hidden, but there before.
    [[nodiscard]] bool builtInPanelRemoved(const QString &panelId) const;
    // Takes away what a panel Arch Dock has no record of left in Plasma: its
    // widget `appletId`, with the Plasma panel round it when that holds
    // nothing else and is no other Arch Dock panel's.
    QVariantMap removeLeftoverWidget(const QString &panelId, int appletId);
    // occupiedScreenEdges for screen `screenIndex` (-1: no screen).
    [[nodiscard]] QStringList occupiedEdgesOfScreen(int screenIndex) const;
    [[nodiscard]] ArchDock::FreePanelHostDiscoveryResult discoverOwnedFreePanelHost(
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelHostMutationResult createConfiguredFreePanelHost(
        int screenIndex,
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelHostMutationResult configureAdoptedFreePanelHost(
        int desktopContainmentId,
        int dockAppletId,
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelHostVerificationOutcome freePanelHostVerification(
        int desktopContainmentId,
        int dockAppletId,
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelRemovalOutcome removeOwnedFreePanelHost(
        int desktopContainmentId,
        int dockAppletId,
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelRemovalOutcome removeOwnedFreePanelHostByIdentity(
        const QString &panelId,
        const QString &ownershipToken) const;
    // Removes every widget showing the panel: how many were removed, or
    // nothing when Plasma did not answer or the desktop or a copy is locked
    // (then none is removed).
    [[nodiscard]] std::optional<int> removeEveryOwnedFreePanelHost(
        const QString &panelId,
        const QString &ownershipToken) const;
    [[nodiscard]] ArchDock::FreePanelRemovalOutcome removeVerifiedFreeTemplateBridge(
        int containmentId,
        const QString &ownershipToken,
        const QString &action = QStringLiteral("create-circular-free-panel")) const;
    [[nodiscard]] QScreen *screenForPanel(const QString &panelId) const;
    [[nodiscard]] QString screenIdForIndex(int screenIndex) const;
    // Plasma numbers the screens in an order of its own. Everywhere in Arch
    // Dock a screen's number is its place in Qt's list; it is turned into
    // Plasma's where a Plasma script is given it, and back where a script
    // answers with one. A screen Plasma does not show there keeps its number.
    [[nodiscard]] int plasmaScreenNumber(int screenIndex) const;
    [[nodiscard]] int plasmaScreenNumber(int screenIndex, const ArchDock::PlasmaPanelAdapter &adapter) const;
    [[nodiscard]] int screenIndexFromPlasma(int plasmaScreen) const;
    // The placement as Plasma is given it, its screen by Plasma's number:
    // every placement written with PlasmaPanelAdapter::applyPlacement goes
    // through here.
    [[nodiscard]] ArchDock::NativePanelPlacement onPlasmasScreen(
        ArchDock::NativePanelPlacement placement, const ArchDock::PlasmaPanelAdapter &adapter) const;
    [[nodiscard]] QList<ArchDock::EdgePanel> edgePanels() const;
    // Arch Dock's usual place for an edge panel along `edge` on screen
    // `screenIndex`, aligned `alignment` there and held by Plasma or, with
    // `bar`, by the bar host: 8 px in from the corner it stands at, plus the
    // length and 8 px more of each switched-on panel listed before it at
    // that corner of the edge and screen, as the edge's plan counts them
    // (ArchDock::EdgePlanEntry::usual), or by their saved lengths without a
    // screen (usualOffsetAmong); 8 px when centred.
    [[nodiscard]] int usualNativePanelOffset(const QString &panelId, const QString &edge, int screenIndex,
                                             const QString &alignment, bool bar) const;
    // The same among the edge panels `panels` (a profile's, say), by their
    // saved lengths (ArchDock::edgeOffset).
    [[nodiscard]] static int usualOffsetAmong(QList<ArchDock::EdgePanel> panels, const QString &panelId,
                                              const QString &edge, int screenIndex,
                                              const QString &alignment, bool bar);
    // How long a screen is along an edge, the screen found as Arch Dock finds
    // a panel's; not known without screens.
    [[nodiscard]] std::optional<int> screenLengthAlongEdge(const QString &screenId, int screenIndex,
                                                           const QString &edge) const;
    // Whether a switched-on edge panel or bar of `panels` other than
    // `panelId` stands on `edge` of screen `screenIndex`; with `filling`,
    // only one that fills it.
    [[nodiscard]] static bool anotherPanelOnEdge(const QList<ArchDock::EdgePanel> &panels, const QString &panelId,
                                                 const QString &edge, int screenIndex, bool filling);
    // The edges of screen `screenIndex` where a panel of Plasma's own
    // stands; none where Plasma cannot say it. Kept until a Plasma panel's
    // window changes, unless a `fresh` answer is asked for.
    [[nodiscard]] QStringList plasmasOwnPanelEdges(int screenIndex, bool fresh) const;
    [[nodiscard]] std::optional<QStringList> askPlasmasOwnPanelEdges(int screenIndex) const;
    // Why the panel may not stand switched on at `edge` of screen
    // `screenIndex`: a panel of Plasma's own stands there. Nothing where it
    // may, where it stands there already or where Plasma cannot say it.
    // `panelId` is empty for a panel still to be made.
    [[nodiscard]] std::optional<QString> plasmasPanelRefusal(const QString &panelId, const QString &edge,
                                                             int screenIndex, bool visible) const;
    // The same for where a change of settings puts a panel.
    [[nodiscard]] std::optional<QString> draftPlasmasPanelRefusal(
        const ArchDock::PanelSettingsTransactionDraft &draft) const;
    // Whether a switched-on edge panel or bar listed before `panelId` in
    // `panels` stands at the corner `end` of `edge` on screen `screenIndex`. Plasma stands a
    // panel fitting its content at its corner whatever its offset: there,
    // over that panel.
    [[nodiscard]] static bool panelBeforeAtCorner(const QList<ArchDock::EdgePanel> &panels, const QString &panelId,
                                                  const QString &edge, int screenIndex, ArchDock::EdgeEnd end);
    // The screen found as Arch Dock finds a panel's, in screen coordinates,
    // and its number in `found`; not known without screens.
    [[nodiscard]] std::optional<QRect> screenAreaFor(const QString &screenId, int screenIndex,
                                                     int *found = nullptr) const;
    // What an edge panel with the settings `value` gives wears that can ask
    // for a thicker panel: its decoration and its theme, which may be a skin.
    // Empty for neither. The dock is told it with its settings and tells it
    // back with the thickness it needs (NativeHostReport::wearing).
    [[nodiscard]] static QString wornLook(const std::function<QVariant(const QString &)> &value);
    // How thick the panel has to be for what it wears (wornLook) to be drawn
    // whole on it, as its dock told, at most half of `acrossScreen` (the
    // screen's size across the panel; 0: not known): 0 for no thicker than
    // set, and nothing until the dock has told it of that look.
    [[nodiscard]] std::optional<int> thicknessForLook(const QString &panelId, const QString &worn,
                                                      int acrossScreen) const;
    // An edge panel as its edge's plan counts it (ArchDock::EdgePlanPanel),
    // from `value` (its settings, or a draft over them), on `edge` of
    // `screen`, screen number `screenIndex`: where its dock and KWin last
    // showed it there and where Plasma was last asked to stand it, where
    // known.
    [[nodiscard]] ArchDock::EdgePlanPanel edgePlanPanel(
        const QString &panelId, const std::function<QVariant(const QString &)> &value, const QString &edge,
        int screenIndex, const QRect &screen) const;
    // The plan for `edge` of `screen`, screen number `screenIndex`
    // (ArchDock::planEdge): its switched-on panels in the order they are
    // listed, `placed` in place of the panel of its id, and the other Plasma
    // panel windows KWin shows by it.
    [[nodiscard]] QList<ArchDock::EdgePlanEntry> nativeEdgePlan(const QString &edge, int screenIndex,
                                                                const QRect &screen,
                                                                const ArchDock::EdgePlanPanel &placed) const;
    // Plans the edges with Plasma panels again and asks Plasma for each panel
    // whose place or length limits changed, or that Plasma has moved to another
    // screen.
    void planEdgesAgain();
    // Where KWin shows the panel's window; nothing while it is not known.
    [[nodiscard]] std::optional<QRectF> nativePanelFrame(const QString &panelId) const;
    // Whether KWin shows a panel further from its edge than Plasma holds it:
    // beside the room another panel keeps there.
    [[nodiscard]] bool shownFurtherIn(const QString &panelId) const;
    // Makes Plasma decide again which panel of such an edge keeps the room.
    void decideEdgeRoomAgain();
    int nativePanelId(const QString &panelId) const;
    int nativeControlAppletId(const QString &panelId) const;
    int nativeDockAppletId(const QString &panelId) const;
    // Whether this widget (its number in Plasma) names an edge panel without
    // being its widget: Plasma's Clone Panel copies the widget with its
    // settings, and a copy stays when the panel is switched off or made a bar.
    [[nodiscard]] bool isWidgetOfPanelCopy(const QString &panelId, int appletId) const;
    // Whether the dock in such a copy sent this report (it names itself in
    // it, `appletId`): it tells of the copy, not of the panel.
    [[nodiscard]] bool reportedByPanelCopy(const QString &panelId, const QVariantMap &report) const;
    [[nodiscard]] QString nativeOwnershipToken(const QString &panelId) const;
    int nativePanelOffset(const QString &panelId) const;
    [[nodiscard]] std::optional<bool> nativePanelExistence(int panelId) const;
    bool nativePanelIsOwned(const QString &panelId, int containmentId) const;
    bool nativePanelIsOwned(const QString &panelId,
                            int containmentId,
                            const QString &ownershipToken) const;
    [[nodiscard]] NativePanelDiscoveryResult discoverNativePanel(
        const QString &panelId,
        const QString &ownershipToken,
        const QString &panelType) const;
    int createNativePanelCandidate(const QString &panelId,
                                   const QString &ownershipToken,
                                   QString *errorCode) const;
    int createNativePanelCandidate(const ArchDock::PanelDefinition &definition,
                                   const QString &ownershipToken,
                                   QString *errorCode) const;
    [[nodiscard]] std::optional<int> verifiedNativeDockAppletId(
        const QString &panelId,
        int containmentId,
        const QString &panelType) const;
    bool rollbackNativePanelCandidate(const QString &panelId,
                                      int containmentId,
                                      const QString &ownershipToken) const;
    bool nativeControlAppletIsOwned(const QString &panelId, int containmentId, int appletId) const;
    bool nativeDockAppletIsOwned(const QString &panelId, int containmentId, int appletId) const;
    [[nodiscard]] std::optional<bool> nativePanelTemporarilyHidden(
        const QString &panelId,
        int containmentId) const;
    // Whether the panel is switched off and has no Plasma panel, as it is
    // then: one made for it would be taken away by the next recovery pass.
    [[nodiscard]] bool switchedOffWithoutHost(const QString &panelId) const;
    // createNativeKdePanel, for a panel being switched on too, whose record
    // says so only once Plasma shows it.
    bool ensureNativePanel(const QString &panelId);
    // Removes the panel's own Plasma panel, whatever widgets it holds, once
    // it is proven to be Arch Dock's, and then lets the record go of it with
    // `values` in the same write. Whether nothing of it is left in Plasma.
    bool removeNativePanelHost(const QString &panelId, const QVariantMap &values);
    // A panel switched on or off in a change of its settings is made in
    // Plasma, or removed there, at once: the recovery passes would do it
    // some seconds later. Whether there was such a change to follow.
    bool followSwitchedPanel(const ArchDock::PanelSettingsTransactionDraft &draft);
    // Whether the panel can have a widget that reports its guards: a panel
    // Plasma holds has none once it is switched off and its Plasma panel gone,
    // and what a switched-off bar's dock last told holds nothing up.
    [[nodiscard]] bool panelReportsGuards(const QString &panelId) const;
    bool synchronizeNativePanelVisibility(const QString &panelId,
                                          bool visible,
                                          bool allowMissingHostRecovery = true,
                                          std::optional<ArchDock::PanelVisibilityMode> requestedMode =
                                              std::nullopt,
                                          QVariantMap persistValues = {});
    [[nodiscard]] ArchDock::NativeVisibilityCapabilities nativeVisibilityCapabilities(
        const QString &panelId) const;
    // The same, from a panel's own record, on the desktop or not: a saved
    // profile's copy, or a new panel a preset is tried on.
    [[nodiscard]] ArchDock::NativeVisibilityCapabilities nativeVisibilityCapabilities(
        const ArchDock::PanelDefinition &definition) const;
    // With withGuards false: what the windows alone say, leaving out what
    // the panel's widget last reported (the pointer on it, a menu open).
    [[nodiscard]] ArchDock::PanelVisibilityDecision nativePanelVisibilityDecision(
        const QString &panelId,
        ArchDock::PanelVisibilityMode mode,
        bool visible,
        bool withGuards = true) const;
    [[nodiscard]] ArchDock::PanelVisibilityDecision nativePanelVisibilityDecision(
        const ArchDock::PanelDefinition &definition,
        ArchDock::PanelVisibilityMode mode,
        bool visible,
        bool withGuards = true) const;
    // followingWindows: decided from the windows (a change of them, or the
    // panel left alone), put back after Plasma's own settings changed the
    // panel, or set anew from the panel's settings by a pass over the panels.
    // A hiding Plasma does not take is then reported and tried again at the
    // next decision, never replaced by a saved Always visible.
    // answerWithinMs: how long Plasma's answers are waited for (-1: as long
    // as D-Bus does, 25 seconds); one that does not come is noted in
    // m_coverHidingUnanswered.
    bool reconcileNativePanelVisibility(
        const QString &panelId,
        int containmentId,
        const QString &ownershipToken,
        ArchDock::PanelVisibilityMode requestedMode,
        bool visible,
        QVariantMap persistValues = {},
        bool followingWindows = false,
        int answerWithinMs = -1);
    // A Plasma-held panel set to Hide for maximized windows, decided from
    // the windows now. One in use is neither hidden nor kept shown for
    // being used: it stays as Plasma has it unless the windows call for
    // it to be shown. A change Plasma gave no answer to is tried again after
    // a few seconds rather than at every change of the windows.
    void decideCoverPanelHiding(const QString &panelId);
    QSet<QString> m_coverHidingUnanswered;
    QTimer m_coverHidingRetryTimer;
    // A panel whose widget no longer holds anything (the pointer left, its
    // menu closed) is decided again from the windows after a short pause.
    void panelLeftAlone(const QString &panelId);
    void decidePanelsLeftAlone();
    // An edge panel Plasma holds that Plasma's own edit mode or panel
    // settings are changing (its widget reports them as its edit guard) is
    // left to Plasma meanwhile. When that ends, what they changed of its
    // edge, thickness, hiding, place along the edge, length and length
    // choice (Fill, Fit content or Custom) becomes the panel's own settings,
    // as Panel Studio sets them, and what else they changed (a move to
    // another screen) is put back.
    void notePlasmaPanelEditing(const QString &panelId, bool editing);
    void takePlasmaPanelEdits();
    // Panel Studio's unsaved change of the panel, a preset tried on it, or
    // its removal not yet settled, lasts on past the editing: what Plasma's
    // own settings changed is taken once it ends (resumePlasmaPanelEdits).
    // So does the editing of a panel listed before it on its screen, still
    // open or not yet taken: the changes are taken in the order the panels
    // are listed, as their usual places count each other.
    [[nodiscard]] bool plasmaPanelEditWaits(const QString &panelId) const;
    // Whether each panel Plasma holds that is listed before this one on its
    // screen shows the length Plasma now gives it, as KWin and its dock tell
    // it. Plasma's edit mode shows a panel longer, by its configure button,
    // until a moment after it closes.
    [[nodiscard]] bool earlierPanelsSettled(const QString &panelId) const;
    // Plasma's own settings are changing the panel, or what they changed
    // waits to be taken. Meanwhile screen changes, recovery passes, Hide
    // for maximized windows, Panel Studio's draft, its Apply and its
    // putting back, and a preset trial's changes and putting back leave
    // the panel where Plasma has it; it is placed from its settings once
    // the change is taken. A profile applied meanwhile (by its shortcut,
    // say), and Arch Dock's older bus calls that reset its settings or
    // switch its desktop panels, still place it, and win.
    [[nodiscard]] bool plasmaPanelEditPending(const QString &panelId) const;
    void resumePlasmaPanelEdits();
    void followPlasmaPanelEdit(const QString &panelId,
                               std::optional<ArchDock::PlasmaPanelHostSettings> before);
    // A hiding Arch Dock itself gives a panel while Plasma's own settings
    // change it is where they go on from, not a change of theirs.
    void notePlasmaPanelHidingSet(const QString &panelId,
                                  const ArchDock::PlasmaPanelVisibilityApplyResult &applied,
                                  ArchDock::PlasmaPanelHidingMode requested);
    // So is an edge, a thickness, a place along the edge or a length Arch
    // Dock's own settings give the panel meanwhile (Panel Studio's Apply, a
    // preset kept): what Plasma's settings changed of it so far is not taken
    // (with a new edge other than the one Plasma holds the panel on, neither
    // the place and length along Plasma's edge, but where that is the edge
    // the editing began on and they were read there, or set aside as read
    // there; a later choice of Plasma's edge brings them back).
    void notePlasmaPanelPlacementDecided(const ArchDock::PanelSettingsTransactionDraft &draft);
    [[nodiscard]] std::optional<ArchDock::PlasmaPanelHostSettings> plasmaPanelHostSettings(
        const QString &panelId) const;
    void recordNativePanelVisibilityResult(const QString &panelId,
                                           QVariantMap result);
    void notifyNativeVisibilityRevision();
    bool adoptNativePanelOwnership(const QString &panelId, int containmentId);
    [[nodiscard]] ArchDock::NativePanelPlacementResult normalizedNativePanelPlacement(
        const QString &panelId,
        const QVariantMap &overrides = {}) const;
    [[nodiscard]] ArchDock::NativePanelPlacementResult normalizedNativePanelPlacement(
        const ArchDock::PanelDefinition &definition,
        const QVariantMap &overrides = {}) const;
    [[nodiscard]] QVariantMap nativePanelPlacementIntent(const QString &panelId) const;
    [[nodiscard]] ArchDock::PlasmaPanelPlacementApplyResult applyNativePanelPlacementTransaction(
        const QString &panelId,
        int containmentId,
        const QString &ownershipToken,
        const QVariantMap &values,
        bool persistIntent);
    bool applyNativePanelPlacement(const QString &panelId,
                                   int containmentId,
                                   const QString &ownershipToken,
                                   QString *errorCode = nullptr);
    bool synchronizeNativePanelPlacement(const QString &panelId);
    void recordNativePanelPlacementResult(
        const QString &panelId,
        ArchDock::PlasmaPanelPlacementApplyResult result);
    [[nodiscard]] QList<ArchDock::PanelSettingsHostResult> applyPanelSettingsHosts(
        const ArchDock::PanelSettingsTransactionDraft &draft,
        bool includeVisibility = true);
    [[nodiscard]] QList<ArchDock::PanelSettingsHostResult> rollbackPanelSettingsHosts(
        const ArchDock::PanelSettingsTransactionDraft &draft,
        bool includeVisibility = true);
    [[nodiscard]] static bool panelSettingsTopologyChanged(
        const ArchDock::PanelDefinition &before,
        const ArchDock::PanelDefinition &after);
    bool removeLegacyControlApplets(const QString &panelId, int containmentId);
    bool attachNativeDockApplet(const QString &panelId, int containmentId);
    // Attaches the panel's dock widget, checks that Plasma holds it, and
    // records it (its id) with the panel.
    bool attachVerifiedNativeDockApplet(const QString &panelId, int containmentId,
                                        const QString &type);
    // Tells the docks and bars, over D-Bus, that something they show changed.
    static void announceRevisions(const QVariantMap &revisions);
    void notifyDockRevision();
    void notifyDockEntriesRevision();
    // Both at once, in one message: a dock then asks for its icons once.
    void notifyDockAndEntriesRevision();
    void updateContentDemand();
    void notifyContentRevision();
    bool panelContentVisible(const QString &panelId) const;
    QVariantList statusEntriesFor(const ArchDock::PanelDefinition &definition, bool availableOnly = false) const;
    QVariantMap entryOverlay(const QVariantMap &entry) const;
    int evaluatePlasmaScript(const QString &script) const;
    [[nodiscard]] std::optional<int> evaluatePlasmaScriptResultOptional(
        const QString &script) const;
    [[nodiscard]] std::optional<int> evaluatePlasmaScriptResultOptional(
        const QString &script, bool dispatchRecoveryCalls,
        const std::function<bool()> &stillCurrent = {}, int answerWithinMs = -1) const;
    int evaluatePlasmaScriptResult(const QString &script) const;
    QWindow *createUtilityWindow(const QUrl &source);
    void presentUtilityWindow(QWindow *window, const QString &panelId = {});
    // Panel Studio, created when it is next opened and destroyed when closed.
    QWindow *settingsWindow();
    void showLaunchStatus(const QString &appId, const QString &text);

    QQmlApplicationEngine &m_engine;
    WindowModel m_windowModel;
    DockModel m_dockModel;
    DockSettings m_settings;
    PanelRegistry m_panelRegistry;
    ArchDock::PresetLibrary m_presetLibrary;
    ArchDock::PresetPreviewSession *m_presetAudition = nullptr;
    ArchDock::ProfileManager *m_profileManager = nullptr;
    // Panel Studio's draft as the desktop shows it: the panel drawn with
    // it, the saved revision it was made on, and the global values it
    // changes.
    struct StudioDraft
    {
        ArchDock::PanelDefinition panel;
        qulonglong baseRevision = 0;
        QVariantMap globals;
    };
    std::optional<StudioDraft> m_studioDraft;
    // What a draft changed in Plasma, to put back when it is dropped: the
    // edge placement shown last, and where a free panel stood before the
    // draft first moved it (its place alone keeps the size it has).
    struct StudioDraftHost
    {
        QString panelId;
        QVariantMap placement;
        std::optional<QVariantMap> freeGeometry;
        std::optional<std::pair<int, int>> freePosition;
        // Its owner moved the panel while the draft was shown: Apply, and a
        // draft put back to the saved settings by hand, save the place it then
        // stands at.
        bool movedByHand = false;
        // Where its widget is since its owner dragged it onto another screen
        // while the draft was shown.
        std::optional<ArchDock::PanelHost> hostElsewhere;
        // A draft put back by hand left the panel where its owner moved it:
        // that place is saved once the panel stands as it is saved.
        bool staysWhereMoved = false;
        // Where the panel stands, unless its way back is known already.
        void noteStanding(const std::optional<QVariantMap> &geometry);
        // Dragged onto another screen it goes back to where it was dropped
        // there, not to the place it had on the screen before.
        void followTo(const ArchDock::PanelHost &host);
    };
    StudioDraftHost m_studioDraftHost;
    QList<StudioDraftHost> m_studioDraftRestores;
    // Takes a panel's entry out of the queue, or nothing when none waits.
    std::optional<StudioDraftHost> takeStudioDraftRestore(const QString &panelId);
    QTimer m_studioDraftHostTimer;
    bool m_studioDraftHostBusy = false;
    SystemStatus m_systemStatus;
    ArchDock::OverlayModel m_overlayModel;
    QTimer m_contentTimer;
    qulonglong m_contentRevision = 0;
    bool m_contentPublishing = false;
    qulonglong m_overlayRevision = 0;
    // A panel as the desktop draws it shows the status; Panel Studio shows
    // its readings (setStudioStatusShown).
    bool m_panelStatusShown = false;
    bool m_studioStatusShown = false;
    // The panel Panel Studio edits on the desktop (setStudioEditedPanel).
    QString m_studioEditedPanelId;
    [[nodiscard]] bool studioHoldsShown(const QString &panelId) const;
    KWinActionBridge m_actionBridge;
    WindowWatcher m_windowWatcher;
    QPointer<QWindow> m_settingsWindow;
    QPointer<QWindow> m_iconPropertiesWindow;
    // activateDockEntryOutcome() calls over D-Bus whose application start is
    // still with KDE's launcher: answered when it reports, oldest first.
    QHash<QString, QList<QDBusMessage>> m_pendingLaunchReplies;
    int m_screenRevision = 0;
    QTimer m_screenChangeTimer;
    bool m_screenChangePending = false;
    // The monitors that are there, and for how long already: one that is
    // missing may come after the others (synchronizeScreenAssignments).
    QStringList m_monitorsThere;
    QTimer m_monitorsSettledTimer;
    // Right after the backend or Plasma starts, a free panel whose widget is
    // not found is only checked again: Plasma may still be restoring its
    // layout.
    QElapsedTimer m_freeHostGraceClock;
    QTimer m_freeHostRetryTimer;
    // Free panels whose desktop widget was not found, and since when.
    QHash<QString, QElapsedTimer> m_missingFreeHosts;
    // Free panels already put back on the desktop since Plasma last started:
    // one try each, so a refusing Plasma is not asked again and again.
    QSet<QString> m_restoredFreeHosts;
    // Panels their owner removed in Plasma, waiting for Plasma to delete
    // them (a removal can be undone until then), and the check that waits.
    // A report is acted on only once Plasma has not had the widget on two
    // looks at least half a minute apart, with its desktops loaded; it ends
    // when Plasma restarts, and after ten minutes when the widget stayed. It
    // is written down (PendingRemovalStore), so that Arch Dock stopping
    // meanwhile does not end it.
    struct PendingRemoval
    {
        // The widget that reported, or -1 from an older widget.
        int appletId = -1;
        // The panel's ownership token when the report came: the report never
        // passes to a newer panel that took the same id.
        QString ownerToken;
        // Reported while Plasma or Arch Dock was starting: a widget then
        // confirmed gone is put back, not taken for its owner's removal.
        bool putBack = false;
        QElapsedTimer received;
        // Since when Plasma has not had the widget; invalid while it has.
        QElapsedTimer missingSince;
    };
    QHash<QString, PendingRemoval> m_removalRequested;
    QTimer m_removalCheckTimer;
    void endRemovalReport(const QString &panelId);
    void saveRemovalReports() const;
    // At start: the removals Arch Dock was waiting for when it stopped.
    void takeUpRemovalReports();
    // Window changes that may cover or uncover a panel are told at most five
    // times a second, and only when what windows cover changed (checkCover).
    void scheduleCoverCheck();
    void checkCover();
    QTimer m_coverTimer;
    qulonglong m_coverRevision = 0;
    size_t m_coverSignature = 0;
    // Show Desktop is on: every window is out of sight, and covers nothing.
    // KWin's scripts do not tell it; KWin itself does, over D-Bus.
    bool m_showingDesktop = false;
    void setShowingDesktop(bool showing);
    // The locked screen lies over every panel.
    bool m_sessionLocked = false;
    // The light 3D defaults were put off at start by an interrupted profile
    // apply; given once it is put right.
    bool m_lightDefaultsDeferred = false;
    // Asks KWin whether it shows the desktop now (at start, and when KWin
    // comes back).
    void askShowingDesktop();
    // The same of the screen locker, which is part of KWin.
    void askSessionLocked();
    void checkRequestedRemovals();
    // A panel's settings are kept (RemovedPanelStore) before its record is
    // deleted: the kept copy's key, or empty (and `error`) when they could
    // not be, in which case the panel is not deleted. A copy kept for a
    // panel that then was not deleted is forgotten again; a deletion is
    // told in the log in one plain line.
    QString keepRemovedPanelSettings(const QVariantMap &record, const QString &cause, QString *error);
    void forgetKeptPanelSettings(const QString &key);
    void reportRemovedPanel(const QVariantMap &record, const QString &cause);
    // Drops what a panel's widget last reported (an open menu, a drag,
    // edit mode) once that widget is gone with its panel or its Plasma
    // panel: it can no longer clear it.
    void forgetPanelInteraction(const QString &panelId);
    // Puts back the panel's Arch Dock widget once Plasma deleted it and
    // kept the panel. An editing in Plasma the old widget reported stays
    // open until the new widget reports (whether Plasma's edit mode still
    // is), or for a while; it ends at once when the widget cannot be put
    // back (endLostWidgetReport).
    void putBackLostWidget(const QString &panelId);
    // Drops what the panel's widget last reported once that widget is
    // gone and the panel kept: an editing in Plasma it reported ends, and
    // its change is taken.
    void endLostWidgetReport(const QString &panelId);
    // Plasma has its desktops (its layout is loaded): a widget it does not
    // have then is really gone.
    bool plasmaDesktopsLoaded() const;
    // The token tying a panel's record to its widget or Plasma panel; empty
    // when it has none (yet, or any more).
    QString panelOwnershipToken(const QString &panelId) const;
    // Whether a Plasma panel still holds the panel's own Arch Dock widget;
    // empty when Plasma did not answer.
    std::optional<bool> nativeDockAppletPresent(const QString &panelId, int containmentId, int appletId) const;
    int m_visibilityRevision = 0;
    QHash<QString, ArchDock::PanelVisibilityLocks> m_panelInteractionGuards;
    // Panels left alone, decided again once the pause after use is over.
    QSet<QString> m_panelsLeftAlone;
    QTimer m_panelLeftAloneTimer;
    // The edge panels Plasma's own edit mode or panel settings are changing
    // (notePlasmaPanelEditing): where Plasma held each when that began, read
    // once its widget's report is answered (none when it could not be read),
    // and whether it has ended. Arch Dock's own settings deciding a part of
    // it meanwhile read that part again (notePlasmaPanelPlacementDecided);
    // placeReadOn and lengthReadOn: the edge Plasma held the panel on when
    // its place along the edge and its length in `before` were read;
    // startEdge: the edge it held the panel on when the editing began;
    // placeSetAside and lengthSetAside: that place and length, each with
    // the edge it was read on, as they were when a new edge other than the
    // one Plasma held the panel on read them again (set aside where none
    // is), until a later new edge brings them back (the edge Plasma then
    // holds the panel on, or another one while Plasma holds it on the edge
    // the editing began on, where they were read there), or Arch Dock's own
    // settings decide that part, which drops them.
    // widgetAwaited: the widget Plasma deleted is being put back, or was,
    // and the new one has not reported yet (the number of that put-back, 0
    // when none is awaited); widgetLost: it could not be put back, and a
    // recovery puts it back once the editing is taken.
    struct PlasmaPanelEdit
    {
        std::optional<ArchDock::PlasmaPanelHostSettings> before;
        QString placeReadOn;
        QString lengthReadOn;
        QString startEdge;
        std::optional<std::pair<ArchDock::PlasmaPanelHostSettings, QString>> placeSetAside;
        std::optional<std::pair<ArchDock::PlasmaPanelHostSettings, QString>> lengthSetAside;
        bool beforeRead = false;
        bool ended = false;
        quint64 widgetAwaited = 0;
        bool widgetLost = false;
        // How long the ended editing waits at most for the panels listed
        // before this one to show their length again (earlierPanelsSettled);
        // none where it does not wait.
        std::optional<QDeadlineTimer> settleBy;
    };
    QHash<QString, PlasmaPanelEdit> m_plasmaPanelEdits;
    quint64 m_widgetPutBacks = 0;
    QTimer m_plasmaPanelEditTimer;
    // What the dock in each Plasma panel last told of its window: the KWin
    // window it is (empty where none matched), how long its row is against
    // the length it has now along the edge (0 where not told), and how thick
    // what it wears needs the panel to be (0: no thicker than set; -1: not
    // told, or not known yet), with that look (wornLook).
    struct NativeHostReport
    {
        QString windowId;
        int natural = 0;
        int slot = 0;
        int thick = -1;
        QString wearing;
        // Where Plasma holds the window, and whether Plasma was asked about
        // the room on its edge since the panel was last shown further in.
        QRectF bounds;
        bool roomAsked = false;
    };
    QHash<QString, NativeHostReport> m_nativeHostReports;
    // Where Plasma was last asked to stand each of its panels, and its two
    // length limits and its thickness then.
    struct NativeEdgeAsked
    {
        QString edge;
        ArchDock::EdgeWritten written;
        ArchDock::NativePanelAlignment alignment = ArchDock::NativePanelAlignment::Center;
        int minimumLength = 0;
        int maximumLength = 0;
        bool grows = false;
        // Nothing while the thickness its look needs was not known: Plasma
        // may hold it thicker then.
        std::optional<int> thickness;
    };
    QHash<QString, NativeEdgeAsked> m_nativeEdgeAsked;
    // Where on another screen a panel's window was when Plasma was last asked
    // to bring it back: asked once for each such place, until it is back.
    QHash<QString, std::pair<QString, QRectF>> m_broughtBackFrom;
    // The edges are planned again a moment after a report or a Plasma panel
    // window changes, once for a burst of them.
    QTimer m_edgePlanTimer;
    // Plasma decides about a panel's room 200 ms after the panel moves; one
    // still shown further in some time after that stays there.
    QTimer m_edgeRoomTimer;
    // Free panels as drawn on the screen, with the room each one's folder
    // opening needs (reportFreePanelArea).
    QHash<QString, QVariantMap> m_freePanelAreas;
    // Free panels whose place is read a moment later (savePlaceOfNewFreePanel).
    QSet<QString> m_placesAwaited;
    // Free panels that moved on a desktop no screen shows.
    QSet<QString> m_placesOutOfSight;
    // What a 3D free panel's tilt leaves of its track (reportPanelSeenRoom).
    QHash<QString, double> m_panelSeenRoom;
    [[nodiscard]] double seenRoomFactor(const ArchDock::PanelDefinition &definition) const;
    // The same once `candidate` is drawn, where its size differs from the
    // panel as it was measured (`measured`, or always without one).
    [[nodiscard]] double predictedSeenRoom(const ArchDock::PanelDefinition &candidate,
                                           const ArchDock::PanelDefinition *measured = nullptr) const;
    QHash<QString, QVariantMap> m_panelPresentationStates;
    QHash<QString, QString> m_pendingPresentationRequests;
    qulonglong m_presentationRequestRevision = 0;
    qulonglong m_dockRevision = 0;
    qulonglong m_dockEntriesRevision = 0;
    qulonglong m_nativePlacementRevision = 0;
    qulonglong m_nativeVisibilityRevision = 0;
    QHash<QString, QVariantMap> m_nativePanelPlacementResults;
    QHash<QString, QVariantMap> m_nativePanelVisibilityResults;
    QHash<QString, QString> m_nativePanelVisibilityStateCache;
    int m_nativePanelRecoveryGeneration = 0;
    bool m_nativePanelRecoveryActive = false;
    // From recovery passes being asked for until the last of them begins.
    bool m_nativePanelRecoveryDue = false;
    // Since the passes were asked for.
    QElapsedTimer m_nativePanelRecoveryClock;
    // A pass was left out while a profile was applied or waited to be
    // recovered, or could make no missing panel while an update held changes.
    bool m_nativePanelRecoveryHeld = false;
    bool m_settingsTransactionAdoptionActive = false;

    // Arch Dock's own bars: edge panels whose host is the bar host rather
    // than Plasma. Their list is sent to the bar host when it changes, and
    // the bar host is kept running while there are bars.
    [[nodiscard]] bool barHosted(const QString &panelId) const;
    [[nodiscard]] bool restsCollapsed(const QString &panelId) const;
    // Whether the panel hides by itself, as toggleAutoHide() turns it on.
    [[nodiscard]] bool autoHides(const QString &panelId) const;
    // Remembers how the panel hid before that; an empty mode forgets it.
    void keepModeBeforeAutoHide(const QString &panelId, const QString &mode);
    void scheduleBarRecordsUpdate();
    void publishBarRecords();
    // A moving window reports on every frame: the bar host is told of
    // window changes at most every few frames, and only while there are bars.
    void scheduleBarWindowsUpdate();
    // A bar's visibility needs nothing from Plasma: what the caller asks to
    // keep is saved, and the bar host shows or hides the bar from it.
    bool persistBarVisibility(const QString &panelId,
                              std::optional<ArchDock::PanelVisibilityMode> requestedMode,
                              const QVariantMap &persistValues);
    // A bar's dock and Plasma widgets, as its record keeps them, and a new
    // list saved; the bar host follows the record.
    [[nodiscard]] QList<ArchDock::Bars::BarWidget> barWidgetsOf(const QString &panelId) const;
    bool setBarWidgets(const QString &panelId, const QList<ArchDock::Bars::BarWidget> &widgets);
    // The keys of the widgets removed from each bar while a preset was tried
    // on it, and what takes them out of its record once no trial runs there.
    QHash<QString, QStringList> m_widgetsRemovedInTrials;
    void takeOutWidgetsRemovedInTrials();
    // The installed Plasma widgets a bar can hold, by plugin id (each a map
    // of its name, icon, description and category), read once and again
    // whenever the list for Panel Studio is asked for, or a widget to add is
    // not in it.
    const QVariantMap &installedBarWidgets(bool reread = false) const;
    BarHostSupervisor m_barHost;
    // The Update button (Panel Studio > Updates).
    ArchDock::Updates::ArchDockUpdates *m_updates = nullptr;
    QTimer m_barRecordsTimer;
    QString m_barRecordsJson;
    // The removed bars brought back since Arch Dock started: each one's new
    // id, and the id it had (BarRecord::formerId).
    QHash<QString, QString> m_formerBarIds;
    // How the panels hid that toggleAutoHide() turned to auto-hide, for as
    // long as they are set to it; also kept in the settings.
    QHash<QString, QString> m_modesBeforeAutoHide;
    // The bars made for Plasma's Add Panel menu, by their templates' tokens,
    // and the tokens of those Panel Studio told have to wait.
    QHash<QString, QString> m_templateBars;
    QSet<QString> m_templatesWaiting;
    QTimer m_barWindowsTimer;
    mutable QVariantMap m_installedBarWidgets;
    mutable bool m_installedBarWidgetsRead = false;
    // The edges of each screen last found to hold a panel of Plasma's own.
    mutable QHash<int, QStringList> m_plasmasOwnPanelEdges;
};
