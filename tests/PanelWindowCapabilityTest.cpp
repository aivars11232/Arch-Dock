#include "model/PanelIconCapacity.h"
#include "content/OverlayModel.h"
#include "updates/ArchDockUpdates.h"
#include "updates/UpdateHold.h"
#include "model/PanelCapabilityResolver.h"
#include "RendererBuildConfig.h"
#include "QmlGarbageCollector.h"
#include "model/PanelDefinition.h"
#include "model/PanelSettingsSchema.h"
#include "PanelRegistry.h"
#include "panel/PanelWindow.h"
#include "panel/ProfileManager.h"
#include "IntentionalStop.h"
#include "persistence/RemovedPanelStore.h"
#include "presets/PresetPreviewSession.h"
#include "themes/ThemePackage.h"
#include "ScreenIdentity.h"
#include "WindowModel.h"
#include "FakePlasmaHost.h"

#include <limits>
#include <KPluginMetaData>

#include <QDir>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJSValue>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QtQuickTest>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QScreen>
#include <QScopeGuard>
#include <QSaveFile>
#include <QSGRendererInterface>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QWheelEvent>
#include <QtMath>
#include <QtTest>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <functional>

namespace
{

QByteArray canonicalBytes(const QVariantMap &value)
{
    return QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact);
}

QVariantMap settingsSnapshot()
{
    QSettings settings;
    settings.sync();
    QVariantMap result;
    const QStringList keys = settings.allKeys();
    for (const QString &key : keys)
    {
        result.insert(key, settings.value(key));
    }
    return result;
}

ArchDock::CapabilityResolution directResolution(
    const ArchDock::PanelDefinition &definition)
{
    return ArchDock::PanelCapabilityResolver::resolve(
        definition,
        ArchDock::PanelCapabilityResolver::productionHostProfile(
            definition.host.kind),
        ArchDock::PanelCapabilityResolver::proceduralThemeProfile(),
        ArchDock::PanelCapabilityResolver::productionRenderers(),
        ArchDock::PanelCapabilityResolver::productionPlatform());
}

QSet<QString> fieldKeys(const QVariantList &fields)
{
    QSet<QString> result;
    for (const QVariant &value : fields)
    {
        result.insert(value.toMap().value(QStringLiteral("key")).toString());
    }
    return result;
}

QVariantMap fieldByKey(const QVariantList &fields, const QString &key)
{
    for (const QVariant &value : fields)
    {
        const QVariantMap field = value.toMap();
        if (field.value(QStringLiteral("key")).toString() == key)
        {
            return field;
        }
    }
    return {};
}

QQuickItem *visibleItem(QQuickWindow *window, const QString &name)
{
    QList<QQuickItem *> pending{window->contentItem()};
    while (!pending.isEmpty()) {
        auto *item = pending.takeLast();
        if (item->isVisible() && item->objectName() == name) return item;
        pending.append(item->childItems());
    }
    return nullptr;
}

// The Studio truth matrix (tests/data/studio-truth-matrix.json).
QVariantMap truthMatrixFixture()
{
    QFile file(QTest::qFindTestData(QStringLiteral("data/studio-truth-matrix.json"),
                                    __FILE__, __LINE__));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

QString sourceText(const QString &relativePath)
{
    QFile file(QTest::qFindTestData(QStringLiteral("../") + relativePath, __FILE__, __LINE__));
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString{};
}

bool sameValue(const QVariant &left, const QVariant &right)
{
    return QJsonValue::fromVariant(left) == QJsonValue::fromVariant(right);
}

// Arch Dock's routine passes over its panels after a change: the screen pass
// a tenth of a second after a screen or its free area changes, and the
// recovery passes half a second, two and five seconds after it or after a
// change of a panel's place, size or hiding. Each puts a panel Plasma holds
// back where Arch Dock keeps it, so a test of what a fix does calls this
// first: it returns once none of them is still to come (false if they go on
// for 20 seconds), and what the test then sees is the fix's own doing.
bool panelPassesOver(PanelWindow &window)
{
    return QTest::qWaitFor([&window] { return !window.panelPassesDueForTesting(); }, 20000);
}

// One panel drawn the way the applet draws it (tests/TruthMatrixPanel.qml),
// grabbed once it has come to rest.
class TruthFrame
{
public:
    TruthFrame(QQmlEngine &engine, bool freeSurface, bool vertical, const QVariantMap &configuration)
    {
        QQmlComponent component(&engine, QUrl::fromLocalFile(QTest::qFindTestData(
            QStringLiteral("TruthMatrixPanel.qml"), __FILE__, __LINE__)));
        if (!component.isReady()) {
            m_error = component.errorString();
            return;
        }
        m_window = std::make_unique<QQuickWindow>();
        m_window->setColor(QColor(QStringLiteral("#101418")));
        // Entries are created with the configuration they draw, as in the
        // applet, whose delegates require their values when they are made.
        m_item.reset(qobject_cast<QQuickItem *>(component.createWithInitialProperties(
            {{QStringLiteral("freeSurface"), freeSurface}, {QStringLiteral("vertical"), vertical},
             {QStringLiteral("configuration"), configuration}})));
        if (!m_item) {
            m_error = component.errorString();
            return;
        }
        // A host of fixed size, the panel's own with room to grow, with the
        // scene centred in it: an icon growing under the pointer stays under
        // it, as on the desktop.
        m_item->setParentItem(m_window->contentItem());
        const QSize host(qCeil(m_item->width()) + 240, qCeil(m_item->height()) + 200);
        m_item->setProperty("hostWidth", host.width());
        m_item->setProperty("hostHeight", host.height());
        m_window->resize(host);
        m_window->show();
        if (!QTest::qWaitForWindowExposed(m_window.get()))
            m_error = QStringLiteral("the harness window was never exposed");
    }

    QString error() const { return m_error; }
    QQuickItem *item() const { return m_item.get(); }
    // Qt Quick's software renderer draws no shader effects.
    bool softwareRenderer() const
    {
        return m_window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software;
    }

    // The resting frame, with the pointer away or over one entry, moved there
    // as a person moves it. It is drawn as for a person with reduced motion
    // and without tooltips, so that every frame comes to rest; motion and
    // tooltips are proven by their own runtime properties. A frame that still
    // equals the reference is given time for a late paint: the procedural
    // surface paints on a worker thread.
    QImage draw(QVariantMap configuration, int hoveredIndex, const QImage &reference = {})
    {
        configuration.insert(QStringLiteral("reducedMotion"), true);
        configuration.insert(QStringLiteral("showTooltips"), false);
        m_item->setProperty("configuration", configuration);
        QImage last;
        QElapsedTimer timer;
        timer.start();
        // The pointer is aimed once and held there, as a hand holds it while
        // the icon under it grows.
        QPoint pointer(1, 1);
        bool aimed = hoveredIndex < 0;
        QElapsedTimer late;
        while (timer.elapsed() < 4000) {
            (void)QQuickTest::qWaitForPolish(m_window.get());
            if (!aimed) {
                QVariant point;
                QMetaObject::invokeMethod(m_item.get(), "entryPoint", Q_RETURN_ARG(QVariant, point),
                                          Q_ARG(QVariant, hoveredIndex));
                pointer = point.toPointF().toPoint();
                aimed = true;
            }
            QTest::mouseMove(m_window.get(), pointer);
            QTest::qWait(25);
            const QImage frame = m_window->grabWindow();
            if (!last.isNull() && frame == last) {
                if (reference.isNull() || frame != reference)
                    return frame;
                if (!late.isValid())
                    late.start();
                if (late.elapsed() > 800)
                    return frame;
                continue;
            }
            m_unsettled = {last, frame};
            last = frame;
        }
        return {};
    }

    // The last two different frames of a draw that never came to rest.
    QPair<QImage, QImage> unsettled() const { return m_unsettled; }

    // A frame every later draw is compared with: drawn until two draws agree,
    // so that no late paint is mistaken for a change.
    QImage reference(const QVariantMap &configuration, int hoveredIndex)
    {
        QImage previous = draw(configuration, hoveredIndex);
        for (int attempt = 0; attempt < 3 && !previous.isNull(); ++attempt) {
            const QImage next = draw(configuration, hoveredIndex, previous);
            if (next == previous)
                return next;
            previous = next;
        }
        return {};
    }

private:
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QQuickItem> m_item;
    QString m_error;
    QPair<QImage, QImage> m_unsettled;
};

// A different valid value for a shown field: the fixture's, or one its
// control offers.
QVariant truthChangedValue(const QVariantMap &field, const QVariant &current, const QVariantMap &effect)
{
    const QStringList choices = field.value(QStringLiteral("choices")).toStringList();
    if (effect.contains(QStringLiteral("value"))) {
        const QVariant value = sameValue(effect.value(QStringLiteral("value")), current)
            ? effect.value(QStringLiteral("alternate")) : effect.value(QStringLiteral("value"));
        // A choice this panel does not offer gives way to one it does.
        if (choices.isEmpty() || choices.contains(value.toString()))
            return value;
    }
    const QString type = field.value(QStringLiteral("type")).toString();
    const QString control = field.value(QStringLiteral("control")).toString();
    if (type == QStringLiteral("boolean") || control == QStringLiteral("switch"))
        return !current.toBool();
    if (!choices.isEmpty()) {
        for (const QString &choice : choices)
            if (choice != current.toString())
                return choice;
        return {};
    }
    if (control == QStringLiteral("color"))
        return current.toString().compare(QStringLiteral("#c83c3c"), Qt::CaseInsensitive) == 0
            ? QStringLiteral("#3cc85a") : QStringLiteral("#c83c3c");
    const QVariant minimum = field.value(QStringLiteral("minimumValue"));
    const QVariant maximum = field.value(QStringLiteral("maximumValue"));
    const double low = minimum.isValid() ? minimum.toDouble() : current.toDouble() - 100;
    const double high = maximum.isValid() ? maximum.toDouble() : current.toDouble() + 100;
    const double delta = effect.contains(QStringLiteral("delta"))
        ? effect.value(QStringLiteral("delta")).toDouble() : (high - low) / 4;
    double next = current.toDouble() + delta;
    if (next > high)
        next = current.toDouble() - delta;
    next = qBound(low, next, high);
    if (type == QStringLiteral("integer"))
        return int(qRound(next));
    return next;
}

}


// A stand-in for the Update button's updater: the properties and calls Panel
// Studio uses, with no network and no password window.
class StandInUpdater final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool offered MEMBER offered CONSTANT)
    Q_PROPERTY(QString runningVersion MEMBER runningVersion CONSTANT)
    Q_PROPERTY(QString state MEMBER state NOTIFY changed)
    Q_PROPERTY(QString step MEMBER step NOTIFY changed)
    Q_PROPERTY(QString line MEMBER line NOTIFY changed)
    Q_PROPERTY(QString lineCode MEMBER lineCode NOTIFY changed)
    Q_PROPERTY(QString details MEMBER details NOTIFY changed)
    Q_PROPERTY(QString lastLooked MEMBER lastLooked NOTIFY changed)
    Q_PROPERTY(QString foundVersion MEMBER foundVersion NOTIFY changed)
    Q_PROPERTY(QString releasedOn MEMBER releasedOn NOTIFY changed)
    Q_PROPERTY(qint64 downloadSize MEMBER downloadSize NOTIFY changed)
    Q_PROPERTY(QStringList noteTitles MEMBER noteTitles NOTIFY changed)
    Q_PROPERTY(QString notes MEMBER notes NOTIFY changed)
    Q_PROPERTY(qint64 received MEMBER received NOTIFY changed)
    Q_PROPERTY(bool canUpdate MEMBER canUpdate NOTIFY changed)
    Q_PROPERTY(bool canStop MEMBER canStop NOTIFY changed)
    Q_PROPERTY(bool canRestart MEMBER canRestart NOTIFY changed)
    Q_PROPERTY(QString installLine MEMBER installLine NOTIFY changed)
    Q_PROPERTY(QString releasesPage MEMBER releasesPage NOTIFY changed)
    Q_PROPERTY(bool holdsSettings MEMBER holdsSettings NOTIFY changed)
    Q_PROPERTY(bool checkAutomatically MEMBER checkAutomatically NOTIFY changed)
    Q_PROPERTY(bool attention MEMBER attention NOTIFY changed)

public:
    using QObject::QObject;
    bool offered = true;
    QString runningVersion = QStringLiteral("0.1.1-55");
    QString state = QStringLiteral("found");
    QString step;
    QString line;
    QString lineCode;
    QString details;
    QString lastLooked;
    QString foundVersion = QStringLiteral("0.1.1-56");
    QString releasedOn = QStringLiteral("3 Dec 2026");
    qint64 downloadSize = 34127137;
    QStringList noteTitles{QStringLiteral("The bars no longer flicker.")};
    QString notes = QStringLiteral("- **The bars no longer flicker.**");
    qint64 received = 0;
    bool canUpdate = true;
    bool canStop = false;
    bool canRestart = true;
    QString installLine;
    QString releasesPage;
    bool holdsSettings = false;
    bool checkAutomatically = true;
    bool attention = true;
    int looks = 0;
    int updates = 0;
    int restarts = 0;
    Q_INVOKABLE void check() { ++looks; }
    Q_INVOKABLE void update() { ++updates; }
    Q_INVOKABLE void stop() {}
    Q_INVOKABLE void restartArchDock() { ++restarts; }
    Q_INVOKABLE void pageOpened() {}
    void hold(bool held)
    {
        holdsSettings = held;
        Q_EMIT changed();
    }

Q_SIGNALS:
    void changed();
};

// Plasma's shell played by the test on the private bus of cover-hiding-test
// and plasma-edit-test: Arch Dock's scripts reach it, never a desktop. The
// hiding is played (FakePlasmaHost), and the panel's placement when a test
// asks (playsPlacement), a preset trial's scripts and the panel's Arch Dock
// widget going and being put back with it; every other script fails as one
// Plasma could not run, so no panel is found or made. A second Plasma panel
// is played too where a test holds one (`second`).
class StandInPlasmaShell final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.PlasmaShell")

public:
    ArchDockTest::FakePlasmaHost host;
    // A second Plasma panel, number 43 with its dock 44 and the owner's mark
    // "second-panel-test", for tests of two panels on one edge
    // (holdSecondEditedPanel): the scripts that name it are answered from
    // its own values, as the first panel's are from `host`. Its dock never
    // goes, and no preset is tried on it.
    struct SecondPanel
    {
        bool held = false;
        // The Arch Dock panel it holds.
        QString panel;
        ArchDockTest::FakePlasmaHost host;
    };
    SecondPanel second;
    // The scripts that set a panel's hiding or switched it off or on.
    int hidingWrites = 0;
    // The panels Plasma was asked to decide about the room of again.
    QStringList roomAsked;
    // The edges of the first screen where a panel of Plasma's own stands,
    // and whether Plasma says so when asked.
    QStringList plasmasEdges;
    bool tellsPlasmasEdges = true;
    // Whether the scripts that read or set the panel's edge, thickness,
    // alignment and lengths are played too.
    bool playsPlacement = false;
    // The Arch Dock panel the Plasma panel held is (holdEditedPanel).
    QString heldPanel = QStringLiteral("bottom");
    // The type of the panel's dock, which a preset tried on the panel reads
    // and puts back.
    QString panelType;
    // The keys of the panel the last put-back of a trial wrote, as its
    // script lists them.
    QStringList trialKeysWritten;
    // Whether the panel's Arch Dock widget is there (holdEditedPanel: 42),
    // as Plasma deletes it once its removal can no longer be undone; one
    // put back gets the next id, and is counted, unless Plasma refuses it
    // (refusesDock).
    bool dockPresent = true;
    int dockId = 42;
    int dockAttaches = 0;
    bool refusesDock = false;
    // Whether Plasma removes the panel held when Arch Dock asks it to, and
    // makes the one it asks for next (51, then 61 and so on, its dock's
    // number one more); off, it refuses both, as while its layout is locked.
    bool removesAndMakes = false;
    // The panel held: its number and its owner's mark, and whether it is
    // there.
    int panelNumber = 41;
    QString ownersMark = QStringLiteral("cover-hiding-test");
    bool panelPresent = true;
    // The panels removed, and the edge each panel made was put on by the
    // script that made it.
    int removals = 0;
    QStringList madeOn;
    // Called while a widget is put in: the new widget's first report can
    // come then (inside a recovery pass, Arch Dock answers other calls
    // while Plasma puts the widget in).
    std::function<void()> whileDockPutIn;
    // The most changes an update counted as under way (UpdateHold) while
    // Arch Dock asked this shell something.
    int mostChangesUnderWay = 0;

    // Plasma's hiding for the panel (or `plasma`'s), then 1 while it is
    // switched off: "autohide|0".
    QString state() const { return state(host); }
    static QString state(const ArchDockTest::FakePlasmaHost &plasma)
    {
        static const QStringList hiding{QStringLiteral("none"), QStringLiteral("autohide"),
                                        QStringLiteral("dodgewindows"),
                                        QStringLiteral("windowsgobelow")};
        return QStringLiteral("%1|%2")
            .arg(hiding.value(plasma.values.value(QStringLiteral("hiding"))))
            .arg(plasma.values.value(QStringLiteral("temporaryHidden")));
    }

    // Where Plasma holds the panel (or `plasma`): its edge, thickness and
    // hiding, "left|92|autohide".
    QString held() const { return held(host); }
    static QString held(const ArchDockTest::FakePlasmaHost &plasma)
    {
        return QStringLiteral("%1|%2|%3")
            .arg(edges().value(plasma.values.value(QStringLiteral("edge"))))
            .arg(plasma.values.value(QStringLiteral("height")))
            .arg(state(plasma).section(QLatin1Char('|'), 0, 0));
    }

    // Where along its edge Plasma holds the panel (or `plasma`) and how
    // long: its alignment, offset, length mode, lower and upper length
    // limits and the length Plasma shows, "left|100|custom|600|600|600".
    QString place() const { return place(host); }
    static QString place(const ArchDockTest::FakePlasmaHost &plasma)
    {
        const auto value = [&plasma](const char *key)
        {
            return plasma.values.value(QLatin1String(key));
        };
        return QStringLiteral("%1|%2|%3|%4|%5|%6")
            .arg(alignments().value(value("alignment")))
            .arg(value("offset"))
            .arg(lengthModes().value(value("lengthMode")))
            .arg(value("minimumLength"))
            .arg(value("maximumLength"))
            .arg(plasma.shown());
    }

public Q_SLOTS:
    QString evaluateScript(const QString &script)
    {
        mostChangesUnderWay =
            std::max(mostChangesUnderWay, ArchDock::Updates::UpdateHold::changesUnderWay());
        if (script.contains(QStringLiteral("var names = ['top','bottom','left','right'];")))
        {
            int held = 0;
            for (const QString &edge : std::as_const(plasmasEdges))
            {
                held |= 1 << edges().indexOf(edge);
            }
            return QStringLiteral("ARCHDOCK_RESULT:%1").arg(tellsPlasmasEdges ? held : -1);
        }
        if (const std::optional<int> answer = playsPlacement ? recoveryAnswer(script) : std::nullopt)
        {
            return QStringLiteral("ARCHDOCK_RESULT:%1").arg(*answer);
        }
        // A preset tried on the panel reads where Plasma holds it and the
        // type of its dock, and puts them back when the trial is over.
        if (playsPlacement && script.contains(QStringLiteral("panelById(41)")) &&
            script.contains(QStringLiteral("\"cover-hiding-test\"")))
        {
            if (script.contains(QStringLiteral("ARCHDOCK_PREVIEW_HOST:")))
            {
                return QStringLiteral("ARCHDOCK_PREVIEW_HOST:") +
                    QString::fromUtf8(QJsonDocument(trialState()).toJson(QJsonDocument::Compact));
            }
            if (script.contains(QStringLiteral("var state = JSON.parse(")))
            {
                return QStringLiteral("ARCHDOCK_RESULT:%1").arg(putTrialStateBack(script) ? 1 : 0);
            }
        }
        if (script.contains(QStringLiteral("panel.hiding = 'dodgewindows';panel.hiding = 'none';")))
        {
            roomAsked.append(script.contains(QStringLiteral("panelById(43)")) ? second.panel : heldPanel);
            return QStringLiteral("ARCHDOCK_RESULT:1");
        }
        const bool hiding = script.contains(QStringLiteral("var actualHiding")) &&
            script.contains(QStringLiteral("var temporaryCode"));
        // The adapter's scripts for one panel all begin so.
        const bool placement = playsPlacement &&
            script.startsWith(QStringLiteral("var result = (function() {try {var panel = panelById("));
        if (!hiding && !placement)
        {
            return QStringLiteral("ARCHDOCK_RESULT:-1003");
        }
        if (hiding && (script.contains(QStringLiteral("panel.hiding = ")) ||
                       script.contains(QStringLiteral("panel.writeConfig('temporaryHidden'"))))
        {
            ++hidingWrites;
        }
        ArchDockTest::FakePlasmaHost &plasma =
            second.held && script.contains(QStringLiteral("panelById(43)")) ? second.host : host;
        return QStringLiteral("ARCHDOCK_RESULT:%1").arg(plasma.execute(script).value_or(-1003));
    }

private:
    static const QStringList &edges()
    {
        static const QStringList names{QStringLiteral("top"), QStringLiteral("bottom"),
                                       QStringLiteral("left"), QStringLiteral("right")};
        return names;
    }

    // Plasma's names for the alignments and the ways a length is set, in
    // the order of the stand-in's numbers for them.
    static const QStringList &alignments()
    {
        static const QStringList names{QStringLiteral("left"), QStringLiteral("center"),
                                       QStringLiteral("right")};
        return names;
    }

    static const QStringList &lengthModes()
    {
        static const QStringList names{QStringLiteral("fit"), QStringLiteral("custom"),
                                       QStringLiteral("fill")};
        return names;
    }

    // What a preset trial reads of the panel, as Plasma's panel properties
    // name it.
    QJsonObject trialState() const
    {
        const auto value = [this](const char *key)
        {
            return host.values.value(QLatin1String(key));
        };
        return QJsonObject{
            {QStringLiteral("location"), edges().value(value("edge"))},
            {QStringLiteral("screen"), value("screen")},
            {QStringLiteral("alignment"), alignments().value(value("alignment"))},
            {QStringLiteral("offset"), value("offset")},
            {QStringLiteral("height"), value("height")},
            {QStringLiteral("minimumLength"), value("minimumLength")},
            {QStringLiteral("maximumLength"), value("maximumLength")},
            {QStringLiteral("length"), value("length")},
            {QStringLiteral("lengthMode"), lengthModes().value(value("lengthMode"))},
            {QStringLiteral("panelType"), panelType},
        };
    }

    // The trial's restore names what to go back to in a JSON string.
    bool putTrialStateBack(const QString &script)
    {
        static const QRegularExpression quoted(
            QStringLiteral("JSON\\.parse\\((\"(?:[^\"\\\\]|\\\\.)*\")\\)"));
        const QRegularExpressionMatch found = quoted.match(script);
        if (!found.hasMatch())
        {
            return false;
        }
        const QString text =
            QJsonDocument::fromJson(QStringLiteral("[%1]").arg(found.captured(1)).toUtf8())
                .array().at(0).toString();
        const QJsonObject state = QJsonDocument::fromJson(text.toUtf8()).object();
        const QMap<QString, std::pair<QString, QStringList>> named{
            {QStringLiteral("location"), {QStringLiteral("edge"), edges()}},
            {QStringLiteral("alignment"), {QStringLiteral("alignment"), alignments()}},
            {QStringLiteral("lengthMode"), {QStringLiteral("lengthMode"), lengthModes()}},
        };
        // Only the keys the script writes, in its list of them.
        static const QRegularExpression listed(QStringLiteral("var keys = \\[([^\\]]*)\\]"));
        trialKeysWritten.clear();
        for (const QString &item : listed.match(script).captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts))
        {
            trialKeysWritten.append(item.trimmed().remove(QLatin1Char('\'')));
        }
        if (trialKeysWritten.isEmpty())
        {
            return false;
        }
        for (const QString &key : std::as_const(trialKeysWritten))
        {
            if (!state.contains(key))
            {
                return false;
            }
            if (!named.contains(key))
            {
                host.values.insert(key, state.value(key).toInt());
                continue;
            }
            const int index = named.value(key).second.indexOf(state.value(key).toString());
            if (index < 0)
            {
                return false;
            }
            host.values.insert(named.value(key).first, index);
        }
        // Where Plasma is played, its panel's own length is bound to what
        // its widgets ask: a length written there is that again at once.
        if (host.playsPlasma)
        {
            host.values.insert(QStringLiteral("length"), host.content);
        }
        // The dock's type only where the script writes it to the panel's
        // own dock.
        if (dockPresent && script.contains(QStringLiteral("panel.widgetById(%1)").arg(dockId)) &&
            script.contains(QStringLiteral("dock.writeConfig('panelType', state.panelType)")))
        {
            panelType = state.value(QStringLiteral("panelType")).toString();
        }
        return true;
    }

    // A recovery pass looks for the panel by its owner's marks, then for its
    // dock, and asks whether the panel is Arch Dock's and switched off:
    // Plasma's answers for the panel held (holdEditedPanel: 41, its dock
    // 42), so that a pass reaches its placement, and for the second panel
    // where one is held (43, its dock 44). A dock that is gone
    // (dockPresent), as asked after by the check of a removal reported for
    // it, is put back by that check or by the last pass. These scripts
    // quote names as JSON does, in double quotes; a script that removes
    // the panel, or makes one, is played only where the test asks for it
    // (removesAndMakes).
    std::optional<int> recoveryAnswer(const QString &script)
    {
        if (script.contains(QStringLiteral("panel.remove()")))
        {
            if (!removesAndMakes || script.contains(QStringLiteral("panelById(43)")))
            {
                return std::nullopt;
            }
            return script.contains(QStringLiteral("new Panel")) ? panelMade(script) : panelRemoved(script);
        }
        // The second panel's scripts name its owner's mark or its number.
        if (second.held && (script.contains(QStringLiteral("\"second-panel-test\"")) ||
                            script.contains(QStringLiteral("panelById(43)"))))
        {
            bool present = true;
            int dock = 44;
            return panelAnswer(script, 43, QStringLiteral("second-panel-test"), second.panel, second.host,
                               present, dock);
        }
        if (!panelPresent)
        {
            // Gone, it is not found, neither by its number nor by its marks.
            return script.contains(QStringLiteral("String(panelById(%1) ? 1 : 0)").arg(panelNumber)) ? 0
                : script.contains(QStringLiteral("var candidates = panels();"))                      ? -1
                                                                                                     : -1003;
        }
        return panelAnswer(script, panelNumber, ownersMark, heldPanel, host, dockPresent, dockId);
    }

    // The panel held removed, where the script names it and its owner's mark.
    std::optional<int> panelRemoved(const QString &script)
    {
        if (!panelPresent || !script.contains(QStringLiteral("panelById(%1)").arg(panelNumber)) ||
            !script.contains(QStringLiteral("\"%1\"").arg(ownersMark)))
        {
            return -1;
        }
        panelPresent = false;
        dockPresent = false;
        ++removals;
        return 1;
    }

    // A panel made in the place of the one removed, with the marks the
    // script gives it.
    std::optional<int> panelMade(const QString &script)
    {
        const auto given = [&script](const QString &pattern)
        {
            return QRegularExpression(pattern).match(script).captured(1);
        };
        if (panelPresent)
        {
            return -1;
        }
        const QString edge = given(QStringLiteral("panel\\.location = \"([a-z]+)\";"));
        madeOn.append(edge.isEmpty() ? QStringLiteral("no edge given") : edge);
        panelNumber = 41 + 10 * int(madeOn.size());
        dockId = panelNumber + 1;
        ownersMark = given(QStringLiteral("panel\\.writeConfig\\('ownerToken', \"([^\"]+)\"\\)"));
        heldPanel = given(QStringLiteral("panel\\.writeConfig\\('panelId', \"([^\"]+)\"\\)"));
        panelPresent = true;
        dockPresent = true;
        // Plasma shows a new panel on its first free edge until told.
        host.values.insert(QStringLiteral("edge"), std::max(0, int(edges().indexOf(edge))));
        host.values.insert(QStringLiteral("hiding"), 0);
        host.values.insert(QStringLiteral("temporaryHidden"), 0);
        return panelNumber;
    }

    // Plasma's answer for one panel it holds: Plasma panel `id`, with the
    // owner's mark `token`, holding the Arch Dock panel `panel`, its dock
    // `dock` where `present`, its hiding in `plasma`.
    std::optional<int> panelAnswer(const QString &script, int id, const QString &token, const QString &panel,
                                   const ArchDockTest::FakePlasmaHost &plasma, bool &present, int &dock)
    {
        const bool held = script.contains(QStringLiteral("\"%1\"").arg(token));
        if (script.contains(QStringLiteral("var candidates = panels();")))
        {
            return held ? id : -1003;
        }
        if (!script.contains(QStringLiteral("panelById(%1)").arg(id)))
        {
            return std::nullopt;
        }
        // Whether the panel is there at all, and whether its dock is.
        if (script.contains(QStringLiteral("String(panelById(%1) ? 1 : 0)").arg(id)))
        {
            return 1;
        }
        if (script.contains(QStringLiteral("var owned = false;")))
        {
            return present && script.contains(QStringLiteral("widgetById(%1)").arg(dock)) ? 1 : 0;
        }
        if (script.contains(QStringLiteral("var docks = panel.widgets('org.archdock.dock');")))
        {
            if (!script.contains(QStringLiteral("\"%1\"").arg(panel)))
            {
                return -1003;
            }
            return present ? dock : -1;
        }
        // The dock put back: Arch Dock's old control widgets looked for
        // (none), the dock added, then checked.
        if (script.contains(QStringLiteral("'org.archdock.control'")))
        {
            return 0;
        }
        if (script.contains(QStringLiteral("var existing = panel.widgets('org.archdock.dock');")))
        {
            if (present)
            {
                return -2;
            }
            if (refusesDock)
            {
                return -1;
            }
            present = true;
            ++dockAttaches;
            ++dock;
            if (whileDockPutIn)
            {
                whileDockPutIn();
            }
            return dock;
        }
        if (script.contains(QStringLiteral("var matches = 0;")))
        {
            return present && script.contains(QStringLiteral("\"%1\"").arg(panel)) ? dock : -1;
        }
        if (script.contains(QStringLiteral("var owned = panel.readConfig('ownerToken', '')")))
        {
            return held ? 1 : 0;
        }
        if (script.contains(QStringLiteral("var temporaryHidden = ")))
        {
            const int temporary = plasma.values.value(QStringLiteral("temporaryHidden"));
            return temporary == 1 && plasma.values.value(QStringLiteral("hiding")) != 1 ? -2 : temporary;
        }
        return std::nullopt;
    }
};

// KWin's scripting played the same way: Arch Dock's window script is loaded
// and run without a KWin, or refused, as while KWin's scripting starts.
class StandInKWinScripting final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Scripting")

public:
    bool accepting = true;
    int loads = 0;
    int refusals = 0;

public Q_SLOTS:
    bool unloadScript(const QString &pluginName)
    {
        m_loaded.remove(pluginName);
        return true;
    }
    bool isScriptLoaded(const QString &pluginName)
    {
        return m_loaded.contains(pluginName);
    }
    int loadScript(const QString &, const QString &pluginName)
    {
        if (!accepting)
        {
            ++refusals;
            return -1;
        }
        ++loads;
        m_loaded.insert(pluginName);
        return 1;
    }

private:
    QSet<QString> m_loaded;
};

// The script KWin makes of it, at /Scripting/Script1.
class StandInKWinScript final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Script")

public Q_SLOTS:
    void run() {}
};

// The stand-ins on the private bus under Plasma's and KWin's names, with Arch
// Dock's own name taken too, so that the bus never starts the Arch Dock that
// is installed. Made before the Arch Dock under test and gone after it.
class CoverHidingBus final
{
public:
    StandInPlasmaShell shell;
    StandInKWinScripting scripting;
    StandInKWinScript script;

    // Empty once the stand-ins are on the bus, else why they are not.
    QString setUp()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_PRIVATE_BUS"))
        {
            return QStringLiteral("Runs as cover-hiding-test or plasma-edit-test, on a private bus.");
        }
        // Holding Arch Dock's name, the test is taken for the Arch Dock of
        // the session, which writes where XDG says: only the test's own
        // folders will do.
        for (const char *folder : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"})
        {
            if (!qEnvironmentVariable(folder).contains(QStringLiteral("/test-data/")))
            {
                return QStringLiteral("%1 is not one of the test's own folders.")
                    .arg(QLatin1String(folder));
            }
        }
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected() || !bus.interface())
        {
            return QStringLiteral("There is no private session bus.");
        }
        m_onBus = true;
        for (const QString &name : names())
        {
            if (bus.interface()->isServiceRegistered(name).value())
            {
                return QStringLiteral("%1 is taken: this is not a private test bus.").arg(name);
            }
        }
        if (!bus.registerObject(QStringLiteral("/PlasmaShell"), &shell,
                                QDBusConnection::ExportAllSlots) ||
            !bus.registerObject(QStringLiteral("/Scripting"), &scripting,
                                QDBusConnection::ExportAllSlots) ||
            !bus.registerObject(QStringLiteral("/Scripting/Script1"), &script,
                                QDBusConnection::ExportAllSlots))
        {
            return QStringLiteral("The stand-ins could not be put on the bus.");
        }
        for (const QString &name : names())
        {
            if (!bus.registerService(name))
            {
                return QStringLiteral("%1 could not be taken.").arg(name);
            }
            m_taken.append(name);
        }
        return {};
    }

    // KWin restarting: its name goes, and comes back.
    bool kwinLeaves()
    {
        return QDBusConnection::sessionBus().unregisterService(QStringLiteral("org.kde.KWin"));
    }
    bool kwinReturns()
    {
        return QDBusConnection::sessionBus().registerService(QStringLiteral("org.kde.KWin"));
    }

    // Plasma restarting: its name goes, and comes back.
    bool plasmaLeaves()
    {
        return QDBusConnection::sessionBus().unregisterService(QStringLiteral("org.kde.plasmashell"));
    }
    bool plasmaReturns()
    {
        return QDBusConnection::sessionBus().registerService(QStringLiteral("org.kde.plasmashell"));
    }

    ~CoverHidingBus()
    {
        if (!m_onBus)
        {
            return;
        }
        QDBusConnection bus = QDBusConnection::sessionBus();
        for (const QString &name : std::as_const(m_taken))
        {
            bus.unregisterService(name);
        }
        for (const QString &path : {QStringLiteral("/Scripting/Script1"),
                                    QStringLiteral("/Scripting"),
                                    QStringLiteral("/PlasmaShell")})
        {
            bus.unregisterObject(path);
        }
    }

private:
    static QStringList names()
    {
        return {QStringLiteral("org.kde.plasmashell"), QStringLiteral("org.kde.KWin"),
                QStringLiteral("org.archdock.ArchDock")};
    }

    bool m_onBus = false;
    QStringList m_taken;
};

class PanelWindowCapabilityTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void backendResolutionMatchesDirectResolverWithoutWrites();
    void editorSnapshotsExposeOnlyProjectedEditableState();
    void segmentsUseRevisionedTransactionsAndHostAuthority();
    void contentProvidersUseTransactionsAndVisibility();
    void studioStatusSamplesWithoutWakingPanels();
    void nativePanelObservationsRequireUniqueFrame();
    void windowsOffTheTaskListStillCoverBars();
    void windowsCoverPanels();
    void showDesktopUncoversPanels();
    void managedVersionTwoCapabilitiesDriveFallbackAndEditorVisibility();
    void rendererProjectionPreservesConsumedValuesWithoutProtectedState();
    void editorDraftResolutionIsReadOnlyAndCannotAuthorizeHiddenState();
    void builtInThemeCandidateCommitsThroughUnifiedTransaction();
    void builtInChassisCandidateProjectsIntoStudioAndRenderer();
    void builtInEnergyCandidateProjectsGlowAndTheme();
    void screenIdentityIsDerivedServerSideAndCannotBeForged();
    void compatibilityConfigurationSurfaceRemainsExactlyBounded();
    void rejectedCapabilityTransactionStopsBeforePersistenceAndHosts();
    void iconOverridesCommitResolveAndResetOneEntryOnly();
    void iconPropertiesPublicInteractionIsTransactional();
    void runningOnlyIconPropertiesAreUnavailable();
    void interactionGuardsReachTheHostVisibilityDecision();
    void coverPanelInUseIsDecidedWhenItsGuardsClear();
    void visibilityIsChangedWherePlasmasPanelStaysAsItIs();
    void coverPanelKeepsItsSettingWhileKWinIsAway();
    void coverPanelFollowsTheWindowsAgainAfterKWinIsBack();
    void coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding();
    void windowScriptIsLoadedWhenKWinComesUpLate();
    void plasmaEditsOfAPanelAreKept();
    void plasmaEditsArchDockDoesNotTakeArePutBack();
    void ownHidingIsNotTakenForAPlasmaEdit();
    void plasmaEditsWaitForStudioTrialsAndRemovals();
    void plasmaEditsOutliveTheirWidgetNotPlasma();
    void plasmaEditsWaitForProfilesNotForUpdates();
    void plasmaEditsKeepTheSpotAndLength_data();
    void plasmaEditsKeepTheSpotAndLength();
    void studioOffsetReachesPlasmaAtOnce_data();
    void studioOffsetReachesPlasmaAtOnce();
    void plasmaEditsOfTwoPanelsOnOneEdgeAreKept_data();
    void plasmaEditsOfTwoPanelsOnOneEdgeAreKept();
    void presetTrialLeavesAGrownPanelsLengthToPlasma();
    void plasmaPanelsMoveOnWhenAnEarlierOneGrows();
    void plasmaIsAskedAgainWhichPanelKeepsTheEdgesRoom();
    void aTallDecorationMakesItsPlasmaPanelThicker();
    void noPanelIsPutOnAnEdgeOfPlasmasOwnPanel();
    void switchedOffPanelsGiveTheirEdgeBack_data();
    void switchedOffPanelsGiveTheirEdgeBack();
    void aPanelPlasmaDoesNotRemoveIsHidden();
    void switchedOffPanelsHoldNothingUp();
    void presentationStateAndRequestsAreObservableThroughTheBackend();
    void presentationProfileIsPublishedForLaterPresets();
    void freePanelContentFollowsItsRecordAndOrdersItsOwnEntries();
    void freeFolderIconsUseNativeMetadata();
    void freePanelAreasAreShared();
    void panelsHoldTheIconsTheirShapeHasRoomFor();
    void edgePanelsHoldTwentyIcons();
    void studioOffersTheMobiusStrip();
    void decorationSettingsFollowTheDecoration();
    void tileSettingsFollowTheBareIconsOnADecoration();
    void hologramSettingsFollowEachPart();
    void studioHologramTabs();
    void panelGlowIsOfferedWhereItIsDrawn();
    void decorationSeatTakesAnIcon();
    void panelsNobodyNamedFollowTheirShape();
    void studioDraftsShowOnTheDesktopAtOnce();
    void studioChangesShowOnTheDesktopAtOnce();
    void profilePanelsAreEditedInTheProfileOnly();
    void studioEditsAProfilesPanel();
    void profilePanelsOfferTheirOwnVisibilityModes();
    void studioPageWheelInput();
    void studioPanelMotionControls();
    void tiltEditorsFollowTheSelectedRenderer();
    void edgePanelIn3DOffersItsOwnSettings();
    void edgePanelIn3DWearsItsOwnPanelpaper();
    void studioEdgePanelIn3DShowsItsPanelpaper();
    void edgeBandsOfferNoNeonOrAuroraGlow();
    void edgeAutoStandsIn3DOfferPedestalHeight();
    void globalReducedMotionReachesEveryDock();
    void emptyEdgePanelHoldsItsOwnItems();
    void emptyEdgePanelSegmentsHoldTheirOwnItems();
    void studioSegmentsListAnEmptyEdgePanelsOwnItems();
    void studioPreviewDrawsAnEmptyEdgePanelsOwnItems();
    void studioPreviewOfASkinnedOr3DEmptyEdgePanelDrawsItsItems();
    void studioSegmentMotionOnlyWithABackgroundOfItsOwn();
    void edgeIconSizeStopsWhereThePanelHoldsIt();
    void studioIconSizePictures();
    void edgePanelsOfferTheBarForWidgetsBeside();
    void edgeStandsWearingTheDecorationHideColourAndOpacity();
    void barsAreNotOffered3D();
    void studioHoldsTheEditedPanelShown();
    void idleRotateIsOfferedOnThreeDPanelsAlone();
    void platformOffRestoresTheCompleteFlatLook();
    void themeCardsResolveEachThemesOwnRenderer();
    void sceneEditAuditionsOnlyAFree3DPanel();
    void settingsLatencyOnTheOwners3DPanel();
    void threeDPanelTakesEveryLayout();
    void studioIconTiles_data();
    void studioIconTiles();
    void studioFolderItemNames_data();
    void studioFolderItemNames();
    void studioPlainSurfaceOffers3DWhereItWorks();
    void studioPicturesComeAndGo();
    void wholePanelRotationFieldsAreGatedByTheResolver();
    void studioMotionAndDirectionRows();
    void studioPagePictures();
    void settingsAudit();
    void studioDecorationPictures();
    void studioFollowUpPictures();
    void studioIconAppearanceOptionsAreTransactional();
    void studioTileParametersAreTransactional();
    void studioFolderShapeRows();
    void edgeFolderPopupsTakeTheirSettings();
    void emptyFreePanelShowsItsBehaviorPage();
    void emptyPanelsOfferNotificationsWhileHoldingApplications();
    void launcherEdgePanelsAndBarsOfferIndicators();
    void studioDropsAChangeToASettingThatWent();
    void studioPreviewPlaysHoverAnimations();
    void studioEdgePreviewPlaysTheHoveredIconsAnimation();
    void studioEdge3DPreviewPlaysHoverAnimations();
    void studioEdge3DPageOffersRenderQuality();
    void studioEdgePagePictures();
    void studioPreviewDrawsEdgePanelsAsTheyAre();
    void studioPreviewFollowsTheDraftedEdge();
    void studioPreviewDrawsProfileAndTrialPanelsOnTheirEdges();
    void studioEdge3DPreviewStandsOnItsOwnEdge();
    void studioEdgePreviewPictures();
    void standLooksLeaveOutPanelForms();
    void standsWearingTheDecorationHideColourAndOpacity();
    void folderStandSettingsShowOnlyWhereTheyAct();
    void meshSceneEditorIsGatedAndTransactional();
    void rendererSwitchRetainsOnlyUnchangedInactiveFields();
    void groupedWindowsFollowLiveKWinUpdates();
    void desktopLaunchIsBoundToTheSelectedPanelEntry();
    void folderRequestsValidatePanelAndChild();
    void studioPresetPagesBrowseWithoutChangingAnyPanel();
    void studioPresetListsMatchTheSelectedPanel();
    void profileServicePersistsAndHonorsPanelGuards();
    void profilesWorkAfterABarIsRemovedInEditMode();
    void studioPicksTheProfileJustMade();
    void presetAuditionGuardsAndInvalidRequestsLeaveNoWrites();
    void presetDefaultsDoNotRewriteExistingInstances();
    void screenSignalsCoalesceAndUtilityWindowFitsWorkArea();
    void closedStudioIsReleased();
    void studioArtworkPersistenceFailure_data();
    void studioArtworkPersistenceFailure();
    void studioEditsOnePanelAtATime();
    void barsFollowTheirRecords();
    void edgeMovesKeepThicknessAndLength();
    void plasmaPanelsAreAskedForTheirOwnSpot_data();
    void plasmaPanelsAreAskedForTheirOwnSpot();
    void plasmaPanelsStandPastEarlierOnesAtTheirEnd_data();
    void plasmaPanelsStandPastEarlierOnesAtTheirEnd();
    void plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot_data();
    void plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot();
    void studioOffersPlasmaPanelsTheirOwnOffset_data();
    void studioOffersPlasmaPanelsTheirOwnOffset();
    void studioOffersPlasmasThreeLengths_data();
    void studioOffersPlasmasThreeLengths();
    void studioOffersFitContentOnlyWhereNoPanelStandsBefore_data();
    void studioOffersFitContentOnlyWhereNoPanelStandsBefore();
    void plasmaPanelsAreAskedToFillOrToEndAtTheirSide_data();
    void plasmaPanelsAreAskedToFillOrToEndAtTheirSide();
    void lengthChoiceAndFitContentAgree_data();
    void lengthChoiceAndFitContentAgree();
    void studioEdgeMoveKeepsTheThickness();
    void removalReportsAndRefusals();
    void studioAddsBars();
    void presetTrialsOnANewPanelAreBars();
    void presetTrialsLeaveAPanelOnItsEdge();
    void newPanelTrialsOfferTheirBarsVisibilityModes();
    void barWidgetsFollowTheirOperations();
    void studioWidgetsPageEditsTheBar();
    void studioShowsEachSettingOnce();
    void ownersFreeCircleOffersOnlyWhatWorks();
    void studioTruthMatrixHarnessIsTheApplet();
    void dockWindowsAndBarPopupsFollowTheirRules();
    void studioUpdatesFollowTheUpdater();
    void studioSaysWhatPlasmaCutsOnAHidingPanel();
    void studioSwitchedOffControlsLookSwitchedOff();
    void updateGuardHoldsEveryChange();
    void updateControlsStayOffTheBus();
    void quitWaitsForTheUpdate();
    void quitDuringTheRestartSaysSo_data();
    void quitDuringTheRestartSaysSo();
    void openingStudioChecksRestartNeeded();
    void studioTruthMatrix_data();
    void studioTruthMatrix();

private:
    QTemporaryDir m_settingsDirectory;
};

void PanelWindowCapabilityTest::freeFolderIconsUseNativeMetadata()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QImage png(32, 32, QImage::Format_ARGB32);
    png.fill(Qt::red);
    const QString pngPath = files.filePath("custom icon.png");
    QVERIFY(png.save(pngPath));
    const QString svgPath = QFileInfo(QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg")).absoluteFilePath();
    const QString panel = registry->addFreePanel();
    const auto outcome = backend.applyPanelSettingsTransaction(panel,
        registry->panelDefinition(panel)->settingsRevision, {{"type", "launcher"}});
    QVERIFY(outcome.value("success").toBool());
    const QStringList icons{"folder-documents", svgPath, pngPath};
    for (int index = 0; index < icons.size(); ++index) {
        const QString folder = files.filePath("Folder " + QString::number(index));
        QVERIFY(QDir().mkpath(folder));
        QFile metadata(folder + "/.directory");
        QVERIFY(metadata.open(QIODevice::WriteOnly));
        metadata.write(("[Desktop Entry]\nIcon=" + icons[index] + "\n").toUtf8());
        metadata.close();
        QVERIFY(backend.addPanelEntries(panel, {QUrl::fromLocalFile(folder).toString()}));
        const auto rows = backend.dockEntriesForPanel(panel, "launcher");
        const auto entry = rows.last().toMap();
        QCOMPARE(entry.value("iconName").toString(), icons[index]);
        QCOMPARE(entry.value("baseIconName").toString(), icons[index]);
        QCOMPARE(entry.value("resolvedGlyph").toString(), icons[index]);
        QVERIFY(entry.value("isFolder").toBool());
        QCOMPARE(rows.size(), index + 1);
    }
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panel)->content.urls.size(), icons.size());
}

void PanelWindowCapabilityTest::freePanelAreasAreShared()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString first = registry->addFreePanel();
    const QString second = registry->addFreePanel();
    QVERIFY(!first.isEmpty() && !second.isEmpty() && first != second);
    // Each free panel's widget reports where it is drawn and the room its
    // folder's smallest opening needs; the others see it, it does not.
    QVERIFY(backend.reportFreePanelArea(first, 100, 200, 300, 150, 120));
    QVERIFY(backend.reportFreePanelArea(second, 700, 200, 250, 250, 180));
    const QVariantList seenByFirst = backend.freePanelAreas(first);
    QCOMPARE(seenByFirst.size(), 1);
    const QVariantMap other = seenByFirst.first().toMap();
    QCOMPARE(other.value("panelId").toString(), second);
    QCOMPARE(other.value("x").toDouble(), 700.0);
    QCOMPARE(other.value("width").toDouble(), 250.0);
    QCOMPARE(other.value("room").toDouble(), 180.0);
    QCOMPARE(backend.freePanelAreas(QString{}).size(), 2);
    // A later report replaces the earlier one.
    QVERIFY(backend.reportFreePanelArea(second, 720, 210, 250, 250, 180));
    QCOMPARE(backend.freePanelAreas(first).first().toMap().value("x").toDouble(), 720.0);
    // Only free panels, and only sane numbers.
    QVERIFY(!backend.reportFreePanelArea(QStringLiteral("bottom"), 0, 0, 100, 100, 50));
    QVERIFY(!backend.reportFreePanelArea(QStringLiteral("free-none"), 0, 0, 100, 100, 50));
    QVERIFY(!backend.reportFreePanelArea(first, 0, 0, 0, 100, 50));
    QVERIFY(!backend.reportFreePanelArea(first, 0, 0, 100, 100, -1));
    QVERIFY(!backend.reportFreePanelArea(first, std::numeric_limits<double>::quiet_NaN(), 0, 100, 100, 50));
    // A folder's contents carry the other panels' areas.
    const QVariantMap snapshot = backend.panelFolderSnapshot(first, QStringLiteral("free-url:file:///nowhere"));
    const QVariantList areas = snapshot.value("freePanelAreas").toList();
    QCOMPARE(areas.size(), 1);
    QCOMPARE(areas.first().toMap().value("panelId").toString(), second);
    // A removed panel is gone from what the others see.
    registry->removePanel(second);
    QVERIFY(!registry->panelIds().contains(second));
    QVERIFY(backend.freePanelAreas(first).isEmpty());
}

void PanelWindowCapabilityTest::panelsHoldTheIconsTheirShapeHasRoomFor()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values);
    };
    // A ring of radius 60 holds five icons of 52 pixels at a 16 pixel gap.
    QVERIFY(set({{"type", "launcher"}, {"layout", "circular"}, {"layoutRadius", 60}, {"iconSize", 52},
                 {"panelRotationMode", "none"}}).value("success").toBool());
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QStringList urls;
    for (int index = 0; index < 6; ++index) {
        const QString folder = files.filePath("Folder " + QString::number(index));
        QVERIFY(QDir().mkpath(folder));
        urls.append(QUrl::fromLocalFile(folder).toString());
    }
    QVERIFY(backend.addPanelEntries(panel, urls.mid(0, 5)));
    QVERIFY2(!backend.addPanelEntries(panel, urls.mid(5, 1)), "a sixth icon on a full ring");
    QVariantMap room = backend.panelIconRoom(panel);
    QCOMPARE(room.value("capacity").toInt(), 5);
    QCOMPARE(room.value("count").toInt(), 5);
    QCOMPARE(room.value("minimumRadius").toInt(), 55);
    // Panel Studio cannot make it smaller, nor its icons bigger, than its
    // icons fit; larger is fine, and then a sixth fits.
    QVariantMap refused = set({{"layoutRadius", 48}});
    QVERIFY(!refused.value("success").toBool());
    QCOMPARE(refused.value("errorCode").toString(), QStringLiteral("panel-too-small"));
    refused = set({{"iconSize", 80}});
    QCOMPARE(refused.value("errorCode").toString(), QStringLiteral("panel-too-small"));
    QCOMPARE(registry->panelDefinition(panel)->layout.radius, 60);
    QVERIFY(set({{"layoutRadius", 80}}).value("success").toBool());
    QVERIFY(backend.addPanelEntries(panel, urls.mid(5, 1)));
    // Its sliders stop where the icons would no longer fit.
    const QVariantList fields = backend.panelSettingsEditorSnapshot(panel, "studio")
        .value("panelFields").toList();
    const int needed = ArchDock::panelMinimumRadius(QStringLiteral("circular"), 6, 52, 6).value();
    QCOMPARE(fieldByKey(fields, "layoutRadius").value("minimumValue").toInt(), needed);
    const int largest = ArchDock::panelMaximumIconSize(QStringLiteral("circular"), 6, 80, 6).value();
    QCOMPARE(fieldByKey(fields, "iconSize").value("maximumValue").toInt(), largest);
    // What a tilt leaves of the track counts only for a panel drawn in 3D,
    // and only a free panel's widget reports it.
    QVERIFY(!backend.reportPanelSeenRoom("bottom", 0.5));
    QVERIFY(!backend.reportPanelSeenRoom(panel, 0.01));
    QVERIFY(backend.reportPanelSeenRoom(panel, 0.5));
    QCOMPARE(backend.panelIconRoom(panel).value("seen").toDouble(), 1.0);
    // Its flat widget reports all of the track.
    QVERIFY(backend.reportPanelSeenRoom(panel, 1.0));
    if (ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT)
    {
        QVERIFY(set({{"rendererTier", "true3d"}}).value("success").toBool());
        QVERIFY(backend.reportPanelSeenRoom(panel, 0.5));
        // Seen tilted to half its track, the six icons no longer fit: none
        // can be added, and the panel cannot be made any smaller.
        QCOMPARE(backend.panelIconRoom(panel).value("seen").toDouble(), 0.5);
        QVERIFY(backend.panelIconRoom(panel).value("capacity").toInt() < 6);
        QVERIFY(set({{"layoutRadius", 70}}).value("errorCode").toString() == QStringLiteral("panel-too-small"));
        QVERIFY(set({{"rendererTier", "procedural2d"}}).value("success").toBool());
    }
    // A row grows with its icons: no limit there.
    QVERIFY(set({{"layout", "horizontal"}}).value("success").toBool());
    QCOMPARE(backend.panelIconRoom(panel).value("capacity").toInt(), -1);
}

// An edge panel takes at most twenty icons, all the edge panels that share
// their launchers together and an Empty one on its own: a drop that would
// pass that is refused whole, and an application is not pinned past it. One
// already there needs no room, and one removed makes room for another.
void PanelWindowCapabilityTest::edgePanelsHoldTwentyIcons()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QStringList urls;
    for (int index = 0; index < 22; ++index) {
        const QString folder = files.filePath("Folder " + QString::number(index));
        QVERIFY(QDir().mkpath(folder));
        urls.append(QUrl::fromLocalFile(folder).toString());
    }
    const QString shared = QStringLiteral("bottom");
    const auto room = [&backend](const QString &panel, const char *what) {
        return backend.panelIconRoom(panel).value(QLatin1String(what)).toInt();
    };
    QCOMPARE(room(shared, "capacity"), 20);
    const int before = room(shared, "count");
    QVERIFY(before < 18);
    QVERIFY(backend.pinDockUrls(urls.mid(0, 18 - before)));
    QCOMPARE(room(shared, "count"), 18);
    QVERIFY2(!backend.pinDockUrls(urls.mid(18, 3)), "three more on a panel of eighteen");
    QCOMPARE(room(shared, "count"), 18);
    QVERIFY(backend.pinDockUrls(urls.mid(18, 2)));
    QCOMPARE(room(shared, "count"), 20);
    QVERIFY2(!backend.pinDockUrl(urls.at(20)), "a twenty-first icon");
    QVERIFY(backend.pinDockUrls({urls.at(18), urls.at(19)}));
    QCOMPARE(room(shared, "count"), 20);
    QVERIFY(backend.togglePinnedDockEntry(QStringLiteral("file:") + QUrl(urls.at(19)).toLocalFile()));
    QCOMPARE(room(shared, "count"), 19);
    QVERIFY(backend.pinPanelUrls(shared, {urls.at(20)}));
    QCOMPARE(room(shared, "count"), 20);

    // An Empty panel's own icons are counted apart from the shared ones.
    const QString own = QStringLiteral("top");
    QVERIFY(backend.applyPanelSettingsTransaction(own, registry->panelDefinition(own)->settingsRevision,
                                                  {{"type", "empty"}}).value("success").toBool());
    QCOMPARE(room(own, "count"), 0);
    QVERIFY(backend.pinPanelUrls(own, urls.mid(0, 20)));
    QVERIFY(!backend.pinPanelUrls(own, {urls.at(20)}));
    QCOMPARE(room(own, "count"), 20);
}

// Panel Studio offers a free panel the Möbius strip by name, as its layout
// and as its folders' opening; an edge panel's folders open a popup, which
// has no band to draw.
void PanelWindowCapabilityTest::studioOffersTheMobiusStrip()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto labelOf = [](const QVariantMap &field, const QString &value) {
        for (const QVariant &option : field.value("options").toList())
            if (option.toMap().value("value").toString() == value)
                return option.toMap().value("label").toString();
        return QString();
    };
    // A folder on it, so its folders' opening is a setting there.
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}}).value("success").toBool());
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QVERIFY(QDir().mkpath(files.filePath("Folder")));
    QVERIFY(backend.addPanelEntries(panel, {QUrl::fromLocalFile(files.filePath("Folder")).toString()}));
    const QVariantList fields = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
    QCOMPARE(labelOf(fieldByKey(fields, "layout"), "mobius"), QStringLiteral("Möbius Strip"));
    QCOMPARE(labelOf(fieldByKey(fields, "folderLayout"), "mobius"), QStringLiteral("Möbius Strip"));
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"layout", "mobius"}}).value("success").toBool());
    QCOMPARE(registry->panelDefinition(panel)->layout.pathType, QStringLiteral("mobius"));
    const QVariantList edge = backend.panelSettingsEditorSnapshot("bottom", "studio").value("panelFields").toList();
    QVERIFY(labelOf(fieldByKey(edge, "folderLayout"), "mobius").isEmpty());
}

// A flat panel can wear a decoration: its picker is offered, its motion and
// colours once one is worn, its speed while it animates; and then the flat
// look's own settings are not, the decoration being drawn in their place.
void PanelWindowCapabilityTest::decorationSettingsFollowTheDecoration()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto shown = [&](const QString &key) {
        const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
            .value("panelFields").toList(), key);
        return !field.isEmpty() && !field.value("inactive").toBool();
    };
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const QStringList motion{QStringLiteral("panelDecorationAnimation"), QStringLiteral("panelDecorationSpeed")};
    const QStringList colours{QStringLiteral("panelDecorationLight"), QStringLiteral("panelDecorationLightFinish"),
                              QStringLiteral("panelDecorationMain"), QStringLiteral("panelDecorationFinish"),
                              QStringLiteral("panelDecorationPalette"), QStringLiteral("panelDecorationMetal"),
                              QStringLiteral("panelDecorationMaterial"),
                              QStringLiteral("panelDecorationHue"), QStringLiteral("panelDecorationStrength"),
                              QStringLiteral("panelDecorationBrightness")};
    QVERIFY(shown("panelDecoration"));
    QVERIFY(shown("appearance"));
    for (const QString &key : motion + colours)
        QVERIFY2(!shown(key), qPrintable(key));

    QVERIFY(apply({{"panelDecoration", "starship-red-core"}}));
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("panelDecoration").toString(),
             QStringLiteral("starship-red-core"));
    QCOMPARE(registry->panelDefinition(panel)->toLegacyMap().value("panelDecoration").toString(),
             QStringLiteral("starship-red-core"));
    for (const QString &key : motion + colours)
        QVERIFY2(shown(key), qPrintable(key));
    for (const QString &key : {QStringLiteral("appearance"), QStringLiteral("color"), QStringLiteral("panelGlow"),
                               QStringLiteral("panelPicture"), QStringLiteral("lookMotionSpeed"),
                               QStringLiteral("glowIntensity")})
        QVERIFY2(!shown(key), qPrintable(key));

    // Its colours are kept as chosen; a palette is its colours in order.
    QVERIFY(apply({{"panelDecorationLight", "#33CC66"}, {"panelDecorationPalette", "#ff0000, #00ff00,#0000ff"},
                   {"panelDecorationMetal", "rose-gold"}}));
    const QVariantMap record = registry->panelDefinition(panel)->toLegacyMap();
    QCOMPARE(record.value("panelDecorationLight").toString().toLower(), QStringLiteral("#33cc66"));
    QCOMPARE(record.value("panelDecorationPalette").toString(), QStringLiteral("#ff0000, #00ff00,#0000ff"));
    QCOMPARE(record.value("panelDecorationMetal").toString(), QStringLiteral("rose-gold"));
    // A metal it does not offer is never kept.
    apply({{"panelDecorationMetal", "plutonium"}});
    const QStringList metals = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList(),
                                          "panelDecorationMetal").value("choices").toStringList();
    QVERIFY(metals.contains(QStringLiteral("rose-gold")));
    QVERIFY(metals.contains(registry->panelDefinition(panel)->toLegacyMap().value("panelDecorationMetal").toString()));

    // Still, it has no speed to set.
    QVERIFY(apply({{"panelDecorationAnimation", false}}));
    QVERIFY(!shown("panelDecorationSpeed"));
    QVERIFY(shown("panelDecorationAnimation"));

    // Taken off, the flat look is back with its settings.
    QVERIFY(apply({{"panelDecoration", ""}}));
    QVERIFY(shown("appearance"));
    for (const QString &key : motion + colours)
        QVERIFY2(!shown(key), qPrintable(key));

    // A 3D panel on a generated platform wears one too, in the platform's
    // place, whose colour then draws nothing; a Möbius strip, whose band
    // turns over, keeps its own.
    QVERIFY(apply({{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"}}));
    QVERIFY(shown("panelDecoration"));
    QVERIFY(shown("scene3DColor"));
    QVERIFY(apply({{"panelDecoration", "carina-nebula"}, {"panelDecorationAnimation", true}}));
    for (const QString &key : motion)
        QVERIFY2(shown(key), qPrintable(key));
    QVERIFY(shown("panelDecorationHue"));
    QVERIFY(!shown("scene3DColor"));
    QVERIFY(apply({{"layout", "mobius"}}));
    QVERIFY(!shown("panelDecoration"));
    for (const QString &key : motion + colours)
        QVERIFY2(!shown(key), qPrintable(key));
}

// Holograms: each part's switch on its own Hologram tab, its settings only
// while it is on; the stands' only where stands are drawn; the icons'
// Turning only on a 3D panel, where they are solids; the light's colours,
// strength, height and motion only while the light is on; a glow's colour
// and reach only while it glows.
void PanelWindowCapabilityTest::hologramSettingsFollowEachPart()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto shown = [&](const QString &key) {
        const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
            .value("panelFields").toList(), key);
        return !field.isEmpty() && !field.value("inactive").toBool();
    };
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto part = [](const QString &prefix) {
        QStringList keys;
        for (const char *name : {"Colours", "OutlineColor", "InlineColor", "VolumeColor", "GlowColor", "Glow",
                                 "GlowReach", "Flicker", "Speed"})
            keys << prefix + QLatin1String(name);
        return keys;
    };
    const QStringList icons = part(QStringLiteral("hologramIcon"))
        + QStringList{QStringLiteral("hologramIconFloat"), QStringLiteral("hologramBeam")};
    const QStringList light{QStringLiteral("hologramLightColor"), QStringLiteral("hologramOpeningColor"),
                            QStringLiteral("hologramBeamStrength"), QStringLiteral("hologramBeamGlow"),
                            QStringLiteral("hologramBeamGlowReach"), QStringLiteral("hologramBeamHeight"),
                            QStringLiteral("hologramBeamMotion")};
    const QStringList panelKeys = part(QStringLiteral("hologramPanel"));
    const QStringList stands = part(QStringLiteral("hologramPedestal"));

    // A new panel: every part's switch, the stands' too (turned on, Panel
    // Studio gives the stands a shape); their settings wait for them.
    QVERIFY(shown("hologramIcons"));
    QVERIFY(shown("hologramPanel"));
    QVERIFY(shown("hologramPedestals"));
    for (const QString &key : icons + light + panelKeys + stands + QStringList{QStringLiteral("hologramIconTurning")})
        QVERIFY2(!shown(key), qPrintable(key));

    // Switched on, a part's settings show; a flat panel's icons are
    // pictures, which do not turn.
    QVERIFY(apply({{"hologramIcons", true}, {"hologramPanel", true}}));
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("hologramIcons").toBool(), true);
    for (const QString &key : icons + light + panelKeys)
        QVERIFY2(shown(key), qPrintable(key));
    QVERIFY(!shown("hologramIconTurning"));
    for (const QString &key : stands)
        QVERIFY2(!shown(key), qPrintable(key));

    // Without its light, the light's own settings go; a glow that is off
    // has no colour or reach to set.
    QVERIFY(apply({{"hologramBeam", false}, {"hologramIconGlow", 0.0}, {"hologramPanelGlow", 0.0}}));
    for (const QString &key : light)
        QVERIFY2(!shown(key), qPrintable(key));
    QVERIFY(shown("hologramBeam"));
    for (const QString &prefix : {QStringLiteral("hologramIcon"), QStringLiteral("hologramPanel")})
    {
        QVERIFY(shown(prefix + "Glow"));
        QVERIFY2(!shown(prefix + "GlowColor"), qPrintable(prefix));
        QVERIFY2(!shown(prefix + "GlowReach"), qPrintable(prefix));
    }

    // Stands: their switch while they are drawn, their settings while it is
    // on. View angle lays a flat panel's stands level; Stand facing is a 3D
    // panel's.
    QVERIFY(apply({{"pedestalShape", "projector"}}));
    QVERIFY(shown("hologramPedestals"));
    for (const QString &key : stands)
        QVERIFY2(!shown(key), qPrintable(key));
    QVERIFY(apply({{"hologramPedestals", true}}));
    for (const QString &key : stands)
        QVERIFY2(shown(key), qPrintable(key));
    QVERIFY(shown("pedestalViewAngle"));
    QVERIFY(!shown("pedestalFacing"));

    // On a 3D panel the icons turn; its stands lie on it, seen as it is,
    // unless they face the viewer, at their own view angle.
    QVERIFY(apply({{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"}}));
    QVERIFY(shown("hologramIconTurning"));
    QVERIFY(shown("pedestalFacing"));
    QVERIFY(!shown("pedestalViewAngle"));
    QVERIFY(apply({{"pedestalFacing", "viewer"}}));
    QVERIFY(shown("pedestalViewAngle"));
    QVERIFY(apply({{"hologramIcons", false}}));
    QVERIFY(!shown("hologramIconTurning"));

    // Stands taken away take their hologram's settings with them, the
    // switch staying; the choice is kept for when they are back.
    QVERIFY(apply({{"pedestalShape", "none"}}));
    QVERIFY(shown("hologramPedestals"));
    for (const QString &key : stands)
        QVERIFY2(!shown(key), qPrintable(key));
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("hologramPedestals").toBool(), true);
}

// Panel Studio's Hologram tabs: one under Panels, one under Icons, one under
// Pedestals while stands are drawn; each shows its part's switch, then,
// while it is on, its colours (each part's own colour empty while it keeps
// the set's, or its own), glow and flicker, and the icons' motion and
// projector light.
void PanelWindowCapabilityTest::studioHologramTabs()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    // The page's rows and whether its tab is offered, seen as Panel Studio
    // opens on it.
    struct Page { bool offered = false; QVariantList rows; };
    const auto page = [&](int section, int tab) {
        Page result;
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", section}, {"subTabIndex", tab}}));
        if (!popup) return result;
        QVariant offered;
        QVariant rows;
        QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, section), Q_ARG(QVariant, tab));
        QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        result.offered = offered.toBool();
        result.rows = toList(rows);
        return result;
    };
    const auto row = [](const Page &shownPage, const QString &key) {
        for (const QVariant &item : shownPage.rows)
            if (item.toMap().value("key").toString() == key)
                return item.toMap();
        return QVariantMap{};
    };
    const auto keys = [](const Page &shownPage) {
        QStringList result;
        for (const QVariant &item : shownPage.rows)
            if (!item.toMap().value("key").toString().isEmpty())
                result << item.toMap().value("key").toString();
        return result;
    };

    // Off: the Panels, Icons and Pedestals tabs hold their switch alone;
    // with no stands too, as turning it on gives the stands a shape.
    Page panels = page(1, 11);
    Page icons = page(2, 6);
    QVERIFY(panels.offered);
    QVERIFY(icons.offered);
    QCOMPARE(keys(panels), QStringList{QStringLiteral("hologramPanel")});
    QCOMPARE(keys(icons), QStringList{QStringLiteral("hologramIcons")});
    QVERIFY(page(4, 1).offered);
    QCOMPARE(keys(page(4, 1)), QStringList{QStringLiteral("hologramPedestals")});

    // On, in Original colours: every part keeps its own colours, the light
    // its icon's.
    QVERIFY(apply({{"hologramIcons", true}, {"pedestalShape", "plate"}}));
    icons = page(2, 6);
    QCOMPARE(keys(icons).first(), QStringLiteral("hologramIcons"));
    for (const char *key : {"hologramIconColours", "hologramIconOutlineColor", "hologramIconGlow",
                            "hologramIconFlicker", "hologramIconFloat", "hologramIconSpeed", "hologramBeam",
                            "hologramLightColor", "hologramBeamHeight", "hologramBeamMotion"})
        QVERIFY2(keys(icons).contains(QLatin1String(key)), key);
    QVERIFY(!keys(icons).contains(QStringLiteral("hologramIconTurning")));
    const QVariantList sets = row(icons, "hologramIconColours").value("options").toList();
    QCOMPARE(sets.size(), 8);
    QCOMPARE(sets.first().toMap().value("label").toString(), QStringLiteral("Original colours"));
    QCOMPARE(sets.first().toMap().value("value").toString(), QStringLiteral("original"));
    QCOMPARE(row(icons, "hologramIconOutlineColor").value("emptyText").toString(), QStringLiteral("Its own colours"));
    QCOMPARE(row(icons, "hologramLightColor").value("emptyText").toString(), QStringLiteral("The icon's own colour"));
    QCOMPARE(row(icons, "hologramIconOutlineColor").value("designed").toString(), QString{});
    QCOMPARE(row(icons, "hologramBeamMotion").value("options").toList().size(), 5);

    // A colour set gives each part its colour.
    QVERIFY(apply({{"hologramIconColours", "cyan"}}));
    icons = page(2, 6);
    QCOMPARE(row(icons, "hologramIconOutlineColor").value("emptyText").toString(), QStringLiteral("From the set"));
    QCOMPARE(row(icons, "hologramIconVolumeColor").value("designed").toString(), QStringLiteral("#5aeaff"));
    QCOMPARE(row(icons, "hologramLightColor").value("designed").toString(), QStringLiteral("#22d8ff"));

    // Without the light, its colours, strength, height and motion go.
    QVERIFY(apply({{"hologramBeam", false}}));
    icons = page(2, 6);
    QVERIFY(keys(icons).contains(QStringLiteral("hologramBeam")));
    for (const char *key : {"hologramLightColor", "hologramOpeningColor", "hologramBeamStrength",
                            "hologramBeamGlow", "hologramBeamGlowReach", "hologramBeamHeight",
                            "hologramBeamMotion"})
        QVERIFY2(!keys(icons).contains(QLatin1String(key)), key);

    // Stands drawn: the Pedestals tab, its switch, then its settings.
    Page stands = page(4, 1);
    QVERIFY(stands.offered);
    QCOMPARE(keys(stands), QStringList{QStringLiteral("hologramPedestals")});
    QVERIFY(apply({{"hologramPedestals", true}, {"hologramPanel", true}}));
    stands = page(4, 1);
    for (const char *key : {"hologramPedestalColours", "hologramPedestalGlow", "hologramPedestalSpeed"})
        QVERIFY2(keys(stands).contains(QLatin1String(key)), key);
    panels = page(1, 11);
    for (const char *key : {"hologramPanelColours", "hologramPanelGlowReach", "hologramPanelFlicker"})
        QVERIFY2(keys(panels).contains(QLatin1String(key)), key);
}

// Panels > Glow is offered where the panel is drawn with it, and nowhere
// else: by the look the panel is drawn in, never on a holographic panel or a
// free panel's segments, whatever is kept from before.
void PanelWindowCapabilityTest::panelGlowIsOfferedWhereItIsDrawn()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto offered = [&](const QString &panel, const QString &key = QStringLiteral("panelGlow")) {
        const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
            .value("panelFields").toList(), key);
        return !field.isEmpty() && !field.value("inactive").toBool();
    };
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const QString free = registry->addFreePanel();
    QVERIFY(apply(free, {{"type", "launcher"}, {"layout", "circular"}, {"appearance", "neon"}, {"panelGlow", 0.5}}));
    QVERIFY(offered(free));
    QVERIFY(offered(free, "panelGlowReach"));

    // Flat: the look itself.
    QVERIFY(apply(free, {{"appearance", "organic"}}));
    QVERIFY(!offered(free));
    QVERIFY(!offered(free, "panelGlowReach"));
    QVERIFY(apply(free, {{"appearance", "neon"}}));
    QVERIFY(offered(free));

    // A holographic panel glows by its own settings.
    QVERIFY(apply(free, {{"hologramPanel", true}}));
    QVERIFY(!offered(free));
    QVERIFY(!offered(free, "panelGlowReach"));
    QVERIFY(offered(free, "hologramPanelGlowReach"));
    QVERIFY(apply(free, {{"hologramPanel", false}}));
    QVERIFY(offered(free));

    // In 3D: what the platform is textured with, the flat look only where
    // the platform wears it - a Möbius strip's band too.
    // The flat look is chosen while the panel is flat.
    QVERIFY(apply(free, {{"rendererTier", "true3d"}}));
    QVERIFY(offered(free));
    QVERIFY(apply(free, {{"rendererTier", "procedural2d"}}));
    QVERIFY(apply(free, {{"appearance", "organic"}}));
    QVERIFY(apply(free, {{"rendererTier", "true3d"}}));
    QVERIFY(!offered(free));
    QVERIFY(apply(free, {{"layout", "mobius"}}));
    QVERIFY(!offered(free));
    QVERIFY(apply(free, {{"layout", "circular"}, {"scene3DMaterial", "metallic"}}));
    QVERIFY(offered(free));
    QVERIFY(apply(free, {{"scene3DTexture", "lime"}}));
    QVERIFY(!offered(free));
    QVERIFY(apply(free, {{"scene3DMaterial", "organic"}, {"scene3DTexture", "none"}}));
    QVERIFY(offered(free));

    // A free panel divided into segments is drawn as strips with no glow;
    // one along a screen edge keeps its look, and its glow, behind them.
    QVERIFY(apply(free, {{"rendererTier", "procedural2d"}, {"layout", "horizontal"}}));
    QVERIFY(apply(free, {{"appearance", "neon"}}));
    QVERIFY(offered(free));
    const auto divided = [&](const QString &panel) {
        ArchDock::PanelSegmentDefinition second;
        second.id = QStringLiteral("second");
        second.source = QStringLiteral("custom");
        second.order = 1;
        return apply(panel, {{"segments", QVariantList{
            registry->panelDefinition(panel)->segments.first().toVariantMap(), second.toVariantMap()}}});
    };
    QVERIFY(divided(free));
    QVERIFY(!offered(free));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(apply(bar, {{"appearance", "neon"}}));
    QVERIFY(offered(bar));
    QVERIFY(divided(bar));
    QVERIFY(offered(bar));
}

// A decoration's launcher seat takes an icon: dropped on it, an item the
// panel did not have is added and seated; freed, the seat lets it go back to
// the row, still on the panel.
void PanelWindowCapabilityTest::decorationSeatTakesAnIcon()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}, {"panelDecoration", "raptor-hull"}}).value("success").toBool());
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QFile note(files.filePath("note.txt"));
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("seat");
    note.close();
    const QString url = QUrl::fromLocalFile(note.fileName()).toString();
    const QString id = ArchDock::PanelContent::urlEntryId(url);
    QVERIFY(backend.seatPanelUrl(panel, url));
    QCOMPARE(registry->panelDefinition(panel)->toLegacyMap().value("panelDecorationSeat").toString(), id);
    QVERIFY(backend.panelEntryOrder(panel).contains(id));
    // Seated again, it is not added twice.
    QVERIFY(backend.seatPanelUrl(panel, url));
    QCOMPARE(backend.panelEntryOrder(panel).count(id), 1);
    QVERIFY(backend.setPanelDecorationSeat(panel, QString()));
    QCOMPARE(registry->panelDefinition(panel)->toLegacyMap().value("panelDecorationSeat").toString(), QString());
    QVERIFY(backend.panelEntryOrder(panel).contains(id));
}

// A panel nobody named goes by what it is: given another shape it takes
// that one's name, a name its owner gives stays through any change, and an
// emptied name is the automatic one again. Panel Studio offers the name.
void PanelWindowCapabilityTest::panelsNobodyNamedFollowTheirShape()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QCOMPARE(registry->panelName(panel), QStringLiteral("Circle"));
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
            values).value("success").toBool();
    };
    QVERIFY(apply({{"layout", "mobius"}}));
    QCOMPARE(registry->panelName(panel), QStringLiteral("Möbius Strip"));
    QVERIFY(apply({{"name", "  My dock  "}}));
    QCOMPARE(registry->panelName(panel), QStringLiteral("My dock"));
    QVERIFY(apply({{"layout", "star"}}));
    QCOMPARE(registry->panelName(panel), QStringLiteral("My dock"));
    QVERIFY(apply({{"name", ""}}));
    QCOMPARE(registry->panelName(panel), QStringLiteral("Star"));
    // Another panel of that shape takes the next number.
    const QString other = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(other, registry->panelDefinition(other)->settingsRevision,
        {{"layout", "star"}}).value("success").toBool());
    QCOMPARE(registry->panelName(other), QStringLiteral("Star 2"));
    // A built-in panel keeps its own name when emptied.
    QVERIFY(backend.applyPanelSettingsTransaction("bottom", registry->panelDefinition("bottom")->settingsRevision,
        {{"name", ""}}).value("success").toBool());
    QCOMPARE(registry->panelName("bottom"), QStringLiteral("Bottom panel"));
    const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
        .value("panelFields").toList(), QStringLiteral("name"));
    QCOMPARE(field.value("control").toString(), QStringLiteral("text"));
    QCOMPARE(field.value("section").toString(), QStringLiteral("panels-general"));
}

// Panel Studio's draft of a panel is drawn on the desktop as it is made;
// its saved settings change only on Apply, and dropping the draft draws them
// again. A draft Apply would refuse is not drawn, and one made on settings
// that changed since waits until Panel Studio makes it again.
void PanelWindowCapabilityTest::studioDraftsShowOnTheDesktopAtOnce()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto revision = [&] { return registry->panelDefinition(panel)->settingsRevision; };
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, revision(), values).value("success").toBool();
    };
    const auto preview = [&](const QVariantMap &values, const QVariantMap &globals = {}) {
        return backend.previewPanelSettingsEditorDraft(panel, revision(), values, globals, "studio");
    };
    const auto drawn = [&](const QString &key) { return backend.panelRendererConfiguration(panel).value(key); };
    QVERIFY(apply({{"type", "launcher"}, {"layout", "circular"}, {"layoutRadius", 60}, {"iconSize", 52},
                   {"panelRotationMode", "none"}, {"panelGlow", 0.2}}));
    const QVariant savedLayout = drawn("layout");
    const QVariant savedGlow = drawn("panelGlow");

    const qulonglong before = backend.dockRevision();
    QVariantMap shown = preview({{"panelGlow", 0.8}, {"layout", "mobius"}});
    QVERIFY(shown.value("success").toBool());
    QVERIFY(shown.value("previewShown").toBool());
    QVERIFY(backend.dockRevision() > before);
    QCOMPARE(drawn("panelGlow").toDouble(), 0.8);
    QCOMPARE(drawn("layout").toString(), QStringLiteral("mobius"));
    // Nothing is saved, and other panels are drawn as saved.
    QCOMPARE(registry->panelDefinition(panel)->layout.pathType, QStringLiteral("circular"));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panel)->layout.pathType, QStringLiteral("circular"));
    QCOMPARE(backend.panelRendererConfiguration("bottom").value("layout").toString(),
             registry->panelValue("bottom", "layout").toString());
    backend.clearPanelSettingsPreview();
    QCOMPARE(drawn("panelGlow"), savedGlow);
    QCOMPARE(drawn("layout"), savedLayout);

    // Five icons fill the ring; a smaller ring is not drawn, and the answer
    // says why.
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QStringList urls;
    for (int index = 0; index < 5; ++index) {
        const QString folder = files.filePath("Folder " + QString::number(index));
        QVERIFY(QDir().mkpath(folder));
        urls.append(QUrl::fromLocalFile(folder).toString());
    }
    QVERIFY(backend.addPanelEntries(panel, urls));
    shown = preview({{"layoutRadius", 48}});
    QVERIFY(shown.value("success").toBool());
    QVERIFY(!shown.value("previewShown").toBool());
    QVERIFY2(shown.value("previewRefusal").toString().contains(QStringLiteral("fit only")),
             qPrintable(shown.value("previewRefusal").toString()));
    QCOMPARE(drawn("layoutRadius").toInt(), 60);

    // Applied, the draft is the saved settings and stays drawn so.
    QVERIFY(preview({{"panelGlow", 0.6}}).value("previewShown").toBool());
    QVERIFY(apply({{"panelGlow", 0.6}}));
    QCOMPARE(drawn("panelGlow").toDouble(), 0.6);
    backend.clearPanelSettingsPreview();
    QCOMPARE(drawn("panelGlow").toDouble(), 0.6);

    // Another change to the panel leaves the draft until Panel Studio makes
    // it again on the new settings.
    QVERIFY(preview({{"panelGlow", 0.9}}).value("previewShown").toBool());
    QVERIFY(apply({{"layoutRadius", 70}}));
    QCOMPARE(drawn("panelGlow").toDouble(), 0.6);
    QCOMPARE(drawn("layoutRadius").toInt(), 70);
    QVERIFY(preview({{"panelGlow", 0.9}}).value("previewShown").toBool());
    QCOMPARE(drawn("panelGlow").toDouble(), 0.9);
    QCOMPARE(drawn("layoutRadius").toInt(), 70);
    // Back to the saved values, there is nothing left to show.
    QVERIFY(!preview({{"panelGlow", 0.6}}).value("previewShown").toBool());
    QCOMPARE(drawn("panelGlow").toDouble(), 0.6);

    // A shared setting's draft is drawn on every panel.
    const double magnification = backend.panelRendererConfiguration("bottom").value("magnification").toDouble();
    QVERIFY(preview({}, {{"magnification", 2.0}}).value("previewShown").toBool());
    QCOMPARE(backend.panelRendererConfiguration("bottom").value("magnification").toDouble(), 2.0);
    QCOMPARE(drawn("magnification").toDouble(), 2.0);
    backend.clearPanelSettingsPreview();
    QCOMPARE(backend.panelRendererConfiguration("bottom").value("magnification").toDouble(), magnification);
}

// Panel Studio shows each change on the desktop panel as it is made: Cancel,
// or closing the window, draws the saved panel again and Apply saves the
// change. Changed elsewhere meanwhile, the panel keeps Panel Studio's
// changes on top of the new settings.
void PanelWindowCapabilityTest::studioChangesShowOnTheDesktopAtOnce()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto revision = [&] { return registry->panelDefinition(panel)->settingsRevision; };
    QVERIFY(backend.applyPanelSettingsTransaction(panel, revision(),
        {{"type", "launcher"}, {"layout", "circular"}, {"panelGlow", 0.2}}).value("success").toBool());
    const auto drawn = [&](const QString &key) { return backend.panelRendererConfiguration(panel).value(key); };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&]() {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
        if (auto *studio = qobject_cast<QQuickWindow *>(popup.get())) {
            studio->show();
            if (!QTest::qWaitForWindowExposed(studio)) popup.reset();
        }
        return popup;
    };
    const auto set = [](QObject *popup, const QString &key, const QVariant &value) {
        return QMetaObject::invokeMethod(popup, "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", key}, {"scope", "panel"}})), Q_ARG(QVariant, value));
    };

    {
        auto popup = open();
        QVERIFY(popup);
        QVERIFY(set(popup.get(), "panelGlow", 0.55));
        QCOMPARE(drawn("panelGlow").toDouble(), 0.55);
        QVERIFY(popup->property("hasPendingChanges").toBool());
        QCOMPARE(PanelRegistry().panelValue(panel, "panelGlow").toDouble(), 0.2);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
        QCOMPARE(drawn("panelGlow").toDouble(), 0.2);
    }
    {
        auto popup = open();
        QVERIFY(popup);
        QVERIFY(set(popup.get(), "panelGlow", 0.7));
        QCOMPARE(drawn("panelGlow").toDouble(), 0.7);
        QVERIFY(backend.applyPanelSettingsTransaction(panel, revision(), {{"layoutRadius", 150}})
            .value("success").toBool());
        QCOMPARE(drawn("layoutRadius").toInt(), 150);
        QTRY_COMPARE(drawn("panelGlow").toDouble(), 0.7);
        QVERIFY(popup->property("hasPendingChanges").toBool());
        QVariant applied;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
        QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
        PanelRegistry saved;
        QCOMPARE(saved.panelValue(panel, "panelGlow").toDouble(), 0.7);
        QCOMPARE(saved.panelValue(panel, "layoutRadius").toInt(), 150);
        QCOMPARE(drawn("panelGlow").toDouble(), 0.7);
        QVERIFY(!popup->property("hasPendingChanges").toBool());
    }
    {
        auto popup = open();
        QVERIFY(popup);
        QVERIFY(set(popup.get(), "panelGlow", 0.3));
        QCOMPARE(drawn("panelGlow").toDouble(), 0.3);
        qobject_cast<QQuickWindow *>(popup.get())->close();
        QCOMPARE(drawn("panelGlow").toDouble(), 0.7);
    }
}

namespace
{
// One panel of a saved profile, as the profile store has it now.
std::optional<ArchDock::PanelDefinition> storedProfilePanel(const QString &profileId, const QString &panelId)
{
    const auto profile = ArchDock::ProfileStore().load(profileId);
    if (!profile) return std::nullopt;
    for (const auto &panel : profile->panels)
        if (panel.identity.id == panelId) return panel;
    return std::nullopt;
}
}

// A saved profile's panels are changed in the profile only: renamed, edited
// with Panel Studio's own checks, removed. The panels on the desktop stay as
// they are until the profile is applied.
void PanelWindowCapabilityTest::profilePanelsAreEditedInTheProfileOnly()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(profiles);
    QVERIFY(registry);
    const QString free = registry->addFreePanel();
    QVERIFY(window.applyPanelSettingsTransaction(free, registry->panelDefinition(free)->settingsRevision,
        {{"type", "launcher"}, {"layout", "circular"}, {"panelGlow", 0.2}}).value("success").toBool());
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Work"),
        {*registry->panelDefinition(free), *registry->panelDefinition(QStringLiteral("bottom"))}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString id = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(id))
            QVERIFY(ArchDock::ProfileStore().remove(id, left->revision));
    });
    const ArchDock::PanelDefinition desktop = *registry->panelDefinition(free);

    QVariantMap listed;
    for (const QVariant &value : profiles->profilePanels(id))
        if (value.toMap().value("id").toString() == free) listed = value.toMap();
    QCOMPARE(listed.value("name").toString(), QStringLiteral("Circle"));
    QCOMPARE(listed.value("edge").toString(), QStringLiteral("free"));
    QVERIFY(listed.value("shown").toBool());

    // Panel Studio's pages on the profile's copy, with the profile's revision
    // and no shared settings.
    const QVariantMap snapshot = window.profilePanelEditorSnapshot(id, free, "studio");
    QVERIFY2(snapshot.value("success").toBool(), qPrintable(snapshot.value("errorCode").toString()));
    QCOMPARE(snapshot.value("revision").toInt(), stored->revision);
    QVERIFY(snapshot.value("globalFields").toList().isEmpty());
    QVERIFY(!fieldByKey(snapshot.value("panelFields").toList(), QStringLiteral("layout")).isEmpty());
    QVERIFY(window.resolveProfilePanelEditorDraft(id, free, stored->revision, {{"panelGlow", 0.9}}, "studio")
        .value("success").toBool());
    QVERIFY(window.profilePanelThemeCandidate(id, free, QStringLiteral("obsidian-glass")).value("success").toBool());

    const QVariantMap applied = window.applyProfilePanelSettings(id, free, stored->revision,
        {{"panelGlow", 0.9}, {"layout", "mobius"}});
    QVERIFY2(applied.value("success").toBool(), qPrintable(applied.value("errorCode").toString()));
    const auto edited = storedProfilePanel(id, free);
    QVERIFY(edited);
    QCOMPARE(edited->toLegacyMap().value("panelGlow").toDouble(), 0.9);
    QCOMPARE(edited->layout.pathType, QStringLiteral("mobius"));
    QCOMPARE(edited->identity.name, QStringLiteral("Möbius Strip"));
    QCOMPARE(ArchDock::ProfileStore().load(id)->revision, stored->revision + 1);
    QCOMPARE(*registry->panelDefinition(free), desktop);
    // A profile changed since is not overwritten.
    QCOMPARE(window.applyProfilePanelSettings(id, free, stored->revision, {{"panelGlow", 0.5}})
        .value("errorCode").toString(), QStringLiteral("stale-profile-revision"));

    int revision = ArchDock::ProfileStore().load(id)->revision;
    QVERIFY(profiles->renameProfilePanel(id, revision, free, QStringLiteral("  Work dock ")).value("success").toBool());
    QCOMPARE(storedProfilePanel(id, free)->identity.name, QStringLiteral("Work dock"));
    QCOMPARE(registry->panelName(free), desktop.identity.name);
    revision = ArchDock::ProfileStore().load(id)->revision;
    QCOMPARE(profiles->renameProfilePanel(id, revision, free, QStringLiteral(" ")).value("errorCode").toString(),
             QStringLiteral("panel-name-required"));
    // A built-in edge panel stays in every arrangement, hidden; a panel of
    // its own leaves the profile.
    QVERIFY(profiles->removeProfilePanel(id, revision, QStringLiteral("bottom")).value("success").toBool());
    QVERIFY(storedProfilePanel(id, QStringLiteral("bottom")));
    QVERIFY(!storedProfilePanel(id, QStringLiteral("bottom"))->visibility.visible);
    revision = ArchDock::ProfileStore().load(id)->revision;
    QVERIFY(profiles->removeProfilePanel(id, revision, free).value("success").toBool());
    QVERIFY(!storedProfilePanel(id, free));
    QCOMPARE(*registry->panelDefinition(free), desktop);
    QVERIFY(registry->panelDefinition(QStringLiteral("bottom"))->visibility.visible);
}

// Panel Studio edits a profile's panel with its own pages, opened from the
// Profiles page: Apply saves the profile, the desktop panel stays as it is,
// and Back returns to the Profiles page.
void PanelWindowCapabilityTest::studioEditsAProfilesPanel()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString free = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(free, registry->panelDefinition(free)->settingsRevision,
        {{"type", "launcher"}, {"layout", "circular"}, {"panelGlow", 0.2}}).value("success").toBool());
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Work"), {*registry->panelDefinition(free)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString id = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(id))
            QVERIFY(ArchDock::ProfileStore().remove(id, left->revision));
    });
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", free},
        {"mainTabIndex", 5}, {"subTabIndex", 0}}));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));

    QVariant opened;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
        Q_ARG(QVariant, id), Q_ARG(QVariant, free)));
    QVERIFY(opened.toBool());
    QVERIFY(popup->property("profileMode").toBool());
    QCOMPARE(popup->property("mainTabIndex").toInt(), 1);
    QCOMPARE(popup->property("editedPanelName").toString(), QStringLiteral("Circle"));
    QTRY_VERIFY(visibleItem(studio, QStringLiteral("studio-profile-edit")));
    // Presets are tried on the desktop: a profile's panel has no Presets
    // page (its decorations are on Appearance).
    const auto offered = [&](int section, int page) {
        QVariant available;
        QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, available),
                                  Q_ARG(QVariant, section), Q_ARG(QVariant, page));
        return available.toBool();
    };
    QVERIFY(!offered(1, 6));
    QVERIFY(!offered(2, 4));
    QVERIFY(!offered(2, 5));

    // Overview names the profile's copy, renamed there, not the desktop panel.
    QVERIFY(ArchDock::ProfileStore().load(id));
    QVERIFY(qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()->contextProperty("profileManager")
        .value<QObject *>())->renameProfilePanel(id, ArchDock::ProfileStore().load(id)->revision, free,
            QStringLiteral("Work dock")).value("success").toBool());
    QTRY_COMPARE(popup->property("editedPanelName").toString(), QStringLiteral("Work dock"));
    QVariant overview;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "overviewPanelRows", Q_RETURN_ARG(QVariant, overview)));
    QString overviewName;
    for (const QVariant &row : overview.toList())
        if (row.toMap().value("label").toString() == QStringLiteral("Name"))
            overviewName = row.toMap().value("value").toString();
    QCOMPARE(overviewName, QStringLiteral("Work dock"));
    QCOMPARE(registry->panelName(free), QStringLiteral("Circle"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "panelGlow"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.8)));
    QVERIFY(popup->property("hasPendingChanges").toBool());
    // Nothing on the desktop changes.
    QCOMPARE(backend.panelRendererConfiguration(free).value("panelGlow").toDouble(), 0.2);
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    QCOMPARE(storedProfilePanel(id, free)->toLegacyMap().value("panelGlow").toDouble(), 0.8);
    QCOMPARE(registry->panelValue(free, "panelGlow").toDouble(), 0.2);
    QCOMPARE(backend.panelRendererConfiguration(free).value("panelGlow").toDouble(), 0.2);
    QVERIFY(!popup->property("hasPendingChanges").toBool());

    // Back to the desktop's panels, on the Profiles page.
    QVariant left;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "leaveProfileMode", Q_RETURN_ARG(QVariant, left)));
    QVERIFY(left.toBool());
    QVERIFY(!popup->property("profileMode").toBool());
    QCOMPARE(popup->property("mainTabIndex").toInt(), 5);
    QCOMPARE(popup->property("selectedPanelId").toString(), free);
    QVERIFY(!visibleItem(studio, QStringLiteral("studio-profile-edit")));
}

// A saved profile's edge panel or bar that is not on the desktop is offered
// the ways it hides from its own record, as when it is there: every mode its
// host has, with its own chosen, and for a bar, while this Qt cannot hide
// bars, the orange line in their place. A free panel has none.
void PanelWindowCapabilityTest::profilePanelsOfferTheirOwnVisibilityModes()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    QVERIFY(registry && profiles);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto modesOf = [](const QVariantMap &snapshot) {
        return fieldByKey(snapshot.value("panelFields").toList(), "visibilityMode").value("choices").toStringList();
    };
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString moved = registry->addPanel(QStringLiteral("right"), QStringLiteral("launcher"));
    const QString free = registry->addFreePanel();
    QVERIFY(!left.isEmpty() && !bar.isEmpty() && !moved.isEmpty() && !free.isEmpty());
    QVERIFY(apply(left, {{"visibilityMode", "auto-hide"}}));
    QVERIFY(apply(bar, {{"visibilityMode", "dodge"}}));
    // What a panel on the desktop is offered: the same for a bar.
    const QStringList panelModes = modesOf(backend.panelSettingsEditorSnapshot(left, "studio"));
    QCOMPARE(panelModes, backend.nativePanelVisibilityStatus(left).value("supportedModes").toStringList());
    QCOMPARE(modesOf(backend.panelSettingsEditorSnapshot(bar, "studio")), panelModes);
    QVERIFY(panelModes.contains(QStringLiteral("auto-hide")) && panelModes.contains(QStringLiteral("dodge")));
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Away"),
        {*registry->panelDefinition(left), *registry->panelDefinition(bar), *registry->panelDefinition(moved),
         *registry->panelDefinition(free)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto kept = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, kept->revision));
    });
    // The left panel and the bar leave the desktop; the right one becomes a
    // bar there, its profile copy staying a Plasma panel.
    registry->removePanel(left);
    registry->removePanel(bar);
    QVERIFY(!registry->panelIds().contains(left));
    QVERIFY(!registry->panelIds().contains(bar));
    QVERIFY(registry->updatePanelChecked(moved, {{"edgeHost", "bar"}}));
    // The Profiles page says who shows each of the profile's panels.
    QHash<QString, QString> hosts;
    for (const QVariant &panel : profiles->profilePanels(profileId))
        hosts.insert(panel.toMap().value("id").toString(), panel.toMap().value("edgeHost").toString());
    QCOMPARE(hosts.value(left), QStringLiteral("plasma"));
    QCOMPARE(hosts.value(bar), QStringLiteral("bar"));
    QCOMPARE(hosts.value(moved), QStringLiteral("plasma"));
    QVERIFY(hosts.contains(free));
    QCOMPARE(hosts.value(free), QString{});
    for (const auto &[id, mode] : {std::pair{left, QStringLiteral("auto-hide")}, std::pair{bar, QStringLiteral("dodge")}})
    {
        const QVariantMap snapshot = backend.profilePanelEditorSnapshot(profileId, id, "studio");
        QVERIFY2(snapshot.value("success").toBool(), qPrintable(id));
        QCOMPARE(modesOf(snapshot), panelModes);
        QStringList values;
        for (const QVariant &option : fieldByKey(snapshot.value("panelFields").toList(), "visibilityMode")
                 .value("options").toList())
            values.append(option.toMap().value("value").toString());
        QCOMPARE(values, panelModes);
        QCOMPARE(snapshot.value("panelValues").toMap().value("visibilityMode").toString(), mode);
        const QVariantMap draft = backend.resolveProfilePanelEditorDraft(profileId, id, stored->revision,
            {{"visibilityMode", "always"}}, "studio");
        QVERIFY2(draft.value("success").toBool(), qPrintable(id));
        QCOMPARE(modesOf(draft), panelModes);
    }
    QCOMPARE(modesOf(backend.profilePanelEditorSnapshot(profileId, moved, "studio")), panelModes);
    QVERIFY(fieldByKey(backend.profilePanelEditorSnapshot(profileId, free, "studio").value("panelFields").toList(),
                       "visibilityMode").isEmpty());

    // Panel Studio's Behavior page of each, from the Profiles page.
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"},
        {"mainTabIndex", 5}, {"subTabIndex", 0}}));
    QVERIFY(popup);
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    // "line" for the orange line, or the modes offered @ the one chosen.
    const auto behavior = [&](const QString &id) {
        QVariant opened;
        QMetaObject::invokeMethod(popup.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
                                  Q_ARG(QVariant, profileId), Q_ARG(QVariant, id));
        if (!opened.toBool())
            return QStringLiteral("not opened");
        popup->setProperty("subTabIndex", 3);
        QVariant rows;
        QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        QStringList parts;
        for (const QVariant &value : toList(rows))
        {
            const QVariantMap row = value.toMap();
            if (row.value("kind").toString() == QStringLiteral("notice")
                && row.value("text").toString().contains(QLatin1String("bars cannot hide")))
                parts.append(QStringLiteral("line"));
            // A profile's copy has no state of Plasma's: no "Visibility
            // detail" line, which said nothing there.
            if (row.value("kind").toString() == QStringLiteral("notice")
                && row.value("text").toString().startsWith(QLatin1String("Visibility detail")))
                parts.append(QStringLiteral("detail"));
            if (row.value("key").toString() != QStringLiteral("visibilityMode"))
                continue;
            QStringList values;
            for (const QVariant &option : toList(row.value("options")))
                values.append(option.toMap().value("value").toString());
            QVariant index;
            QMetaObject::invokeMethod(popup.get(), "fieldOptionIndex", Q_RETURN_ARG(QVariant, index),
                                      Q_ARG(QVariant, row));
            const int chosen = index.toInt();
            parts.append(values.join(',') + QLatin1Char('@')
                + (chosen >= 0 && chosen < values.size() ? values.at(chosen) : QString{}));
        }
        return parts.join(QLatin1Char(' '));
    };
    const auto all = [&]() {
        return behavior(bar) + QStringLiteral(" | ") + behavior(left) + QStringLiteral(" | ") + behavior(moved);
    };
    const QString modes = panelModes.join(',');
    QCOMPARE(all(), modes + QStringLiteral("@dodge | ") + modes + QStringLiteral("@auto-hide | ")
        + modes + QStringLiteral("@always"));
    backend.setBarsCanHideForTesting(false);
    const auto canHideAgain = qScopeGuard([&] { backend.setBarsCanHideForTesting(true); });
    QCOMPARE(all(), QStringLiteral("line | ") + modes + QStringLiteral("@auto-hide | ") + modes
        + QStringLiteral("@always"));
    backend.setBarsCanHideForTesting(true);
    // Panels > General, the page a profile's panel opens on, has no
    // "Placement detail" line either: a profile's copy has no placement of
    // Plasma's.
    for (const QString &id : {left, bar, moved})
    {
        QVariant opened;
        QMetaObject::invokeMethod(popup.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
                                  Q_ARG(QVariant, profileId), Q_ARG(QVariant, id));
        QVERIFY2(opened.toBool(), qPrintable(id));
        popup->setProperty("subTabIndex", 0);
        QVariant rows;
        QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &value : toList(rows))
            QVERIFY2(!value.toMap().value("text").toString().startsWith(QLatin1String("Placement detail")),
                     qPrintable(id + QStringLiteral(": ") + value.toMap().value("text").toString()));
    }
    QVariant leftProfile;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "leaveProfileMode", Q_RETURN_ARG(QVariant, leftProfile)));
    QVERIFY(leftProfile.toBool());
    QVERIFY(!popup->property("profileMode").toBool());

    // The mode offered is the one kept.
    const QVariantMap kept = backend.applyProfilePanelSettings(profileId, left,
        ArchDock::ProfileStore().load(profileId)->revision, {{"visibilityMode", "dodge"}});
    QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, left)->visibility.hostMode, QStringLiteral("dodge"));
    QVERIFY(!registry->panelIds().contains(left));
}

void PanelWindowCapabilityTest::studioIconTiles_data()
{
    QTest::addColumn<bool>("native");
    QTest::newRow("native") << true;
    QTest::newRow("free") << false;
}

void PanelWindowCapabilityTest::studioFolderItemNames_data()
{
    QTest::addColumn<bool>("native");
    QTest::newRow("native") << true;
    QTest::newRow("free") << false;
}

void PanelWindowCapabilityTest::studioFolderItemNames()
{
    QFETCH(bool, native);
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = native ? QStringLiteral("bottom") : registry->addFreePanel();
    // Folder settings are offered for content that can hold folders, the
    // launcher and hybrid content that take drops.
    if (!native)
        QVERIFY(backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, {{"type", "launcher"}})
            .value("success").toBool());
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    QVERIFY(before.value("folderShowNames").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    for (const bool apply : {false, true}) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 3},
            {"width", 980}, {"height", 720}}));
        QVERIFY(popup);
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(QQuickTest::qWaitForPolish(window));
        auto *toggle = visibleItem(window, "studio-switch-folderShowNames");
        QVERIFY(toggle && toggle->isEnabled());
        toggle->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QVERIFY(popup->property("hasSettingsChanges").toBool());
        const auto candidate = popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
        QVERIFY(!candidate.value("folderShowNames").toBool());
        QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
        auto *button = visibleItem(window, apply ? "studio-apply" : "studio-cancel");
        QVERIFY(button && button->isEnabled());
        button->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        if (!apply) {
            QTRY_VERIFY(!window->isVisible());
            QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
        }
        else {
            QVERIFY(QQuickTest::qWaitForPolish(window));
            QCOMPARE(popup->property("studioError").toString(), QString{});
            QVERIFY(!popup->property("hasSettingsChanges").toBool());
            PanelRegistry reloaded;
            QVERIFY(reloaded.panelDefinition(panel));
            QVERIFY(!reloaded.panelDefinition(panel)->content.folderShowNames);
            QVERIFY(!backend.panelRendererConfiguration(panel).value("folderShowNames").toBool());
        }
    }
}

void PanelWindowCapabilityTest::studioPlainSurfaceOffers3DWhereItWorks()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
    QVERIFY(popup);
    // A plain circular free panel can be drawn in 3D wherever the session has
    // a 3D renderer: the private native session does, offscreen runs do not.
    const bool session3D = qEnvironmentVariableIsSet("ARCHDOCK_NATIVE_UI_PROBE")
        && ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT;
    QTRY_COMPARE(popup->property("scene3DControlsAvailable").toBool(), session3D);
    // Appearance no longer sends people to the themes for 3D: it points to
    // The one 3D page where 3D works. a
    // session that cannot draw 3D has no 3D page, and no note about it
    // either.
    QVariant rows;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "panelAppearanceRows", Q_RETURN_ARG(QVariant, rows)));
    const auto actionsOf = [](const QVariant &list) {
        QStringList result;
        for (const auto &row : list.toList())
            for (const auto &action : row.toMap().value("actions").toList())
                result.append(action.toMap().value("action").toString());
        return result;
    };
    const auto explains = [](const QVariant &list) {
        for (const auto &row : list.toList())
            if (row.toMap().value("text").toString().contains("unavailable in this session"))
                return true;
        return false;
    };
    QVariant offered;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
        Q_ARG(QVariant, 1), Q_ARG(QVariant, 10)));
    QCOMPARE(offered.toBool(), session3D);
    QCOMPARE(actionsOf(rows).contains("open-3d-page"), session3D);
    QVERIFY(!actionsOf(rows).contains("browse-3d-themes"));
    QVERIFY(!explains(rows));
    if (session3D) {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
            Q_ARG(QVariant, "open-3d-page"), Q_ARG(QVariant, QVariantMap{})));
        QCOMPARE(popup->property("subTabIndex").toInt(), 10);
        // With a 3D renderer the page offers the switch for this very panel.
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "panel3DRows", Q_RETURN_ARG(QVariant, rows)));
        bool switchOffered = false;
        for (const auto &row : rows.toList())
            switchOffered |= row.toMap().value("platformToggle").toBool()
                && row.toMap().value("label").toString() == QStringLiteral("Platform presentation");
        QVERIFY(switchOffered);
        QVERIFY(!explains(rows));
    }
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
        Q_ARG(QVariant, "browse-3d-themes"), Q_ARG(QVariant, QVariantMap{})));
    QCOMPARE(popup->property("subTabIndex").toInt(), 6);
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    QVERIFY(!popup->property("hasPendingChanges").toBool());
}

void PanelWindowCapabilityTest::studioPicturesComeAndGo()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"appearance", "neon"}, {"iconTilesEnabled", false}}).value("success").toBool());
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
    QVERIFY(popup);
    const auto value = [&](const QString &key) {
        QVariant result;
        QMetaObject::invokeMethod(popup.get(), "panelValue", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, key), Q_ARG(QVariant, QVariant()));
        return result;
    };
    // What the file chooser hands over for the row it was opened for.
    const auto use = [&](const QString &key, const QString &file) {
        popup->setProperty("pictureRow", QVariantMap{{"key", key}});
        return QMetaObject::invokeMethod(popup.get(), "usePicture",
            Q_ARG(QVariant, QUrl::fromLocalFile(file).toString()));
    };
    const auto remove = [&](const QString &key) {
        const QVariant row = QVariantMap{{"key", key}};
        return QMetaObject::invokeMethod(popup.get(), "removePicture", Q_ARG(QVariant, row));
    };
    const QString picture = QFINDTESTDATA("fixtures/pictures/red-blue.png");
    QVERIFY(!picture.isEmpty());
    // The row for importing a picture is on the page only while the
    // imported picture is the chosen panelpaper.
    const auto pictureRowShown = [&]() {
        QVariant rows;
        if (!QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows)))
            return false;
        const QVariantList list = rows.metaType() == QMetaType::fromType<QJSValue>()
            ? rows.value<QJSValue>().toVariant().toList() : rows.toList();
        for (const QVariant &row : list) {
            const QVariantMap map = row.toMap();
            if (map.value("key").toString() == QStringLiteral("panelPicture"))
                return map.value("available", true).toBool();
        }
        return false;
    };
    QVERIFY(!pictureRowShown());

    // The panel wears Arch Dock's own copy as its look, and is Neon again
    // once the picture is removed.
    QVERIFY(use("panelPicture", picture));
    QVERIFY(pictureRowShown());
    QCOMPARE(popup->property("studioError").toString(), QString{});
    const QUrl copy(value("panelPicture").toString());
    QVERIFY2(copy.isLocalFile() && copy.toLocalFile() != picture, qPrintable(copy.toString()));
    QVERIFY(QFile::exists(copy.toLocalFile()));
    QCOMPARE(value("appearance").toString(), QStringLiteral("picture"));
    // A panel wearing a picture has no glow to set, as stone does not glow,
    // and no colour, as the picture covers it in its own; it has a relief,
    // flat as well, though which way it stands is a 3D panel's choice.
    QVariant offered;
    for (const QString &key : {QStringLiteral("panelGlow"), QStringLiteral("color"),
                               QStringLiteral("panelPictureDirection")}) {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, key)));
        QVERIFY2(!offered.toBool(), qPrintable(key));
    }
    for (const QString &key : {QStringLiteral("panelPictureDepth"), QStringLiteral("panelPictureRise"),
                               QStringLiteral("panelPictureContrast"), QStringLiteral("panelPictureLevel"),
                               QStringLiteral("panelPictureSmoothing")}) {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, key)));
        QVERIFY2(offered.toBool(), qPrintable(key));
    }
    QVERIFY(remove("panelPicture"));
    QCOMPARE(value("panelPicture").toString(), QString{});
    QCOMPARE(value("appearance").toString(), QStringLiteral("neon"));
    QVERIFY(!pictureRowShown());
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
        Q_ARG(QVariant, QStringLiteral("color"))));
    QVERIFY(offered.toBool());

    // A stand gets a shape to wear it on, and Picture as its Look.
    QVERIFY(use("pedestalPicture", picture));
    QCOMPARE(value("pedestalShape").toString(), QStringLiteral("disc"));
    QCOMPARE(value("pedestalMaterial").toString(), QStringLiteral("picture"));
    QCOMPARE(value("pedestalTexture").toString(), QStringLiteral("material"));
    // Its colour would not show through the picture, so it is not offered;
    // its relief is a 3D stand's, not a flat panel's.
    for (const QString &key : {QStringLiteral("pedestalColor"), QStringLiteral("pedestalPictureDepth")}) {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, key)));
        QVERIFY2(!offered.toBool(), qPrintable(key));
    }

    // A file that is no picture is refused with a message and changes nothing.
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString notAPicture = files.filePath(QStringLiteral("notes.png"));
    {
        QFile file(notAPicture);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not a picture");
    }
    QVERIFY(use("panelPicture", notAPicture));
    QVERIFY(!popup->property("studioError").toString().isEmpty());
    QCOMPARE(value("panelPicture").toString(), QString{});
    QCOMPARE(value("appearance").toString(), QStringLiteral("neon"));

    // Nothing is saved before Apply.
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);

    // Apply keeps the stand's picture and its Look.
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    PanelRegistry saved;
    QCOMPARE(saved.panelValue(panel, "pedestalMaterial").toString(), QStringLiteral("picture"));
    QVERIFY(QUrl(saved.panelValue(panel, "pedestalPicture").toString()).isLocalFile());
    QCOMPARE(saved.panelValue(panel, "appearance").toString(), QStringLiteral("neon"));

    // Without its picture the stand's colour is offered again.
    QVERIFY(remove("pedestalPicture"));
    QCOMPARE(value("pedestalMaterial").toString(), QStringLiteral("panel"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
        Q_ARG(QVariant, QStringLiteral("pedestalColor"))));
    QVERIFY(offered.toBool());
}

void PanelWindowCapabilityTest::studioIconTiles()
{
    QFETCH(bool, native);
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = native ? QStringLiteral("bottom") : registry->addFreePanel();
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&] {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 3}, {"width", 980}, {"height", 720}}));
    };
    const auto item = [](QObject *popup, const QString &name) -> QQuickItem * {
        // Repeater delegates belong to the visual tree, which can differ from
        // QObject ownership. Walk the displayed controls like the wheel probe.
        return visibleItem(qobject_cast<QQuickWindow *>(popup), name);
    };
    const auto edit = [&](QObject *popup) {
        auto *window = qobject_cast<QQuickWindow *>(popup);
        window->show();
        if (!QTest::qWaitForWindowExposed(window) || !QQuickTest::qWaitForPolish(window)) return false;
        auto *toggle = item(popup, QStringLiteral("studio-switch-iconTilesEnabled"));
        if (!toggle || !toggle->isVisible()) {
            qWarning() << "Tile toggle missing or hidden:" << toggle
                << "section:" << popup->property("mainTabIndex")
                << "editor error:" << popup->property("studioError");
            return false;
        }
        QTest::mouseClick(window, Qt::LeftButton, {}, toggle->mapToScene(QPointF(toggle->width()/2, toggle->height()/2)).toPoint());
        if (!QQuickTest::qWaitForPolish(window)) return false;
        // Editing rebuilds the form delegates; reacquire the next control.
        auto *mode = item(popup, QStringLiteral("studio-combo-iconTileMode"));
        if (!mode || !mode->isVisible()) {
            qWarning() << "Tile mode missing or hidden:" << mode;
            return false;
        }
        mode->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        return QQuickTest::qWaitForPolish(window);
    };
    const auto click = [&](QObject *popup, const char *name) {
        auto *button = item(popup, QLatin1String(name));
        if (!button || !button->isVisible() || !button->isEnabled()) return false;
        QTest::mouseClick(qobject_cast<QQuickWindow *>(popup), Qt::LeftButton, {},
            button->mapToScene(QPointF(button->width()/2, button->height()/2)).toPoint());
        return true;
    };
    auto popup = open(); QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    QVERIFY(edit(popup.get()));
    QVERIFY(popup->property("hasSettingsChanges").toBool());
    const auto candidate = popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
    QCOMPARE(candidate.value("iconTileMode").toString(), QStringLiteral("custom"));
    QVERIFY(!candidate.value("iconTilesEnabled").toBool());
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    QVERIFY(click(popup.get(), "studio-cancel"));
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    popup.reset();
    popup = open(); QVERIFY(popup);
    QVERIFY(edit(popup.get()));
    QVERIFY(click(popup.get(), "studio-apply"));
    QCOMPARE(popup->property("studioError").toString(), QString{});
    QVERIFY(!popup->property("hasSettingsChanges").toBool());
    PanelRegistry reloaded;
    const auto saved = reloaded.panelDefinition(panel);
    QVERIFY(saved);
    QCOMPARE(saved->iconStyle.tileMode, QStringLiteral("custom"));
    QVERIFY(!saved->iconStyle.tilesEnabled);
    QCOMPARE(saved->settingsRevision, before.value("settingsRevision").toULongLong() + 1);
}

void PanelWindowCapabilityTest::studioPanelMotionControls()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel,
        registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}, {"layout", "ring"}, {"x", 340}, {"y", 220}}).value("success").toBool());
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    const auto freeFields = fieldKeys(backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList());
    for (const QString &key : {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("panelRotationMode")})
        QVERIFY2(freeFields.contains(key), qPrintable(key));
    // A free panel has no opening or
    // closing mechanism, so none of its settings is offered there.
    for (const QString &key : {QStringLiteral("presentationMode"), QStringLiteral("openDelay"),
         QStringLiteral("closeDelay"), QStringLiteral("collapseMechanism")})
        QVERIFY2(!freeFields.contains(key), qPrintable(key));
    // A curved free panel opens its folders along its own curve by default,
    // and offers that first, and the Möbius strip last; native panels keep
    // the five popup layouts.
    QCOMPARE(registry->panelValue(panel, QStringLiteral("folderLayout")).toString(), QStringLiteral("track"));
    const QVariantMap freeFolder = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
        .value("panelFields").toList(), QStringLiteral("folderLayout"));
    QCOMPARE(freeFolder.value("choices").toStringList(),
             QStringList({QStringLiteral("fan"), QStringLiteral("track"), QStringLiteral("grid"),
                          QStringLiteral("ring"), QStringLiteral("mobius")}));
    // Along the dock and an arc are one opening, under one name.
    QCOMPARE(freeFolder.value("options").toList().at(1).toMap().value("label").toString(),
             QStringLiteral("Along the dock"));
    const auto nativeFields = fieldKeys(backend.panelSettingsEditorSnapshot("bottom", "studio").value("panelFields").toList());
    QVERIFY(nativeFields.contains("presentationMode"));
    QVERIFY(!nativeFields.contains("x") && !nativeFields.contains("y"));
    const auto nativeBefore = registry->panelDefinition("bottom")->toPersistedMap();
    const auto refused = backend.applyPanelSettingsTransaction("bottom",
        registry->panelDefinition("bottom")->settingsRevision, {{"x", 340}});
    QCOMPARE(refused.value("errorCode").toString(), QStringLiteral("unavailable-panel-field"));
    QCOMPARE(registry->panelDefinition("bottom")->toPersistedMap(), nativeBefore);
    for (const auto &status : {backend.nativePanelPlacementStatus("bottom"), backend.nativePanelVisibilityStatus("bottom")}) {
        QCOMPARE(status.value("status").toString(), QStringLiteral("not-attempted"));
        QCOMPARE(status.value("errorCode").toString(), QString{});
        QVERIFY(!status.value("success").toBool());
    }
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&](const QString &panelId) {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            {"selectedPanelId", panelId}, {"mainTabIndex", 1}, {"subTabIndex", 9},
            {"width", 980}, {"height", 720}}));
    };
    const auto item = [](QObject *popup, const QString &name) -> QQuickItem * {
        QList<QQuickItem *> pending{qobject_cast<QQuickWindow *>(popup)->contentItem()};
        while (!pending.isEmpty()) {
            auto *candidate = pending.takeLast();
            if (candidate->isVisible() && candidate->objectName() == name) return candidate;
            pending.append(candidate->childItems());
        }
        return nullptr;
    };
    const auto press = [&](QObject *popup, const QString &name) {
        auto *window = qobject_cast<QQuickWindow *>(popup);
        auto *button = item(popup, name);
        QVERIFY(button && button->isEnabled());
        QTest::mouseClick(window, Qt::LeftButton, {},
            button->mapToScene({button->width()/2, button->height()/2}).toPoint());
    };
    // The free panel: position and rotation are edited and kept or dropped.
    for (const bool apply : {false, true}) {
        auto popup = open(panel); QVERIFY(popup);
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QVERIFY(!item(popup.get(), "studio-combo-presentationMode"));
        popup->setProperty("subTabIndex", 0);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        for (const QString &key : {QStringLiteral("x"), QStringLiteral("y")}) {
            auto *position = item(popup.get(), "studio-spin-" + key);
            QVERIFY(position);
            position->forceActiveFocus();
            QTest::keyClick(window, Qt::Key_Up);
            QVERIFY(QQuickTest::qWaitForPolish(window));
        }
        popup->setProperty("subTabIndex", 9);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        auto *rotation = item(popup.get(), "studio-combo-panelRotationMode");
        QVERIFY(rotation);
        rotation->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QCOMPARE(popup->property("studioError").toString(), QString{});
        QCOMPARE(popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap()
            .value("panelRotationMode").toString(), QStringLiteral("clockwise"));
        QVERIFY(popup->property("hasSettingsChanges").toBool());
        QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
        press(popup.get(), apply ? "studio-apply" : "studio-cancel");
        if (apply) QVERIFY(QQuickTest::qWaitForPolish(window));
        else QTRY_VERIFY(!window->isVisible());
        QCOMPARE(popup->property("studioError").toString(), QString{});
        if (!apply) QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    }
    PanelRegistry reloaded;
    const auto saved = reloaded.panelDefinition(panel);
    QVERIFY(saved);
    QCOMPARE(saved->placement.x, 341);
    QCOMPARE(saved->placement.y, 221);
    QCOMPARE(saved->presentation.mode, QStringLiteral("open"));
    QCOMPARE(saved->layout.rotationMode, QStringLiteral("clockwise"));
    // The edge panel keeps its opening and closing: the resting state and its
    // mechanism are edited on Animations, previewed, and kept on Apply.
    auto popup = open(QStringLiteral("bottom")); QVERIFY(popup);
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(QQuickTest::qWaitForPolish(window));
    auto *resting = item(popup.get(), "studio-combo-presentationMode");
    QVERIFY(resting);
    resting->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Down);
    QVERIFY(QQuickTest::qWaitForPolish(window));
    QCOMPARE(popup->property("studioError").toString(), QString{});
    const auto candidate = popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
    QCOMPARE(candidate.value("presentationMode").toString(), QStringLiteral("collapsed"));
    QCOMPARE(candidate.value("collapseMechanism").toString(), QStringLiteral("collapse-horizontal"));
    // The panel's preview is on Overview.
    QVERIFY(!item(popup.get(), "panel-studio-live-renderer-preview"));
    popup->setProperty("mainTabIndex", 0);
    QVERIFY(QQuickTest::qWaitForPolish(window));
    auto *preview = item(popup.get(), "panel-studio-live-renderer-preview");
    QVERIFY(preview);
    QTRY_COMPARE(preview->property("collapseProgress").toDouble(), 1.0);
    popup->setProperty("mainTabIndex", 1);
    popup->setProperty("subTabIndex", 9);
    QVERIFY(QQuickTest::qWaitForPolish(window));
    press(popup.get(), "studio-apply");
    QVERIFY(QQuickTest::qWaitForPolish(window));
    QCOMPARE(popup->property("studioError").toString(), QString{});
    PanelRegistry edgeReloaded;
    QCOMPARE(edgeReloaded.panelDefinition("bottom")->presentation.mode, QStringLiteral("collapsed"));
    QCOMPARE(edgeReloaded.panelDefinition("bottom")->presentation.collapseMechanism,
             QStringLiteral("collapse-horizontal"));
}

void PanelWindowCapabilityTest::platformOffRestoresTheCompleteFlatLook()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto apply = [&](const QVariantMap &values) {
        return window.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values, {});
    };
    auto flat = window.panelThemeCandidate(panel, "holographic-ring").value("values").toMap();
    flat.insert("appearance", "organic");
    flat.insert("color", "#476b83");
    flat.insert("opacity", 0.63);
    flat.insert("iconSize", 57);
    flat.insert("spacing", 13);
    flat.insert("iconShape", "diamond");
    flat.insert("panelMotionTarget", "items");
    flat.insert("panelRotationMode", "clockwise");
    flat.insert("panelTravelSpeed", 0.75);
    const auto initial = apply(flat);
    QVERIFY2(initial.value("success").toBool(), qPrintable(initial.value("errorMessage").toString()));
    const auto expected = ArchDock::PanelSettingsSchema::flatLookValues(
        registry->panelDefinition(panel)->toLegacyMap());
    QVERIFY(expected.contains("iconShape"));
    const auto motionValues = [&]() {
        const auto record = registry->panelDefinition(panel)->toLegacyMap();
        QVariantMap values;
        for (const QString &key : {QStringLiteral("panelMotionTarget"), QStringLiteral("panelRotationMode"),
                                   QStringLiteral("panelTravelSpeed"), QStringLiteral("panelRotationTrigger")})
            values.insert(key, record.value(key));
        return values;
    };
    const auto motion = motionValues();
    for (const QString &theme : {QStringLiteral("ring-platform-blue"),
                                QStringLiteral("octagon-platform-steel"),
                                QStringLiteral("arc-platform-orange"),
                                QStringLiteral("mesh-platform-cyan")}) {
        const auto candidate = window.panelThemeCandidate(panel, theme);
        QVERIFY2(candidate.value("success").toBool(), qPrintable(candidate.value("errorMessage").toString()));
        const auto loaded = apply(candidate.value("values").toMap());
        QVERIFY2(loaded.value("success").toBool(), qPrintable(loaded.value("errorMessage").toString()));
        QCOMPARE(registry->panelDefinition(panel)->surface.parameters2D.value("previousFlatLook").toMap(), expected);
        QCOMPARE(motionValues(), motion);
        PanelRegistry reopened;
        const auto remembered = reopened.panelDefinition(panel)->surface.parameters2D.value("previousFlatLook").toMap();
        QCOMPARE(remembered, expected);
        QCOMPARE(window.panelSettingsEditorSnapshot(panel, "studio").value("flatLookValues").toMap(),
                 ArchDock::PanelSettingsSchema::flatLookValues(reopened.panelDefinition(panel)->toLegacyMap()));
        auto restore = remembered;
        restore.insert("previousFlatLook", QVariantMap{});
        const auto restored = apply(restore);
        QVERIFY2(restored.value("success").toBool(), qPrintable(restored.value("errorMessage").toString()));
        QCOMPARE(ArchDock::PanelSettingsSchema::flatLookValues(registry->panelDefinition(panel)->toLegacyMap()), expected);
        QCOMPARE(motionValues(), motion);
        QCOMPARE(registry->panelDefinition(panel)->surface.parameters2D.value("previousFlatLook").toMap(), QVariantMap{});
        PanelRegistry restoredRegistry;
        QCOMPARE(ArchDock::PanelSettingsSchema::flatLookValues(restoredRegistry.panelDefinition(panel)->toLegacyMap()), expected);
    }
}

void PanelWindowCapabilityTest::tiltEditorsFollowTheSelectedRenderer()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto panel = registry->addFreePanel();
    auto fields = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
    QVERIFY(!fieldKeys(fields).contains("bakedTilt"));
    QVERIFY(!fieldKeys(fields).contains("scene3DCameraPitch"));
    const auto baked = registry->themeCandidate(panel, "ring-platform-blue", "complete");
    QVERIFY(baked.value("success").toBool());
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        baked.value("values").toMap()).value("success").toBool());
    fields = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
    const auto tilt = fieldByKey(fields, "bakedTilt");
    QVERIFY(!tilt.isEmpty());
    QCOMPARE(tilt.value("minimumValue").toDouble(), -10.0);
    QCOMPARE(tilt.value("maximumValue").toDouble(), 10.0);
    QVERIFY(!fieldKeys(fields).contains("scene3DCameraPitch"));
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"bakedTilt", 8.0}}).value("success").toBool());
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters2_5D.value("tilt").toDouble(), 8.0);
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    QCOMPARE(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"bakedTilt", 11.0}}).value("errorCode").toString(), QStringLiteral("tilt-out-of-range"));
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    const auto mesh = registry->themeCandidate(panel, "mesh-platform-cyan", "complete");
    QVERIFY(mesh.value("success").toBool());
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        mesh.value("values").toMap()).value("success").toBool());
    fields = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
    const bool available = ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT;
    QCOMPARE(fieldKeys(fields).contains("scene3DCameraPitch"), available);
    QCOMPARE(fieldKeys(fields).contains("scene3DCameraYaw"), available);
    QCOMPARE(fieldKeys(fields).contains("scene3DThickness"), available);
    QCOMPARE(fieldKeys(fields).contains("scene3DIconElevation"), available);
    QVERIFY(!fieldKeys(fields).contains("bakedTilt"));
    if (available) {
        QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
            {{"scene3DCameraPitch", -35.0}, {"scene3DCameraYaw", -20.0},
             {"scene3DThickness", 1.6}, {"scene3DIconElevation", 0.5}, {"scene3DIconDepth", 0.45},
             {"scene3DIconTurn", 20.0}, {"scene3DIconRelief", "block"},
             {"scene3DIconLighting", 0.8}, {"scene3DIconSolid", true}}).value("success").toBool());
        QCOMPARE(backend.panelRendererConfiguration(panel).value("scene3DCameraPitch").toDouble(), -35.0);
        const auto parameters = registry->panelDefinition(panel)->surface.parameters3D;
        QCOMPARE(parameters.value("cameraYaw").toDouble(), -20.0);
        QCOMPARE(parameters.value("thickness").toDouble(), 1.6);
        QCOMPARE(parameters.value("iconElevation").toDouble(), 0.5);
        QCOMPARE(parameters.value("iconDepth").toDouble(), 0.45);
        QCOMPARE(parameters.value("iconTurn").toDouble(), 20.0);
        QCOMPARE(parameters.value("iconRelief").toString(), QStringLiteral("block"));
        QCOMPARE(parameters.value("iconLighting").toDouble(), 0.8);
        // The 3D icons switch is kept with the panel and comes back with it.
        QVERIFY(parameters.value("iconSolid").toBool());
        QVERIFY(registry->panelDefinition(panel)->toLegacyMap().value("scene3DIconSolid").toBool());
    }
    const auto nativeBefore = registry->panelDefinition("bottom")->toPersistedMap();
    QVERIFY(!backend.applyPanelSettingsTransaction("bottom", registry->panelDefinition("bottom")->settingsRevision,
        {{"scene3DCameraPitch", 30.0}}).value("success").toBool());
    QCOMPARE(registry->panelDefinition("bottom")->toPersistedMap(), nativeBefore);
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panel)->surface.parameters2_5D.value("tilt").toDouble(), 8.0);
    if (available)
        QVERIFY(reloaded.panelDefinition(panel)->surface.parameters3D.value("iconSolid").toBool());
}

// An edge panel drawn in 3D stands on a straight platform along its edge,
// and the scene sets most of its 3D for it. What is its own is offered as on
// a free panel: on its 3D page its tilt from the screen's edge toward the
// middle, -60 to 60 degrees, and the quality it is drawn at; on Pedestals >
// 3D its Auto stands' column height, shown while Shape is Auto. The panel's
// own colour, which colours that platform, stays offered.
void PanelWindowCapabilityTest::edgePanelIn3DOffersItsOwnSettings()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const auto fieldsOf = [&](const QString &id) {
        return backend.panelSettingsEditorSnapshot(id, "studio").value("panelFields").toList();
    };
    // The 3D page's own rows; the look, its colour and its texture are on
    // Appearance.
    const auto ownKeys = [](const QVariantList &fields) {
        QSet<QString> keys;
        for (const QVariant &value : fields)
        {
            const QVariantMap field = value.toMap();
            const QString key = field.value("key").toString();
            if (field.value("section").toString() == QStringLiteral("panels-3d")
                && key != QStringLiteral("scene3DColor") && key != QStringLiteral("scene3DMaterial")
                && key != QStringLiteral("scene3DTexture"))
                keys.insert(key);
        }
        return keys;
    };
    const QSet<QString> edgeOwn{QStringLiteral("scene3DCameraPitch"), QStringLiteral("scene3DQuality")};
    const QString panel = QStringLiteral("bottom");
    auto fields = fieldsOf(panel);
    QVERIFY(!fieldKeys(fields).contains("scene3DCameraPitch"));
    QVERIFY(!fieldKeys(fields).contains("scene3DQuality"));
    // Flat, a render quality is refused and nothing changes.
    const QVariantMap flat = registry->panelDefinition(panel)->toPersistedMap();
    QCOMPARE(apply(panel, {{"scene3DQuality", "high"}}).value("errorCode").toString(),
             QStringLiteral("unavailable-panel-field"));
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), flat);
    QVERIFY(apply(panel, {{"rendererTier", "true3d"}}).value("success").toBool());
    QCOMPARE(backend.panelRendererConfiguration(panel).value("effectiveRendererTier").toString(),
             QStringLiteral("true3d"));
    fields = fieldsOf(panel);
    QStringList panel3D;
    for (const QVariant &value : fields)
    {
        const QVariantMap field = value.toMap();
        const QString key = field.value("key").toString();
        if (key.startsWith("scene3D") && field.value("section").toString() != QStringLiteral("icons-3d"))
            panel3D.append(key);
    }
    panel3D.sort();
    QCOMPARE(panel3D, QStringList({QStringLiteral("scene3DCameraPitch"), QStringLiteral("scene3DIconElevation"),
                                   QStringLiteral("scene3DQuality")}));
    // The Auto column's height waits for Auto stands.
    QVERIFY(fieldByKey(fields, "scene3DIconElevation").value("inactive").toBool());
    QCOMPARE(ownKeys(fields), edgeOwn);
    const auto tilt = fieldByKey(fields, "scene3DCameraPitch");
    QCOMPARE(tilt.value("label").toString(), QStringLiteral("Tilt"));
    QCOMPARE(tilt.value("minimumValue").toDouble(), -60.0);
    QCOMPARE(tilt.value("maximumValue").toDouble(), 60.0);
    QVERIFY(fieldKeys(fields).contains("color"));
    // Render quality as a free panel's: Low, Medium or High, Medium unless
    // chosen.
    const QVariantMap quality = fieldByKey(fields, "scene3DQuality");
    QVERIFY(!quality.value("inactive").toBool());
    QCOMPARE(quality.value("label").toString(), QStringLiteral("Render quality"));
    QCOMPARE(quality.value("choices").toStringList(),
             QStringList({QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high")}));
    QCOMPARE(quality.value("defaultValue").toString(), QStringLiteral("medium"));
    QCOMPARE(backend.panelSettingsEditorSnapshot(panel, "studio").value("panelValues").toMap()
                 .value("scene3DQuality").toString(), QStringLiteral("medium"));
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    auto mesh = registry->themeCandidate(free, QStringLiteral("mesh-platform-cyan"), QStringLiteral("complete"))
        .value(QStringLiteral("values")).toMap();
    mesh.insert(QStringLiteral("rendererTier"), QStringLiteral("true3d"));
    QVERIFY(apply(free, mesh).value("success").toBool());
    const QVariantMap freeQuality = fieldByKey(fieldsOf(free), "scene3DQuality");
    QVERIFY(!freeQuality.isEmpty());
    for (const char *property : {"label", "choices", "defaultValue", "kind"})
        QVERIFY2(quality.value(property) == freeQuality.value(property), property);
    QVERIFY(apply(panel, {{"scene3DCameraPitch", 45.0}}).value("success").toBool());
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("cameraPitch").toDouble(), 45.0);
    // It leans the other way too.
    QVERIFY(apply(panel, {{"scene3DCameraPitch", -35.0}}).value("success").toBool());
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("cameraPitch").toDouble(), -35.0);
    for (const QString &value : {QStringLiteral("high"), QStringLiteral("low"), QStringLiteral("medium")})
    {
        QVERIFY2(apply(panel, {{"scene3DQuality", value}}).value("success").toBool(), qPrintable(value));
        QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("quality").toString(), value);
        QCOMPARE(backend.panelRendererConfiguration(panel).value("scene3DQuality").toString(), value);
        if (value == QStringLiteral("high"))
        {
            // Kept when Arch Dock starts again.
            PanelRegistry reloaded;
            QCOMPARE(reloaded.panelDefinition(panel)->surface.parameters3D.value("quality").toString(), value);
        }
    }
    // A bar is not offered 3D (barsAreNotOffered3D): set to it, it is drawn
    // in its flat look, with no 3D settings of its own.
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(apply(bar, {{"rendererTier", "true3d"}}).value("success").toBool());
    QVERIFY(ownKeys(fieldsOf(bar)).isEmpty());
    QCOMPARE(apply(bar, {{"scene3DQuality", "high"}}).value("errorCode").toString(),
             QStringLiteral("unavailable-panel-field"));
    // A saved profile's copy of the 3D panel: chosen there, the desktop's
    // panel stays as it is.
    QString error;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Edge 3D"),
        {*registry->panelDefinition(panel)}, &error);
    QVERIFY2(profile, qPrintable(error));
    const QString profileId = profile->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    QVERIFY(fieldKeys(backend.profilePanelEditorSnapshot(profileId, panel, "studio").value("panelFields").toList())
        .contains("scene3DQuality"));
    const QVariantMap desktop = registry->panelDefinition(panel)->toPersistedMap();
    const QVariantMap kept = backend.applyProfilePanelSettings(profileId, panel, profile->revision,
        {{"scene3DQuality", "high"}});
    QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, panel)->surface.parameters3D.value("quality").toString(),
             QStringLiteral("high"));
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), desktop);
}

// An edge panel's or a bar's 3D plate is generated along its edge and wears
// the flat panelpaper as its Default: its Appearance page keeps the
// Panelpaper list and the look's own settings, as when it is flat, and a
// decoration worn in its place greys the list out. A free 3D panel picks its
// look on its 3D Panelpaper.
void PanelWindowCapabilityTest::edgePanelIn3DWearsItsOwnPanelpaper()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const auto fieldsOf = [&](const QString &id) {
        return backend.panelSettingsEditorSnapshot(id, "studio").value("panelFields").toList();
    };
    // A bar is drawn flat (barsAreNotOffered3D): the bottom panel alone.
    for (const QString &id : {QStringLiteral("bottom")})
    {
        QVERIFY2(apply(id, {{"appearance", "lightning"}}).value("success").toBool(), qPrintable(id));
        const QStringList flatChoices = fieldByKey(fieldsOf(id), "appearance").value("choices").toStringList();
        QVERIFY2(flatChoices.contains(QStringLiteral("metallic")), qPrintable(id));
        QVERIFY2(apply(id, {{"rendererTier", "true3d"}}).value("success").toBool(), qPrintable(id));
        QCOMPARE(backend.panelRendererConfiguration(id).value("effectiveRendererTier").toString(),
                 QStringLiteral("true3d"));
        const QVariantList fields = fieldsOf(id);
        const QVariantMap look = fieldByKey(fields, "appearance");
        QVERIFY2(!look.isEmpty(), qPrintable(id));
        QVERIFY(!look.value("inactive").toBool());
        QCOMPARE(look.value("label").toString(), QStringLiteral("Panelpaper"));
        QCOMPARE(look.value("section").toString(), QStringLiteral("panels-appearance"));
        QCOMPARE(look.value("choices").toStringList(), flatChoices);
        const QList<QPair<QString, QString>> lightningRows{
            {QStringLiteral("panelLookBackground"), QStringLiteral("Lightning background")},
            {QStringLiteral("panelLookColour"), QStringLiteral("Lightning colour")},
            {QStringLiteral("lookMotionSpeed"), QStringLiteral("Strike rate")}};
        for (const auto &[key, label] : lightningRows)
        {
            const QVariantMap field = fieldByKey(fields, key);
            QVERIFY2(!field.isEmpty() && !field.value("inactive").toBool(), qPrintable(id + QStringLiteral(": ") + key));
            QCOMPARE(field.value("label").toString(), label);
            QCOMPARE(field.value("section").toString(), QStringLiteral("panels-appearance"));
        }
        // A free panel's 3D look settings are not an edge plate's.
        for (const QString &key : {QStringLiteral("scene3DMaterial"), QStringLiteral("scene3DTexture"),
                                   QStringLiteral("scene3DColor")})
            QVERIFY2(fieldByKey(fields, key).isEmpty(), qPrintable(id + QStringLiteral(": ") + key));
        QVERIFY(!fieldByKey(fields, "scene3DCameraPitch").isEmpty());
        // Another panelpaper is taken, and the plate wears it in 3D.
        const QVariantMap metal = apply(id, {{"appearance", "metallic"}});
        QVERIFY2(metal.value("success").toBool(), qPrintable(id + QStringLiteral(": ")
            + metal.value("errorCode").toString()));
        const QVariantMap configuration = backend.panelRendererConfiguration(id);
        QCOMPARE(configuration.value("appearance").toString(), QStringLiteral("metallic"));
        QCOMPARE(configuration.value("scene3DMaterial").toString(), QStringLiteral("theme"));
        QCOMPARE(configuration.value("scene3DTexture").toString(), QStringLiteral("theme"));
        QCOMPARE(configuration.value("effectiveRendererTier").toString(), QStringLiteral("true3d"));
        QCOMPARE(fieldByKey(fieldsOf(id), "panelLookColour").value("label").toString(), QStringLiteral("Metal finish"));
        // A decoration stands in the plate's place: the list stays, greyed out.
        QVERIFY(apply(id, {{"panelDecoration", "starship-red-core"}}).value("success").toBool());
        const QVariantMap decorated = fieldByKey(fieldsOf(id), "appearance");
        QVERIFY2(!decorated.isEmpty() && decorated.value("inactive").toBool(), qPrintable(id));
        QVERIFY(apply(id, {{"panelDecoration", ""}}).value("success").toBool());
        // Crystal's sparkle is drawn on a flat panel alone.
        QVERIFY(apply(id, {{"appearance", "crystal"}}).value("success").toBool());
        QVERIFY(fieldByKey(fieldsOf(id), "sparkleIntensity").isEmpty());
        QVERIFY(apply(id, {{"appearance", "metallic"}}).value("success").toBool());
    }
    // A saved profile's copy of the 3D edge panel takes another panelpaper;
    // the desktop's panel keeps its own.
    QString error;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Edge 3D"),
        {*registry->panelDefinition(QStringLiteral("bottom"))}, &error);
    QVERIFY2(profile, qPrintable(error));
    const QString profileId = profile->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    QVERIFY(fieldKeys(backend.profilePanelEditorSnapshot(profileId, QStringLiteral("bottom"), "studio")
        .value("panelFields").toList()).contains("appearance"));
    const QVariantMap kept = backend.applyProfilePanelSettings(profileId, QStringLiteral("bottom"),
        profile->revision, {{"appearance", "neon"}});
    QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, QStringLiteral("bottom"))->surface.appearance, QStringLiteral("neon"));
    QCOMPARE(registry->panelValue(QStringLiteral("bottom"), "appearance").toString(), QStringLiteral("metallic"));
    // A free 3D panel's look is its 3D Panelpaper.
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    QVERIFY(apply(free, {{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"},
                         {"scene3DMaterial", "lightning"}, {"scene3DTexture", "lightning"}}).value("success").toBool());
    const QVariantList freeFields = fieldsOf(free);
    QVERIFY(fieldByKey(freeFields, "appearance").isEmpty());
    QVERIFY(fieldByKey(freeFields, "color").isEmpty());
    QVERIFY(!fieldByKey(freeFields, "scene3DMaterial").isEmpty());
    const QVariantMap freeColour = fieldByKey(freeFields, "panelLookColour");
    QCOMPARE(freeColour.value("section").toString(), QStringLiteral("panels-3d"));
    QCOMPARE(freeColour.value("label").toString(), QStringLiteral("Lightning colour"));
}

// Panel Studio's Appearance page of a 3D edge panel or bar shows its
// panelpaper list under the Panelpaper heading, with the look's own settings
// after its colour, and no Reset material, which has nothing to reset there
// (asked for all the same, it does nothing and raises no error). A free 3D
// panel keeps its 3D Panelpaper and the button.
void PanelWindowCapabilityTest::studioEdgePanelIn3DShowsItsPanelpaper()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    QStringList typeErrors;
    connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings)
        {
            if (warning.url().path().contains(QStringLiteral("/qml/runtime/"))
                && warning.toString().contains(QStringLiteral("TypeError")))
                typeErrors.append(warning.toString());
        }
    });
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // The rows shown, the first one under the Panelpaper heading, and whether
    // Reset material is offered.
    struct Page {
        int headings = 0;
        QString firstUnderHeading;
        QVariantMap firstRow;
        QStringList shown;
        bool reset = false;
        QVariantList rows;
    };
    const auto read = [&](QObject *popup) {
        Page page;
        QVariant value;
        QMetaObject::invokeMethod(popup, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
        page.rows = toList(value);
        bool underHeading = false;
        for (const QVariant &item : page.rows)
        {
            const QVariantMap row = item.toMap();
            const QString kind = row.value("kind").toString();
            if (kind == QStringLiteral("section"))
            {
                underHeading = row.value("label").toString() == QStringLiteral("Panelpaper");
                if (underHeading)
                    ++page.headings;
                continue;
            }
            for (const QVariant &action : toList(row.value("actions")))
                if (action.toMap().value("action").toString() == QStringLiteral("reset-3d-material"))
                    page.reset = true;
            const QString key = row.value("key").toString();
            if (key.isEmpty() || kind == QStringLiteral("readonly")
                || (row.contains("available") && !row.value("available").toBool()))
                continue;
            page.shown.append(key);
            if (underHeading && page.firstUnderHeading.isEmpty())
            {
                page.firstUnderHeading = key;
                page.firstRow = row;
            }
        }
        return page;
    };
    const auto open = [&](const QString &id) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
        if (auto *window = qobject_cast<QQuickWindow *>(popup.get()))
        {
            window->show();
            QTest::qWaitForWindowExposed(window);
        }
        return popup;
    };
    const auto resetMaterial = [&](QObject *popup) {
        QMetaObject::invokeMethod(popup, "performStudioAction",
            Q_ARG(QVariant, QStringLiteral("reset-3d-material")), Q_ARG(QVariant, QVariantMap{}));
        QCoreApplication::processEvents();
    };
    // A bar is drawn flat (barsAreNotOffered3D): the bottom panel alone.
    for (const QString &id : {QStringLiteral("bottom")})
    {
        QVERIFY2(apply(id, {{"appearance", "lightning"}}), qPrintable(id));
        QVERIFY2(apply(id, {{"rendererTier", "true3d"}}), qPrintable(id));
        std::unique_ptr<QObject> popup = open(id);
        QVERIFY(popup);
        if (popup->property("scene3DControlsAvailable").toBool())
            QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
        const Page page = read(popup.get());
        QCOMPARE(page.headings, 1);
        QVERIFY2(page.firstUnderHeading == QStringLiteral("appearance"),
                 qPrintable(id + QStringLiteral(": ") + page.firstUnderHeading));
        QCOMPARE(page.firstRow.value("kind").toString(), QStringLiteral("combo"));
        QStringList options;
        for (const QVariant &option : toList(page.firstRow.value("options")))
            options.append(option.toMap().value("value").toString());
        QVERIFY2(options.contains(QStringLiteral("lightning")) && options.contains(QStringLiteral("metallic")),
                 qPrintable(options.join(',')));
        const qsizetype colour = page.shown.indexOf(QStringLiteral("color"));
        QVERIFY2(colour >= 0, qPrintable(id + QStringLiteral(": ") + page.shown.join(',')));
        for (const QString &key : {QStringLiteral("panelLookBackground"), QStringLiteral("panelLookColour"),
                                   QStringLiteral("lookMotionSpeed")})
            QVERIFY2(page.shown.indexOf(key) > colour, qPrintable(id + QStringLiteral(": ") + page.shown.join(',')));
        QVERIFY2(!page.reset, qPrintable(id));
        const qsizetype errors = typeErrors.size();
        resetMaterial(popup.get());
        QVERIFY2(typeErrors.size() == errors, qPrintable(typeErrors.join('\n')));
        QVERIFY(!popup->property("hasPendingChanges").toBool());
        // The list takes another panelpaper, and the panel stays in 3D.
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "appearance"}, {"scope", "panel"}})),
            Q_ARG(QVariant, QStringLiteral("metallic"))));
        QVERIFY(popup->property("hasPendingChanges").toBool());
        QVariant applied;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
        QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
        QCOMPARE(registry->panelValue(id, "appearance").toString(), QStringLiteral("metallic"));
        QCOMPARE(backend.panelRendererConfiguration(id).value("effectiveRendererTier").toString(),
                 QStringLiteral("true3d"));
    }
    // A free 3D panel: its 3D Panelpaper, and Reset material puts it back.
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    QVERIFY(apply(free, {{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"},
                         {"scene3DMaterial", "lightning"}, {"scene3DTexture", "lightning"}}));
    std::unique_ptr<QObject> popup = open(free);
    QVERIFY(popup);
    const bool drawn3D = popup->property("scene3DControlsAvailable").toBool();
    if (drawn3D)
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
    const Page page = read(popup.get());
    QVERIFY(!page.shown.contains(QStringLiteral("appearance")));
    if (drawn3D)
    {
        bool material = false;
        for (const QVariant &row : page.rows)
            material = material || (row.toMap().value("key").toString() == QStringLiteral("scene3DMaterial")
                && row.toMap().value("label").toString() == QStringLiteral("Panelpaper"));
        QVERIFY(material);
        QVERIFY(page.reset);
    }
    const qsizetype errors = typeErrors.size();
    resetMaterial(popup.get());
    QVERIFY2(typeErrors.size() == errors, qPrintable(typeErrors.join('\n')));
    for (const QString &key : {QStringLiteral("scene3DMaterial"), QStringLiteral("scene3DTexture")})
    {
        QVariant staged;
        QMetaObject::invokeMethod(popup.get(), "panelValue", Q_RETURN_ARG(QVariant, staged),
                                  Q_ARG(QVariant, key), Q_ARG(QVariant, QVariant{}));
        QCOMPARE(staged.toString(), QStringLiteral("theme"));
    }
    QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges");
}

// An edge panel's or a bar's flat look is a band drawn without a halo, so
// that its light stays in the panel: Neon's light is all halo and Aurora's
// curtains do not take the setting, so neither offers a glow there, and a
// value set in another look is kept, not changed. The looks whose light is
// in the band offer theirs. A free panel's halo is drawn round it, so every
// look offers its glow.
void PanelWindowCapabilityTest::edgeBandsOfferNoNeonOrAuroraGlow()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const auto glowOf = [&](const QString &id) {
        return fieldByKey(backend.panelSettingsEditorSnapshot(id, "studio").value("panelFields").toList(),
                          "glowIntensity");
    };
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    const QString free = registry->addFreePanel();
    QVERIFY(!left.isEmpty() && !bar.isEmpty() && !free.isEmpty());
    const QHash<QString, QString> labels{{QStringLiteral("neon"), QStringLiteral("Neon glow")},
        {QStringLiteral("aurora"), QStringLiteral("Aurora glow")},
        {QStringLiteral("lightning"), QStringLiteral("Lightning glow")},
        {QStringLiteral("plasma"), QStringLiteral("Plasma glow")},
        {QStringLiteral("futuristic"), QStringLiteral("Circuit glow")}};
    for (const QString &look : {QStringLiteral("neon"), QStringLiteral("aurora"), QStringLiteral("lightning"),
                                QStringLiteral("plasma"), QStringLiteral("futuristic")})
    {
        for (const QString &id : {QStringLiteral("bottom"), left, bar, free})
        {
            const QString tag = id + QLatin1Char('/') + look;
            QVERIFY2(apply(id, {{"appearance", look}}).value("success").toBool(), qPrintable(tag));
            const QVariantMap field = glowOf(id);
            const bool none = id != free && (look == QStringLiteral("neon") || look == QStringLiteral("aurora"));
            QVERIFY2(field.isEmpty() == none, qPrintable(tag));
            if (!none)
                QCOMPARE(field.value("label").toString(), labels.value(look));
        }
    }
    // A value set in another look is kept, and refused while it cannot act.
    QVERIFY(apply("bottom", {{"appearance", "plasma"}, {"glowIntensity", 1.6}}).value("success").toBool());
    QCOMPARE(backend.panelRendererConfiguration("bottom").value("glowIntensity").toDouble(), 1.6);
    QVERIFY(apply("bottom", {{"appearance", "neon"}}).value("success").toBool());
    QCOMPARE(registry->panelValue("bottom", "glowIntensity").toDouble(), 1.6);
    const QVariantMap before = registry->panelDefinition("bottom")->toPersistedMap();
    QCOMPARE(apply("bottom", {{"glowIntensity", 0.4}}).value("errorCode").toString(),
             QStringLiteral("unavailable-panel-field"));
    QCOMPARE(registry->panelDefinition("bottom")->toPersistedMap(), before);
    // Panel Studio sends its whole snapshot: the value it was given passes.
    QVERIFY(apply("bottom", {{"opacity", 0.8}, {"glowIntensity", 1.6}}).value("success").toBool());
    QVERIFY(apply("bottom", {{"appearance", "plasma"}}).value("success").toBool());
    QVERIFY(!glowOf("bottom").isEmpty());
    QCOMPARE(backend.panelSettingsEditorSnapshot("bottom", "studio").value("panelValues").toMap()
                 .value("glowIntensity").toDouble(), 1.6);
    // A free panel's Neon glow acts.
    QVERIFY(apply(free, {{"appearance", "neon"}}).value("success").toBool());
    QVERIFY(apply(free, {{"glowIntensity", 0.4}}).value("success").toBool());
    // Panel Studio's Appearance page.
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto glowRows = [&](const QString &id, bool *offered) {
        QStringList rows;
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
        if (!studio)
            return rows;
        QVariant appearance;
        QMetaObject::invokeMethod(studio.get(), "panelAppearanceRows", Q_RETURN_ARG(QVariant, appearance));
        for (const QVariant &row : toList(appearance))
            if (row.toMap().value("key").toString() == QStringLiteral("glowIntensity"))
                rows.append(row.toMap().value("label").toString());
        QVariant isOffered;
        QMetaObject::invokeMethod(studio.get(), "fieldOffered", Q_RETURN_ARG(QVariant, isOffered),
                                  Q_ARG(QVariant, QStringLiteral("glowIntensity")));
        *offered = isOffered.toBool();
        return rows;
    };
    bool offered = true;
    QVERIFY(apply("bottom", {{"appearance", "aurora"}}).value("success").toBool());
    QCOMPARE(glowRows("bottom", &offered), QStringList{});
    QVERIFY(!offered);
    QVERIFY(apply("bottom", {{"appearance", "plasma"}}).value("success").toBool());
    QCOMPARE(glowRows("bottom", &offered), QStringList{QStringLiteral("Plasma glow")});
    QVERIFY(offered);
    QVERIFY(apply(bar, {{"appearance", "neon"}}).value("success").toBool());
    QCOMPARE(glowRows(bar, &offered), QStringList{});
    QVERIFY(!offered);
    // Why: the flat renderer draws a look's halo only round a look that is no
    // band, and Aurora's light is in its curtains, before the moving light the
    // glow brightens (tst_PanelScene shows the edge look is a band).
    const QString flat = sourceText(QStringLiteral("qml/ArchDock/Rendering/renderers/PanelProcedural2D.qml"))
        .simplified();
    QVERIFY(!flat.isEmpty());
    QVERIFY(flat.contains(QStringLiteral("context.shadowColor = root.lookGlow > 0 "
                                         "&& !(Number(root.geometry.bandWidth || 0) > 0)")));
    const qsizetype curtains = flat.indexOf(QStringLiteral("if (root.surfaceStyle.clearGround) return"));
    QVERIFY(curtains >= 0);
    QVERIFY(curtains < flat.indexOf(QStringLiteral("context.strokeStyle = \"rgba(225,250,255,\" + Math.min(1, root.lookGlow *")));
}

// On a 3D edge panel or bar an Auto stand is a column under its icon, as
// tall as Pedestal height sets: the row is offered on Pedestals > 3D while
// Shape is Auto, and kept, out of sight, with another shape.
void PanelWindowCapabilityTest::edgeAutoStandsIn3DOfferPedestalHeight()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto heightOf = [&](const QString &id) {
        return fieldByKey(backend.panelSettingsEditorSnapshot(id, "studio").value("panelFields").toList(),
                          "scene3DIconElevation");
    };
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // Where 3D is drawn (the private session's native run), the page itself.
    const bool drawn3D = qEnvironmentVariableIsSet("ARCHDOCK_NATIVE_UI_PROBE");
    // A bar is drawn flat (barsAreNotOffered3D): the bottom panel alone.
    for (const QString &id : {QStringLiteral("bottom")})
    {
        QVERIFY2(apply(id, {{"pedestalShape", "auto"}}), qPrintable(id));
        QVERIFY2(heightOf(id).isEmpty(), qPrintable(id));
        QVERIFY2(apply(id, {{"rendererTier", "true3d"}}), qPrintable(id));
        QCOMPARE(backend.panelRendererConfiguration(id).value("effectiveRendererTier").toString(),
                 QStringLiteral("true3d"));
        QVariantMap height = heightOf(id);
        QVERIFY2(!height.isEmpty() && !height.value("inactive").toBool(), qPrintable(id));
        QCOMPARE(height.value("section").toString(), QStringLiteral("pedestals-3d"));
        QCOMPARE(height.value("label").toString(), QStringLiteral("Pedestal height"));
        QCOMPARE(height.value("minimumValue").toDouble(), 0.0);
        // Up to 1.2 icon sizes: taller, the edge panel's near camera would
        // show the column as a spike running off the screen.
        QCOMPARE(height.value("maximumValue").toDouble(), 1.2);
        QCOMPARE(height.value("defaultValue").toDouble(), 0.3);
        QVERIFY2(apply(id, {{"scene3DIconElevation", 1.2}}), qPrintable(id));
        QCOMPARE(registry->panelDefinition(id)->surface.parameters3D.value("iconElevation").toDouble(), 1.2);
        QCOMPARE(backend.panelRendererConfiguration(id).value("scene3DIconElevation").toDouble(), 1.2);
        for (const QString &shape : {QStringLiteral("auto"), QStringLiteral("disc")})
        {
            const QString tag = id + QLatin1Char('/') + shape;
            QVERIFY2(apply(id, {{"pedestalShape", shape}}), qPrintable(tag));
            std::unique_ptr<QObject> popup(component.createWithInitialProperties({
                {"selectedPanelId", id}, {"mainTabIndex", 4}, {"subTabIndex", 2}}));
            QVERIFY2(popup, qPrintable(tag));
            QVariant offered;
            QMetaObject::invokeMethod(popup.get(), "fieldOffered", Q_RETURN_ARG(QVariant, offered),
                                      Q_ARG(QVariant, QStringLiteral("scene3DIconElevation")));
            QVERIFY2(offered.toBool() == (shape == QStringLiteral("auto")), qPrintable(tag));
            if (!drawn3D)
                continue;
            auto *window = qobject_cast<QQuickWindow *>(popup.get());
            QVERIFY(window);
            window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
            QVariant rows;
            QMetaObject::invokeMethod(popup.get(), "pedestal3DRows", Q_RETURN_ARG(QVariant, rows));
            QStringList keys;
            for (const QVariant &row : toList(rows))
                if (!row.toMap().value("key").toString().isEmpty())
                    keys.append(row.toMap().value("key").toString());
            if (shape == QStringLiteral("auto"))
            {
                QVERIFY2(keys.count(QStringLiteral("scene3DIconElevation")) == 1, qPrintable(keys.join(',')));
                QCOMPARE(keys.last(), QStringLiteral("scene3DIconElevation"));
            }
            else
            {
                QVERIFY2(!keys.contains(QStringLiteral("scene3DIconElevation")), qPrintable(keys.join(',')));
            }
        }
        // With another shape the value is kept, and a change is still taken.
        height = heightOf(id);
        QVERIFY2(!height.isEmpty() && height.value("inactive").toBool(), qPrintable(id));
        QCOMPARE(registry->panelDefinition(id)->surface.parameters3D.value("iconElevation").toDouble(), 1.2);
        QVERIFY2(apply(id, {{"scene3DIconElevation", 0.8}}), qPrintable(id));
    }
    // A free panel's column still goes up to 2 icon sizes.
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    QVERIFY(apply(free, {{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"},
                         {"pedestalShape", "auto"}}));
    QCOMPARE(heightOf(free).value("maximumValue").toDouble(), 2.0);
}

// Reduced motion is one global setting: every dock, edge or free, is told of
// it, and its icon animations hold still. A panel's record keeps a flag of
// its own, which once hid the global setting from every dock.
void PanelWindowCapabilityTest::globalReducedMotionReachesEveryDock()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString free = registry->addFreePanel();
    const auto reduced = [&](const QString &panel) {
        const bool dock = backend.dockConfiguration(panel).value("reducedMotion").toBool();
        const bool renderer = backend.panelRendererConfiguration(panel).value("reducedMotion").toBool();
        return dock && renderer ? 1 : !dock && !renderer ? 0 : -1;
    };
    for (const bool on : {true, false})
    {
        QVERIFY(backend.applyPanelSettingsTransaction("bottom", registry->panelDefinition("bottom")->settingsRevision,
            {}, {{"reducedMotion", on}}).value("success").toBool());
        QCOMPARE(reduced("bottom"), on ? 1 : 0);
        QCOMPARE(reduced(free), on ? 1 : 0);
    }
}

// An Empty panel along an edge holds the folders and files dropped on it
// alone: they are its own entries, which its own remove takes away again,
// and the launchers the other edge panels share stay as they were. Panel
// Studio offers Empty on every edge panel and on a bar, which then holds its
// own items beside its widgets too, and calls the hybrid type Launcher +
// open apps.
void PanelWindowCapabilityTest::emptyEdgePanelHoldsItsOwnItems()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString folder = files.filePath("Projects");
    QVERIFY(QDir().mkpath(folder));
    QFile note(files.filePath("note.txt"));
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("note");
    note.close();
    const QString panel = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!panel.isEmpty());
    QVERIFY(registry->panelDefinition(panel)->holdsOwnEntries());
    const auto appIds = [](const QVariantList &entries) {
        QStringList ids;
        for (const QVariant &entry : entries)
            ids.append(entry.toMap().value("appId").toString());
        return ids;
    };
    const QStringList shared = appIds(backend.dockEntries(QStringLiteral("launcher")));
    QVERIFY(backend.pinPanelUrls(panel, {QUrl::fromLocalFile(folder).toString(),
                                         QUrl::fromLocalFile(note.fileName()).toString()}));
    const QVariantList own = backend.dockEntriesForPanel(panel, QStringLiteral("empty"));
    QCOMPARE(own.size(), 2);
    for (const QVariant &value : own)
    {
        const QVariantMap entry = value.toMap();
        QVERIFY(ArchDock::PanelContent::isUrlEntryId(entry.value("panelEntryId").toString()));
        QVERIFY(!entry.value("running").toBool());
    }
    QCOMPARE(appIds(backend.dockEntries(QStringLiteral("launcher"))), shared);
    QVERIFY(backend.removePanelContent(panel, own.first().toMap().value("panelEntryId").toString()));
    QCOMPARE(backend.dockEntriesForPanel(panel, QStringLiteral("empty")).size(), 1);

    const auto typeField = [&backend](const QString &id) {
        return fieldByKey(backend.panelSettingsEditorSnapshot(id, "studio").value("panelFields").toList(), "type");
    };
    const QVariantMap type = typeField(panel);
    QVERIFY(type.value("choices").toStringList().contains("empty"));
    QString hybridName;
    for (const QVariant &option : type.value("options").toList())
        if (option.toMap().value("value").toString() == QLatin1String("hybrid"))
            hybridName = option.toMap().value("label").toString();
    QCOMPARE(hybridName, QStringLiteral("Launcher + open apps"));
    // Every edge offers it, whatever the panel shows now.
    for (const QString &edge : {QStringLiteral("bottom"), QStringLiteral("left"), QStringLiteral("right")})
    {
        const QString other = registry->addPanel(edge, QStringLiteral("hybrid"));
        QVERIFY2(!other.isEmpty(), qPrintable(edge));
        QVERIFY2(typeField(other).value("choices").toStringList().contains("empty"), qPrintable(edge));
    }
    // So does a bar, and an Empty bar holds its own items, its dock kept.
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(typeField(bar).value("choices").toStringList().contains("empty"));
    QVERIFY(backend.applyPanelSettingsTransaction(bar, registry->panelDefinition(bar)->settingsRevision,
        {{QStringLiteral("type"), QStringLiteral("empty")}}).value("success").toBool());
    QVERIFY(registry->panelDefinition(bar)->holdsOwnEntries());
    QVERIFY(backend.pinPanelUrls(bar, {QUrl::fromLocalFile(folder).toString()}));
    const QVariantList barOwn = backend.dockEntriesForPanel(bar, QStringLiteral("empty"));
    QCOMPARE(barOwn.size(), 1);
    QVERIFY(!barOwn.first().toMap().value("running").toBool());
    QCOMPARE(appIds(backend.dockEntries(QStringLiteral("launcher"))), shared);
}

// Idle rotate turns each icon on its upright axis over its stand, which only
// a 3D panel draws, so the Animation list offers it on 3D panels alone. A
// flat panel that already uses it keeps it listed, so the list still shows
// the panel's own value.
void PanelWindowCapabilityTest::idleRotateIsOfferedOnThreeDPanelsAlone()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto choices = [&](const QString &panelId) {
        return fieldByKey(backend.panelSettingsEditorSnapshot(panelId, "studio")
            .value("panelFields").toList(), QStringLiteral("iconAnimation"))
            .value("choices").toStringList();
    };
    const QString panel = registry->addFreePanel();
    const auto blue = registry->themeCandidate(panel, "ring-platform-blue", "complete");
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        blue.value("values").toMap()).value("success").toBool());
    QVERIFY(choices(panel).contains(QStringLiteral("spin")));
    QVERIFY(!choices(panel).contains(QStringLiteral("idle-rotate")));
    QVERIFY(!choices(QStringLiteral("bottom")).isEmpty());
    QVERIFY(!choices(QStringLiteral("bottom")).contains(QStringLiteral("idle-rotate")));
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        return;
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"rendererTier", "true3d"}}).value("success").toBool());
    QVERIFY(choices(panel).contains(QStringLiteral("idle-rotate")));
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"iconAnimation", "idle-rotate"}}).value("success").toBool());
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"rendererTier", "procedural2d"}}).value("success").toBool());
    QCOMPARE(registry->panelValue(panel, QStringLiteral("iconAnimation")).toString(),
             QStringLiteral("idle-rotate"));
    QVERIFY(choices(panel).contains(QStringLiteral("idle-rotate")));
}

// Desktop 3D editing starts only for a free panel drawn in 3D,
// and the panel's gizmo cannot change anything outside such an edit.
void PanelWindowCapabilityTest::sceneEditAuditionsOnlyAFree3DPanel()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && session);
    const auto begin = [&](const QString &panelId) {
        return session->beginPreview({{"kind", "scene3d"}, {"panelId", panelId}});
    };
    QCOMPARE(begin("bottom").value("errorCode").toString(), QStringLiteral("scene-edit-needs-free-panel"));
    const QString panel = registry->addFreePanel();
    const auto blue = registry->themeCandidate(panel, "ring-platform-blue", "complete");
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        blue.value("values").toMap()).value("success").toBool());
    QCOMPARE(begin(panel).value("errorCode").toString(), QStringLiteral("scene-edit-needs-3d"));
    QCOMPARE(session->beginPreview({{"kind", "scene3d"}, {"panelId", panel}, {"presetId", "x"}})
                 .value("errorCode").toString(), QStringLiteral("invalid-preview-request"));
    QVERIFY(!backend.panelRendererConfiguration(panel).value("sceneEditActive").toBool());
    QCOMPARE(backend.updateSceneEditDraft(panel, {{"scene3DRoll", 10.0}}).value("errorCode").toString(),
             QStringLiteral("scene-edit-not-active"));
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        return;
    // Drawn in 3D, the panel passes preparation; this session has no Plasma
    // host to verify, which the private desktop matrix provides.
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"rendererTier", "true3d"}}).value("success").toBool());
    const auto started = begin(panel);
    QVERIFY(!started.value("success").toBool());
    const QString reason = started.value("errorCode").toString();
    QVERIFY2(!reason.startsWith("scene-edit") && reason != "invalid-preview-request"
             && reason != "panel-not-found", qPrintable(reason));
    QCOMPARE(session->state(), QStringLiteral("IDLE"));
    QVERIFY(!backend.panelRendererConfiguration(panel).value("sceneEditActive").toBool());
}

// What a user waits for while editing a 3D panel in Panel
// Studio. The panel is Orange in its own 3D on a circle of radius 300
// tilted to 60 degrees. Each operation is timed several times; with
// ARCHDOCK_BENCHMARK_DIR set, p50 and p95 and the theme packages read from
// disk are written there as settings-latency.json.
// Every Dock layout the Layout page offers a 3D panel can be picked there.
// A layout the 3D look could not draw used to be offered anyway, and picking
// it failed with "Draft validation failed: validation-failed
// (no-safe-renderer-fallback)". Both kinds of 3D look are checked: the
// generated platform in a glowing look, and a theme's own mesh.
void PanelWindowCapabilityTest::threeDPanelTakesEveryLayout()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString generated = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(generated, registry->panelDefinition(generated)->settingsRevision,
        {{"type", "launcher"}, {"layout", "circular"}, {"rendererTier", "true3d"},
         {"scene3DMaterial", "plasma"}, {"scene3DTexture", "plasma"}}).value("success").toBool());
    const QString mesh = registry->addFreePanel();
    const auto cyan = registry->themeCandidate(mesh, "mesh-platform-cyan", "complete");
    QVERIFY(cyan.value("success").toBool());
    QVariantMap cyanValues = cyan.value("values").toMap();
    cyanValues.insert("layout", "ring");
    cyanValues.insert("rendererTier", "true3d");
    const auto cyanResult = backend.applyPanelSettingsTransaction(mesh, registry->panelDefinition(mesh)->settingsRevision, cyanValues);
    QVERIFY2(cyanResult.value("success").toBool(), qPrintable(cyanResult.value("errorCode").toString()));
    QStringList refused;
    for (const QString &panel : {generated, mesh}) {
        // The layouts the Layout page offers, as Panel Studio lists them.
        const QVariantMap snapshot = backend.panelSettingsEditorSnapshot(panel, "studio");
        QStringList offered;
        bool shown = false;
        for (const QVariant &field : snapshot.value("panelFields").toList()) {
            const QVariantMap map = field.toMap();
            if (map.value("key").toString() != "layout") continue;
            shown = !map.value("inactive").toBool();
            offered = map.value("choices").toStringList();
        }
        QVERIFY2(!offered.isEmpty(), qPrintable(panel + " lists no layouts"));
        for (const QString &layout : std::as_const(offered)) {
            const QVariantMap resolved = backend.resolvePanelSettingsEditorDraft(panel,
                registry->panelDefinition(panel)->settingsRevision, {{"layout", layout}}, {}, "studio");
            if (!resolved.value("success").toBool()) {
                const QVariantMap capability = resolved.value("capabilityResolution").toMap();
                QString layoutReason;
                for (const QVariant &decision : capability.value("layouts").toList())
                    if (decision.toMap().value("id").toString() == layout)
                        layoutReason = decision.toMap().value("reasonCode").toString();
                refused << QStringLiteral("%1 %2: %3 (%4; layout %5)").arg(panel, layout,
                    resolved.value("errorCode").toString(), capability.value("reasonCode").toString(), layoutReason);
            }
        }
        qInfo().noquote() << panel << (shown ? "offers" : "keeps (one choice, not shown)") << offered.join(QLatin1Char(' '));
        // What is offered stands on a 3D platform: none of it turns the
        // panel flat.
        for (const QString &layout : std::as_const(offered)) {
            const QVariantMap resolved = backend.resolvePanelSettingsEditorDraft(panel,
                registry->panelDefinition(panel)->settingsRevision, {{"layout", layout}}, {}, "studio");
            const QString tier = resolved.value("capabilityResolution").toMap()
                .value("renderer").toMap().value("effectiveTier").toString();
            if (resolved.value("success").toBool() && tier != QStringLiteral("true3d"))
                refused << QStringLiteral("%1 %2: drawn %3, not in 3D").arg(panel, layout, tier);
        }
    }
    QVERIFY2(refused.isEmpty(), qPrintable(refused.join(QStringLiteral("; "))));

    // A star is offered on the generated platform.
    const QVariantMap generatedSnapshot = backend.panelSettingsEditorSnapshot(generated, "studio");
    QStringList generatedLayouts;
    for (const QVariant &field : generatedSnapshot.value("panelFields").toList())
        if (field.toMap().value("key").toString() == "layout")
            generatedLayouts = field.toMap().value("choices").toStringList();
    QVERIFY2(generatedLayouts.contains("star"), qPrintable(generatedLayouts.join(QLatin1Char(' '))));
    QVERIFY(!generatedLayouts.contains("fan"));

    // A layout with no 3D platform, saved before the Studio hid it or sent
    // from elsewhere, is drawn flat by the look's own renderer, not refused.
    const QVariantMap fan = backend.resolvePanelSettingsEditorDraft(generated,
        registry->panelDefinition(generated)->settingsRevision, {{"layout", "fan"}}, {}, "studio");
    QVERIFY2(fan.value("success").toBool(), qPrintable(fan.value("errorCode").toString()));
    QCOMPARE(fan.value("capabilityResolution").toMap().value("renderer").toMap()
                 .value("effectiveTier").toString(), QStringLiteral("procedural2d"));
}

void PanelWindowCapabilityTest::settingsLatencyOnTheOwners3DPanel()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto orange = registry->themeCandidate(panel, "arc-platform-orange", "complete");
    QVERIFY(orange.value("success").toBool());
    QVariantMap values = orange.value("values").toMap();
    values.insert("layout", "circular");
    values.insert("layoutRadius", 300);
    values.insert("rendererTier", "true3d");
    values.insert("scene3DCameraPitch", 60.0);
    // The native Orange platform draws its own material. Its baked tint is
    // unavailable in true 3D; leave the native material's default colour.
    values.remove("color");
    const auto setupResult = backend.applyPanelSettingsTransaction(
        panel, registry->panelDefinition(panel)->settingsRevision, values);
    auto setupDiagnostic = setupResult;
    setupDiagnostic.remove(QStringLiteral("capabilityResolution"));
    QVERIFY2(setupResult.value("success").toBool(),
             qPrintable(QString::fromUtf8(QJsonDocument::fromVariant(setupDiagnostic).toJson(QJsonDocument::Compact))));

    struct Measured { QString name; QList<double> ms; double loads; };
    QList<Measured> results;
    const auto measure = [&](const QString &name, int count, const std::function<void(int)> &operation) {
        Measured result{name, {}, 0};
        const quint64 before = ArchDock::ThemePackage::loadCount();
        for (int index = 0; index < count; ++index) {
            QElapsedTimer timer;
            timer.start();
            operation(index);
            result.ms.append(timer.nsecsElapsed() / 1e6);
        }
        result.loads = double(ArchDock::ThemePackage::loadCount() - before) / count;
        std::sort(result.ms.begin(), result.ms.end());
        results.append(result);
        return result;
    };
    const auto percentile = [](const QList<double> &sorted, double share) {
        return sorted.value(qMin(sorted.size() - 1, int(std::ceil(share * sorted.size())) - 1));
    };
    // Warm up once: the first projection may load what later ones reuse.
    backend.resolvePanelSettingsEditorDraft(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"spacing", 9}}, {}, "studio");
    // Every change in Studio re-projects the draft.
    const auto edit = measure("studio edit (draft projection)", 15, [&](int index) {
        QVERIFY(backend.resolvePanelSettingsEditorDraft(panel, registry->panelDefinition(panel)->settingsRevision,
            {{"spacing", 2 + index % 12}}, {}, "studio").value("success").toBool());
    });
    measure("studio page load (editor snapshot)", 10, [&](int) {
        QVERIFY(!backend.panelSettingsEditorSnapshot(panel, "studio").isEmpty());
    });
    measure("live panel renderer configuration", 10, [&](int) {
        QVERIFY(!backend.panelRendererConfiguration(panel).isEmpty());
    });
    measure("theme catalog candidates", 10, [&](int) {
        QVERIFY(!backend.resolvedThemeDefinitions(panel).isEmpty());
    });
    measure("apply (settings transaction)", 10, [&](int index) {
        QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
            {{"spacing", 2 + index % 12}}).value("success").toBool());
    });
    QJsonArray rows;
    for (const auto &result : results) {
        const double p50 = percentile(result.ms, 0.5), p95 = percentile(result.ms, 0.95);
        qInfo().noquote() << QStringLiteral("SETTINGS LATENCY %1: p50 %2 ms, p95 %3 ms, %4 package reads each")
            .arg(result.name).arg(p50, 0, 'f', 1).arg(p95, 0, 'f', 1).arg(result.loads, 0, 'f', 1);
        rows.append(QJsonObject{{"operation", result.name}, {"p50Ms", p50}, {"p95Ms", p95},
                                {"samples", result.ms.size()}, {"packageReadsEach", result.loads}});
    }
    const QString directory = qEnvironmentVariable("ARCHDOCK_BENCHMARK_DIR");
    if (!directory.isEmpty()) {
        QVERIFY(QDir().mkpath(directory));
        QFile file(QDir(directory).filePath("settings-latency.json"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(rows).toJson());
    }
    // The measured hot path: each Studio edit read the panel's theme package
    // from disk about 70 times (every asset hashed, the 3D mesh parsed). Once
    // read, a package is reused while its manifest is unchanged.
    for (const auto &result : results)
        QVERIFY2(result.loads == 0, qPrintable(QStringLiteral("%1 read %2 theme packages each")
            .arg(result.name).arg(result.loads)));
    Q_UNUSED(edit);
}

void PanelWindowCapabilityTest::themeCardsResolveEachThemesOwnRenderer()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // The panel the broken cards were observed on wears the Blue Ring
    // platform, so its saved renderer tier is baked 2.5D.
    const QString panel = registry->addFreePanel();
    const auto platform = registry->themeCandidate(panel, "ring-platform-blue", "complete");
    QVERIFY(platform.value("success").toBool());
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        platform.value("values").toMap()).value("success").toBool());
    QCOMPARE(registry->panelDefinition(panel)->surface.rendererTier, QStringLiteral("baked2.5d"));

    const auto themesFor = [&](const QString &panelId) {
        QHash<QString, QVariantMap> result;
        for (const auto &value : backend.resolvedThemeDefinitions(panelId))
            result.insert(value.toMap().value("id").toString(), value.toMap());
        return result;
    };
    const auto rendererOf = [](const QVariantMap &theme) {
        return theme.value("capabilityResolution").toMap().value("renderer").toMap();
    };
    const auto themes = themesFor(panel);
    QCOMPARE(themes.size(), 16);

    // Each skin is resolved with its own tier, not the platform's.
    for (const QString id : {"energy-frame-cyan", "energy-frame-green", "energy-frame-orange",
                             "energy-frame-purple", "sci-fi-chassis-dark", "sci-fi-chassis-red",
                             "sci-fi-chassis-blue"}) {
        const auto theme = themes.value(id);
        QVERIFY2(theme.value("available").toBool(), qPrintable(id));
        const auto renderer = rendererOf(theme);
        QCOMPARE(renderer.value("requestedTier").toString(), QStringLiteral("skinned2d"));
        QCOMPARE(renderer.value("effectiveTier").toString(), QStringLiteral("skinned2d"));
        QVERIFY2(!renderer.value("fallbackApplied").toBool(),
            qPrintable(id + ": " + renderer.value("reasonCode").toString()));
    }

    // The true-3D themes. The mesh platform asks for its mesh scene, and the
    // answer stays truthful in a build that has no 3D renderer.
    const bool spatial = ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT;
    QVERIFY(themes.value("mesh-platform-cyan").value("available").toBool());
    const auto mesh = rendererOf(themes.value("mesh-platform-cyan"));
    QCOMPARE(mesh.value("requestedTier").toString(), QStringLiteral("true3d"));
    QCOMPARE(mesh.value("effectiveTier").toString(),
        spatial ? QStringLiteral("true3d") : QStringLiteral("procedural2d"));
    QCOMPARE(mesh.value("fallbackApplied").toBool(), !spatial);
    if (!spatial)
        QVERIFY(mesh.value("reasonCode").toString().startsWith("renderer-"));
    const auto orange = rendererOf(themes.value("arc-platform-orange"));
    QCOMPARE(orange.value("effectiveTier").toString(), QStringLiteral("baked2.5d"));
    QVERIFY(!orange.value("fallbackApplied").toBool());

    // A theme whose style names no tier is listed again and resolves with
    // its own renderer instead of inheriting the platform's.
    for (const QString id : {"holographic-ring", "obsidian-glass", "neon-segments",
                             "metallic-shelf", "minimal-underline"}) {
        const auto theme = themes.value(id);
        QVERIFY2(theme.value("available").toBool(),
            qPrintable(id + ": " + theme.value("reasonCode").toString()));
        QCOMPARE(rendererOf(theme).value("effectiveTier").toString(), QStringLiteral("procedural2d"));
        QVERIFY2(!rendererOf(theme).value("fallbackApplied").toBool(), qPrintable(id));
    }

    // A card says what Load does: one resolution answers both.
    for (auto it = themes.cbegin(); it != themes.cend(); ++it) {
        const auto candidate = registry->themeCandidate(panel, it.key(), "complete");
        QVERIFY2(candidate.value("success").toBool() == it.value().value("available").toBool(),
            qPrintable(it.key() + ": " + candidate.value("errorCode").toString()));
        if (candidate.value("success").toBool())
            QCOMPARE(candidate.value("capabilityResolution").toMap().value("renderer").toMap(),
                rendererOf(it.value()));
    }

    // A genuine incompatibility is still reported: an edge panel cannot take
    // a free-only platform, and says why.
    const auto native = themesFor("bottom");
    QVERIFY(!native.value("ring-platform-blue").value("available").toBool());
    QCOMPARE(native.value("ring-platform-blue").value("reasonCode").toString(),
        QStringLiteral("host-layout-unsupported"));
    QVERIFY(native.value("energy-frame-cyan").value("available").toBool());
    QCOMPARE(rendererOf(native.value("energy-frame-cyan")).value("effectiveTier").toString(),
        QStringLiteral("skinned2d"));

    // The cards Panel Studio draws for the platform panel.
    {
        QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 2},
            {"width", 980}, {"height", 720}}));
        QVERIFY(popup);
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(QQuickTest::qWaitForPolish(window));
        // Panels > Appearance lists the decorations under the panelpaper;
        // a card is drawn only near the visible part of the page, so each
        // is scrolled into view.
        QQuickItem *form = visibleItem(window, "studio-page-form");
        QVERIFY(form);
        const auto showLook = [&](const QString &id) {
            if (QQuickItem *slot = visibleItem(window, "studio-decoration-" + id))
                QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(slot)));
        };
        for (auto it = themes.cbegin(); it != themes.cend(); ++it) {
            const QString id = it.key();
            showLook(id);
            QQuickItem *card = nullptr;
            // A free panel lists the looks made for free docks: the horizontal skins resolve but have no card.
            const QStringList orientations = it.value().value("capabilities").toMap()
                .value("orientations").toStringList();
            if (!orientations.isEmpty() && !orientations.contains(QStringLiteral("free"))) {
                QQuickItem *hidden = visibleItem(window, "theme-live-preview-" + id);
                QVERIFY2(hidden == nullptr, qPrintable(id + QStringLiteral(" listed on a free panel")));
                continue;
            }
            QTRY_VERIFY2((card = visibleItem(window, "theme-live-preview-" + id)) != nullptr, qPrintable(id));
            const QString resolved = rendererOf(it.value()).value("effectiveTier").toString();
            // The offscreen consumer has no mesh backend; its truthful
            // fallback is covered by the renderer capability tests.
            if (resolved != QStringLiteral("true3d")) {
                QTRY_COMPARE(card->property("activeRendererTier").toString(), resolved);
                QVERIFY2(!card->property("fallbackApplied").toBool(),
                    qPrintable(id + ": " + card->property("rendererStatusText").toString()));
            }
            // Readable at card size: the preview is as tall as a preset
            // card's and the panel's places for icons are not specks.
            QVERIFY2(card->height() >= 110, qPrintable(id));
            auto *scene = card->property("panelSceneItem").value<QQuickItem *>();
            QVERIFY2(scene, qPrintable(id));
            const double iconPixels = scene->property("layoutGeometry").value<QJSValue>().toVariant()
                .toMap().value("iconSize").toDouble() * card->property("sceneFitScale").toDouble();
            QVERIFY2(iconPixels >= 14, qPrintable(id + ": " + QString::number(iconPixels)));
            if (id.startsWith("energy-frame-"))
                QVERIFY2(iconPixels >= 24, qPrintable(id + ": " + QString::number(iconPixels)));
        }
        QVERIFY(!popup->property("hasPendingChanges").toBool());
    }

    // Loading a theme with no tier of its own replaces the platform's tier.
    const auto ring = registry->themeCandidate(panel, "holographic-ring", "complete");
    QVERIFY2(ring.value("success").toBool(), qPrintable(ring.value("errorCode").toString()));
    QCOMPARE(ring.value("values").toMap().value("rendererTier").toString(), QStringLiteral("procedural2d"));
    const auto loaded = backend.applyPanelSettingsTransaction(panel,
        registry->panelDefinition(panel)->settingsRevision, ring.value("values").toMap());
    QVERIFY2(loaded.value("success").toBool(), qPrintable(loaded.value("errorCode").toString()));
    const auto applied = backend.panelRendererConfiguration(panel);
    QCOMPARE(applied.value("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
    QVERIFY(!applied.value("capabilityResolution").toMap().value("renderer").toMap()
        .value("fallbackApplied").toBool());
}

void PanelWindowCapabilityTest::studioPageWheelInput()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errors) {
        for (const auto &error : errors) warnings.append(error.toString());
    });
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel,
        registry->panelDefinition(panel)->settingsRevision, {{"type", "launcher"}})
        .value("success").toBool());
    const auto before = registry->panelDefinition(panel)->toPersistedMap();
    const bool native = qEnvironmentVariable("ARCHDOCK_NATIVE_UI_PROBE") == "1";
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // Panels > Behavior keeps enough rows to overflow at this size, and the
    // Panels tabs overflow its width; Appearance lost its Shape row
    // and Icons now has too few tabs to overflow.
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 3},
        {"width", 640}, {"height", 520}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(QQuickTest::qWaitForPolish(window));
    const auto item = [&](const QString &name) {
        return popup->findChild<QQuickItem *>(name);
    };
    auto *page = item("studio-page-scroll");
    auto *form = item("studio-page-form");
    auto *tabs = item("studio-page-tabs");
    QVERIFY(page && form && tabs);
    auto *inner = form->property("contentItem").value<QQuickItem *>();
    auto *outer = page->property("contentItem").value<QQuickItem *>();
    auto *tabView = tabs->property("contentItem").value<QQuickItem *>();
    QVERIFY(inner && outer && tabView);
    auto *previousTabs = item("studio-tabs-previous");
    auto *nextTabs = item("studio-tabs-next");
    QVERIFY2(previousTabs && nextTabs, "Overflowing Studio tabs need visible navigation controls");
    // Keep simulated input separate from the compositor-driven probe.
    if (!native) {
        const auto click = [&](QQuickItem *button) {
            QTest::mouseClick(window, Qt::LeftButton, {},
                button->mapToScene({button->width() / 2, button->height() / 2}).toPoint());
            return QQuickTest::qWaitForPolish(window);
        };
        popup->setProperty("mainTabIndex", 0);
        popup->setProperty("subTabIndex", 0);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QVERIFY(!previousTabs->isVisible() && !nextTabs->isVisible());
        popup->setProperty("mainTabIndex", 1);
        popup->setProperty("subTabIndex", 0);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QVERIFY(previousTabs->isVisible() && nextTabs->isVisible());
        QVERIFY(!previousTabs->isEnabled() && nextTabs->isEnabled());
        nextTabs->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QVERIFY(tabView->property("contentX").toDouble() > 0);
        QCOMPARE(popup->property("subTabIndex").toInt(), 0);
        for (int step = 0; nextTabs->isEnabled() && step < 20; ++step) {
            const double position = tabView->property("contentX").toDouble();
            QVERIFY(click(nextTabs));
            QVERIFY2(tabView->property("contentX").toDouble() > position,
                qPrintable(QStringLiteral("step=%1 before=%2 after=%3 button=(%4,%5) enabled=%6 view-width=%7 content-width=%8")
                    .arg(step).arg(position).arg(tabView->property("contentX").toDouble())
                    .arg(nextTabs->mapToScene({0, 0}).x()).arg(nextTabs->mapToScene({0, 0}).y())
                    .arg(nextTabs->isEnabled()).arg(tabView->width())
                    .arg(tabView->property("contentWidth").toDouble())));
        }
        QVERIFY(!nextTabs->isEnabled());
        QQuickItem *lastTab = nullptr;
        QVERIFY(QMetaObject::invokeMethod(tabs, "itemAt", Q_RETURN_ARG(QQuickItem *, lastTab), Q_ARG(int, 9)));
        QVERIFY(lastTab);
        const auto lastPosition = lastTab->mapToItem(tabView, {0, 0});
        QVERIFY(lastPosition.x() >= -1);
        QVERIFY(lastPosition.x() + lastTab->width() <= tabView->width() + 1);
        QVERIFY(click(lastTab));
        QCOMPARE(popup->property("subTabIndex").toInt(), 9);
        for (int step = 0; previousTabs->isEnabled() && step < 20; ++step)
            QVERIFY(click(previousTabs));
        QVERIFY(!previousTabs->isEnabled());
        QCOMPARE(popup->property("subTabIndex").toInt(), 9);
        popup->setProperty("mainTabIndex", 1);
        popup->setProperty("subTabIndex", 3);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        tabView->setProperty("contentX", 0);
    }
    if (native) {
        QVERIFY(inner->property("contentHeight").toDouble() > inner->height()
            || outer->property("contentHeight").toDouble() > outer->height());
        const QString root = qEnvironmentVariable("ARCHDOCK_RENDERING_SESSION_ROOT");
        const QFileInfo directory(root);
        QVERIFY(directory.isDir() && directory.ownerId() == getuid());
        QVERIFY(directory.absolutePath() == "/tmp" && directory.fileName().startsWith("archdock-rendering-import."));
        QCOMPARE(qEnvironmentVariable("XDG_RUNTIME_DIR"), root + "/runtime");
        window->setTitle("Arch Dock UI input probe");
        window->contentItem()->forceActiveFocus();
        inner->setProperty("contentY", 0);
        outer->setProperty("contentY", 0);
        int sample = 0;
        QElapsedTimer deadline;
        deadline.start();
        while (!QFileInfo::exists(root + "/ui-probe.done") && deadline.elapsed() < 25000) {
            QVariantList controls;
            QList<QQuickItem *> pending{form};
            while (!pending.isEmpty()) {
                auto *control = pending.takeLast();
                if (control->isVisible() && (control->objectName().startsWith("studio-spin-")
                    || control->objectName().startsWith("studio-combo-"))) {
                    const QPointF point = control->mapToScene({30, 15});
                    controls.append(QVariantMap{{"name", control->objectName()},
                        {"point", QVariantList{point.x(), point.y()}},
                        {"value", control->property(control->objectName().startsWith("studio-spin-")
                            ? "value" : "currentIndex")}});
                }
                pending.append(control->childItems());
            }
            const auto point = [](QQuickItem *item, QPointF local) {
                const auto mapped = item->mapToScene(local);
                return QVariantList{mapped.x(), mapped.y()};
            };
            const QPointF top = page->mapToScene({0, 0});
            const QVariantMap state{{"sample", ++sample}, {"size", QVariantList{window->width(), window->height()}},
                {"header", point(page, {50, 20})}, {"tabs", point(tabs, {150, 15})},
                {"viewport", QVariantList{top.x(), top.y(), page->width(), page->height()}},
                {"innerY", inner->property("contentY")}, {"outerY", outer->property("contentY")},
                {"tabX", tabView->property("contentX")}, {"selection", popup->property("subTabIndex")},
                {"previousTabs", QVariantMap{{"point", point(previousTabs, {previousTabs->width()/2, previousTabs->height()/2})},
                    {"enabled", previousTabs->isEnabled()}}},
                {"nextTabs", QVariantMap{{"point", point(nextTabs, {nextTabs->width()/2, nextTabs->height()/2})},
                    {"enabled", nextTabs->isEnabled()}}},
                {"controls", controls}};
            QSaveFile output(root + "/ui-probe.json");
            QVERIFY(output.open(QIODevice::WriteOnly));
            QVERIFY(output.write(QJsonDocument::fromVariant(state).toJson(QJsonDocument::Compact)) > 0);
            QVERIFY(output.commit());
            QTest::qWait(50);
        }
        QVERIFY2(QFileInfo::exists(root + "/ui-probe.done"), "Native EIS UI driver did not complete");
        QVERIFY(!popup->property("hasSettingsChanges").toBool());
        QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        return;
    }
    const auto wheel = [&](QQuickItem *target, QPointF point, QPoint pixels, QPoint angles,
                           Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        const QPointF position = target->mapToScene(point);
        QWheelEvent event(position, window->mapToGlobal(position.toPoint()), pixels, angles,
                          Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &event);
        QCoreApplication::processEvents();
    };
    const auto overflows = [](QQuickItem *view) {
        return view->property("contentHeight").toDouble() > view->height();
    };
    QQuickItem *primary = overflows(inner) ? inner : outer;
    QVERIFY(overflows(primary));
    inner->setProperty("contentY", 0);
    outer->setProperty("contentY", 0);
    wheel(page, {50, 20}, {0, -32}, {});
    QCOMPARE(primary->property("contentY").toDouble(), 32.0);
    if (primary == inner) QCOMPARE(outer->property("contentY").toDouble(), 0.0);
    primary->setProperty("contentY", primary->property("contentHeight").toDouble() - primary->height());
    const double end = primary->property("contentY").toDouble();
    wheel(page, {50, 20}, {0, -32}, {});
    QCOMPARE(primary->property("contentY").toDouble(), end);
    if (primary == inner) QVERIFY(outer->property("contentY").toDouble() > 0);
    outer->setProperty("contentY", 0);
    QVERIFY(tabView->property("contentWidth").toDouble() > tabView->width());
    wheel(tabs, {150, 15}, {}, {-120, 0});
    QVERIFY(tabView->property("contentX").toDouble() > 0);
    QCOMPARE(popup->property("subTabIndex").toInt(), 3);
    const double x = tabView->property("contentX").toDouble();
    wheel(tabs, {150, 15}, {-17, 0}, {});
    QCOMPARE(tabView->property("contentX").toDouble(), x + 17);
    wheel(tabs, {150, 15}, {0, -22}, {}, Qt::ShiftModifier);
    QCOMPARE(tabView->property("contentX").toDouble(), x + 39);
    QCOMPARE(popup->property("subTabIndex").toInt(), 3);
    primary->setProperty("contentY", 0);
    wheel(tabs, {150, 15}, {0, -30}, {});
    QCOMPARE(primary->property("contentY").toDouble(), 30.0);
    QCOMPARE(popup->property("subTabIndex").toInt(), 3);
    struct Selection { int section; int page; QString prefix; const char *property; };
    for (const auto &selection : {Selection{2, 0, "studio-spin-", "value"},
                                 Selection{1, 3, "studio-combo-", "currentIndex"}}) {
        popup->setProperty("mainTabIndex", selection.section);
        popup->setProperty("subTabIndex", selection.page);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        inner->setProperty("contentY", 0);
        QQuickItem *control = nullptr;
        QList<QQuickItem *> pending{form};
        while (!pending.isEmpty()) {
            auto *candidate = pending.takeLast();
            if (candidate->isVisible() && candidate->objectName().startsWith(selection.prefix)) {
                control = candidate;
                break;
            }
            pending.append(candidate->childItems());
        }
        QVERIFY(control);
        const char *property = selection.property;
        const auto value = control->property(property);
        auto *outerContent = outer->property("contentItem").value<QQuickItem *>();
        QVERIFY(outerContent);
        const double maxY = qMax(0.0, outer->property("contentHeight").toDouble() - outer->height());
        outer->setProperty("contentY", qBound(0.0,
            control->mapToItem(outerContent, {30, 15}).y() - outer->height() / 2, maxY));
        QQuickItem *scrolling = overflows(inner) ? inner : outer;
        QVERIFY(overflows(scrolling));
        const double y = scrolling->property("contentY").toDouble();
        const bool atEnd = y >= scrolling->property("contentHeight").toDouble() - scrolling->height();
        wheel(control, {30, 15}, {}, {0, atEnd ? 120 : -120});
        QCOMPARE(control->property(property), value);
        QVERIFY(scrolling->property("contentY").toDouble() != y);
    }
    QVERIFY(!popup->property("hasSettingsChanges").toBool());
    QCOMPARE(registry->panelDefinition(panel)->toPersistedMap(), before);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
}

void PanelWindowCapabilityTest::studioArtworkPersistenceFailure_data()
{
    QTest::addColumn<QString>("action");
    QTest::addColumn<bool>("partial");
    QTest::newRow("import") << QString("import") << false;
    QTest::newRow("clear") << QString("clear") << false;
    QTest::newRow("committed-settings-failed-artwork") << QString("import") << true;
}

void PanelWindowCapabilityTest::studioArtworkPersistenceFailure()
{
    QFETCH(QString, action); QFETCH(bool, partial);
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto source = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/theme-v2/valid-procedural.json"));
    QVERIFY(registry->importTheme("bottom", source));
    registry->setPanelValue("bottom", "themeStatus", "Previously adopted artwork");
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get()); QVERIFY(studio);
    studio->show(); QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    const auto before = registry->panelSnapshot("bottom");
    const QString path = QSettings().fileName();
    const auto permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    bool blocked = false;
    const auto block = [&] { blocked = QFile::setPermissions(path, QFileDevice::ReadOwner); };
    QMetaObject::Connection afterCommit;
    if (partial)
    {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "opacity"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.61)));
        QVERIFY(popup->property("hasSettingsChanges").toBool());
        afterCommit = connect(registry, &PanelRegistry::revisionChanged, popup.get(), block);
    }
    else block();
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "stageArtifact",
        Q_ARG(QVariant, action), Q_ARG(QVariant, source)));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "acceptStudioChanges"));
    if (partial) disconnect(afterCommit);
    QVERIFY(blocked);
    QVERIFY(studio->isVisible());
    QCOMPARE(popup->property("artifactDraft").value<QJSValue>().toVariant().toMap().value("action").toString(), action);
    const QString error = popup->property("studioError").toString();
    QVERIFY2(error.contains("sav", Qt::CaseInsensitive), qPrintable(error));
    QCOMPARE(error.contains("settings transaction completed", Qt::CaseInsensitive), partial);
    QCOMPARE(registry->panelValue("bottom", "themePackageManifest"), before.value("themePackageManifest"));
    if (partial) QCOMPARE(registry->panelValue("bottom", "opacity").toDouble(), 0.61);
    else QCOMPARE(registry->panelValue("bottom", "settingsRevision"), before.value("settingsRevision"));
    QVERIFY(QFile::setPermissions(path, permissions));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue("bottom", "themePackageManifest"), before.value("themePackageManifest"));
    if (partial) QCOMPARE(reloaded.panelValue("bottom", "opacity").toDouble(), 0.61);
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "acceptStudioChanges"));
    QVERIFY(!studio->isVisible());
    QVERIFY(!popup->property("hasPendingChanges").toBool());
    if (action == "clear") QVERIFY(registry->panelValue("bottom", "themePackageManifest").toString().isEmpty());
}

// Panel Studio edits one panel, as Plasma's own panel settings do: the one
// whose "Configure Arch Dock…" opened it. Opened on its own, or from a
// panel's "Add panel…", it shows the page for a new panel - a free panel or
// one on any screen edge - with its bare preview and the button that adds
// it. While a panel is edited, its place is shown, locked. Configure on
// another panel moves the window there; with changes not applied yet, the
// user is asked first and the panel stays. The General page adds and
// removes no panel. An edge panel with nothing on it yet is previewed bare
// instead of as an empty card.
void PanelWindowCapabilityTest::barsFollowTheirRecords()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QSignalSpy listChanged(&backend, &PanelWindow::barHostRecordsChanged);
    const auto bars = [&backend] {
        QJsonArray list = QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array();
        QHash<QString, QJsonObject> byId;
        for (const QJsonValue &bar : list)
            byId.insert(bar.toObject().value("id").toString(), bar.toObject());
        return byId;
    };
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto shown = [&](const QString &panel, const QString &key) {
        const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
            .value("panelFields").toList(), key);
        return !field.isEmpty() && !field.value("inactive").toBool();
    };

    // Two bars on one edge: edge panels of Arch Dock's own, listed for the
    // bar host in their order; a Plasma panel is not listed.
    QVERIFY(backend.createBar("sideways", "launcher").isEmpty());
    const QString left = backend.createBar("bottom", "launcher");
    const QString right = backend.createBar("bottom", "hybrid");
    const QString plasmaPanel = registry->addPanel("top", "launcher");
    QVERIFY(!left.isEmpty() && !right.isEmpty() && left != right);
    QCOMPARE(registry->panelDefinition(left)->host.edgeHost, QStringLiteral("bar"));
    QCOMPARE(registry->panelDefinition(plasmaPanel)->host.edgeHost, QStringLiteral("plasma"));
    QTRY_COMPARE(bars().size(), 2);
    QVERIFY(!bars().contains(plasmaPanel));
    QCOMPARE(bars().value(left).value("edge").toString(), QStringLiteral("bottom"));
    QCOMPARE(bars().value(left).value("type").toString(), QStringLiteral("launcher"));
    QCOMPARE(bars().value(right).value("type").toString(), QStringLiteral("hybrid"));
    QVERIFY(bars().value(left).value("order").toInt() < bars().value(right).value("order").toInt());
    QVERIFY(bars().value(left).value("reservesSpace").toBool());
    QTRY_VERIFY(listChanged.count() >= 1);

    // Each its own place and length: one at the corner, one in the middle
    // and moved along, as Panel Studio sets them.
    QVERIFY(apply(left, {{"alignment", "start"}, {"width", 640}}));
    QVERIFY(apply(right, {{"alignment", "center"}, {"width", 560}, {"offset", -150}}));
    QTRY_COMPARE(bars().value(left).value("alignment").toString(), QStringLiteral("start"));
    QCOMPARE(bars().value(left).value("fixedLength").toInt(), 640);
    QCOMPARE(bars().value(right).value("alignment").toString(), QStringLiteral("center"));
    QCOMPARE(bars().value(right).value("fixedLength").toInt(), 560);
    QCOMPARE(bars().value(right).value("offset").toInt(), -150);
    QVERIFY(apply(right, {{"dynamic", true}}));
    QTRY_COMPARE(bars().value(right).value("lengthMode").toString(), QStringLiteral("fit"));
    // Fitting its content, a bar is held only by the widest limits.
    QCOMPARE(bars().value(right).value("minimumLength").toInt(), 48);
    QCOMPARE(bars().value(right).value("maximumLength").toInt(), 4096);
    // A bar that hides keeps no room for itself.
    QVERIFY(apply(right, {{"visibilityMode", "auto-hide"}}));
    QTRY_VERIFY(!bars().value(right).value("reservesSpace").toBool());
    // Hidden and shown again with no Plasma panel to ask.
    QVERIFY(backend.setPanelVisible(right, false));
    QTRY_VERIFY(!bars().value(right).value("visible").toBool());
    QVERIFY(backend.setPanelVisible(right, true));
    QTRY_VERIFY(bars().value(right).value("visible").toBool());

    // Offset: a bar's own; a Plasma panel's only where it moves it, at the
    // start or end of its edge (not in the middle, as this one stands); a
    // free panel has no edge.
    QVERIFY(shown(left, "offset"));
    QVERIFY(!shown(plasmaPanel, "offset"));
    QVERIFY(!shown(registry->addFreePanel(), "offset"));

    // A bar's widget going away removes nothing, even after the wait in
    // which a Plasma panel's removal is confirmed; Arch Dock's own Remove
    // does, with no Plasma panel to ask.
    backend.panelRemovalRequested(left, true);
    backend.panelRemovalReported(left, true, 7);
    QTest::qWait(5500);
    QVERIFY(registry->panelIds().contains(left));
    // A profile saved before the removal: nothing below changes it.
    QString profileError;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Bars"),
        {*registry->panelDefinition(left), *registry->panelDefinition(right)}, &profileError);
    QVERIFY2(profile, qPrintable(profileError));
    const QString profileId = profile->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto stored = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, stored->revision));
    });
    const QString leftName = registry->panelName(left);
    QVERIFY(backend.removePanel(left).value("success").toBool());
    QVERIFY(!registry->panelIds().contains(left));
    QTRY_COMPARE(bars().size(), 1);
    QVERIFY(bars().contains(right));

    // Its settings are kept: Panel Studio lists it, and Bring back makes it
    // again as it was, at its own place and length, then lists it no more.
    const QVariantList removed = backend.removedPanels();
    QVERIFY(!removed.isEmpty());
    const QVariantMap kept = removed.first().toMap();
    QCOMPARE(kept.value("name").toString(), leftName);
    QCOMPARE(kept.value("kind").toString(), QStringLiteral("bar"));
    QCOMPARE(kept.value("edge").toString(), QStringLiteral("bottom"));
    // Bring back follows Panel Studio's rule for a new bar: it may join other
    // bars on its edge, but not a Plasma panel standing there. The built-in
    // bottom panel is such a Plasma panel here, so the bar stays out, and
    // stays listed, until that panel is hidden.
    QVERIFY(registry->panelValue("bottom", "visible").toBool());
    const QVariantMap refused = backend.bringBackRemovedPanel(kept.value("key").toString());
    QVERIFY(!refused.value("success").toBool());
    QCOMPARE(refused.value("errorCode").toString(), QStringLiteral("edge-taken"));
    QCOMPARE(backend.removedPanels().first().toMap().value("key"), kept.value("key"));
    registry->setPanelValue("bottom", "visible", false);
    const QVariantMap back = backend.bringBackRemovedPanel(kept.value("key").toString());
    QVERIFY2(back.value("success").toBool(), qPrintable(back.value("errorCode").toString()));
    const QString again = back.value("panelId").toString();
    QVERIFY(registry->panelIds().contains(again));
    // It comes back under a number never given out before, so a widget the
    // removal left in Plasma never shows it. The profile saved before the
    // removal is as it was and still holds the old number.
    QVERIFY(again != left);
    const auto profileAfter = ArchDock::ProfileStore().load(profileId);
    QVERIFY(profileAfter.has_value());
    QCOMPARE(profileAfter->revision, profile->revision);
    QVERIFY(std::any_of(profileAfter->panels.cbegin(), profileAfter->panels.cend(),
                        [&left](const ArchDock::PanelDefinition &panel) { return panel.identity.id == left; }));
    QCOMPARE(registry->panelName(again), leftName);
    QCOMPARE(registry->panelDefinition(again)->host.edgeHost, QStringLiteral("bar"));
    QTRY_COMPARE(bars().size(), 2);
    QCOMPARE(bars().value(again).value("alignment").toString(), QStringLiteral("start"));
    QCOMPARE(bars().value(again).value("fixedLength").toInt(), 640);
    for (const QVariant &entry : backend.removedPanels())
        QVERIFY(entry.toMap().value("key") != kept.value("key"));
    QVERIFY(!backend.bringBackRemovedPanel(kept.value("key").toString()).value("success").toBool());

    // A widget's own Remove Panel: a panel Arch Dock no longer has is
    // refused with words for the widget to show; a bar goes as with Remove.
    const QVariantMap unknown = backend.removePanelOfWidget(QStringLiteral("panel-gone"), QString{});
    QVERIFY(!unknown.value("success").toBool());
    QCOMPARE(unknown.value("errorCode").toString(), QStringLiteral("panel-not-found"));
    QVERIFY(!unknown.value("message").toString().isEmpty());
    QVERIFY(backend.removePanelOfWidget(again, QString{}).value("success").toBool());
    QVERIFY(!registry->panelIds().contains(again));
}

// Removal reports and Remove Panel's refusals, with no Plasma to ask: a
// report from a second copy of a panel's widget speaks only for that copy; a
// report in the first 90 s after a start is not acted on; nothing is removed
// when its settings cannot be kept first, or by a widget that is not the
// panel's own; and a removal Plasma does not answer leaves the kept panels
// as they were.
void PanelWindowCapabilityTest::removalReportsAndRefusals()
{
    if (!qEnvironmentVariableIsEmpty("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
        QSKIP("Plasma must not answer here");
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString freeId = registry->addFreePanel();
    QVERIFY(!freeId.isEmpty());
    QVERIFY(registry->commitVerifiedFreeHostAssociation(
        freeId, 42, 73, QStringLiteral("token-a"), 0, QStringLiteral("output:test"), QStringLiteral("desktop")));

    // A second copy (widget 99) going away is not the panel (widget 73) going.
    QTest::ignoreMessage(QtInfoMsg, QRegularExpression(
        QStringLiteral("A second copy of panel %1 \\(widget 99\\) was removed from Plasma").arg(freeId)));
    backend.panelRemovalReported(freeId, true, 99);
    // The panel's own widget right after Arch Dock started: not acted on.
    QTest::ignoreMessage(QtInfoMsg, QRegularExpression(
        QStringLiteral("%1.*was reported removed while Plasma or Arch Dock was starting").arg(freeId)));
    backend.panelRemovalReported(freeId, true, 73);
    QVERIFY(registry->panelIds().contains(freeId));

    // A widget with another token is a leftover: refused, the panel stays.
    const QVariantMap leftover = backend.removePanelOfWidget(freeId, QStringLiteral("token-b"));
    QVERIFY(!leftover.value("success").toBool());
    QCOMPARE(leftover.value("errorCode").toString(), QStringLiteral("not-this-panels-widget"));
    QVERIFY(registry->panelIds().contains(freeId));

    // Its own widget, but Plasma does not answer: the panel stays, says why,
    // and the kept panels are the ones there were.
    ArchDock::RemovedPanelStore store;
    const auto keysOf = [](const QList<ArchDock::RemovedPanelStore::Entry> &entries)
    {
        QStringList keys;
        for (const auto &entry : entries) keys.append(entry.key);
        return keys;
    };
    const QStringList keptBefore = keysOf(store.entries());
    const QVariantMap unanswered = backend.removePanelOfWidget(freeId, QStringLiteral("token-a"));
    QVERIFY(!unanswered.value("success").toBool());
    QVERIFY(!unanswered.value("message").toString().isEmpty());
    QVERIFY(registry->panelIds().contains(freeId));
    QCOMPARE(keysOf(store.entries()), keptBefore);

    // The start-up report above still waits (no Plasma here to confirm
    // anything): once its time is up it is dropped, and the panel stays.
    qputenv("ARCHDOCK_REMOVAL_REPORT_LIFETIME_MS", "1000");
    auto restoreLifetime = qScopeGuard([] { qunsetenv("ARCHDOCK_REMOVAL_REPORT_LIFETIME_MS"); });
    QTest::ignoreMessage(QtInfoMsg, QRegularExpression(
        QStringLiteral("%1.*stays: its widget was not removed after all").arg(freeId)));
    QTest::qWait(6500);
    QVERIFY(registry->panelIds().contains(freeId));

    // Settings that cannot be kept (a folder where the list belongs, in a
    // throw-away data folder): a bar, which needs no Plasma to go, stays,
    // and the refusal says why.
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QTemporaryDir throwAway;
    QVERIFY(throwAway.isValid());
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const bool hadDataHome = qEnvironmentVariableIsSet("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", throwAway.path().toLocal8Bit());
    auto restoreDataHome = qScopeGuard([&] {
        if (hadDataHome) qputenv("XDG_DATA_HOME", dataHome);
        else qunsetenv("XDG_DATA_HOME");
    });
    const QString listPath = ArchDock::RemovedPanelStore::defaultPath();
    QVERIFY(listPath.startsWith(throwAway.path()));
    QVERIFY(QDir().mkpath(listPath));
    const QVariantMap notKept = backend.removePanel(bar);
    QVERIFY(!notKept.value("success").toBool());
    QCOMPARE(notKept.value("errorCode").toString(), QStringLiteral("settings-not-kept"));
    QVERIFY(!notKept.value("message").toString().isEmpty());
    QVERIFY(registry->panelIds().contains(bar));
    // With room for the list, the same Remove Panel works.
    QVERIFY(QDir(listPath).removeRecursively());
    QVERIFY(backend.removePanel(bar).value("success").toBool());
    QVERIFY(!registry->panelIds().contains(bar));
}

void PanelWindowCapabilityTest::studioAddsBars()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    registry->setPanelValue("bottom", "visible", true);
    registry->setPanelValue("top", "visible", false);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"},
        {"mainTabIndex", 1}, {"subTabIndex", 0}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get()); QVERIFY(studio);
    studio->show(); QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    const auto add = [&](const QString &kind) {
        QVariant result;
        if (!QMetaObject::invokeMethod(popup.get(), "openNewPanelPage", Q_RETURN_ARG(QVariant, result),
                                       Q_ARG(QVariant, kind)) || !result.toBool())
            return false;
        return QMetaObject::invokeMethod(popup.get(), "performStudioAction", Q_RETURN_ARG(QVariant, result),
                                         Q_ARG(QVariant, QStringLiteral("add-new-panel")), Q_ARG(QVariant, QVariantMap{}));
    };
    const auto bars = [&backend] {
        return QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array().size();
    };

    // An edge panel added in Panel Studio is a bar, which Studio then edits;
    // a bar does not take its edge, so a second one goes beside it.
    for (int count = 1; count <= 2; ++count)
    {
        const QStringList before = registry->panelIds();
        QVERIFY(add(QStringLiteral("left")));
        QStringList added = registry->panelIds();
        for (const QString &id : before)
            added.removeAll(id);
        QCOMPARE(added.size(), 1);
        QCOMPARE(registry->panelValue(added.first(), "edge").toString(), QStringLiteral("left"));
        QCOMPARE(registry->panelDefinition(added.first())->host.edgeHost, QStringLiteral("bar"));
        QTRY_COMPARE(popup->property("selectedPanelId").toString(), added.first());
        QTRY_COMPARE(bars(), count);
    }
    // Top, a built-in edge panel that is hidden with nothing of it in
    // Plasma, comes back as a bar; no panel is added.
    const int panels = registry->panelIds().size();
    QVERIFY(add(QStringLiteral("top")));
    QCOMPARE(registry->panelIds().size(), panels);
    QCOMPARE(registry->panelDefinition("top")->host.edgeHost, QStringLiteral("bar"));
    QVERIFY(registry->panelValue("top", "visible").toBool());
    QTRY_COMPARE(popup->property("selectedPanelId").toString(), QStringLiteral("top"));
    QTRY_COMPARE(bars(), 3);
    // Bottom stays the Plasma panel it is, its edge taken.
    QCOMPARE(registry->panelDefinition("bottom")->host.edgeHost, QStringLiteral("plasma"));
    QVERIFY(backend.occupiedScreenEdges().contains(QStringLiteral("bottom")));
    QVERIFY(!backend.occupiedScreenEdges().contains(QStringLiteral("left")));
}

void PanelWindowCapabilityTest::presetTrialsOnANewPanelAreBars()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && session);
    const auto bars = [&backend] {
        QStringList ids;
        for (const QJsonValue &bar : QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array())
            ids.append(bar.toObject().value("id").toString());
        return ids;
    };
    const QVariantMap request{{"kind", "panel"}, {"presetId", "obsidian-glass-dock"},
        {"panelId", "bottom"}, {"newPanel", true}};

    // A preset tried on a new panel is tried on a bar of Arch Dock's own,
    // which the bar host shows before it is kept; cancelled, it goes.
    auto result = session->beginPreview(request);
    QVERIFY2(result.value("success").toBool(), qPrintable(result.value("errorCode").toString()));
    const QString trial = session->status().value("panelId").toString();
    QVERIFY(!registry->panelIds().contains(trial));
    QCOMPARE(session->previewDefinition(trial)->host.edgeHost, QStringLiteral("bar"));
    QCOMPARE(bars(), QStringList{trial});
    QVERIFY(session->cancel().value("success").toBool());
    QVERIFY(bars().isEmpty());
    QVERIFY(!registry->panelIds().contains(trial));

    // Kept, it is a bar with nothing of it in Plasma.
    result = session->beginPreview(request);
    QVERIFY2(result.value("success").toBool(), qPrintable(result.value("errorCode").toString()));
    const QString kept = session->status().value("panelId").toString();
    result = session->applyAsActive();
    QVERIFY2(result.value("success").toBool(), qPrintable(result.value("errorCode").toString()));
    const auto definition = registry->panelDefinition(kept);
    QVERIFY(definition);
    QCOMPARE(definition->host.edgeHost, QStringLiteral("bar"));
    QCOMPARE(definition->host.nativePanelId, -1);
    QVERIFY(definition->host.nativeOwnershipToken.isEmpty());
    QCOMPARE(bars(), QStringList{kept});
}

// A preset gives a panel that is on the desktop its look and leaves it on its
// edge, the preset's thickness and length turned for that edge. It is tried
// on one of Arch Dock's bars as on a Plasma panel: the bar host shows the
// trial, cancelled the bar is as it was, kept it is the same bar with what it
// holds. The Edge can still be changed in the trial. An icon preset is tried
// on a bar too.
void PanelWindowCapabilityTest::presetTrialsLeaveAPanelOnItsEdge()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && session);
    const auto endTrial = qScopeGuard([&] {
        if (session->active())
            session->cancel();
    });
    const auto shownBar = [&backend](const QString &id) {
        for (const QJsonValue &bar : QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array())
            if (bar.toObject().value("id").toString() == id)
                return bar.toObject().toVariantMap();
        return QVariantMap{};
    };
    for (const QString &edge : {QStringLiteral("left"), QStringLiteral("top")})
    {
        const bool side = edge == QStringLiteral("left");
        const QString bar = backend.createBar(edge, QStringLiteral("launcher"));
        QVERIFY2(!bar.isEmpty(), qPrintable(edge));
        const auto before = *registry->panelDefinition(bar);
        const QVariantMap shownBefore = shownBar(bar);
        QCOMPARE(shownBefore.value("edge").toString(), edge);
        const QVariantMap request{{"kind", "panel"}, {"presetId", "obsidian-glass-dock"}, {"panelId", bar}};
        QVariantMap trial = session->beginPreview(request);
        QVERIFY2(trial.value("success").toBool(), qPrintable(edge + QLatin1Char(' ') + trial.value("errorCode").toString()));
        QCOMPARE(session->status().value("panelId").toString(), bar);
        QVERIFY(!session->status().value("temporary").toBool());
        // The preset is 720 long and 76 thick.
        QCOMPARE(session->previewDefinition(bar)->placement.edge, edge);
        QCOMPARE(session->previewDefinition(bar)->placement.width, side ? 76 : 720);
        QCOMPARE(session->previewDefinition(bar)->placement.height, side ? 720 : 76);
        QCOMPARE(shownBar(bar).value("edge").toString(), edge);
        QCOMPARE(shownBar(bar).value("thickness").toInt(), 76);
        QVERIFY(*registry->panelDefinition(bar) == before);
        QVERIFY(session->cancel().value("success").toBool());
        QCOMPARE(session->state(), QStringLiteral("IDLE"));
        QCOMPARE(shownBar(bar), shownBefore);
        QVERIFY(*registry->panelDefinition(bar) == before);

        // Moved in the trial, it goes; back to the preset, it is on its edge.
        QVERIFY(session->beginPreview(request).value("success").toBool());
        trial = session->updateDraft({{"edge", "right"}});
        QVERIFY2(trial.value("success").toBool(), qPrintable(trial.value("errorCode").toString()));
        QCOMPARE(shownBar(bar).value("edge").toString(), QStringLiteral("right"));
        QCOMPARE(shownBar(bar).value("thickness").toInt(), 76);
        QVERIFY(session->updateDraft({}).value("success").toBool());
        QCOMPARE(shownBar(bar).value("edge").toString(), edge);

        // Kept, it is the same bar on its edge, in the preset's look.
        trial = session->applyAsActive();
        QVERIFY2(trial.value("success").toBool(), qPrintable(trial.value("errorCode").toString()));
        const auto kept = *registry->panelDefinition(bar);
        QCOMPARE(kept.placement.edge, edge);
        QCOMPARE(kept.host.edgeHost, QStringLiteral("bar"));
        QCOMPARE(kept.content.type, before.content.type);
        QCOMPARE(kept.content.barWidgets, before.content.barWidgets);
        QCOMPARE(kept.surface.completeThemeId, QStringLiteral("obsidian-glass"));
        QVERIFY(kept.presetOrigin && kept.presetOrigin->panelPresetId == QStringLiteral("obsidian-glass-dock"));
        QCOMPARE(shownBar(bar).value("thickness").toInt(), 76);

        trial = session->beginPreview({{"kind", "icon"}, {"presetId", "glass-tile"}, {"panelId", bar}});
        QVERIFY2(trial.value("success").toBool(), qPrintable(trial.value("errorCode").toString()));
        QVERIFY(session->cancel().value("success").toBool());
        QVERIFY(*registry->panelDefinition(bar) == kept);
    }
}

// A preset tried on a new panel is tried on one of Arch Dock's bars, before
// any is on the desktop: its Behavior page offers what such a bar hides with,
// or, while this Qt cannot hide bars, the orange line in their place, and the
// mode chosen is the kept bar's.
void PanelWindowCapabilityTest::newPanelTrialsOfferTheirBarsVisibilityModes()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && session);
    const QStringList modes = fieldByKey(backend.panelSettingsEditorSnapshot(QStringLiteral("bottom"), "studio")
        .value("panelFields").toList(), "visibilityMode").value("choices").toStringList();
    QVERIFY(modes.contains(QStringLiteral("auto-hide")) && modes.contains(QStringLiteral("dodge")));
    QCOMPARE(registry->panelValue(QStringLiteral("bottom"), "edgeHost").toString(), QStringLiteral("plasma"));
    const QVariantMap began = session->beginPreview({{"kind", "panel"}, {"presetId", "obsidian-glass-dock"},
        {"panelId", "bottom"}, {"newPanel", true}});
    QVERIFY2(began.value("success").toBool(), qPrintable(began.value("errorCode").toString()));
    const auto cancelTrial = qScopeGuard([&] {
        if (session->active())
            session->cancel();
    });
    QVERIFY(session->status().value("temporary").toBool());
    QVERIFY(!registry->panelIds().contains(session->status().value("panelId").toString()));
    QCOMPARE(fieldByKey(session->status().value("editorProjection").toMap().value("panelFields").toList(),
                        "visibilityMode").value("choices").toStringList(), modes);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"}}));
    QVERIFY(popup);
    QVariant loaded;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "loadAuditionEditor", Q_RETURN_ARG(QVariant, loaded)));
    QVERIFY(loaded.toBool());
    popup->setProperty("mainTabIndex", 1);
    popup->setProperty("subTabIndex", 3);
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    // The hiding row's modes, or "line" for the orange line.
    const auto hiding = [&]() {
        QVariant rows;
        QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &value : toList(rows))
        {
            const QVariantMap row = value.toMap();
            if (row.value("kind").toString() == QStringLiteral("notice")
                && row.value("text").toString().contains(QLatin1String("bars cannot hide")))
                return QStringLiteral("line");
            if (row.value("key").toString() != QStringLiteral("visibilityMode"))
                continue;
            QStringList values;
            for (const QVariant &option : toList(row.value("options")))
                values.append(option.toMap().value("value").toString());
            return values.join(',');
        }
        return QString{};
    };
    QCOMPARE(hiding(), modes.join(','));
    backend.setBarsCanHideForTesting(false);
    const auto canHideAgain = qScopeGuard([&] { backend.setBarsCanHideForTesting(true); });
    QCOMPARE(hiding(), QStringLiteral("line"));
    backend.setBarsCanHideForTesting(true);
    QCOMPARE(hiding(), modes.join(','));
    // The mode chosen is the kept bar's.
    const QVariantMap drafted = session->updateDraft({{"visibilityMode", "dodge"}});
    QVERIFY2(drafted.value("success").toBool(), qPrintable(drafted.value("errorCode").toString()));
    const QString kept = session->status().value("panelId").toString();
    const QVariantMap applied = session->applyAsActive();
    QVERIFY2(applied.value("success").toBool(), qPrintable(applied.value("errorCode").toString()));
    const auto definition = registry->panelDefinition(kept);
    QVERIFY2(definition, qPrintable(kept));
    QCOMPARE(definition->visibility.hostMode, QStringLiteral("dodge"));
    QCOMPARE(definition->host.edgeHost, QStringLiteral("bar"));
}

void PanelWindowCapabilityTest::barWidgetsFollowTheirOperations()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    // What the bar host is told the bar holds, in order.
    const auto held = [&backend, &bar] {
        QStringList held;
        for (const QJsonValue &record : QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array())
            if (record.toObject().value("id").toString() == bar)
                for (const QJsonValue &widget : record.toObject().value("widgets").toArray())
                    held.append(widget.toObject().value("key").toString() == QLatin1String("dock")
                        ? QStringLiteral("dock") : widget.toObject().value("plugin").toString());
        return held;
    };
    QCOMPARE(held(), QStringList{QStringLiteral("dock")});

    // Plasma's installed widgets, never Arch Dock's own.
    QStringList installed;
    for (const QVariant &widget : backend.availableBarWidgets())
        installed.append(widget.toMap().value("plugin").toString());
    QVERIFY(!installed.contains(QStringLiteral("org.archdock.dock")));
    QVERIFY(std::none_of(installed.cbegin(), installed.cend(),
                         [](const QString &plugin) { return plugin.contains(QLatin1String(".private.")); }));
    // The system tray is a widget holding a containment of its own: Plasma
    // offers it for panels, and bars offer it too.
    if (KPluginMetaData::findPluginById(QStringLiteral("plasma/applets"), QStringLiteral("org.kde.plasma.systemtray")).isValid())
        QVERIFY(installed.contains(QStringLiteral("org.kde.plasma.systemtray")));
    const QString clock = QStringLiteral("org.kde.plasma.digitalclock");
    if (!installed.contains(clock))
        QSKIP("Plasma's digital clock is not installed here");
    QVERIFY(backend.addBarWidget(bar, QStringLiteral("org.archdock.dock")).isEmpty());
    QVERIFY(backend.addBarWidget(bar, QStringLiteral("no.such.widget")).isEmpty());
    QVERIFY(backend.addBarWidget(QStringLiteral("bottom"), clock).isEmpty());

    const QString first = backend.addBarWidget(bar, clock);
    const QString second = backend.addBarWidget(bar, clock);
    QVERIFY(!first.isEmpty() && !second.isEmpty() && first != second);
    QCOMPARE(held(), (QStringList{QStringLiteral("dock"), clock, clock}));
    QVERIFY(backend.moveBarWidget(bar, QStringLiteral("dock"), 99));
    QCOMPARE(held(), (QStringList{clock, clock, QStringLiteral("dock")}));
    const QVariantList listed = backend.barWidgetList(bar);
    QCOMPARE(listed.size(), 3);
    QCOMPARE(listed.first().toMap().value("key").toString(), first);
    QVERIFY(!listed.first().toMap().value("name").toString().isEmpty());
    QCOMPARE(listed.last().toMap().value("key").toString(), QStringLiteral("dock"));

    // The dock stays; a widget goes from Panel Studio or from its own menu.
    QVERIFY(!backend.removeBarWidget(bar, QStringLiteral("dock")));
    QVERIFY(backend.removeBarWidget(bar, first));
    QVERIFY(backend.barWidgetRemoved(bar, second));
    QVERIFY(!backend.removeBarWidget(bar, second));
    QCOMPARE(held(), QStringList{QStringLiteral("dock")});
}

// Panel Studio's Widgets page is a bar's: it lists the bar's widgets in their
// order and changes the bar through the backend; a free panel has no such
// page.
void PanelWindowCapabilityTest::studioWidgetsPageEditsTheBar()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    const QString free = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto offered = [&](QObject *popup) {
        QVariant available;
        QMetaObject::invokeMethod(popup, "subtabAvailable", Q_RETURN_ARG(QVariant, available),
                                  Q_ARG(QVariant, 1), Q_ARG(QVariant, 12));
        return available.toBool();
    };
    std::unique_ptr<QObject> freeStudio(component.createWithInitialProperties({{"selectedPanelId", free},
        {"mainTabIndex", 1}, {"subTabIndex", 0}}));
    QVERIFY(freeStudio);
    QVERIFY(!offered(freeStudio.get()));

    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", bar},
        {"mainTabIndex", 1}, {"subTabIndex", 12}}));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    QVERIFY(offered(popup.get()));
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    QQuickItem *page = visibleItem(studio, QStringLiteral("panel-studio-widgets-page"));
    QVERIFY(page);
    QVERIFY(!visibleItem(studio, QStringLiteral("studio-page-form")));
    const auto listed = [&page] {
        const QVariant value = page->property("widgets");
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    QCOMPARE(listed().size(), 1);
    QCOMPARE(listed().first().toMap().value("key").toString(), QStringLiteral("dock"));

    const QString clock = QStringLiteral("org.kde.plasma.digitalclock");
    QVERIFY(QMetaObject::invokeMethod(page, "installedListOpened"));
    const QVariantList installed = backend.availableBarWidgets();
    if (std::none_of(installed.cbegin(), installed.cend(),
                     [&clock](const QVariant &widget) { return widget.toMap().value("plugin").toString() == clock; }))
        QSKIP("Plasma's digital clock is not installed here");
    QVERIFY(QMetaObject::invokeMethod(page, "addRequested", Q_ARG(QString, clock)));
    QTRY_COMPARE(listed().size(), 2);
    const QString key = listed().last().toMap().value("key").toString();
    QVERIFY(QMetaObject::invokeMethod(page, "moveRequested", Q_ARG(QString, key), Q_ARG(int, 0)));
    QTRY_COMPARE(listed().first().toMap().value("key").toString(), key);
    QVERIFY(QMetaObject::invokeMethod(page, "removeRequested", Q_ARG(QString, key)));
    QTRY_COMPARE(listed().size(), 1);
    QCOMPARE(popup->property("barWidgetsNotice").toString(), QString());
}

void PanelWindowCapabilityTest::studioEditsOnePanelAtATime()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    registry->setPanelValue("bottom", "visible", true);
    registry->setPanelValue("top", "visible", false);
    // A free panel with no desktop widget (tests run without Plasma).
    const QString unhosted = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "top"},
        {"mainTabIndex", 1}, {"subTabIndex", 0}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get()); QVERIFY(studio);
    studio->show(); QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    // No list of panels anywhere: the window edits Top, whose place is shown
    // locked, and nothing is added from here.
    QVERIFY(!popup->findChild<QQuickItem *>(QStringLiteral("studio-add-picked-panel")));
    const auto place = [&](const QString &kind) {
        return visibleItem(studio, QStringLiteral("studio-new-panel-") + kind);
    };
    QVERIFY(place("top"));
    QVERIFY(!place("top")->isEnabled());
    QVERIFY(place("top")->property("checked").toBool());
    // The places it cannot be moved to are not shown.
    QVERIFY(!place("free"));
    QVERIFY(!place("bottom"));
    QVERIFY(!visibleItem(studio, QStringLiteral("studio-add-new-panel")));
    // The preview of the panel itself is on Overview; an edge panel with
    // nothing on it is drawn bare there.
    QVERIFY(!visibleItem(studio, QStringLiteral("panel-studio-live-renderer-preview")));
    popup->setProperty("mainTabIndex", 0);
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    QVERIFY(visibleItem(studio, QStringLiteral("panel-studio-live-renderer-preview")));
    QVERIFY(popup->property("previewShowsBarePanel").toBool());
    auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
    QVERIFY(preview);
    const QJSValue bare = preview->property("effectiveEntries").value<QJSValue>();
    QCOMPARE(bare.property("length").toInt(), 3);
    QVERIFY(bare.property(0).property("placeholder").toBool());
    // The General page adds and removes no panel.
    QVariant general;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "panelGeneralRows", Q_RETURN_ARG(QVariant, general)));
    const QStringList addOrRemove{"create-free", "create-edge", "add-new-panel", "remove-panel"};
    for (const QVariant &row : general.value<QJSValue>().toVariant().toList())
        for (const QVariant &action : row.toMap().value("actions").toList())
        {
            const QString name = action.toMap().value("action").toString();
            QVERIFY2(!addOrRemove.contains(name), qPrintable(name));
        }
    // The new panel page, for each place: the bare panel in the preview, the
    // button adds it, nothing to edit until it exists. One panel to an edge:
    // the bottom edge has one already, so it cannot be picked, and asking
    // for it opens the page on a free panel.
    QVariant opened;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "openNewPanelPage", Q_RETURN_ARG(QVariant, opened),
        Q_ARG(QVariant, QStringLiteral("bottom"))));
    QVERIFY(opened.toBool());
    QCOMPARE(popup->property("newPanelEdge").toString(), QStringLiteral("free"));
    QTRY_VERIFY(place("bottom") && !place("bottom")->isEnabled());
    for (const QString &kind : {QStringLiteral("free"), QStringLiteral("top"),
                                QStringLiteral("left"), QStringLiteral("right")})
    {
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "openNewPanelPage", Q_RETURN_ARG(QVariant, opened),
            Q_ARG(QVariant, kind)));
        QVERIFY(opened.toBool());
        QTRY_COMPARE(popup->property("newPanelEdge").toString(), kind);
        QCOMPARE(popup->property("mainTabIndex").toInt(), 1);
        QTRY_VERIFY(place(kind) && place(kind)->isEnabled() && place(kind)->property("checked").toBool());
        auto *add = visibleItem(studio, QStringLiteral("studio-add-new-panel"));
        QVERIFY(add);
        QVERIFY(add->isEnabled());
        QTRY_VERIFY(visibleItem(studio, QStringLiteral("panel-studio-new-panel-preview")));
        QVERIFY(!visibleItem(studio, QStringLiteral("studio-page-form")));
    }
    // Configure on a panel: the window edits it, its place locked.
    QVariant moved;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "editPanel", Q_RETURN_ARG(QVariant, moved),
        Q_ARG(QVariant, QStringLiteral("bottom"))));
    QVERIFY(moved.toBool());
    QCOMPARE(popup->property("selectedPanelId").toString(), QStringLiteral("bottom"));
    QVERIFY(!popup->property("newPanelPicked").toBool());
    QTRY_VERIFY(place("bottom") && !place("bottom")->isEnabled() && place("bottom")->property("checked").toBool());
    QVERIFY(!visibleItem(studio, QStringLiteral("studio-add-new-panel")));
    // With a change not applied, Configure on another panel asks first, and
    // the window stays on this panel; so does Add panel….
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "opacity"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.61)));
    QVERIFY(popup->property("hasPendingChanges").toBool());
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "editPanel", Q_RETURN_ARG(QVariant, moved),
        Q_ARG(QVariant, unhosted)));
    QVERIFY(!moved.toBool());
    QCOMPARE(popup->property("selectedPanelId").toString(), QStringLiteral("bottom"));
    QCOMPARE(popup->property("pendingSwitch").toString(), unhosted);
    auto *question = popup->findChild<QObject *>(QStringLiteral("unappliedChangesDialog"));
    QVERIFY(question);
    QTRY_VERIFY(question->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "openNewPanelPage", Q_RETURN_ARG(QVariant, opened),
        Q_ARG(QVariant, QStringLiteral("free"))));
    QVERIFY(!opened.toBool());
    QVERIFY(!popup->property("newPanelPicked").toBool());
    // Discarded, the window moves on to the panel asked for.
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "discardStudioChanges"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "continueSwitch", Q_ARG(QVariant, unhosted)));
    QCOMPARE(popup->property("selectedPanelId").toString(), unhosted);
    QTRY_VERIFY(place("free") && place("free")->property("checked").toBool());
}

// Make sure there aren't any duplicate settings";
// icon settings belong to Icons, tile settings to Icon Tiles and stand
// settings to Pedestals. Every page offered for a free and an edge panel: no
// setting is on two pages, the tile shape and the hover names are where they
// belong, and Overview lists tiles and stands only when they are drawn.
void PanelWindowCapabilityTest::studioShowsEachSettingOnce()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString free = registry->addFreePanel();
    registry->setPanelValue(free, "type", "launcher");
    registry->setPanelValue("bottom", "visible", true);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    for (const QString &panel : {free, QStringLiteral("bottom")})
    {
        registry->setPanelValue(panel, "iconTilesEnabled", false);
        registry->setPanelValue(panel, "pedestalShape", "none");
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
        QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
        const auto offered = [&](int section, int subtab) {
            QVariant result;
            return QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, result),
                       Q_ARG(QVariant, section), Q_ARG(QVariant, subtab)) && result.toBool();
        };
        // Icons and stands each have their own 3D tab on every panel, flat
        // or 3D, edge or free, before a stand is chosen.
        QVERIFY2(offered(2, 7), qPrintable(panel));
        QVERIFY2(offered(4, 2), qPrintable(panel));
        QHash<QString, QString> pages;
        for (int section = 1; section <= 4; ++section)
        {
            popup->setProperty("mainTabIndex", section);
            const int count = qMax(1, int(popup->property("currentSubtabs").value<QJSValue>().property("length").toInt()));
            for (int subtab = 0; subtab < count; ++subtab)
            {
                if (!offered(section, subtab)) continue;
                popup->setProperty("subTabIndex", subtab);
                QVariant rows;
                QVERIFY(QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows)));
                const QString page = QStringLiteral("%1:%2").arg(section).arg(subtab);
                QSet<QString> here;
                for (const QVariant &value : rows.value<QJSValue>().toVariant().toList())
                {
                    const QVariantMap row = value.toMap();
                    const QString key = row.value("key").toString();
                    if (key.isEmpty() || row.value("kind").toString() == "readonly" || row.contains("segmentIndex"))
                        continue;
                    const QString id = row.value("scope").toString() + ":" + key;
                    if (here.contains(id)) continue;
                    here.insert(id);
                    // Pedestals > 3D repeats the stands' shape on purpose: it is
                    // the one stand setting there before a stand is chosen, so
                    // the 3D tab is there on every panel and before any panel.
                    if (id == QStringLiteral("panel:pedestalShape") && page == QStringLiteral("4:2"))
                        continue;
                    QVERIFY2(!pages.contains(id), qPrintable(QStringLiteral("%1 on %2 and %3 (%4)")
                        .arg(id, pages.value(id), page, panel)));
                    pages.insert(id, page);
                }
            }
        }
        QCOMPARE(pages.value("settings:showTooltips"), QStringLiteral("2:1"));
        QVERIFY(!offered(0, 2));
        QVERIFY(!offered(0, 3));
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "iconTilesEnabled"}, {"scope", "panel"}})), Q_ARG(QVariant, true)));
        QVERIFY(offered(0, 2));
        // The shape under the icons is offered while tiles are drawn, on Icon
        // Tiles alone.
        const auto pageKeys = [&](int section, int subtab) {
            popup->setProperty("mainTabIndex", section);
            popup->setProperty("subTabIndex", subtab);
            QVariant rows;
            QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
            QStringList keys;
            for (const QVariant &value : rows.value<QJSValue>().toVariant().toList())
                keys.append(value.toMap().value("key").toString());
            return keys;
        };
        QCOMPARE(pageKeys(3, 0).count("iconShape"), 1);
        QCOMPARE(pageKeys(2, 0).count("iconShape"), 0);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "pedestalShape"}, {"scope", "panel"}})), Q_ARG(QVariant, QStringLiteral("plate"))));
        QVERIFY(offered(0, 3));
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "discardStudioChanges"));
    }
}

void PanelWindowCapabilityTest::screenSignalsCoalesceAndUtilityWindowFitsWorkArea()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    QVERIFY(QFileInfo::exists(QStringLiteral(":/qt/qml/ArchDock/qml/runtime/SettingsPopup.qml")));
    QVERIFY(QFileInfo::exists(QStringLiteral(":/qt/qml/ArchDock/qml/runtime/StudioForm.qml")));
    PanelWindow backend(engine);
    QScreen *screen = QGuiApplication::primaryScreen();
    QVERIFY(screen);
    QSignalSpy changes(&backend, &PanelWindow::screenRevisionChanged);
    screen->geometryChanged(screen->geometry());
    screen->availableGeometryChanged(screen->availableGeometry());
    screen->logicalDotsPerInchChanged(screen->logicalDotsPerInch());
    QTRY_COMPARE(changes.count(), 1);
    QTest::qWait(150);
    QCOMPARE(changes.count(), 1);
    backend.showSettings();
    QWindow *studio = nullptr;
    for (QWindow *window : QGuiApplication::allWindows())
        if (window->title() == QStringLiteral("Arch Dock Panel Studio")) studio = window;
    QVERIFY(studio);
    QVERIFY(studio->width() <= studio->screen()->availableGeometry().width());
    QVERIFY(studio->height() <= studio->screen()->availableGeometry().height());
    QVERIFY(studio->width() > 0 && studio->height() > 0);
}

// Panel Studio is the heaviest thing the backend loads (its live preview,
// preset cards and their renderers). A closed Studio is destroyed rather than
// kept hidden: hidden, it held its whole scene in memory and its preview
// animations kept waking the backend. Opening it again builds a new one.
void PanelWindowCapabilityTest::closedStudioIsReleased()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    const auto findStudio = [] {
        QPointer<QWindow> found;
        for (QWindow *window : QGuiApplication::allWindows())
            if (window->title() == QStringLiteral("Arch Dock Panel Studio")) found = window;
        return found;
    };
    backend.showSettings();
    QPointer<QWindow> studio = findStudio();
    QVERIFY(studio);
    QTRY_VERIFY(studio->isVisible());
    studio->close();
    QTRY_VERIFY_WITH_TIMEOUT(studio.isNull(), 5000);
    QVERIFY(findStudio().isNull());

    backend.showSettings();
    QPointer<QWindow> reopened = findStudio();
    QVERIFY(reopened);
    QTRY_VERIFY(reopened->isVisible());
}

void PanelWindowCapabilityTest::groupedWindowsFollowLiveKWinUpdates()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
        QSKIP("Requires the disposable KWin Wayland rendering-import-smoke session");
    QCOMPARE(QGuiApplication::platformName(), QStringLiteral("wayland"));
    QVERIFY(!qEnvironmentVariableIsEmpty("ARCHDOCK_RENDERING_SESSION_ROOT"));
    auto bus = QDBusConnection::sessionBus();
    const QString service = QStringLiteral("org.archdock.ArchDock");
    QVERIFY(bus.registerService(service));
    const QString oldDesktopFile = QGuiApplication::desktopFileName();
    const auto release = qScopeGuard([&] {
        bus.unregisterService(service);
        QGuiApplication::setDesktopFileName(oldDesktopFile);
    });
    QGuiApplication::setDesktopFileName(QStringLiteral("org.archdock.previewfixture"));
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    auto *dock = qobject_cast<DockModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("dockModel")).value<QObject *>());
    QVERIFY(windows);
    QVERIFY(dock);
    QQuickWindow first;
    QQuickWindow second;
    first.setTitle(QStringLiteral("Arch Dock preview first"));
    second.setTitle(QStringLiteral("Arch Dock preview second"));
    first.resize(320, 180);
    second.resize(320, 180);
    first.show();
    second.show();
    const auto idForTitle = [&](const QString &title) {
        for (const WindowItem &item : windows->windows())
            if (item.caption == title)
                return item.internalId;
        return QString{};
    };
    QTRY_VERIFY_WITH_TIMEOUT(!idForTitle(first.title()).isEmpty(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!idForTitle(second.title()).isEmpty(), 5000);
    const QString firstId = idForTitle(first.title());
    const QString secondId = idForTitle(second.title());
    QVERIFY(firstId != secondId);
    QString appId;
    for (const QVariant &value : dock->panelEntries(QStringLiteral("tasks")))
    {
        const auto entry = value.toMap();
        if (entry.value("windowIds").toStringList().contains(firstId))
            appId = entry.value("appId").toString();
    }
    QVERIFY(!appId.isEmpty());
    const auto rows = [&] { return dock->applicationEntry(appId).value("windowPreviews").toList(); };
    const auto rowForId = [&](const QString &id) {
        for (const QVariant &value : rows())
            if (value.toMap().value("windowId").toString() == id)
                return value.toMap();
        return QVariantMap{};
    };
    QCOMPARE(rows().size(), 2);
    QVERIFY(rowForId(secondId).value("canActivate").toBool());
    second.setTitle(QStringLiteral("Arch Dock preview renamed"));
    QTRY_COMPARE(rowForId(secondId).value("title").toString(), second.title());
    QVERIFY(backend.requestDockWindowAction(appId, firstId, QStringLiteral("minimize")));
    QTRY_VERIFY(rowForId(firstId).value("minimized").toBool());
    QVERIFY(!rowForId(secondId).value("minimized").toBool());
    QVERIFY(backend.requestDockWindowAction(appId, firstId, QStringLiteral("restore")));
    QTRY_VERIFY(!rowForId(firstId).value("minimized").toBool());
    second.showMinimized();
    QTRY_VERIFY(rowForId(secondId).value("minimized").toBool());
    QVERIFY(backend.activateDockWindow(appId, secondId));
    QTRY_VERIFY(!rowForId(secondId).value("minimized").toBool());
    QTRY_VERIFY(rowForId(secondId).value("active").toBool());
    QVERIFY(backend.requestDockWindowAction(appId, firstId, QStringLiteral("close")));
    QTRY_COMPARE(rows().size(), 1);
    QTRY_VERIFY(!first.isVisible());
    QVERIFY(rowForId(firstId).isEmpty());
    QVERIFY(!backend.activateDockWindow(appId, firstId));
    QVERIFY(!backend.requestDockWindowAction(appId, firstId, QStringLiteral("close")));
    QVERIFY(rowForId(secondId).value("active").toBool());
    QVERIFY(backend.requestDockWindowAction(appId, secondId, QStringLiteral("close")));
    QTRY_VERIFY(rows().isEmpty());
    QTRY_VERIFY(!second.isVisible());
}

void PanelWindowCapabilityTest::desktopLaunchIsBoundToTheSelectedPanelEntry()
{
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString mainMarker = files.filePath(QStringLiteral("main"));
    const QString actionMarker = files.filePath(QStringLiteral("action"));
    const QString path = files.filePath(QStringLiteral("launcher.desktop"));
    QFile desktop(path);
    QVERIFY(desktop.open(QIODevice::WriteOnly));
    desktop.write(QStringLiteral(
        "[Desktop Entry]\nType=Application\nName=Fixture\nIcon=applications-system\n"
        "Exec=/usr/bin/touch \"%1\"\nActions=Write;\n"
        "[Desktop Action Write]\nName=Write\nExec=/usr/bin/touch \"%2\"\n")
        .arg(mainMarker, actionMarker).toUtf8());
    desktop.close();
    QVERIFY(desktop.setPermissions(desktop.permissions() | QFileDevice::ExeOwner));
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panelId = registry->addFreePanel();
    const QString url = QUrl::fromLocalFile(path).toString();
    const QString entryId = ArchDock::PanelContent::urlEntryId(url);
    QVERIFY(window.addPanelEntries(panelId, {url}));
    QVERIFY(window.applyPanelSettingsTransaction(panelId,
        registry->panelDefinition(panelId)->settingsRevision,
        {{QStringLiteral("type"), QStringLiteral("launcher")}})
        .value(QStringLiteral("success")).toBool());
    const auto entries = window.dockEntriesForPanel(panelId, QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 1);
    const auto entry = entries.first().toMap();
    QCOMPARE(entry.value("appId").toString(), entryId);
    QVERIFY(entry.value("canNewInstance").toBool());
    QCOMPARE(entry.value("desktopActions").toList().size(), 1);
    QVERIFY(!window.launchDockEntry(QStringLiteral("missing"), entryId, QString{}));
    QVERIFY(!window.launchDockEntry(QStringLiteral("bottom"), entryId, QString{}));
    QVERIFY(!window.launchDockEntry(panelId, QStringLiteral("unknown"), QString{}));
    QVERIFY(!window.launchDockEntry(panelId, entryId, QStringLiteral("unknown")));
    QVERIFY(window.launchDockEntry(panelId, entryId, QString{}));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(mainMarker), 5000);
    QVERIFY(window.launchDockEntry(panelId, entryId, QStringLiteral("Write")));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(actionMarker), 5000);
    QCOMPARE(window.dockEntriesForPanel(panelId, QStringLiteral("launcher"))
        .first().toMap().value("stableIdentity"), entry.value("stableIdentity"));
    QVERIFY(window.removePanelEntry(panelId, entryId));
    QVERIFY(!window.launchDockEntry(panelId, entryId, QString{}));
}

void PanelWindowCapabilityTest::folderRequestsValidatePanelAndChild()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    for (const auto &name : {QStringLiteral("document.txt"), QStringLiteral("unsafe.desktop")})
    {
        QFile file(folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("document\n");
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString freePanel = registry->addFreePanel();
    const QString foreignPanel = registry->addFreePanel();
    const QString url = QUrl::fromLocalFile(folder.path()).toString();
    const QString nativeId = QStringLiteral("file:") + QFileInfo(folder.path()).canonicalFilePath();
    const QString freeId = ArchDock::PanelContent::urlEntryId(url);
    QVERIFY(window.pinDockUrl(url));
    QVERIFY(window.addPanelEntries(freePanel, {url}));
    QVERIFY(window.applyPanelSettingsTransaction(freePanel,
        registry->panelDefinition(freePanel)->settingsRevision,
        {{QStringLiteral("type"), QStringLiteral("launcher")}})
        .value(QStringLiteral("success")).toBool());
    const auto before = settingsSnapshot();
    const auto native = window.panelFolderSnapshot(QStringLiteral("bottom"), nativeId);
    const auto free = window.panelFolderSnapshot(freePanel, freeId);
    QCOMPARE(native.value("status").toString(), QStringLiteral("ready"));
    QCOMPARE(free.value("entries"), native.value("entries"));
    const auto children = native.value("entries").toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(window.dockFolderEntries(nativeId).size(), 2);
    const QString documentId = children.first().toMap().value("id").toString();
    QCOMPARE(children.first().toMap().value("name").toString(), QStringLiteral("document.txt"));
    const QString unsafeId = children.last().toMap().value("id").toString();
    for (const auto &panel : {QStringLiteral("missing"), foreignPanel})
    {
        QCOMPARE(window.panelFolderSnapshot(panel, freeId).value("errorCode").toString(),
                 QStringLiteral("folder-entry-unavailable"));
        QVERIFY(!window.openPanelFolderChild(panel, freeId, documentId).value("success").toBool());
    }
    QVERIFY(!window.openPanelFolderChild(freePanel, nativeId, documentId).value("success").toBool());
    QVERIFY(!window.openPanelFolderChild(freePanel, freeId, QStringLiteral("folder-child:file:///etc/passwd"))
                 .value("success").toBool());
    QCOMPARE(window.openPanelFolderChild(freePanel, freeId, unsafeId).value("errorCode").toString(),
             QStringLiteral("executable-entry"));
    QCOMPARE(settingsSnapshot(), before);
    QVERIFY(QFile::remove(folder.filePath("document.txt")));
    QCOMPARE(window.openPanelFolderChild(freePanel, freeId, documentId).value("errorCode").toString(),
             QStringLiteral("child-not-listed"));
    QVERIFY(window.removePanelEntry(freePanel, freeId));
    QCOMPARE(window.panelFolderSnapshot(freePanel, freeId).value("errorCode").toString(),
             QStringLiteral("folder-entry-unavailable"));
    QVERIFY(QDir(folder.path()).removeRecursively());
    QCOMPARE(window.panelFolderSnapshot(QStringLiteral("bottom"), nativeId).value("status").toString(),
             QStringLiteral("unavailable"));
    QVERIFY(!window.openPanelFolderChild(QStringLiteral("bottom"), nativeId, documentId)
                 .value("success").toBool());
}

void PanelWindowCapabilityTest::rendererSwitchRetainsOnlyUnchangedInactiveFields()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        return;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panelId = registry->addFreePanel();
    auto values = registry->themeCandidate(panelId, QStringLiteral("mesh-platform-cyan"),
        QStringLiteral("complete")).value(QStringLiteral("values")).toMap();
    values.insert(QStringLiteral("rendererTier"), QStringLiteral("procedural2d"));
    QVERIFY(window.applyPanelSettingsTransaction(panelId,
        registry->panelDefinition(panelId)->settingsRevision, values, {})
        .value(QStringLiteral("success")).toBool());
    const auto snapshot = window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio"));
    QVERIFY(!fieldKeys(snapshot.value(QStringLiteral("panelFields")).toList())
        .contains(QStringLiteral("scene3DQuality")));
    const auto revision = registry->panelDefinition(panelId)->settingsRevision;
    const auto before = registry->panelDefinition(panelId)->toPersistedMap();
    // A value other than the default (high): the default
    // is no change and passes without touching the field.
    QCOMPARE(window.applyPanelSettingsTransaction(panelId, revision,
        {{QStringLiteral("scene3DQuality"), QStringLiteral("low")}}, {})
        .value(QStringLiteral("errorCode")).toString(), QStringLiteral("unavailable-panel-field"));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), before);
    values = snapshot.value(QStringLiteral("panelValues")).toMap();
    QVERIFY(values.contains(QStringLiteral("appearance")));
    values.insert(QStringLiteral("rendererTier"), QStringLiteral("true3d"));
    const auto resolved = window.resolvePanelSettingsEditorDraft(panelId, revision,
        values, {}, QStringLiteral("studio"));
    QVERIFY2(resolved.value(QStringLiteral("success")).toBool(),
             qPrintable(resolved.value(QStringLiteral("errorMessage")).toString()));
    QVERIFY(!fieldKeys(resolved.value(QStringLiteral("panelFields")).toList())
        .contains(QStringLiteral("appearance")));
    QVERIFY(fieldKeys(resolved.value(QStringLiteral("panelFields")).toList())
        .contains(QStringLiteral("scene3DQuality")));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), before);
    auto invalid = values;
    invalid.insert(QStringLiteral("appearance"), values.value(QStringLiteral("appearance")) ==
        QStringLiteral("platform") ? QStringLiteral("flat") : QStringLiteral("platform"));
    const auto rejected = window.applyPanelSettingsTransaction(panelId, revision, invalid, {});
    QCOMPARE(rejected.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("unavailable-panel-field"));
    invalid = values;
    invalid.insert(QStringLiteral("hostKind"), QStringLiteral("free-desktop"));
    QCOMPARE(window.applyPanelSettingsTransaction(panelId, revision, invalid, {})
        .value(QStringLiteral("errorCode")).toString(), QStringLiteral("protected-panel-field"));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), before);
    QVERIFY(window.applyPanelSettingsTransaction(panelId, revision, values, {})
        .value(QStringLiteral("success")).toBool());
    QCOMPARE(window.panelRendererConfiguration(panelId)
        .value(QStringLiteral("effectiveRendererTier")).toString(), QStringLiteral("true3d"));
}

void PanelWindowCapabilityTest::meshSceneEditorIsGatedAndTransactional()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panelId = registry->addFreePanel();
    QVERIFY(!panelId.isEmpty());
    const auto theme = registry->themeCandidate(panelId, QStringLiteral("mesh-platform-cyan"),
                                               QStringLiteral("complete"));
    QVERIFY(theme.value(QStringLiteral("success")).toBool());
    const auto applied = window.applyPanelSettingsTransaction(panelId,
        registry->panelDefinition(panelId)->settingsRevision, theme.value(QStringLiteral("values")).toMap(), {});
    QVERIFY2(applied.value(QStringLiteral("success")).toBool(),
             qPrintable(applied.value(QStringLiteral("errorMessage")).toString()));
    const bool available = ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT;
    const auto snapshot = window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio"));
    QCOMPARE(fieldKeys(snapshot.value(QStringLiteral("panelFields")).toList())
        .contains(QStringLiteral("scene3DQuality")), available);
    const auto keys = fieldKeys(snapshot.value(QStringLiteral("panelFields")).toList());
    for (const QString &key : {QStringLiteral("scene3DColor"), QStringLiteral("scene3DMaterial"),
                               QStringLiteral("scene3DTexture"), QStringLiteral("scene3DFold")})
        QCOMPARE(keys.contains(key), available);
    for (const QString &key : {QStringLiteral("layoutAngle"), QStringLiteral("panelRotationMode"),
                               QStringLiteral("panelRotationSpeed"), QStringLiteral("panelRotationTrigger")})
        QVERIFY(keys.contains(key));
    const auto configuration = window.panelRendererConfiguration(panelId);
    QCOMPARE(configuration.value(QStringLiteral("capabilityResolution")).toMap()
        .value(QStringLiteral("rotation")).toMap().value(QStringLiteral("available")).toBool(), true);
    QCOMPARE(configuration.value(QStringLiteral("effectiveRendererTier")).toString(),
             available ? QStringLiteral("true3d") : QStringLiteral("procedural2d"));
    QVERIFY(configuration.value(QStringLiteral("themeDefinition")).toMap()
        .contains(QStringLiteral("scene3DResources")));
    if (available)
    {
        const auto material = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{"scene3DColor", "#557799"}, {"scene3DMaterial", "metallic"},
             {"scene3DTexture", "organic"}, {"scene3DFold", 0.75}}, {});
        QVERIFY2(material.value("success").toBool(), qPrintable(material.value("errorMessage").toString()));
        const auto drawn = window.panelRendererConfiguration(panelId);
        QCOMPARE(drawn.value("scene3DColor").toString(), QStringLiteral("#557799"));
        QCOMPARE(drawn.value("scene3DMaterial").toString(), QStringLiteral("metallic"));
        QCOMPARE(drawn.value("scene3DTexture").toString(), QStringLiteral("organic"));
        QCOMPARE(drawn.value("scene3DFold").toDouble(), 0.75);
        PanelRegistry reopened;
        QCOMPARE(reopened.panelDefinition(panelId)->surface.parameters3D.value("texture").toString(), QStringLiteral("organic"));
        const auto reset = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{"scene3DColor", ""}, {"scene3DMaterial", "theme"},
             {"scene3DTexture", "theme"}, {"scene3DFold", 0.0}}, {});
        QVERIFY(reset.value("success").toBool());
        // The platform colour is put away while the panel wears a picture,
        // which is drawn in its own colours, and offered again without it.
        const QVariantMap copy = registry->importPicture(
            QUrl::fromLocalFile(QFINDTESTDATA("fixtures/pictures/red-blue.png")));
        QVERIFY2(copy.value("success").toBool(), qPrintable(copy.value("message").toString()));
        const auto colourField = [&]() {
            return fieldByKey(window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio"))
                .value(QStringLiteral("panelFields")).toList(), QStringLiteral("scene3DColor"));
        };
        QVERIFY(!colourField().value(QStringLiteral("inactive")).toBool());
        const auto wearing = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{"panelPicture", copy.value("url")}, {"scene3DMaterial", "picture"},
             {"scene3DTexture", "picture"}}, {});
        QVERIFY2(wearing.value("success").toBool(), qPrintable(wearing.value("errorMessage").toString()));
        QVERIFY(colourField().value(QStringLiteral("inactive")).toBool());
        const auto bare = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{"panelPicture", ""}, {"scene3DMaterial", "theme"}, {"scene3DTexture", "theme"}}, {});
        QVERIFY(bare.value("success").toBool());
        QVERIFY(!colourField().value(QStringLiteral("inactive")).toBool());
        // A 3D stand wearing a picture of its own gets the relief rows and
        // loses its colour row; in another look it is the other way round.
        const auto standField = [&](const QString &key) {
            return fieldByKey(window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio"))
                .value(QStringLiteral("panelFields")).toList(), key);
        };
        const auto standPicture = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{"pedestalShape", "disc"}, {"pedestalPicture", copy.value("url")}, {"pedestalMaterial", "picture"}}, {});
        QVERIFY2(standPicture.value("success").toBool(), qPrintable(standPicture.value("errorMessage").toString()));
        for (const QString &key : {QStringLiteral("pedestalPictureDepth"), QStringLiteral("pedestalPictureRise"),
                                   QStringLiteral("pedestalPictureDirection")}) {
            QVERIFY2(!standField(key).isEmpty(), qPrintable(key));
            QVERIFY2(!standField(key).value(QStringLiteral("inactive")).toBool(), qPrintable(key));
        }
        QVERIFY(standField(QStringLiteral("pedestalColor")).value(QStringLiteral("inactive")).toBool());
        const auto standPlain = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision, {{"pedestalMaterial", "glass"}}, {});
        QVERIFY(standPlain.value("success").toBool());
        QVERIFY(standField(QStringLiteral("pedestalPictureDepth")).value(QStringLiteral("inactive")).toBool());
        QVERIFY(!standField(QStringLiteral("pedestalColor")).value(QStringLiteral("inactive")).toBool());
        // The flowing looks are plain looks: the panel wears them with no
        // rows of their own, and takes them off again.
        for (const QString &look : {QStringLiteral("river"), QStringLiteral("magma"), QStringLiteral("theme")})
        {
            const auto flowing = window.applyPanelSettingsTransaction(panelId,
                registry->panelDefinition(panelId)->settingsRevision,
                {{"scene3DMaterial", look}, {"scene3DTexture", "theme"}}, {});
            QVERIFY2(flowing.value("success").toBool(), qPrintable(flowing.value("errorMessage").toString()));
        }
        const auto rotationDraft = window.resolvePanelSettingsEditorDraft(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{QStringLiteral("panelRotationMode"), QStringLiteral("clockwise")}}, {}, QStringLiteral("studio"));
        QVERIFY2(rotationDraft.value(QStringLiteral("success")).toBool(),
                 qPrintable(rotationDraft.value(QStringLiteral("errorMessage")).toString()));
        for (const QString &quality : {QStringLiteral("low"), QStringLiteral("high"), QStringLiteral("low")})
        {
            const auto changed = window.applyPanelSettingsTransaction(panelId,
                registry->panelDefinition(panelId)->settingsRevision,
                {{QStringLiteral("scene3DQuality"), quality}}, {});
            QVERIFY2(changed.value(QStringLiteral("success")).toBool(),
                     qPrintable(changed.value(QStringLiteral("errorMessage")).toString()));
            QCOMPARE(window.panelRendererConfiguration(panelId).value(QStringLiteral("scene3DQuality")).toString(), quality);
        }
    }
    else
    {
        const auto rejected = window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{QStringLiteral("scene3DQuality"), QStringLiteral("low")}}, {});
        QVERIFY(!rejected.value(QStringLiteral("success")).toBool());
    }
    if (qEnvironmentVariableIsEmpty("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
        return;
    const QString popupSource = QFINDTESTDATA("../qml/runtime/SettingsPopup.qml");
    QQmlComponent component(&engine, QUrl::fromLocalFile(popupSource));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {QStringLiteral("selectedPanelId"), panelId}, {QStringLiteral("mainTabIndex"), 1},
        {QStringLiteral("subTabIndex"), 10}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    const auto rendererToggle = [&](bool presentation = false) -> QQuickItem * {
        QList<QQuickItem *> pending{studio->contentItem()};
        while (!pending.isEmpty())
        {
            QQuickItem *item = pending.takeLast();
            pending.append(item->childItems());
            if (!item->inherits("QQuickSwitch") || !item->isVisible())
                continue;
            for (QQuickItem *parent = item->parentItem(); parent; parent = parent->parentItem())
            {
                const QVariant value = parent->property("modelData");
                const auto row = value.metaType() == QMetaType::fromType<QJSValue>()
                    ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
                if (row.value("key").toString() == QStringLiteral("rendererTier")
                    && row.value(presentation ? "platformToggle" : "rendererToggle").toBool())
                    return item;
            }
        }
        return nullptr;
    };
    if (available)
    {
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DControlsAvailable").toBool(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 5000);
        // Recreating the form must not let a click use its unpolished geometry.
        popup->setProperty("subTabIndex", 1);
        popup->setProperty("subTabIndex", 10);
        QVERIFY(QQuickTest::qWaitForPolish(studio));
        QTRY_VERIFY(rendererToggle(true));
        QVERIFY(rendererToggle(true)->property("checked").toBool());
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle(true)->mapToScene(QPointF(rendererToggle(true)->width() / 2,
                                                rendererToggle(true)->height() / 2)).toPoint());
        QTRY_VERIFY(!popup->property("scene3DQualityVisible").toBool());
        QVERIFY(popup->property("scene3DControlsAvailable").toBool());
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
        QTRY_COMPARE(window.panelRendererConfiguration(panelId).value(QStringLiteral("effectiveRendererTier")).toString(),
                     QStringLiteral("procedural2d"));
        QVERIFY(!fieldKeys(window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio"))
            .value(QStringLiteral("panelFields")).toList()).contains(QStringLiteral("scene3DQuality")));
        QVERIFY(QQuickTest::qWaitForPolish(studio));
        QTRY_VERIFY(rendererToggle(true));
        QVERIFY(!rendererToggle(true)->property("checked").toBool());
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle(true)->mapToScene(QPointF(rendererToggle(true)->width() / 2,
                                                rendererToggle(true)->height() / 2)).toPoint());
        QTRY_VERIFY2(popup->property("scene3DQualityVisible").toBool(),
                     qPrintable(popup->property("studioError").toString()));
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
        QVERIFY(!studio->isVisible());
        QCOMPARE(window.panelRendererConfiguration(panelId)
            .value(QStringLiteral("effectiveRendererTier")).toString(), QStringLiteral("procedural2d"));
        studio->show();
        QVERIFY(QTest::qWaitForWindowExposed(studio));
        QTRY_VERIFY(!popup->property("scene3DQualityVisible").toBool());
    }
    else
    {
        QVERIFY(!popup->property("scene3DControlsAvailable").toBool());
        QVERIFY(!popup->property("scene3DQualityVisible").toBool());
        QVERIFY(!rendererToggle());
    }
    studio->close();
    if (available) {
        // The existing Orange artwork must remain usable while its 3D switch
        // offers a circular world-space platform without changing saved state.
        popup.reset();
        const auto orange = registry->themeCandidate(panelId, "arc-platform-orange", "complete");
        QVERIFY(orange.value("success").toBool());
        auto values = orange.value("values").toMap();
        values.insert("layout", "arc");
        QVERIFY(window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision, values, {}).value("success").toBool());
        const auto saved = registry->panelDefinition(panelId)->toPersistedMap();
        popup.reset(component.createWithInitialProperties({
            {"selectedPanelId", panelId}, {"mainTabIndex", 1}, {"subTabIndex", 10}}));
        QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
        studio = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(studio);
        studio->show();
        QVERIFY(QTest::qWaitForWindowExposed(studio));
        QTRY_VERIFY_WITH_TIMEOUT(rendererToggle(), 5000);
        QVERIFY(!rendererToggle()->property("checked").toBool());
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle()->mapToScene(QPointF(rendererToggle()->width()/2, rendererToggle()->height()/2)).toPoint());
        QTRY_VERIFY(popup->property("scene3DQualityVisible").toBool());
        QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), saved);
        QVERIFY(QQuickTest::qWaitForPolish(studio));
        QTRY_VERIFY(rendererToggle() && rendererToggle()->property("checked").toBool());
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle()->mapToScene(QPointF(rendererToggle()->width()/2, rendererToggle()->height()/2)).toPoint());
        QTRY_VERIFY2(!rendererToggle()->property("checked").toBool(),
            qPrintable(QStringLiteral("draft=%1 off=%2 error=%3 position=%4,%5")
                .arg(popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap().value("rendererTier").toString(),
                     popup->property("scene3DOffTier").toString(), popup->property("studioError").toString())
                .arg(rendererToggle()->mapToScene(QPointF(0, 0)).x())
                .arg(rendererToggle()->mapToScene(QPointF(0, 0)).y())));
        QTRY_VERIFY(!popup->property("scene3DQualityVisible").toBool());
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
        QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), saved);

        // A baked 2.5D panel is switched to 3D on the 3D page
        // and back, and keeps its own theme throughout.
        popup.reset();
        const auto blue = registry->themeCandidate(panelId, "ring-platform-blue", "complete");
        QVERIFY(blue.value("success").toBool());
        QVERIFY(window.applyPanelSettingsTransaction(panelId,
            registry->panelDefinition(panelId)->settingsRevision, blue.value("values").toMap(), {})
                .value("success").toBool());
        QCOMPARE(window.panelRendererConfiguration(panelId).value("effectiveRendererTier").toString(),
                 QStringLiteral("baked2.5d"));
        popup.reset(component.createWithInitialProperties({
            {"selectedPanelId", panelId}, {"mainTabIndex", 1}, {"subTabIndex", 10}}));
        QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
        studio = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(studio);
        studio->show();
        QVERIFY(QTest::qWaitForWindowExposed(studio));
        QTRY_VERIFY_WITH_TIMEOUT(rendererToggle(), 5000);
        QVERIFY(!rendererToggle()->property("checked").toBool());
        QVERIFY(QQuickTest::qWaitForPolish(studio));
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle()->mapToScene(QPointF(rendererToggle()->width() / 2,
                                                rendererToggle()->height() / 2)).toPoint());
        QTRY_VERIFY2(popup->property("scene3DQualityVisible").toBool(),
                     qPrintable(popup->property("studioError").toString()));
        // The page holds the whole 3D editor, and Reset returns the transform.
        QVariant rows;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "panel3DRows", Q_RETURN_ARG(QVariant, rows)));
        QStringList keys, actions;
        for (const auto &row : rows.toList()) {
            keys.append(row.toMap().value("key").toString());
            for (const auto &action : row.toMap().value("actions").toList())
                actions.append(action.toMap().value("action").toString());
        }
        for (const QString &key : {"scene3DCameraPitch", "scene3DCameraYaw", "scene3DRoll",
                 "scene3DFieldOfView", "scene3DThickness", "scene3DQuality",
                 "scene3DKeyLight", "scene3DFillLight", "scene3DTransitions", "scene3DFloat"})
            QVERIFY2(keys.contains(key), qPrintable(key));
        // Moving and scaling are done by hand on the desktop: Edit on desktop
        // and Reset stay, the sliders went.
        for (const QString &key : {"scene3DPositionX", "scene3DPositionY", "scene3DPositionZ", "scene3DScale",
                 "scene3DScaleX", "scene3DScaleY"})
            QVERIFY2(!keys.contains(key), qPrintable(key));
        QVERIFY(actions.contains("edit-3d-on-desktop") && actions.contains("reset-3d-transform"));
        // Pedestal height is Auto's column height: a new panel has no stands
        //, so it is kept unseen until Auto is chosen.
        QVERIFY(!keys.contains("scene3DIconElevation"));
        // The blue ring stands on a generated platform, so the
        // platform's width and its bend are offered.
        for (const QString &key : {"scene3DBand", "scene3DBend"})
            QVERIFY2(keys.contains(key), qPrintable(key));
        // 
        // icon spacing is on Icons > Appearance and the Dock layout on Layout,
        // where the blue ring's ring and circle, which draw the same, are not
        // two choices.
        for (const QString &key : {"spacing", "layout"})
            QVERIFY2(!keys.contains(key), qPrintable(key));
        QVERIFY(actions.contains("reset-3d-transform"));
        // Desktop editing is offered from the same page.
        QVERIFY(actions.contains("edit-3d-on-desktop"));
        const QVariantMap rollField{{"key", "scene3DRoll"}, {"scope", "panel"}};
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, rollField), Q_ARG(QVariant, 45.0)));
        QCOMPARE(popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap()
                     .value("scene3DRoll").toDouble(), 45.0);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
            Q_ARG(QVariant, "reset-3d-transform"), Q_ARG(QVariant, QVariantMap{})));
        QCOMPARE(popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap()
                     .value("scene3DRoll").toDouble(), 0.0);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
        QTRY_COMPARE(window.panelRendererConfiguration(panelId).value("effectiveRendererTier").toString(),
                     QStringLiteral("true3d"));
        QCOMPARE(registry->panelValue(panelId, "completeThemeId").toString(), QStringLiteral("ring-platform-blue"));
        QVERIFY(window.panelRendererConfiguration(panelId).value("themeDefinition").toMap()
                    .value("genericScene3D").toBool());
        // Off returns the same theme in its own baked renderer.
        QVERIFY(QQuickTest::qWaitForPolish(studio));
        QTRY_VERIFY(rendererToggle() && rendererToggle()->property("checked").toBool());
        QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
            rendererToggle()->mapToScene(QPointF(rendererToggle()->width() / 2,
                                                rendererToggle()->height() / 2)).toPoint());
        QTRY_VERIFY(!popup->property("scene3DQualityVisible").toBool());
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
        QTRY_COMPARE(window.panelRendererConfiguration(panelId).value("effectiveRendererTier").toString(),
                     QStringLiteral("baked2.5d"));
        QCOMPARE(registry->panelValue(panelId, "completeThemeId").toString(), QStringLiteral("ring-platform-blue"));
        studio->close();
    }
    qInfo() << "Private Studio mesh controls and transaction checks passed; build available:" << available;
}

void PanelWindowCapabilityTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QSettings::setPath(
        QSettings::NativeFormat,
        QSettings::UserScope,
        m_settingsDirectory.path());
}

// On the private bus of cover-hiding-test only the tests made for it run:
// every other test counts on there being no session bus at all (main()).
void PanelWindowCapabilityTest::init()
{
    static const QStringList privateBusTests{
        QStringLiteral("coverPanelInUseIsDecidedWhenItsGuardsClear"),
        QStringLiteral("visibilityIsChangedWherePlasmasPanelStaysAsItIs"),
        QStringLiteral("coverPanelKeepsItsSettingWhileKWinIsAway"),
        QStringLiteral("coverPanelFollowsTheWindowsAgainAfterKWinIsBack"),
        QStringLiteral("coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding"),
        QStringLiteral("windowScriptIsLoadedWhenKWinComesUpLate"),
        QStringLiteral("plasmaEditsOfAPanelAreKept"),
        QStringLiteral("plasmaEditsArchDockDoesNotTakeArePutBack"),
        QStringLiteral("ownHidingIsNotTakenForAPlasmaEdit"),
        QStringLiteral("plasmaEditsWaitForStudioTrialsAndRemovals"),
        QStringLiteral("plasmaEditsOutliveTheirWidgetNotPlasma"),
        QStringLiteral("plasmaEditsWaitForProfilesNotForUpdates"),
        QStringLiteral("plasmaEditsKeepTheSpotAndLength"),
        QStringLiteral("studioOffsetReachesPlasmaAtOnce"),
        QStringLiteral("plasmaEditsOfTwoPanelsOnOneEdgeAreKept"),
        QStringLiteral("presetTrialLeavesAGrownPanelsLengthToPlasma"),
        QStringLiteral("plasmaPanelsMoveOnWhenAnEarlierOneGrows"),
        QStringLiteral("plasmaIsAskedAgainWhichPanelKeepsTheEdgesRoom"),
        QStringLiteral("aTallDecorationMakesItsPlasmaPanelThicker"),
        QStringLiteral("noPanelIsPutOnAnEdgeOfPlasmasOwnPanel"),
        QStringLiteral("switchedOffPanelsGiveTheirEdgeBack"),
        QStringLiteral("aPanelPlasmaDoesNotRemoveIsHidden"),
        QStringLiteral("switchedOffPanelsHoldNothingUp"),
    };
    if (qEnvironmentVariableIsSet("ARCHDOCK_TEST_PRIVATE_BUS") &&
        !privateBusTests.contains(QString::fromLatin1(QTest::currentTestFunction())))
    {
        QSKIP("Only the tests made for the private bus run on it.");
    }
}

void PanelWindowCapabilityTest::cleanup()
{
    QSettings settings;
    settings.clear();
    settings.sync();

    // Imported themes and pictures, in the tests' own data folder.
    for (const QString &managed : {QStringLiteral("themes"), QStringLiteral("pictures")})
    {
        const QString root = QDir(
            QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                                 .filePath(managed);
        if (QFileInfo::exists(root))
        {
            QVERIFY2(QDir(root).removeRecursively(), qPrintable(root));
        }
    }
}

void PanelWindowCapabilityTest::backendResolutionMatchesDirectResolverWithoutWrites()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    const QVariantMap configurationBefore = window.dockConfiguration(
        QStringLiteral("bottom"));
    const QVariantMap panelBefore = configurationBefore.value(
        QStringLiteral("panel")).toMap();
    QVERIFY(!panelBefore.isEmpty());
    QString definitionError;
    const std::optional<ArchDock::PanelDefinition> definition =
        ArchDock::PanelDefinition::fromLegacyMap(
            panelBefore, &definitionError);
    QVERIFY2(definition.has_value(), qPrintable(definitionError));
    const QVariantMap settingsBefore = settingsSnapshot();

    const QVariantMap direct = directResolution(*definition).toVariantMap();
    const QVariantMap exposed = window.resolvePanelCapabilities(
        QStringLiteral("bottom"));
    const QVariantMap configurationResolution = configurationBefore.value(
        QStringLiteral("capabilityResolution")).toMap();

    QCOMPARE(canonicalBytes(exposed), canonicalBytes(direct));
    QCOMPARE(canonicalBytes(configurationResolution), canonicalBytes(direct));
    QCOMPARE(configurationBefore.value(QStringLiteral("effectiveRendererTier")).toString(),
             QStringLiteral("procedural2d"));
    QCOMPARE(canonicalBytes(window.resolvePanelCapabilities(
                 QStringLiteral("bottom"))),
             canonicalBytes(exposed));

    QVariantMap candidateRecord = panelBefore;
    candidateRecord.insert(QStringLiteral("opacity"), 0.55);
    candidateRecord.insert(
        QStringLiteral("settingsRevision"),
        QString::number(definition->settingsRevision));
    const std::optional<ArchDock::PanelDefinition> candidate =
        ArchDock::PanelDefinition::fromLegacyMap(
            candidateRecord, &definitionError);
    QVERIFY2(candidate.has_value(), qPrintable(definitionError));
    const QVariantMap exposedDraft = window.resolvePanelCapabilities(
        QStringLiteral("bottom"),
        {{QStringLiteral("opacity"), 0.55}});
    QCOMPARE(canonicalBytes(exposedDraft),
             canonicalBytes(directResolution(*candidate).toVariantMap()));

    const QVariantMap configurationAfter = window.dockConfiguration(
        QStringLiteral("bottom"));
    QCOMPARE(configurationAfter.value(QStringLiteral("panel")).toMap(), panelBefore);
    QCOMPARE(configurationAfter.value(QStringLiteral("settingsRevision")).toULongLong(),
             definition->settingsRevision);
    QCOMPARE(settingsSnapshot(), settingsBefore);
}

void PanelWindowCapabilityTest::editorSnapshotsExposeOnlyProjectedEditableState()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);

    const QVariantMap nativeSnapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("native"));
    QVERIFY(nativeSnapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(nativeSnapshot.value(QStringLiteral("status")).toString(),
             QStringLiteral("loaded"));
    QCOMPARE(nativeSnapshot.value(QStringLiteral("consumer")).toString(),
             QStringLiteral("native"));

    const QVariantList nativeFields = nativeSnapshot.value(
        QStringLiteral("panelFields")).toList();
    const QSet<QString> nativeKeys = fieldKeys(nativeFields);
    QCOMPARE(nativeKeys.size(), 9);
    QVERIFY(nativeKeys.contains(QStringLiteral("visible")));
    QVERIFY(nativeKeys.contains(QStringLiteral("visibilityMode")));
    QVERIFY(nativeKeys.contains(QStringLiteral("acceptDrops")));
    QVERIFY(nativeKeys.contains(QStringLiteral("iconStyle")));
    for (const QString &key : {QStringLiteral("folderLayout"), QStringLiteral("folderSpeed"),
         QStringLiteral("folderEasing"), QStringLiteral("folderExpandOnClick"),
         QStringLiteral("folderShowNames")})
        QVERIFY(nativeKeys.contains(key));
    QCOMPARE(fieldByKey(nativeFields, QStringLiteral("folderLayout"))
                 .value(QStringLiteral("choices")).toStringList(),
             QStringList({QStringLiteral("fan"), QStringLiteral("grid"), QStringLiteral("ring")}));
    QVERIFY(!nativeKeys.contains(QStringLiteral("layout")));
    QVERIFY(!nativeKeys.contains(QStringLiteral("layoutAngle")));
    QVERIFY(!nativeKeys.contains(QStringLiteral("layoutRadius")));
    QVERIFY(!nativeKeys.contains(QStringLiteral("surface3D")));
    const QVariantMap visibilityMode = fieldByKey(
        nativeFields, QStringLiteral("visibilityMode"));
    QCOMPARE(visibilityMode.value(QStringLiteral("choices")).toStringList(),
             window.nativePanelVisibilityStatus(QStringLiteral("bottom"))
                 .value(QStringLiteral("supportedModes")).toStringList());
    const QVariantMap iconStyle = fieldByKey(
        nativeFields, QStringLiteral("iconStyle"));
    QCOMPARE(iconStyle.value(QStringLiteral("choices")).toStringList(),
             QStringList({QStringLiteral("plain-original"),
                          QStringLiteral("metallic-blue"),
                          QStringLiteral("metallic-red"),
                          QStringLiteral("neon-green"),
                          QStringLiteral("neon-orange"),
                          QStringLiteral("dark-orb")}));
    const QVariantList iconStyleOptions = iconStyle.value(
        QStringLiteral("options")).toList();
    QCOMPARE(iconStyleOptions.size(), 6);
    QCOMPARE(iconStyleOptions.constFirst().toMap()
                 .value(QStringLiteral("label")).toString(),
             QStringLiteral("Plain Original"));
    QCOMPARE(iconStyleOptions.constLast().toMap()
                 .value(QStringLiteral("label")).toString(),
             QStringLiteral("Dark Orb"));

    const QSet<QString> nativeGlobalKeys = fieldKeys(nativeSnapshot.value(
        QStringLiteral("globalFields")).toList());
    QCOMPARE(nativeGlobalKeys.size(), 1);
    QVERIFY(nativeGlobalKeys.contains(QStringLiteral("showTooltips")));

    const QVariantMap nativeValues = nativeSnapshot.value(
        QStringLiteral("panelValues")).toMap();
    for (auto it = nativeValues.cbegin(); it != nativeValues.cend(); ++it)
    {
        const auto *descriptor =
            ArchDock::PanelSettingsSchema::panelDescriptor(it.key());
        QVERIFY2(descriptor, qPrintable(it.key()));
        QCOMPARE(descriptor->access,
                 ArchDock::PanelSettingsFieldAccess::Editor);
    }
    for (const QString &protectedOrInternal : {
             QStringLiteral("id"),
             QStringLiteral("builtIn"),
             QStringLiteral("hostKind"),
             QStringLiteral("screenId"),
             QStringLiteral("nativePanelId"),
             QStringLiteral("nativeOwnershipToken"),
             QStringLiteral("nativeRecoveryState"),
             QStringLiteral("physicsEnabled"),
             QStringLiteral("pathAnchor"),
             QStringLiteral("iconThemeId"),
             QStringLiteral("surface3D")})
    {
        QVERIFY2(!nativeValues.contains(protectedOrInternal),
                 qPrintable(protectedOrInternal));
    }

    const QVariantMap studioSnapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("studio"));
    QVERIFY(studioSnapshot.value(QStringLiteral("success")).toBool());
    const QVariantList studioFields = studioSnapshot.value(
        QStringLiteral("panelFields")).toList();
    // An edge panel's applet
    // lays its row out from the panel's own orientation and padding, so the
    // record's Dock layout, Layout scale and Panel padding reach nothing there
    // and are not offered.
    for (const QString &noEffect : {QStringLiteral("layout"), QStringLiteral("layoutScale"),
                                    QStringLiteral("layoutPadding")})
        QVERIFY2(fieldByKey(studioFields, noEffect).isEmpty(), qPrintable(noEffect));
    const QSet<QString> studioKeys = fieldKeys(studioFields);
    QVERIFY(studioKeys.contains(QStringLiteral("folderLayout")));
    QCOMPARE(fieldByKey(studioFields, QStringLiteral("folderLayout"))
                 .value(QStringLiteral("choices")),
             fieldByKey(nativeFields, QStringLiteral("folderLayout")).value(QStringLiteral("choices")));
    QVERIFY(!studioKeys.contains(QStringLiteral("layoutAngle")));
    QVERIFY(!studioKeys.contains(QStringLiteral("layoutRadius")));
    QVERIFY(!studioKeys.contains(QStringLiteral("pathSides")));
    QVERIFY(!studioKeys.contains(QStringLiteral("surface3D")));
    QCOMPARE(studioSnapshot.value(
                 QStringLiteral("iconStyleProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QCOMPARE(studioSnapshot.value(QStringLiteral("iconStyleDefinition"))
                 .toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("plain-original"));
    QVERIFY(!studioSnapshot.value(QStringLiteral("iconStyles")).toList().isEmpty());
    QVERIFY(!window.iconStyleDefinitions().isEmpty());
}

void PanelWindowCapabilityTest::managedVersionTwoCapabilitiesDriveFallbackAndEditorVisibility()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    const QString panelId = registry->addFreePanel();
    QVERIFY(!panelId.isEmpty());
    registry->setPanelValue(
        panelId, QStringLiteral("layout"), QStringLiteral("ring"));
    QCOMPARE(registry->panelValue(panelId, QStringLiteral("layout")).toString(),
             QStringLiteral("ring"));

    const QString manifestPath = QFINDTESTDATA(
        QStringLiteral("fixtures/theme-v2/valid-baked25d-ring.json"));
    QVERIFY(!manifestPath.isEmpty());
    QVERIFY(registry->importTheme(panelId, QUrl::fromLocalFile(manifestPath)));

    const QVariantMap validSnapshot = window.panelSettingsEditorSnapshot(
        panelId, QStringLiteral("studio"));
    QVERIFY(validSnapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(validSnapshot.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QCOMPARE(validSnapshot.value(QStringLiteral("themeDefinition"))
                 .toMap()
                 .value(QStringLiteral("id"))
                 .toString(),
             QStringLiteral("fixture-baked-ring"));
    const QVariantMap validResolution = validSnapshot.value(
        QStringLiteral("capabilityResolution")).toMap();
    QVERIFY(validResolution.value(QStringLiteral("available")).toBool());
    QCOMPARE(validResolution.value(QStringLiteral("themeId")).toString(),
             QStringLiteral("fixture-baked-ring"));
    const QVariantMap validRenderer = validResolution.value(
        QStringLiteral("renderer")).toMap();
    // The free host presents the installed baked renderer, so this
    // package now resolves to the tier it asked for instead of falling back.
    QCOMPARE(validRenderer.value(QStringLiteral("requestedTier")).toString(),
             QStringLiteral("baked2.5d"));
    QCOMPARE(validRenderer.value(QStringLiteral("effectiveTier")).toString(),
             QStringLiteral("baked2.5d"));
    QVERIFY(!validRenderer.value(QStringLiteral("fallbackApplied")).toBool());
    QCOMPARE(validRenderer.value(QStringLiteral("reasonCode")).toString(),
             QStringLiteral("available"));

    const QVariantList validFields = validSnapshot.value(
        QStringLiteral("panelFields")).toList();
    QCOMPARE(fieldByKey(validFields, QStringLiteral("layout"))
                 .value(QStringLiteral("choices")).toStringList(),
             QStringList({QStringLiteral("ring"), QStringLiteral("polygon")}));
    const QSet<QString> validKeys = fieldKeys(validFields);
    QVERIFY(validKeys.contains(QStringLiteral("layoutAngle")));
    QVERIFY(validKeys.contains(QStringLiteral("layoutRadius")));
    QVERIFY(validKeys.contains(QStringLiteral("pathOrientation")));
    // The procedural surface controls belong to the procedural renderer. This
    // package is drawn by the baked renderer, so offering them would be the
    // kind of non-working control the interface rules forbid. Opacity is not
    // one of them: every renderer applies it to the surface it draws.
    QVERIFY(!validKeys.contains(QStringLiteral("appearance")));
    QVERIFY(!validKeys.contains(QStringLiteral("shape")));
    QVERIFY(validKeys.contains(QStringLiteral("opacity")));
    QVERIFY(validKeys.contains(QStringLiteral("themeFit")));
    QVERIFY(validKeys.contains(QStringLiteral("iconShape")));
    QVERIFY(!validKeys.contains(QStringLiteral("color")));
    QVERIFY(!validKeys.contains(QStringLiteral("layoutRows")));
    QVERIFY(!validKeys.contains(QStringLiteral("pathSides")));

    const QVariantMap validRendererConfiguration =
        window.panelRendererConfiguration(panelId);
    QCOMPARE(validRendererConfiguration.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QVERIFY(validRendererConfiguration.value(
        QStringLiteral("themeProjectionError")).toString().isEmpty());
    const QVariantMap validThemeDefinition = validRendererConfiguration.value(
        QStringLiteral("themeDefinition")).toMap();
    QCOMPARE(validThemeDefinition.value(QStringLiteral("id")).toString(),
             QStringLiteral("fixture-baked-ring"));
    QVERIFY(validThemeDefinition.value(QStringLiteral("valid")).toBool());
    QVERIFY(!validThemeDefinition.value(
        QStringLiteral("assetPaths")).toMap().isEmpty());

    const QUrl managedManifest(registry->panelValue(
        panelId, QStringLiteral("themePackageManifest")).toString());
    QVERIFY(managedManifest.isLocalFile());
    QFile corruptManifest(managedManifest.toLocalFile());
    QVERIFY(corruptManifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(corruptManifest.write(QByteArrayLiteral("not-json")), qint64{8});
    corruptManifest.close();

    const QVariantMap invalidSnapshot = window.panelSettingsEditorSnapshot(
        panelId, QStringLiteral("studio"));
    QVERIFY(invalidSnapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(invalidSnapshot.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("error"));
    QCOMPARE(invalidSnapshot.value(
                 QStringLiteral("themeProjectionError")).toString(),
             QStringLiteral("invalid-json"));
    QVERIFY(invalidSnapshot.value(
        QStringLiteral("themeDefinition")).toMap().isEmpty());
    const QVariantMap invalidResolution = invalidSnapshot.value(
        QStringLiteral("capabilityResolution")).toMap();
    QVERIFY(!invalidResolution.value(QStringLiteral("available")).toBool());
    QCOMPARE(invalidResolution.value(QStringLiteral("reasonCode")).toString(),
             QStringLiteral("invalid-capability-input"));
    QVERIFY(invalidResolution.value(QStringLiteral("renderer"))
                .toMap()
                .value(QStringLiteral("effectiveTier"))
                .toString()
                .isEmpty());
    const QVariantMap invalidRendererConfiguration =
        window.panelRendererConfiguration(panelId);
    QCOMPARE(invalidRendererConfiguration.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("error"));
    QCOMPARE(invalidRendererConfiguration.value(
                 QStringLiteral("themeProjectionError")).toString(),
             QStringLiteral("invalid-json"));
    QVERIFY(invalidRendererConfiguration.value(
        QStringLiteral("themeDefinition")).toMap().isEmpty());

    const QSet<QString> invalidKeys = fieldKeys(invalidSnapshot.value(
        QStringLiteral("panelFields")).toList());
    for (const QString &unsupported : {
             QStringLiteral("layout"),
             QStringLiteral("layoutScale"),
             QStringLiteral("layoutAngle"),
             QStringLiteral("layoutRadius"),
             QStringLiteral("pathOrientation"),
             QStringLiteral("appearance"),
             QStringLiteral("shape"),
             QStringLiteral("color"),
             QStringLiteral("themeFit"),
             QStringLiteral("iconShape"),
             QStringLiteral("iconSize"),
             QStringLiteral("spacing")})
    {
        QVERIFY2(!invalidKeys.contains(unsupported), qPrintable(unsupported));
    }
    // Opacity depends on no theme capability: whatever surface is drawn in
    // place of the broken package still applies it.
    QVERIFY(invalidKeys.contains(QStringLiteral("opacity")));
}

void PanelWindowCapabilityTest::rendererProjectionPreservesConsumedValuesWithoutProtectedState()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    const QVariantMap legacy = window.dockConfiguration(QStringLiteral("bottom"));
    const QVariantMap renderer = window.panelRendererConfiguration(
        QStringLiteral("bottom"));
    QVERIFY(!renderer.isEmpty());

    const QStringList consumedKeys{
        QStringLiteral("acceptDrops"),
        QStringLiteral("animationDuration"),
        QStringLiteral("animationIntensity"),
        QStringLiteral("animationSpeed"),
        QStringLiteral("animationTrigger"),
        QStringLiteral("appearance"),
        QStringLiteral("color"),
        QStringLiteral("iconAnimation"),
        QStringLiteral("iconShape"),
        QStringLiteral("iconSize"),
        QStringLiteral("iconStyle"),
        QStringLiteral("layout"),
        QStringLiteral("layoutAngle"),
        QStringLiteral("layoutPadding"),
        QStringLiteral("layoutRadius"),
        QStringLiteral("layoutRows"),
        QStringLiteral("layoutScale"),
        QStringLiteral("magnification"),
        QStringLiteral("magnificationEnabled"),
        QStringLiteral("opacity"),
        QStringLiteral("pathOrientation"),
        QStringLiteral("pathSides"),
        QStringLiteral("reducedMotion"),
        QStringLiteral("showIndicators"),
        QStringLiteral("showReflections"),
        QStringLiteral("showTooltips"),
        QStringLiteral("spacing"),
        QStringLiteral("themeAsset"),
    };
    for (const QString &key : consumedKeys)
    {
        QVERIFY2(renderer.contains(key), qPrintable(key));
        QCOMPARE(renderer.value(key), legacy.value(key));
    }
    QVERIFY(renderer.contains(QStringLiteral("capabilityResolution")));
    QVERIFY(renderer.contains(QStringLiteral("effectiveRendererTier")));
    // A panel without a theme carries only the small projection of the 3D
    // platform generated for it: an edge panel's straight one along its edge.
    QCOMPARE(renderer.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QVERIFY(renderer.value(
        QStringLiteral("themeProjectionError")).toString().isEmpty());
    QVERIFY(renderer.value(QStringLiteral("themeDefinition")).toMap()
                .value(QStringLiteral("genericScene3D")).toBool());
    QCOMPARE(renderer.value(
                 QStringLiteral("iconStyleProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QVERIFY(renderer.value(
        QStringLiteral("iconStyleProjectionError")).toString().isEmpty());
    const QVariantMap iconStyleDefinition = renderer.value(
        QStringLiteral("iconStyleDefinition")).toMap();
    QCOMPARE(iconStyleDefinition.value(QStringLiteral("id")).toString(),
             QStringLiteral("plain-original"));
    QVERIFY(iconStyleDefinition.value(QStringLiteral("valid")).toBool());

    for (const QString &protectedOrDiagnostic : {
             QStringLiteral("id"),
             QStringLiteral("builtIn"),
             QStringLiteral("hostKind"),
             QStringLiteral("screenId"),
             QStringLiteral("nativePanelId"),
             QStringLiteral("nativeOwnershipToken"),
             QStringLiteral("nativeRecoveryState"),
             QStringLiteral("iconThemeId"),
             QStringLiteral("surface3D"),
             QStringLiteral("themeStatus")})
    {
        QVERIFY2(!renderer.contains(protectedOrDiagnostic),
                 qPrintable(protectedOrDiagnostic));
    }
}

void PanelWindowCapabilityTest::editorDraftResolutionIsReadOnlyAndCannotAuthorizeHiddenState()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("native"));
    QVERIFY(snapshot.value(QStringLiteral("success")).toBool());
    const quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();
    const QVariantMap panelBefore = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    const QVariantMap settingsBefore = settingsSnapshot();

    const QVariantMap resolved = window.resolvePanelSettingsEditorDraft(
        QStringLiteral("bottom"),
        revision,
        {{QStringLiteral("opacity"), 0.42}},
        {},
        QStringLiteral("native"));
    QVERIFY(resolved.value(QStringLiteral("success")).toBool());
    QCOMPARE(resolved.value(QStringLiteral("status")).toString(),
             QStringLiteral("resolved"));
    QCOMPARE(resolved.value(QStringLiteral("consumer")).toString(),
             QStringLiteral("native"));
    QCOMPARE(resolved.value(QStringLiteral("candidateRevision")).toULongLong(),
             revision + 1);
    QVERIFY(!resolved.value(QStringLiteral("panelValues")).toMap().contains(
        QStringLiteral("opacity")));
    QCOMPARE(window.dockConfiguration(QStringLiteral("bottom"))
                 .value(QStringLiteral("panel")).toMap(),
             panelBefore);
    QCOMPARE(settingsSnapshot(), settingsBefore);

    const QVariantMap protectedResult = window.resolvePanelSettingsEditorDraft(
        QStringLiteral("bottom"),
        revision,
        {{QStringLiteral("id"), QStringLiteral("forged")}},
        {},
        QStringLiteral("studio"));
    QVERIFY(!protectedResult.value(QStringLiteral("success")).toBool());
    QCOMPARE(protectedResult.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("protected-panel-field"));

    const QVariantMap hiddenResult = window.resolvePanelSettingsEditorDraft(
        QStringLiteral("bottom"),
        revision,
        {{QStringLiteral("surface3D"),
          QVariantMap{{QStringLiteral("depth"), 12}}}},
        {},
        QStringLiteral("studio"));
    QVERIFY(!hiddenResult.value(QStringLiteral("success")).toBool());
    QCOMPARE(hiddenResult.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("unavailable-panel-field"));

    const QVariantMap unavailableResult = window.resolvePanelSettingsEditorDraft(
        QStringLiteral("bottom"),
        revision,
        {{QStringLiteral("layoutRadius"), 240}},
        {},
        QStringLiteral("studio"));
    QVERIFY(!unavailableResult.value(QStringLiteral("success")).toBool());
    QCOMPARE(unavailableResult.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("unavailable-panel-field"));

    QCOMPARE(window.dockConfiguration(QStringLiteral("bottom"))
                 .value(QStringLiteral("panel")).toMap(),
             panelBefore);
    QCOMPARE(settingsSnapshot(), settingsBefore);
}

void PanelWindowCapabilityTest::builtInThemeCandidateCommitsThroughUnifiedTransaction()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("studio"));
    const quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();
    const QVariantMap theme = registry->themeCandidate(
        QStringLiteral("bottom"),
        QStringLiteral("obsidian-glass"),
        QStringLiteral("complete"));
    QVERIFY(theme.value(QStringLiteral("success")).toBool());
    const QVariantMap values = theme.value(QStringLiteral("values")).toMap();
    QVERIFY(!values.isEmpty());
    QVERIFY(!values.contains(QStringLiteral("id")));
    QVERIFY(!values.contains(QStringLiteral("builtIn")));
    QVERIFY(!values.contains(QStringLiteral("screenId")));
    QVERIFY(!values.contains(QStringLiteral("surface3D")));

    // Studio loads a theme through panelThemeCandidate(),
    // which leaves out values for fields that do not act on the panel. An edge
    // panel's applet draws its own row, so the theme's layout is not set.
    const QVariantMap studioValues = window.panelThemeCandidate(
        QStringLiteral("bottom"), QStringLiteral("obsidian-glass")).value(QStringLiteral("values")).toMap();
    QVERIFY(!studioValues.contains(QStringLiteral("layout")));
    QCOMPARE(studioValues.value(QStringLiteral("completeThemeId")), values.value(QStringLiteral("completeThemeId")));
    const QVariantMap result = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"), revision, studioValues, {});
    QVERIFY2(result.value(QStringLiteral("success")).toBool(),
             qPrintable(QStringLiteral("%1/%2: %3")
                            .arg(result.value(QStringLiteral("status")).toString(),
                                 result.value(QStringLiteral("errorCode")).toString(),
                                 result.value(QStringLiteral("errorMessage")).toString())));
    QCOMPARE(result.value(QStringLiteral("status")).toString(),
             QStringLiteral("succeeded"));
    QCOMPARE(result.value(QStringLiteral("revision")).toULongLong(),
             revision + 1);
    QVERIFY(!result.contains(QStringLiteral("panelValues")));

    const QVariantMap persisted = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    QCOMPARE(persisted.value(QStringLiteral("completeThemeId")).toString(),
             QStringLiteral("obsidian-glass"));
    QCOMPARE(persisted.value(QStringLiteral("appearance")).toString(),
             QStringLiteral("glass"));
    QCOMPARE(persisted.value(QStringLiteral("opacity")).toReal(), 0.88);
    QCOMPARE(persisted.value(QStringLiteral("settingsRevision")).toULongLong(),
             revision + 1);
}

void PanelWindowCapabilityTest::builtInChassisCandidateProjectsIntoStudioAndRenderer()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("studio"));
    QVERIFY(snapshot.value(QStringLiteral("success")).toBool());
    const quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();
    const QVariantList themes = snapshot.value(QStringLiteral("themes")).toList();
    QCOMPARE(themes.size(), 16);
    const auto meshTheme = std::find_if(themes.cbegin(), themes.cend(), [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() == QStringLiteral("mesh-platform-cyan");
    });
    QVERIFY(meshTheme != themes.cend());
    QVERIFY(meshTheme->toMap().value(QStringLiteral("valid")).toBool());
    QVERIFY(!meshTheme->toMap().value(QStringLiteral("available")).toBool());
    int chassisThemeCount = 0;
    for (const QVariant &value : themes)
    {
        const QVariantMap theme = value.toMap();
        if (theme.value(QStringLiteral("category")).toString() !=
            QStringLiteral("chassis"))
        {
            continue;
        }
        ++chassisThemeCount;
        QVERIFY(theme.value(QStringLiteral("available")).toBool());
        QCOMPARE(theme.value(
                     QStringLiteral("themeProjectionStatus")).toString(),
                 QStringLiteral("ready"));
        QVERIFY(theme.value(QStringLiteral("valid")).toBool());
        QVERIFY(!theme.value(
            QStringLiteral("assetPaths")).toMap().isEmpty());
        QCOMPARE(theme.value(QStringLiteral("previewConfiguration"))
                     .toMap()
                     .value(QStringLiteral("seed"))
                     .toString(),
                 QStringLiteral("chassis-family-v1"));
    }
    QCOMPARE(chassisThemeCount, 3);

    const QVariantMap theme = registry->themeCandidate(
        QStringLiteral("bottom"),
        QStringLiteral("sci-fi-chassis-red"),
        QStringLiteral("complete"));
    QVERIFY(theme.value(QStringLiteral("success")).toBool());
    const QVariantMap values = theme.value(QStringLiteral("values")).toMap();
    QCOMPARE(values.value(QStringLiteral("rendererTier")).toString(),
             QStringLiteral("skinned2d"));
    QCOMPARE(values.value(QStringLiteral("layout")).toString(),
             QStringLiteral("horizontal"));

    // Studio loads a theme through panelThemeCandidate(),
    // which leaves out values for fields that do not act on the panel. An edge
    // panel's applet draws its own row, so the theme's layout is not set.
    const QVariantMap studioValues = window.panelThemeCandidate(
        QStringLiteral("bottom"), QStringLiteral("sci-fi-chassis-red")).value(QStringLiteral("values")).toMap();
    QVERIFY(!studioValues.contains(QStringLiteral("layout")));
    QCOMPARE(studioValues.value(QStringLiteral("rendererTier")).toString(), QStringLiteral("skinned2d"));
    const QString layoutBefore = window.panelRendererConfiguration(QStringLiteral("bottom"))
        .value(QStringLiteral("layout")).toString();
    const QVariantMap result = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"), revision, studioValues, {});
    QVERIFY2(result.value(QStringLiteral("success")).toBool(),
             qPrintable(QStringLiteral("%1/%2: %3")
                            .arg(result.value(QStringLiteral("status")).toString(),
                                 result.value(QStringLiteral("errorCode")).toString(),
                                 result.value(QStringLiteral("errorMessage")).toString())));
    QCOMPARE(result.value(QStringLiteral("status")).toString(),
             QStringLiteral("succeeded"));

    const QVariantMap renderer = window.panelRendererConfiguration(
        QStringLiteral("bottom"));
    QCOMPARE(renderer.value(QStringLiteral("effectiveRendererTier")).toString(),
             QStringLiteral("skinned2d"));
    QCOMPARE(renderer.value(
                 QStringLiteral("themeProjectionStatus")).toString(),
             QStringLiteral("ready"));
    QCOMPARE(renderer.value(QStringLiteral("themeDefinition"))
                 .toMap()
                 .value(QStringLiteral("id"))
                 .toString(),
             QStringLiteral("sci-fi-chassis-red"));
    // The theme leaves the Dock layout, which an edge panel does not offer,
    // as it was. The applet draws the row along the bottom edge, the
    // horizontal layout this theme is made for: plasma-dock-widget sets an
    // edge panel's layout from its form factor.
    QCOMPARE(renderer.value(QStringLiteral("layout")).toString(), layoutBefore);
}

void PanelWindowCapabilityTest::builtInEnergyCandidateProjectsGlowAndTheme()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("studio"));
    QVERIFY(snapshot.value(QStringLiteral("success")).toBool());
    const quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();

    const QVariantMap expectedTints{
        {QStringLiteral("energy-frame-cyan"), QStringLiteral("#44ddea")},
        {QStringLiteral("energy-frame-green"), QStringLiteral("#4ee68a")},
        {QStringLiteral("energy-frame-orange"), QStringLiteral("#ff873c")},
        {QStringLiteral("energy-frame-purple"), QStringLiteral("#b96cff")},
    };
    QVariantMap projectedThemes;
    for (const QVariant &value : snapshot.value(QStringLiteral("themes")).toList())
    {
        const QVariantMap candidate = value.toMap();
        const QString candidateId = candidate.value(QStringLiteral("id")).toString();
        if (expectedTints.contains(candidateId))
        {
            projectedThemes.insert(candidateId, candidate);
        }
    }
    QCOMPARE(projectedThemes.size(), expectedTints.size());

    QVariantMap cyanValues;
    for (auto iterator = expectedTints.constBegin();
         iterator != expectedTints.constEnd(); ++iterator)
    {
        const QString themeId = iterator.key();
        const QVariantMap projectedTheme = projectedThemes.value(themeId).toMap();
        QVERIFY2(!projectedTheme.isEmpty(), qPrintable(themeId));
        QVERIFY2(projectedTheme.value(QStringLiteral("available")).toBool(),
                 qPrintable(themeId));
        QCOMPARE(projectedTheme.value(
                     QStringLiteral("themeProjectionStatus")).toString(),
                 QStringLiteral("ready"));
        QVERIFY2(projectedTheme.value(QStringLiteral("valid")).toBool(),
                 qPrintable(themeId));
        QVERIFY(projectedTheme.value(QStringLiteral("capabilities"))
                    .toMap()
                    .value(QStringLiteral("features"))
                    .toList()
                    .contains(QStringLiteral("dynamic-glow")));

        const QVariantMap theme = registry->themeCandidate(
            QStringLiteral("bottom"), themeId, QStringLiteral("complete"));
        QVERIFY2(theme.value(QStringLiteral("success")).toBool(),
                 qPrintable(themeId));
        const QVariantMap values = theme.value(QStringLiteral("values")).toMap();
        QCOMPARE(values.value(QStringLiteral("rendererTier")).toString(),
                 QStringLiteral("skinned2d"));
        QCOMPARE(values.value(QStringLiteral("color")).toString(),
                 iterator.value().toString());
        QCOMPARE(values.value(QStringLiteral("glowIntensity")).toReal(), 1.15);
        if (themeId == QStringLiteral("energy-frame-cyan"))
        {
            cyanValues = values;
        }
    }
    QVERIFY(!cyanValues.isEmpty());

    // Studio loads a theme through panelThemeCandidate(),
    // which leaves out values for fields that do not act on the panel. An edge
    // panel's applet draws its own row, so the theme's layout is not set.
    const QVariantMap studioValues = window.panelThemeCandidate(
        QStringLiteral("bottom"), QStringLiteral("energy-frame-cyan")).value(QStringLiteral("values")).toMap();
    QVERIFY(!studioValues.contains(QStringLiteral("layout")));
    QCOMPARE(studioValues.value(QStringLiteral("glowIntensity")), cyanValues.value(QStringLiteral("glowIntensity")));
    const QVariantMap result = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"), revision, studioValues, {});
    QVERIFY2(result.value(QStringLiteral("success")).toBool(),
             qPrintable(result.value(QStringLiteral("errorMessage")).toString()));

    const QVariantMap renderer = window.panelRendererConfiguration(
        QStringLiteral("bottom"));
    QCOMPARE(renderer.value(QStringLiteral("effectiveRendererTier")).toString(),
             QStringLiteral("skinned2d"));
    QCOMPARE(renderer.value(QStringLiteral("color")).toString(),
             QStringLiteral("#44ddea"));
    QCOMPARE(renderer.value(QStringLiteral("glowIntensity")).toReal(), 1.15);
    const QVariantMap runtimeTheme = renderer.value(
        QStringLiteral("themeDefinition")).toMap();
    QCOMPARE(runtimeTheme.value(QStringLiteral("id")).toString(),
             QStringLiteral("energy-frame-cyan"));
    QVERIFY(runtimeTheme.value(QStringLiteral("capabilities"))
                .toMap()
                .value(QStringLiteral("features"))
                .toList()
                .contains(QStringLiteral("dynamic-glow")));
}

void PanelWindowCapabilityTest::screenIdentityIsDerivedServerSideAndCannotBeForged()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    QVERIFY(QGuiApplication::primaryScreen());
    const QString expectedScreenId = ArchDock::persistentScreenId(
        QGuiApplication::primaryScreen());
    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(
        QStringLiteral("bottom"), QStringLiteral("studio"));
    const quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();

    const QVariantMap applied = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"),
        revision,
        {{QStringLiteral("screen"), 0}},
        {});
    QVERIFY(applied.value(QStringLiteral("success")).toBool());
    QCOMPARE(applied.value(QStringLiteral("status")).toString(),
             QStringLiteral("succeeded"));
    const quint64 appliedRevision = applied.value(
        QStringLiteral("revision")).toULongLong();
    QCOMPARE(appliedRevision, revision + 1);
    const QVariantMap persisted = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    QCOMPARE(persisted.value(QStringLiteral("screen")).toInt(), 0);
    QCOMPARE(persisted.value(QStringLiteral("screenId")).toString(),
             expectedScreenId);

    const QVariantMap forged = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"),
        appliedRevision,
        {{QStringLiteral("screenId"), QStringLiteral("forged-client-id")}},
        {});
    QVERIFY(!forged.value(QStringLiteral("success")).toBool());
    QCOMPARE(forged.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("protected-panel-field"));
    const QVariantMap afterForgery = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    QCOMPARE(afterForgery.value(QStringLiteral("settingsRevision")).toULongLong(),
             appliedRevision);
    QCOMPARE(afterForgery.value(QStringLiteral("screenId")).toString(),
             expectedScreenId);
}

void PanelWindowCapabilityTest::compatibilityConfigurationSurfaceRemainsExactlyBounded()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    const QVariantMap before = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    const quint64 revisionBefore = before.value(
        QStringLiteral("settingsRevision")).toULongLong();

    QVERIFY(window.setDockConfiguration(
        QStringLiteral("bottom"), QStringLiteral("opacity"), 0.43));
    const QVariantMap applied = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    QCOMPARE(applied.value(QStringLiteral("opacity")).toReal(), 0.43);
    QCOMPARE(applied.value(QStringLiteral("settingsRevision")).toULongLong(),
             revisionBefore + 1);

    QVERIFY(!window.setDockConfiguration(
        QStringLiteral("bottom"), QStringLiteral("layout"),
        QStringLiteral("horizontal")));
    QVERIFY(!window.setDockConfiguration(
        QStringLiteral("bottom"), QStringLiteral("physicsEnabled"), true));
    const QVariantMap rejected = window.dockConfiguration(
        QStringLiteral("bottom")).value(QStringLiteral("panel")).toMap();
    QCOMPARE(rejected.value(QStringLiteral("layout")).toString(),
             applied.value(QStringLiteral("layout")).toString());
    QCOMPARE(rejected.value(QStringLiteral("settingsRevision")).toULongLong(),
             revisionBefore + 1);
}

void PanelWindowCapabilityTest::rejectedCapabilityTransactionStopsBeforePersistenceAndHosts()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    const QVariantMap configurationBefore = window.dockConfiguration(
        QStringLiteral("bottom"));
    const QVariantMap panelBefore = configurationBefore.value(
        QStringLiteral("panel")).toMap();
    const quint64 revisionBefore = panelBefore.value(
        QStringLiteral("settingsRevision")).toULongLong();
    const QVariantMap settingsBefore = settingsSnapshot();

    const QVariantMap outcome = window.applyPanelSettingsTransaction(
        QStringLiteral("bottom"),
        revisionBefore,
        {{QStringLiteral("layout"), QStringLiteral("ring")}},
        {});

    QCOMPARE(outcome.value(QStringLiteral("status")).toString(),
             QStringLiteral("validation-failed"));
    QCOMPARE(outcome.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("capability-unavailable"));
    QCOMPARE(outcome.value(QStringLiteral("revision")).toULongLong(),
             revisionBefore);
    QCOMPARE(outcome.value(QStringLiteral("hostResults")).toList().size(), 0);
    const QVariantMap resolution = outcome.value(
        QStringLiteral("capabilityResolution")).toMap();
    QVERIFY(!resolution.value(QStringLiteral("available")).toBool());
    QCOMPARE(resolution.value(QStringLiteral("reasonCode")).toString(),
             QStringLiteral("host-layout-unsupported"));

    const QVariantMap configurationAfter = window.dockConfiguration(
        QStringLiteral("bottom"));
    QCOMPARE(configurationAfter.value(QStringLiteral("panel")).toMap(), panelBefore);
    QCOMPARE(configurationAfter.value(QStringLiteral("settingsRevision")).toULongLong(),
             revisionBefore);
    QCOMPARE(settingsSnapshot(), settingsBefore);
}

void PanelWindowCapabilityTest::nativePanelObservationsRequireUniqueFrame()
{
    WindowModel model;
    WindowWatcher watcher(model);
    QSignalSpy changed(&watcher, &WindowWatcher::nativePanelsChanged);
    const QRectF bounds(288, 628, 720, 92);
    const auto update = [&](const QString &id, int x, bool hidden) {
        watcher.windowUpdated(id, {}, QStringLiteral("plasmashell"), {}, {}, false, false,
            QString::fromUtf8(QJsonDocument::fromVariant(
                QVariantMap{{"dock", true}, {"hidden", hidden}, {"x", x}, {"y", 628},
                            {"width", 720}, {"height", 92}}).toJson(QJsonDocument::Compact)));
    };
    update("native-1", 280, false);
    QVERIFY(watcher.nativePanelState(bounds).value("available").toBool());
    QVERIFY(!watcher.nativePanelState(bounds).value("hidden").toBool());
    // Where KWin shows it, not where it was asked for.
    QCOMPARE(watcher.nativePanelState(bounds).value("x").toReal(), 280.0);
    QCOMPARE(watcher.nativePanelState(bounds).value("y").toReal(), 628.0);
    for (int i = 0; i < 10; ++i) update("native-1", 280, false);
    QCOMPARE(changed.count(), 1);
    update("native-1", 280, true);
    QCOMPARE(changed.count(), 2);
    QVERIFY(watcher.nativePanelState(bounds).value("hidden").toBool());
    update("native-2", 288, false);
    QVERIFY(!watcher.nativePanelState(bounds).value("available").toBool());
    watcher.windowRemoved("native-2");
    QVERIFY(watcher.nativePanelState(bounds).value("hidden").toBool());
    update("native-1", 2000, false);
    QVERIFY(!watcher.nativePanelState(bounds).value("available").toBool());
    watcher.windowRemoved("native-1");
    QVERIFY(!watcher.nativePanelState(QRectF(2000, 628, 720, 92)).value("available").toBool());
    QVERIFY(!watcher.nativePanelState({}).value("available").toBool());
}

void PanelWindowCapabilityTest::windowsOffTheTaskListStillCoverBars()
{
    WindowModel model;
    WindowWatcher watcher(model);
    QSignalSpy untracked(&watcher, &WindowWatcher::untrackedWindowsChanged);
    const auto state = [](int x, bool onCurrentDesktop) {
        return QString::fromUtf8(QJsonDocument::fromVariant(
            QVariantMap{{"x", x}, {"y", 600}, {"width", 400}, {"height", 300},
                        {"onCurrentDesktop", onCurrentDesktop}}).toJson(QJsonDocument::Compact));
    };
    // An application's window is on the task list; Panel Studio's and
    // Spectacle's are not, yet are kept as windows that may cover a bar; a
    // bar's own window is neither.
    watcher.windowAdded("app", "org.kde.dolphin", "org.kde.dolphin", "dolphin", "Files", true, false, state(0, true));
    watcher.windowAdded("studio", {}, "arch-dock", "arch-dock", "Arch Dock Panel Studio", false, false, state(100, true));
    watcher.windowAdded("shot", {}, "org.kde.spectacle", "spectacle", "Spectacle", false, false, state(200, true));
    watcher.windowAdded("bar", {}, "arch-dock-bars", "arch-dock-bars", {}, false, false, state(300, true));
    QCOMPARE(model.windows().size(), 1);
    QCOMPARE(model.windows().first().internalId, QStringLiteral("app"));
    QCOMPARE(watcher.untrackedWindows().size(), 2);
    QCOMPARE(untracked.count(), 2);

    // Panel Studio moved: its place follows, the task list is untouched.
    watcher.windowUpdated("studio", {}, "arch-dock", "arch-dock", "Arch Dock Panel Studio", true, false, state(500, true));
    QCOMPARE(untracked.count(), 3);
    const QList<WindowItem> kept = watcher.untrackedWindows();
    const auto studio = std::find_if(kept.cbegin(), kept.cend(),
                                     [](const WindowItem &item) { return item.internalId == QStringLiteral("studio"); });
    QVERIFY(studio != kept.cend());
    QCOMPARE(studio->frameGeometry.x(), 500);
    QCOMPARE(model.windows().size(), 1);

    // A window moved to another virtual desktop says so.
    QSignalSpy changedRoles(&model, &QAbstractItemModel::dataChanged);
    watcher.windowUpdated("app", "org.kde.dolphin", "org.kde.dolphin", "dolphin", "Files", true, false, state(0, false));
    QVERIFY(!model.windows().first().onCurrentDesktop);
    QCOMPARE(changedRoles.count(), 1);
    QVERIFY(changedRoles.first().at(2).value<QList<int>>().contains(WindowModel::OnCurrentDesktopRole));

    watcher.windowRemoved("studio");
    watcher.windowRemoved("shot");
    QVERIFY(watcher.untrackedWindows().isEmpty());
}

void PanelWindowCapabilityTest::windowsCoverPanels()
{
    WindowModel model;
    WindowWatcher watcher(model);
    const auto state = [](const QRect &frame, const QVariantMap &extra = {}) {
        QVariantMap value{{"x", frame.x()}, {"y", frame.y()}, {"width", frame.width()},
                          {"height", frame.height()}, {"onCurrentDesktop", true}};
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            value.insert(it.key(), it.value());
        return QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact));
    };
    const auto update = [&](const QString &id, const QRect &frame, const QVariantMap &extra = {},
                            bool minimized = false, const QString &caption = QStringLiteral("Shell")) {
        watcher.windowUpdated(id, "org.kde.konsole", "org.kde.konsole", "konsole", caption, false, minimized,
                              state(frame, extra));
    };
    // A free panel drawn across parts of pixels.
    const QRectF panel(400.5, 300.25, 300, 200);
    QVERIFY(!windowsCoverArea(model.windows(), panel, true));

    // A window holding all of a free panel hides it; a panel drawn above
    // windows (an edge panel, a bar) only a full-screen one hides.
    const QRect maximised(0, 0, 1920, 1040);
    watcher.windowAdded("big", "org.kde.konsole", "org.kde.konsole", "konsole", "Shell", true, false,
                        state(maximised, {{"maximized", true}}));
    QVERIFY(windowsCoverArea(model.windows(), panel, true));
    QVERIFY(!windowsCoverArea(model.windows(), panel, false));
    const size_t covering = windowCoverSignature(model.windows());

    // Its caption changing, or its being active, covers nothing more.
    update("big", maximised, {{"maximized", true}}, false, QStringLiteral("Shell - busy"));
    QCOMPARE(windowCoverSignature(model.windows()), covering);

    // Minimised, hidden, on another virtual desktop, or drawn see-through
    // by KWin, it hides nothing.
    const QList<QPair<bool, QVariantMap>> outOfSight{
        {true, {}}, {false, {{"hidden", true}}},
        {false, {{"onCurrentDesktop", false}}}, {false, {{"opacity", 0.8}}}};
    for (const auto &[minimized, extra] : outOfSight)
    {
        update("big", maximised, extra, minimized);
        QVERIFY2(!windowsCoverArea(model.windows(), panel, true),
                 QJsonDocument::fromVariant(extra).toJson(QJsonDocument::Compact).constData());
        QVERIFY(windowCoverSignature(model.windows()) != covering);
    }

    // Partly over it a window hides nothing; two side by side hide it
    // together.
    update("big", QRect(0, 0, 550, 1040));
    QVERIFY(!windowsCoverArea(model.windows(), panel, true));
    watcher.windowAdded("right", "org.kde.dolphin", "org.kde.dolphin", "dolphin", "Files", false, false,
                        state(QRect(550, 0, 1370, 1040)));
    QVERIFY(windowsCoverArea(model.windows(), panel, true));

    // A free panel reaching under Plasma's own taskbar: the windows end at
    // the taskbar, which hides the rest of it from above the desktop.
    const QRectF nearTaskbar(400, 1000, 300, 60);
    QVERIFY(!windowsCoverArea(model.windows(), nearTaskbar, true));
    QVERIFY(windowsCoverArea(model.windows(), nearTaskbar, true, {QRect(0, 1040, 1920, 40)}));
    // Above windows, an edge panel is not hidden by Plasma's panels.
    QVERIFY(!windowsCoverArea(model.windows(), nearTaskbar, false, {QRect(0, 1040, 1920, 40)}));

    // Full screen and active, a window hides an edge panel too: KWin draws
    // it above the panels.
    const QRectF bottomPanel(0, 1032, 1920, 48);
    QVERIFY(!windowsCoverArea(model.windows(), bottomPanel, false));
    const auto fullScreen = [&](bool active) {
        watcher.windowUpdated("right", "org.kde.dolphin", "org.kde.dolphin", "dolphin", "Files", active, false,
                              state(QRect(0, 0, 1920, 1080), {{"fullScreen", true}}));
    };
    fullScreen(true);
    QVERIFY(windowsCoverArea(model.windows(), bottomPanel, false));
    const size_t lifted = windowCoverSignature(model.windows());
    // Another window on its screen made active: KWin lets the full-screen
    // one drop below the panels, which show again.
    fullScreen(false);
    watcher.windowUpdated("big", "org.kde.konsole", "org.kde.konsole", "konsole", "Shell", true, false,
                          state(QRect(0, 0, 550, 1040)));
    QVERIFY(!windowsCoverArea(model.windows(), bottomPanel, false));
    QVERIFY(windowCoverSignature(model.windows()) != lifted);
    // The active window on another screen: the full-screen one stays above.
    watcher.windowUpdated("big", "org.kde.konsole", "org.kde.konsole", "konsole", "Shell", true, false,
                          state(QRect(1920, 0, 800, 600)));
    QVERIFY(windowsCoverArea(model.windows(), bottomPanel, false));

    // Less than a whole pixel is never taken for covered.
    QVERIFY(!windowsCoverArea(model.windows(), QRectF(10.5, 10.5, 1.2, 1.2), true));
    QVERIFY(!windowsCoverArea(model.windows(), QRectF(), true));
}

// Show Desktop, which KWin tells over D-Bus (its scripts do not see it),
// puts every window out of sight: no panel is covered while it is on, and
// panels are told to ask again when it comes and goes.
void PanelWindowCapabilityTest::showDesktopUncoversPanels()
{
    // A live KWin would answer the backend's own question about Show Desktop.
    if (!qEnvironmentVariableIsEmpty("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
        QSKIP("KWin must not answer here");
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *model = window.findChild<WindowModel *>();
    QVERIFY(model);
    WindowItem big;
    big.internalId = QStringLiteral("big");
    big.frameGeometry = QRect(0, 0, 1920, 1080);
    model->addWindow(big);
    const QVariantMap area{{"x", 0}, {"y", 0}, {"width", 100}, {"height", 100}};
    QVERIFY(window.panelAreaCovered(area, true));
    // The window's own first check.
    QTRY_VERIFY(window.coverRevision() > 0);
    const auto before = window.coverRevision();
    QVERIFY(QMetaObject::invokeMethod(&window, "kwinShowingDesktopChanged", Q_ARG(bool, true)));
    QVERIFY(!window.panelAreaCovered(area, true));
    QTRY_VERIFY(window.coverRevision() > before);
    const auto shown = window.coverRevision();
    QVERIFY(QMetaObject::invokeMethod(&window, "kwinShowingDesktopChanged", Q_ARG(bool, false)));
    QVERIFY(window.panelAreaCovered(area, true));
    QTRY_VERIFY(window.coverRevision() > shown);
}

void PanelWindowCapabilityTest::contentProvidersUseTransactionsAndVisibility()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *status = qobject_cast<SystemStatus *>(engine.rootContext()
        ->contextProperty(QStringLiteral("systemStatus")).value<QObject *>());
    QVERIFY(registry && status);
    for (const auto &id : registry->panelIds()) {
        registry->updatePanel(id, {{"visible", false}});
        QVERIFY(!registry->panelValue(id, QStringLiteral("visible")).toBool());
    }
    QTRY_VERIFY(status->availableSources().contains(QStringLiteral("status:cpu")));
    const auto panelId = registry->addFreePanel();
    auto panel = *registry->panelDefinition(panelId);
    panel.segments.first().source = QStringLiteral("status");
    panel.segments.first().entryIds = {QStringLiteral("status:cpu"), QStringLiteral("status:memory")};
    // Launch feedback is offered for content that launches applications
    //, so this panel holds launcher content.
    const auto applied = window.applyPanelSettingsTransaction(panelId, panel.settingsRevision,
        {{"type", "launcher"}, {"layout", "horizontal"},
         {"segments", QVariantList{panel.segments.first().toVariantMap()}},
         {"showTemporaryStatus", false}});
    QVERIFY2(applied.value("success").toBool(), qPrintable(applied.value("errorMessage").toString()));
    const auto rows = window.dockEntriesForPanel(panelId, "launcher");
    QCOMPARE(rows.size(), 2);
    for (const auto &value : rows) {
        const auto entry = value.toMap();
        QVERIFY(entry.value("isStatus").toBool());
        QVERIFY(entry.value("statusAvailable").toBool());
        QVERIFY(!window.activateDockEntry(entry.value("appId").toString()));
        QVERIFY(!window.launchDockEntry(panelId, entry.value("appId").toString(), {}));
    }
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panelId)->segments, registry->panelDefinition(panelId)->segments);
    QVERIFY(!reloaded.panelDefinition(panelId)->content.showTemporaryStatus);
    registry->updatePanel(panelId, {{"visible", true}});
    QVERIFY(registry->panelValue(panelId, QStringLiteral("visible")).toBool());
    const auto before = status->sampleCount();
    QVERIFY(window.reportPanelPresentationState(panelId,
        {{"surfaceState", "open"}, {"hostPhase", "revealed"}}));
    QTRY_VERIFY(status->sampleCount() > before);
    QVERIFY(window.reportPanelPresentationState(panelId,
        {{"surfaceState", "collapsed"}, {"hostPhase", "concealed"}}));
    QTest::qWait(150);
    const auto concealed = status->sampleCount();
    const auto revision = window.contentRevision();
    QTest::qWait(2150);
    QCOMPARE(status->sampleCount(), concealed);
    QCOMPARE(window.contentRevision(), revision);
    QVERIFY(window.reportPanelPresentationState(panelId,
        {{"surfaceState", "open"}, {"hostPhase", "revealed"}}));
    QTRY_VERIFY(status->sampleCount() > concealed);
}

// Panel Studio showing status readings has them sampled, without making
// every panel read its entries again: only a panel showing the status makes
// a reading news to the panels.
void PanelWindowCapabilityTest::studioStatusSamplesWithoutWakingPanels()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *status = qobject_cast<SystemStatus *>(engine.rootContext()
        ->contextProperty(QStringLiteral("systemStatus")).value<QObject *>());
    QVERIFY(registry && status);
    for (const auto &id : registry->panelIds())
        registry->updatePanel(id, {{"visible", false}});
    // A panel shown that does not show the status: nothing is sampled.
    const auto panelId = registry->addFreePanel();
    registry->updatePanel(panelId, {{"visible", true}});
    QVERIFY(window.reportPanelPresentationState(panelId,
        {{"surfaceState", "open"}, {"hostPhase", "revealed"}}));
    QTRY_VERIFY(status->sampleCount() >= 2);
    QTest::qWait(300);
    const auto idle = status->sampleCount();
    QTest::qWait(2150);
    QCOMPARE(status->sampleCount(), idle);

    // The Studio shows readings: sampled, the panels not woken.
    const auto overlays = window.overlayRevision();
    window.setStudioStatusShown(true);
    QTRY_VERIFY(status->sampleCount() > idle);
    const auto revision = window.contentRevision();
    const auto sampled = status->sampleCount();
    QTRY_VERIFY_WITH_TIMEOUT(status->sampleCount() > sampled, 3000);
    QCOMPARE(window.contentRevision(), revision);
    QCOMPARE(window.overlayRevision(), overlays);

    // Shown no more: sampling stops.
    window.setStudioStatusShown(false);
    QTest::qWait(150);
    const auto stopped = status->sampleCount();
    QTest::qWait(2150);
    QCOMPARE(status->sampleCount(), stopped);
}

void PanelWindowCapabilityTest::segmentsUseRevisionedTransactionsAndHostAuthority()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panelId = registry->addFreePanel();
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString url = QUrl::fromLocalFile(folder.path()).toString();
    QVERIFY(window.addPanelEntries(panelId, {url}));
    const QString entryId = ArchDock::PanelContent::urlEntryId(url);
    auto base = *registry->panelDefinition(panelId);
    ArchDock::PanelSegmentDefinition custom;
    custom.id = QStringLiteral("files");
    custom.source = QStringLiteral("custom");
    custom.order = 1;
    custom.entryIds = {entryId};
    custom.background = QStringLiteral("solid");
    custom.padding = 12;
    const QVariantList segments{base.segments.first().toVariantMap(), custom.toVariantMap()};
    const auto applied = window.applyPanelSettingsTransaction(panelId, base.settingsRevision,
        {{QStringLiteral("layout"), QStringLiteral("horizontal")},
         {QStringLiteral("type"), QStringLiteral("launcher")},
         {QStringLiteral("segments"), segments}});
    QVERIFY2(applied.value("success").toBool(), qPrintable(QString::fromUtf8(canonicalBytes(applied))));
    QCOMPARE(registry->panelDefinition(panelId)->settingsRevision, base.settingsRevision + 1);
    QCOMPARE(registry->panelDefinition(panelId)->segments.size(), 2);
    QCOMPARE(window.dockEntriesForPanel(panelId, QStringLiteral("launcher")).first()
        .toMap().value("segmentId").toString(), QStringLiteral("files"));
    const auto persisted = registry->panelDefinition(panelId)->toPersistedMap();
    const auto stale = window.applyPanelSettingsTransaction(panelId, base.settingsRevision,
        {{QStringLiteral("segments"), segments}});
    QCOMPARE(stale.value("errorCode").toString(), QStringLiteral("stale-revision"));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), persisted);
    const auto revision = registry->panelDefinition(panelId)->settingsRevision;
    for (const auto &bad : {
        QVariantMap{{"entryIds", QStringList{QStringLiteral("foreign-entry")}}},
        QVariantMap{{"source", QStringLiteral("status")}, {"entryIds", QStringList{QStringLiteral("status:unknown")}}},
        QVariantMap{{"motionProfile", QStringLiteral("missing-profile")}}})
    {
        auto invalid = custom.toVariantMap();
        for (auto it = bad.cbegin(); it != bad.cend(); ++it)
            invalid.insert(it.key(), it.value());
        const auto rejected = window.applyPanelSettingsTransaction(panelId, revision,
            {{QStringLiteral("segments"), QVariantList{base.segments.first().toVariantMap(), invalid}}});
        QVERIFY(!rejected.value("success").toBool());
        QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), persisted);
    }
    const auto radial = window.applyPanelSettingsTransaction(panelId, revision,
        {{QStringLiteral("layout"), QStringLiteral("ring")}});
    QCOMPARE(radial.value("errorCode").toString(), QStringLiteral("unavailable-segment-feature"));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), persisted);
    auto first = base.segments.first();
    first.order = 1;
    custom.order = 0;
    QVERIFY(window.applyPanelSettingsTransaction(panelId, revision,
        {{QStringLiteral("segments"), QVariantList{first.toVariantMap(), custom.toVariantMap()}}})
        .value("success").toBool());
    QCOMPARE(registry->panelDefinition(panelId)->segments.first().id, QStringLiteral("files"));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panelId)->segments, registry->panelDefinition(panelId)->segments);
    const auto native = window.panelSettingsEditorSnapshot(QStringLiteral("bottom"), QStringLiteral("studio"));
    const auto descriptor = fieldByKey(native.value("panelFields").toList(), QStringLiteral("segments"));
    QVERIFY(descriptor.value("segmentCapabilities").toMap().value("available").toBool());
    QCOMPARE(descriptor.value("segmentCapabilities").toMap().value("sources").toStringList().contains(QStringLiteral("status")),
        !window.contentRuntimeSnapshot(QStringLiteral("bottom")).value("availableSources").toStringList().isEmpty());
    first.order = 0;
    QVERIFY(window.applyPanelSettingsTransaction(panelId, revision + 1,
        {{QStringLiteral("segments"), QVariantList{first.toVariantMap()}}}).value("success").toBool());
    QCOMPARE(window.dockEntriesForPanel(panelId, QStringLiteral("launcher")).first()
        .toMap().value("segmentId").toString(), QStringLiteral("main"));
    if (qEnvironmentVariableIsEmpty("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
        return;
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {QStringLiteral("selectedPanelId"), panelId}, {QStringLiteral("mainTabIndex"), 1},
        {QStringLiteral("subTabIndex"), 5}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));
    const auto candidate = [&]() {
        return popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
    };
    const auto action = [&](const QString &name, int index = 0) {
        return QMetaObject::invokeMethod(popup.get(), "performStudioAction",
            Q_ARG(QVariant, name), Q_ARG(QVariant, (QVariantMap{{QStringLiteral("segmentIndex"), index}})));
    };
    const auto beforeStudio = registry->panelDefinition(panelId)->toPersistedMap();
    QVERIFY(action(QStringLiteral("segment-add")));
    QTRY_COMPARE(candidate().value("segments").toList().size(), 2);
    QVERIFY(popup->property("studioError").toString().isEmpty());
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), beforeStudio);
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"segmentIndex", 1}, {"entryId", entryId}})), Q_ARG(QVariant, true)));
    QTRY_COMPARE(candidate().value("segmentEntries").toList().first().toMap()
        .value("segmentId").toString(), QStringLiteral("segment-1"));
    QVERIFY(action(QStringLiteral("segment-up"), 1));
    QCOMPARE(candidate().value("segments").toList().first().toMap().value("id").toString(),
        QStringLiteral("segment-1"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
    QCOMPARE(registry->panelDefinition(panelId)->toPersistedMap(), beforeStudio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    QTRY_COMPARE(candidate().value("segments").toList().size(), 1);
    QVERIFY(action(QStringLiteral("segment-add")));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
    QTRY_COMPARE(registry->panelDefinition(panelId)->segments.size(), 2);
    QVERIFY(!popup->property("hasPendingChanges").toBool());
    QVERIFY(action(QStringLiteral("segment-remove"), 1));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
    QTRY_COMPARE(registry->panelDefinition(panelId)->segments.size(), 1);
    studio->close();
    qInfo() << "Private Studio segment draft, preview ownership, reorder, Cancel, Apply and removal passed";
}

void PanelWindowCapabilityTest::iconOverridesCommitResolveAndResetOneEntryOnly()
{
    QTemporaryDir desktopEntries;
    QVERIFY(desktopEntries.isValid());
    const auto writeDesktopEntry = [&desktopEntries](
        const QString &fileName,
        const QString &name,
        const QString &iconName)
    {
        const QString path = desktopEntries.filePath(fileName);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            return QString{};
        }
        file.write("[Desktop Entry]\nType=Application\nName=");
        file.write(name.toUtf8());
        file.write("\nIcon=");
        file.write(iconName.toUtf8());
        file.write("\nExec=/bin/true\n");
        file.close();
        return path;
    };
    const QString firstPath = writeDesktopEntry(
        QStringLiteral("org.example.first.desktop"),
        QStringLiteral("First app"),
        QStringLiteral("applications-system"));
    const QString secondPath = writeDesktopEntry(
        QStringLiteral("org.example.second.desktop"),
        QStringLiteral("Second app"),
        QStringLiteral("utilities-terminal"));
    QVERIFY(!firstPath.isEmpty());
    QVERIFY(!secondPath.isEmpty());

    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    QVERIFY(window.pinDockUrls({QUrl::fromLocalFile(firstPath).toString(),
                               QUrl::fromLocalFile(secondPath).toString()}));
    QVariantList entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(entries.size(), 2);
    const QVariantMap first = entries.at(0).toMap();
    const QVariantMap second = entries.at(1).toMap();
    QVERIFY(first.value(QStringLiteral("iconPropertiesSupported")).toBool());
    QVERIFY(second.value(QStringLiteral("iconPropertiesSupported")).toBool());
    const QVariantMap snapshot = window.iconOverrideSnapshot(
        QStringLiteral("bottom"), first);
    QVERIFY(snapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(snapshot.value(QStringLiteral("status")).toString(),
             QStringLiteral("loaded"));
    const QString firstIdentity = snapshot.value(
        QStringLiteral("entryIdentity")).toString();
    QVERIFY(!firstIdentity.isEmpty());
    const QVariantMap stableSnapshot = window.iconOverrideSnapshotForIdentity(
        QStringLiteral("bottom"), firstIdentity);
    QVERIFY(stableSnapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(stableSnapshot.value(QStringLiteral("entryIdentity")).toString(),
             firstIdentity);
    QCOMPARE(stableSnapshot.value(QStringLiteral("baseGlyph")).toString(),
             first.value(QStringLiteral("baseIconName")).toString());
    QCOMPARE(stableSnapshot.value(QStringLiteral("baseLabel")).toString(),
             first.value(QStringLiteral("baseDisplayName")).toString());
    const quint64 revision = snapshot.value(
        QStringLiteral("revision")).toULongLong();

    const QVariantMap applied = window.applyIconOverrideTransaction(
        QStringLiteral("bottom"),
        revision,
        firstIdentity,
        {
            {QStringLiteral("customGlyph"),
             QStringLiteral("file:///missing/window-test.svg")},
            {QStringLiteral("customLabel"), QStringLiteral("Only first")},
            {QStringLiteral("tileEnabled"), false},
            {QStringLiteral("styleReference"), QStringLiteral("dark-orb")},
            {QStringLiteral("animationProfileReference"),
             QStringLiteral("future-orbit")},
        });
    QVERIFY2(applied.value(QStringLiteral("success")).toBool(),
             qPrintable(applied.value(QStringLiteral("errorMessage")).toString()));
    QCOMPARE(applied.value(QStringLiteral("status")).toString(),
             QStringLiteral("succeeded"));
    QCOMPARE(applied.value(QStringLiteral("revision")).toULongLong(),
             revision + 1);

    entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(entries.size(), 2);
    const QVariantMap resolvedFirst = entries.at(0).toMap();
    const QVariantMap resolvedSecond = entries.at(1).toMap();
    QCOMPARE(resolvedFirst.value(QStringLiteral("stableIdentity")).toString(),
             firstIdentity);
    QVERIFY(resolvedFirst.value(
        QStringLiteral("iconOverrideApplied")).toBool());
    QCOMPARE(resolvedFirst.value(QStringLiteral("iconName")).toString(),
             QStringLiteral("applications-system"));
    QCOMPARE(resolvedFirst.value(QStringLiteral("displayName")).toString(),
             QStringLiteral("Only first"));
    QVERIFY(!resolvedFirst.value(QStringLiteral("tileEnabled")).toBool());
    QCOMPARE(resolvedFirst.value(
                 QStringLiteral("resolvedIconStyleDefinition")).toMap()
                 .value(QStringLiteral("id")).toString(),
             QStringLiteral("dark-orb"));
    // The style definition is sent once per entry, not twice.
    QVERIFY(!resolvedFirst.value(QStringLiteral("iconOverrideResolution")).toMap()
                 .contains(QStringLiteral("iconStyleDefinition")));
    QVERIFY(!resolvedSecond.value(
        QStringLiteral("iconOverrideApplied")).toBool());
    QCOMPARE(resolvedSecond.value(QStringLiteral("iconName")).toString(),
             second.value(QStringLiteral("iconName")).toString());
    QCOMPARE(resolvedSecond.value(QStringLiteral("displayName")).toString(),
             second.value(QStringLiteral("displayName")).toString());

    const QVariantMap stale = window.applyIconOverrideTransaction(
        QStringLiteral("bottom"),
        revision,
        firstIdentity,
        {{QStringLiteral("customLabel"), QStringLiteral("Stale")}});
    QVERIFY(!stale.value(QStringLiteral("success")).toBool());
    QCOMPARE(stale.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("stale-revision"));

    const QVariantMap reset = window.resetIconOverrideTransaction(
        QStringLiteral("bottom"), revision + 1, firstIdentity);
    QVERIFY(reset.value(QStringLiteral("success")).toBool());
    QCOMPARE(reset.value(QStringLiteral("revision")).toULongLong(),
             revision + 2);
    entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QVERIFY(!entries.at(0).toMap().value(
        QStringLiteral("iconOverrideApplied")).toBool());
    QVERIFY(!entries.at(1).toMap().value(
        QStringLiteral("iconOverrideApplied")).toBool());
    QCOMPARE(entries.at(1).toMap().value(QStringLiteral("iconName")).toString(),
             second.value(QStringLiteral("iconName")).toString());
}

void PanelWindowCapabilityTest::iconPropertiesPublicInteractionIsTransactional()
{
    QTemporaryDir desktopEntries;
    QVERIFY(desktopEntries.isValid());
    const QString desktopPath = desktopEntries.filePath(
        QStringLiteral("org.example.interaction.desktop"));
    QFile desktopFile(desktopPath);
    QVERIFY(desktopFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    desktopFile.write(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Interaction app\n"
        "Icon=applications-development\n"
        "Exec=/bin/true\n");
    desktopFile.close();

    const QDir sourceRoot(QFileInfo(QString::fromUtf8(__FILE__))
                              .absoluteDir()
                              .filePath(QStringLiteral("..")));
    QQmlApplicationEngine engine;
    // The module contains generated build facts. Normal tests consume the
    // build module; the private smoke supplies its staged QML_IMPORT_PATH.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_PRIVATE_INTERACTION_TEST"))
    {
        engine.addImportPath(QDir(QCoreApplication::applicationDirPath())
                                 .filePath(QStringLiteral("qml-imports")));
    }
    PanelWindow window(engine);
    QVERIFY(window.pinDockUrl(QUrl::fromLocalFile(desktopPath).toString()));

    const QVariantList initialEntries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(initialEntries.size(), 1);
    const QVariantMap initialEntry = initialEntries.constFirst().toMap();
    QVERIFY(initialEntry.value(
        QStringLiteral("iconPropertiesSupported")).toBool());
    const QString identity = initialEntry.value(
        QStringLiteral("stableIdentity")).toString();
    QVERIFY(!identity.isEmpty());

    QQmlComponent harnessComponent(
        &engine,
        QUrl::fromLocalFile(sourceRoot.filePath(
            QStringLiteral("tests/IconPropertiesInteractionHarness.qml"))));
    QVERIFY2(harnessComponent.isReady(),
             qPrintable(harnessComponent.errorString()));
    std::unique_ptr<QObject> harnessObject(
        harnessComponent.createWithInitialProperties({
            {QStringLiteral("interactionEntry"), initialEntry},
        }));
    QVERIFY2(harnessObject, qPrintable(harnessComponent.errorString()));
    auto *harnessWindow = qobject_cast<QQuickWindow *>(harnessObject.get());
    QVERIFY(harnessWindow);
    QVERIFY(QTest::qWaitForWindowExposed(harnessWindow));

    auto *liveEntry = harnessWindow->findChild<QQuickItem *>(
        QStringLiteral("liveDockEntry"));
    auto *pointerTarget = harnessWindow->findChild<QQuickItem *>(
        QStringLiteral("dockEntryPointerTarget"));
    auto *propertiesAction = harnessWindow->findChild<QQuickItem *>(
        QStringLiteral("iconPropertiesAction"));
    QVERIFY(liveEntry);
    QVERIFY(pointerTarget);
    QVERIFY(propertiesAction);

    // QTest sends Qt events without a compositor input serial. This editor
    // transaction fixture therefore uses Popup.Item (0); the EIS-driven
    // window-interaction-smoke covers the production native popup window.
    QObject *menu = propertiesAction->property("menu").value<QObject *>();
    QVERIFY(menu);
    QVERIFY(QQmlProperty::write(menu, QStringLiteral("popupType"), 0));

    const auto clickItem = [](QQuickItem *item, Qt::MouseButton button)
    {
        if (!item || !item->window())
        {
            return false;
        }
        const QPointF sceneCenter = item->mapToScene(
            QPointF(item->width() / 2.0, item->height() / 2.0));
        QTest::mouseClick(item->window(), button, Qt::NoModifier,
                          sceneCenter.toPoint());
        return true;
    };
    const auto waitUntil = [](const auto &predicate, int timeout = 5000)
    {
        QElapsedTimer timer;
        timer.start();
        while (!predicate() && timer.elapsed() < timeout)
        {
            QTest::qWait(20);
        }
        return predicate();
    };
    const auto editorWindow = []() -> QQuickWindow *
    {
        for (QWindow *candidate : QGuiApplication::allWindows())
        {
            if (candidate->objectName() == QStringLiteral("iconPropertiesWindow"))
            {
                return qobject_cast<QQuickWindow *>(candidate);
            }
        }
        return nullptr;
    };
    const auto openEditorFromLiveMenu = [&]()
    {
        if (!clickItem(pointerTarget, Qt::RightButton) ||
            !waitUntil([&]
            {
                return liveEntry->property("contextMenuVisible").toBool() &&
                    propertiesAction->isVisible();
            }))
        {
            return static_cast<QQuickWindow *>(nullptr);
        }
        if (!clickItem(propertiesAction, Qt::LeftButton) ||
            !waitUntil([&]
            {
                QQuickWindow *candidate = editorWindow();
                return candidate && candidate->isVisible();
            }))
        {
            return static_cast<QQuickWindow *>(nullptr);
        }
        if (liveEntry->property("contextMenuVisible").toBool())
        {
            return static_cast<QQuickWindow *>(nullptr);
        }
        return editorWindow();
    };
    const auto replaceText = [&](QQuickItem *field, const QString &text)
    {
        if (!clickItem(field, Qt::LeftButton) || !field->window())
        {
            return false;
        }
        if (!waitUntil([&]
            {
                return field->hasActiveFocus();
            }))
        {
            return false;
        }
        QTest::keySequence(field->window(), QKeySequence::SelectAll);
        for (const QChar character : text)
        {
            QTest::keyClick(field->window(), character.toLatin1());
        }
        return waitUntil([&]
        {
            return field->property("text").toString() == text;
        });
    };

    QQuickWindow *propertiesWindow = openEditorFromLiveMenu();
    QVERIFY(propertiesWindow);
    const QVariantMap openResult = harnessWindow->property(
        "lastOpenResult").toMap();
    QVERIFY(openResult.value(QStringLiteral("success")).toBool());
    QCOMPARE(openResult.value(QStringLiteral("status")).toString(),
             QStringLiteral("opened"));
    QCOMPARE(openResult.value(QStringLiteral("entryIdentity")).toString(),
             identity);

    auto *labelField = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("customLabelField"));
    auto *applyButton = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("applyButton"));
    QVERIFY(labelField);
    QVERIFY(applyButton);
    QVERIFY(replaceText(labelField, QStringLiteral("Applied through live UI")));
    QVERIFY(waitUntil([&]
    {
        return applyButton->isEnabled();
    }));
    QVERIFY(clickItem(applyButton, Qt::LeftButton));
    QVERIFY(waitUntil([&]
    {
        return !propertiesWindow->isVisible();
    }));

    QVariantList entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.constFirst().toMap().value(
                 QStringLiteral("displayName")).toString(),
             QStringLiteral("Applied through live UI"));
    QVERIFY(entries.constFirst().toMap().value(
        QStringLiteral("iconOverrideApplied")).toBool());
    const quint64 appliedRevision = window.dockConfiguration(
        QStringLiteral("bottom"))
                                        .value(QStringLiteral("settingsRevision"))
                                        .toULongLong();

    propertiesWindow = openEditorFromLiveMenu();
    QVERIFY(propertiesWindow);
    labelField = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("customLabelField"));
    auto *cancelButton = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("cancelButton"));
    QVERIFY(labelField);
    QVERIFY(cancelButton);
    QVERIFY(replaceText(labelField, QStringLiteral("Discarded draft")));
    QVERIFY(clickItem(cancelButton, Qt::LeftButton));
    QVERIFY(waitUntil([&]
    {
        return !propertiesWindow->isVisible();
    }));
    QCOMPARE(window.dockConfiguration(QStringLiteral("bottom"))
                 .value(QStringLiteral("settingsRevision"))
                 .toULongLong(),
             appliedRevision);
    entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(entries.constFirst().toMap().value(
                 QStringLiteral("displayName")).toString(),
             QStringLiteral("Applied through live UI"));

    propertiesWindow = openEditorFromLiveMenu();
    QVERIFY(propertiesWindow);
    labelField = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("customLabelField"));
    QVERIFY(labelField);
    QVERIFY(replaceText(labelField, QStringLiteral("Window-close draft")));
    propertiesWindow->close();
    QVERIFY(waitUntil([&]
    {
        return !propertiesWindow->isVisible();
    }));
    QCOMPARE(window.dockConfiguration(QStringLiteral("bottom"))
                 .value(QStringLiteral("settingsRevision"))
                 .toULongLong(),
             appliedRevision);

    propertiesWindow = openEditorFromLiveMenu();
    QVERIFY(propertiesWindow);
    labelField = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("customLabelField"));
    QVERIFY(labelField);
    QCOMPARE(labelField->property("text").toString(),
             QStringLiteral("Applied through live UI"));
    auto *resetButton = propertiesWindow->findChild<QQuickItem *>(
        QStringLiteral("resetButton"));
    QVERIFY(resetButton);
    QVERIFY(waitUntil([&]
    {
        return resetButton->isEnabled();
    }));
    QVERIFY(clickItem(resetButton, Qt::LeftButton));
    QVERIFY(waitUntil([&]
    {
        return !propertiesWindow->isVisible();
    }));
    entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("hybrid"));
    QCOMPARE(entries.constFirst().toMap().value(
                 QStringLiteral("displayName")).toString(),
             QStringLiteral("Interaction app"));
    QVERIFY(!entries.constFirst().toMap().value(
        QStringLiteral("iconOverrideApplied")).toBool());
}

void PanelWindowCapabilityTest::runningOnlyIconPropertiesAreUnavailable()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    WindowModel *windowModel = qobject_cast<WindowModel *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("windowModel"))
            .value<QObject *>());
    QVERIFY(windowModel);

    WindowItem running;
    running.internalId = QStringLiteral("transient-window");
    running.resourceClass = QStringLiteral("transient-only-app");
    running.iconName = QStringLiteral("application-x-executable");
    running.caption = QStringLiteral("Transient only");
    windowModel->setWindows({running});

    const QVariantList entries = window.dockEntriesForPanel(
        QStringLiteral("bottom"), QStringLiteral("tasks"));
    QCOMPARE(entries.size(), 1);
    const QVariantMap entry = entries.constFirst().toMap();
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QVERIFY(!entry.value(QStringLiteral("pinned")).toBool());
    QVERIFY(!entry.value(
        QStringLiteral("iconPropertiesSupported")).toBool());
    const QString identity = entry.value(
        QStringLiteral("stableIdentity")).toString();
    QVERIFY(!identity.isEmpty());

    const QVariantMap snapshot = window.iconOverrideSnapshotForIdentity(
        QStringLiteral("bottom"), identity);
    QVERIFY(!snapshot.value(QStringLiteral("success")).toBool());
    QCOMPARE(snapshot.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("entry-not-supported"));

    const QVariantMap shown = window.showIconProperties(
        QStringLiteral("bottom"), identity);
    QVERIFY(!shown.value(QStringLiteral("success")).toBool());
    QCOMPARE(shown.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("entry-not-supported"));

    const quint64 revision = window.dockConfiguration(
        QStringLiteral("bottom"))
                                   .value(QStringLiteral("settingsRevision"))
                                   .toULongLong();
    const QVariantMap applied = window.applyIconOverrideTransaction(
        QStringLiteral("bottom"), revision, identity,
        {{QStringLiteral("customLabel"), QStringLiteral("Not allowed")}});
    QVERIFY(!applied.value(QStringLiteral("success")).toBool());
    QCOMPARE(applied.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("entry-not-supported"));
}

// The applet's guards reach the backend.
//
// decidePanelVisibility already refused to conceal a locked panel, and
// PanelVisibilityTest proves that rule for every guard. What was missing is the
// channel: nothing ever populated those locks, so the decision always ran with
// every guard false. Only the applet knows a menu is open. This proves the
// channel carries it, is idempotent, and refuses a panel Arch Dock does not own.
void PanelWindowCapabilityTest::interactionGuardsReachTheHostVisibilityDecision()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);

    const QVariantMap initial = window.panelInteractionGuards(
        QStringLiteral("bottom"));
    QCOMPARE(initial.value(QStringLiteral("popupOpen")).toBool(), false);
    QCOMPARE(initial.value(QStringLiteral("pointerInside")).toBool(), false);

    const int revisionBefore = window.visibilityRevision();
    QVERIFY(window.reportPanelInteractionGuards(
        QStringLiteral("bottom"),
        {{QStringLiteral("popupOpen"), true},
         {QStringLiteral("pointerInside"), true}}));
    QVERIFY(window.visibilityRevision() > revisionBefore);

    const QVariantMap stored = window.panelInteractionGuards(
        QStringLiteral("bottom"));
    QCOMPARE(stored.value(QStringLiteral("popupOpen")).toBool(), true);
    QCOMPARE(stored.value(QStringLiteral("pointerInside")).toBool(), true);
    QCOMPARE(stored.value(QStringLiteral("dragActive")).toBool(), false);
    QCOMPARE(stored.value(QStringLiteral("editMode")).toBool(), false);

    // Reporting the same guards again must not spin the visibility revision
    // and wake every listener for nothing.
    const int revisionAfterFirst = window.visibilityRevision();
    QVERIFY(window.reportPanelInteractionGuards(
        QStringLiteral("bottom"),
        {{QStringLiteral("popupOpen"), true},
         {QStringLiteral("pointerInside"), true}}));
    QCOMPARE(window.visibilityRevision(), revisionAfterFirst);

    // A panel Arch Dock does not own cannot report anything.
    QVERIFY(!window.reportPanelInteractionGuards(
        QStringLiteral("not-a-panel"),
        {{QStringLiteral("popupOpen"), true}}));

    // Whatever the mode, a panel holding a guard is never concealed.
    window.setPanelVisibilityMode(QStringLiteral("bottom"),
                                  QStringLiteral("auto-hide"));
    QVERIFY(!window.shouldConcealPanel(QStringLiteral("bottom")));

    QVERIFY(window.reportPanelInteractionGuards(
        QStringLiteral("bottom"),
        {{QStringLiteral("popupOpen"), false},
         {QStringLiteral("pointerInside"), false}}));
    QCOMPARE(window.panelInteractionGuards(QStringLiteral("bottom"))
                 .value(QStringLiteral("popupOpen")).toBool(),
             false);
}

namespace
{
// The bottom panel held by the stand-in Plasma panel and set to Hide for
// maximized windows. Returns once Arch Dock's passes over its panels after
// the change are over, so that none of them comes during the checks.
bool holdCoverPanel(PanelWindow &window, PanelRegistry &registry, bool visible)
{
    return registry.commitVerifiedNativePanelAssociation(
               QStringLiteral("bottom"), 41, 42, QStringLiteral("cover-hiding-test")) &&
        registry.updatePanelChecked(
            QStringLiteral("bottom"),
            {{QStringLiteral("visibilityMode"), QStringLiteral("cover")},
             {QStringLiteral("visible"), visible}}) &&
        panelPassesOver(window);
}

// A window as KWin's window script reports it, on the panels' screen:
// maximized over all of it, or a normal one over part of it.
WindowItem coverTestWindow(const QString &id, bool active, bool maximized)
{
    const QRect screen = QGuiApplication::primaryScreen()->geometry();
    WindowItem window;
    window.internalId = id;
    window.resourceClass = QStringLiteral("cover-hiding-test");
    window.caption = id;
    window.frameGeometry = maximized
        ? screen
        : QRect(screen.topLeft() + QPoint(40, 40), screen.size() / 2);
    window.screenIndex = 0;
    window.active = active;
    window.maximized = maximized;
    return window;
}

QString coverPanelMode(PanelRegistry &registry)
{
    return registry.panelValue(QStringLiteral("bottom"), QStringLiteral("visibilityMode"))
        .toString();
}

// The bottom panel (or `panelId`, the stand-in's heldPanel) held by the
// stand-in Plasma panel (Plasma's panel `plasmaPanel` with the dock `dock`
// and the owner's mark `token`: the stand-in's first panel unless they say
// otherwise), as Plasma's own edit mode finds it: along the bottom, 76 thick
// and 720 long, its icons filling it, centred and always shown (`values`
// change any of that). Returns once Arch Dock's passes over its panels
// after the change are over.
bool holdEditedPanel(PanelWindow &window, PanelRegistry &registry, const QVariantMap &values = {},
                     const QString &panelId = QStringLiteral("bottom"), int plasmaPanel = 41, int dock = 42,
                     const QString &token = QStringLiteral("cover-hiding-test"))
{
    QVariantMap record{
        {QStringLiteral("edge"), QStringLiteral("bottom")},
        {QStringLiteral("width"), 720},
        {QStringLiteral("height"), 76},
        {QStringLiteral("dynamic"), false},
        {QStringLiteral("iconSize"), 52},
        {QStringLiteral("alignment"), QStringLiteral("center")},
        {QStringLiteral("visibilityMode"), QStringLiteral("always")},
        {QStringLiteral("visible"), true},
    };
    record.insert(values);
    return registry.commitVerifiedNativePanelAssociation(panelId, plasmaPanel, dock, token) &&
        registry.updatePanelChecked(panelId, record) &&
        panelPassesOver(window);
}

// The same for the stand-in's second Plasma panel (43, its dock 44), which
// then holds `panelId`, Plasma played for it as for the first.
bool holdSecondEditedPanel(PanelWindow &window, PanelRegistry &registry, StandInPlasmaShell &shell,
                           const QString &panelId, const QVariantMap &values)
{
    shell.second.held = true;
    shell.second.panel = panelId;
    shell.second.host.playsPlasma = shell.host.playsPlasma;
    return holdEditedPanel(window, registry, values, panelId, 43, 44, QStringLiteral("second-panel-test"));
}

// The guard the panel's widget reports while Plasma's edit mode or the
// panel's own Plasma settings are open.
const QVariantMap plasmaEditing{{QStringLiteral("editMode"), true}};

// Plasma's edit mode opened on the panel the stand-in holds and the panel
// changed in it by `change` (on Plasma's values, as FakePlasmaHost keeps
// them, or through Plasma's own setters where it plays Plasma); closed
// again unless `closes` is false.
bool editInPlasmaWith(PanelWindow &window, StandInPlasmaShell &shell,
                      const std::function<void(ArchDockTest::FakePlasmaHost &)> &change, bool closes = true)
{
    if (shell.host.playsPlasma)
    {
        shell.host.setEditMode(true);
    }
    if (!window.reportPanelInteractionGuards(shell.heldPanel, plasmaEditing))
    {
        return false;
    }
    QTest::qWait(100);
    change(shell.host);
    if (!closes)
    {
        return true;
    }
    if (shell.host.playsPlasma)
    {
        shell.host.setEditMode(false);
    }
    return window.reportPanelInteractionGuards(shell.heldPanel, {});
}

// The same, Plasma's values set as `changes` name them.
bool editInPlasma(PanelWindow &window, StandInPlasmaShell &shell, const QMap<QString, int> &changes,
                  bool closes = true)
{
    return editInPlasmaWith(
        window, shell,
        [&changes](ArchDockTest::FakePlasmaHost &host)
        {
            for (auto change = changes.cbegin(); change != changes.cend(); ++change)
            {
                host.values.insert(change.key(), change.value());
            }
        },
        closes);
}

// The screen's free area changing, as when Plasma moves a panel or makes it
// thicker: Arch Dock's screen-change pass follows a tenth of a second later.
void screenAreaChanges()
{
    QScreen *screen = QGuiApplication::primaryScreen();
    Q_EMIT screen->availableGeometryChanged(screen->availableGeometry());
}

QVariant bottomValue(PanelRegistry &registry, const QString &key)
{
    return registry.panelValue(QStringLiteral("bottom"), key);
}

// The ways to hide that Panel Studio's Visibility list offers on a page of
// its editor: a panel as it is, or a draft of it.
QStringList visibilityChoicesOn(const QVariantMap &page)
{
    return fieldByKey(page.value(QStringLiteral("panelFields")).toList(),
                      QStringLiteral("visibilityMode"))
        .value(QStringLiteral("choices")).toStringList();
}

// The ways to hide that Panel Studio's Visibility list offers a panel.
QStringList studioVisibilityChoices(PanelWindow &window, const QString &panelId)
{
    return visibilityChoicesOn(
        window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio")));
}
}

// Hide for maximized windows on a panel Plasma holds: used over a maximized
// window (the pointer on it, or one of its menus open), the panel is neither
// hidden nor switched to always shown, which would make the maximized window
// smaller; a moment after it is left alone it follows the windows again.
void PanelWindowCapabilityTest::coverPanelInUseIsDecidedWhenItsGuardsClear()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdCoverPanel(window, *registry, true));
    const QVariantMap inUse{{QStringLiteral("pointerInside"), true}};
    WindowItem big = coverTestWindow(QStringLiteral("big"), true, true);
    const WindowItem other = coverTestWindow(QStringLiteral("other"), false, false);

    // A maximized window: Plasma hides the panel.
    windows->setWindows({big});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));

    // In use, a change of the windows that still calls for it to hide leaves
    // it as Plasma has it (Plasma keeps a panel in use up itself).
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), inUse));
    const int writes = bus.shell.hidingWrites;
    windows->setWindows({big, other});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
    QCOMPARE(bus.shell.hidingWrites, writes);

    // A change that calls for it to be shown is taken at once, in use or
    // not: here the maximized window is minimized from the panel.
    big.minimized = true;
    windows->setWindows({big, other});
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));

    // Left alone with nothing maximized shown, it stays shown.
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTest::qWait(600);
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));

    // Used again while a window is maximized: it stays shown while in use,
    // and hides once it is left alone, not at once but after the pause Arch
    // Dock's own bars take before they hide.
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), inUse));
    big.minimized = false;
    windows->setWindows({big, other});
    QTest::qWait(600);
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.state(), QStringLiteral("autohide|0"), 2000);

    // The panel's own setting is never touched.
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(registry->panelValue(QStringLiteral("bottom"), QStringLiteral("visible")).toBool());
}

// Panel Studio's Visibility is changed also where Plasma's panel is already as
// the new mode has it: Hide for maximized windows to Always visible while the
// windows have the panel shown, to Auto-hide while they have it hidden, and
// both back. The panel then follows the mode picked.
void PanelWindowCapabilityTest::visibilityIsChangedWherePlasmasPanelStaysAsItIs()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdCoverPanel(window, *registry, true));
    const QString panel = QStringLiteral("bottom");
    WindowItem big = coverTestWindow(QStringLiteral("big"), true, true);
    const auto maximizedShown = [&](bool shown)
    {
        big.minimized = !shown;
        windows->setWindows({big});
    };
    // Empty once the mode is the panel's, saved and reported, else why not.
    const auto changed = [&](const QString &mode) -> QString
    {
        const QVariantMap applied = window.applyPanelSettingsTransaction(
            panel, registry->panelDefinition(panel)->settingsRevision, {{QStringLiteral("visibilityMode"), mode}});
        const QVariantMap status = window.nativePanelVisibilityStatus(panel);
        if (!applied.value(QStringLiteral("success")).toBool())
        {
            return QStringLiteral("refused: ") + applied.value(QStringLiteral("errorCode")).toString();
        }
        if (coverPanelMode(*registry) != mode ||
            status.value(QStringLiteral("requestedMode")).toString() != mode ||
            status.value(QStringLiteral("effectiveMode")).toString() != mode)
        {
            return QStringLiteral("saved %1, reported %2 of %3")
                .arg(coverPanelMode(*registry), status.value(QStringLiteral("effectiveMode")).toString(),
                     status.value(QStringLiteral("requestedMode")).toString());
        }
        return QString();
    };
    const QString shown = QStringLiteral("none|0");
    const QString hidden = QStringLiteral("autohide|0");

    // Shown by the windows, and then always.
    maximizedShown(true);
    QCOMPARE(bus.shell.state(), hidden);
    maximizedShown(false);
    QCOMPARE(bus.shell.state(), shown);
    QCOMPARE(changed(QStringLiteral("always")), QString());
    maximizedShown(true);
    QTest::qWait(600);
    QCOMPARE(bus.shell.state(), shown);

    // Back to Hide for maximized windows while nothing is maximized.
    maximizedShown(false);
    QCOMPARE(changed(QStringLiteral("cover")), QString());
    QCOMPARE(bus.shell.state(), shown);
    maximizedShown(true);
    QTRY_COMPARE(bus.shell.state(), hidden);

    // Hidden by the windows, and then Auto-hide, and back.
    QCOMPARE(changed(QStringLiteral("auto-hide")), QString());
    maximizedShown(false);
    QTest::qWait(600);
    QCOMPARE(bus.shell.state(), hidden);
    maximizedShown(true);
    QCOMPARE(changed(QStringLiteral("cover")), QString());
    QCOMPARE(bus.shell.state(), hidden);
    maximizedShown(false);
    QTRY_COMPARE(bus.shell.state(), shown);
}

// After a KWin restart Hide for maximized windows stays the panel's setting:
// while KWin's window list is away a switched-off panel stays off and keeps
// it.
void PanelWindowCapabilityTest::coverPanelKeepsItsSettingWhileKWinIsAway()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdCoverPanel(window, *registry, false));
    windows->setWindows({coverTestWindow(QStringLiteral("big"), true, true)});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    const int writes = bus.shell.hidingWrites;

    // KWin goes, and comes back before its scripting is up.
    bus.scripting.accepting = false;
    QVERIFY(bus.kwinLeaves());
    QTRY_VERIFY(windows->windows().isEmpty());
    QVERIFY(bus.kwinReturns());
    QTRY_VERIFY(bus.scripting.refusals > 0);

    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(!registry->panelValue(QStringLiteral("bottom"), QStringLiteral("visible")).toBool());
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    QCOMPARE(bus.shell.hidingWrites, writes);
    const QVariantMap status = window.nativePanelVisibilityStatus(QStringLiteral("bottom"));
    QVERIFY(status.value(QStringLiteral("status")).toString() != QStringLiteral("fallback-applied"));
    // What Panel Studio's orange line about the wait reads.
    QVERIFY(!status.value(QStringLiteral("watcherAvailable")).toBool());
    // Beside that line Panel Studio goes on showing the panel's own setting,
    // and offers it again after another one is picked before Apply; a panel
    // set otherwise (the top one, which can hide in other ways) is offered
    // Hide for maximized windows only once the list is there.
    QVERIFY(studioVisibilityChoices(window, QStringLiteral("bottom"))
                .contains(QStringLiteral("cover")));
    QVERIFY(visibilityChoicesOn(window.resolvePanelSettingsEditorDraft(
                                    QStringLiteral("bottom"),
                                    registry->panelDefinition(QStringLiteral("bottom"))
                                        ->settingsRevision,
                                    {{QStringLiteral("visibilityMode"), QStringLiteral("always")}},
                                    {}, QStringLiteral("studio")))
                .contains(QStringLiteral("cover")));
    const QStringList topChoices = studioVisibilityChoices(window, QStringLiteral("top"));
    QVERIFY(topChoices.contains(QStringLiteral("auto-hide")));
    QVERIFY(!topChoices.contains(QStringLiteral("cover")));

    // Still held by Plasma but set to Always visible, the panel is not
    // offered it either: the setting keeps it among the choices, not Plasma.
    QVERIFY(registry->updatePanelChecked(
        QStringLiteral("bottom"),
        {{QStringLiteral("visibilityMode"), QStringLiteral("always")}}));
    QCOMPARE(registry->panelDefinition(QStringLiteral("bottom"))->host.nativePanelId, 41);
    const QStringList heldChoices = studioVisibilityChoices(window, QStringLiteral("bottom"));
    QVERIFY(heldChoices.contains(QStringLiteral("auto-hide")));
    QVERIFY(!heldChoices.contains(QStringLiteral("cover")));
}

// While KWin's window list is away a panel set to Hide for maximized windows
// is shown (no window is known to hide it for) and keeps its setting; once
// KWin's scripting is up again it follows the windows as before.
void PanelWindowCapabilityTest::coverPanelFollowsTheWindowsAgainAfterKWinIsBack()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdCoverPanel(window, *registry, true));
    const WindowItem big = coverTestWindow(QStringLiteral("big"), true, true);
    windows->setWindows({big});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));

    bus.scripting.accepting = false;
    QVERIFY(bus.kwinLeaves());
    QTRY_VERIFY(windows->windows().isEmpty());
    QVERIFY(bus.kwinReturns());
    QTRY_VERIFY(bus.scripting.refusals > 0);
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(registry->panelValue(QStringLiteral("bottom"), QStringLiteral("visible")).toBool());
    QVERIFY(!window.nativePanelVisibilityStatus(QStringLiteral("bottom"))
                 .value(QStringLiteral("watcherAvailable")).toBool());

    // KWin's scripting comes up: Panel Studio is told (its orange line goes),
    // and the window script reports the maximized window again.
    QSignalSpy told(&window, &PanelWindow::nativeVisibilityRevisionChanged);
    const int loads = bus.scripting.loads;
    bus.scripting.accepting = true;
    QTRY_VERIFY(bus.scripting.loads > loads);
    QVERIFY(window.nativePanelVisibilityStatus(QStringLiteral("bottom"))
                .value(QStringLiteral("watcherAvailable")).toBool());
    QVERIFY(told.count() > 0);
    windows->setWindows({big});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
}

// A change of the windows that Plasma does not take (one of its scripts
// failing) is reported and tried again at the next change: the panel keeps
// Hide for maximized windows instead of being saved as Always visible.
void PanelWindowCapabilityTest::coverPanelKeepsItsSettingWhenPlasmaRefusesAHiding()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdCoverPanel(window, *registry, true));

    bus.shell.host.failFirstMutationProperty = QStringLiteral("hiding");
    const WindowItem big = coverTestWindow(QStringLiteral("big"), true, true);
    windows->setWindows({big});
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(registry->panelValue(QStringLiteral("bottom"), QStringLiteral("visible")).toBool());
    const QVariantMap refused = window.nativePanelVisibilityStatus(QStringLiteral("bottom"));
    QVERIFY(!refused.value(QStringLiteral("success")).toBool());
    QVERIFY(!refused.value(QStringLiteral("fallbackApplied")).toBool());
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));

    // The next change of the windows is tried again, and taken.
    windows->setWindows({big, coverTestWindow(QStringLiteral("other"), false, false)});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
    QVERIFY(window.nativePanelVisibilityStatus(QStringLiteral("bottom"))
                .value(QStringLiteral("success")).toBool());
}

// Arch Dock started before KWin's scripting is up (as a session starts)
// tries again, as after a KWin restart, until its window script is loaded;
// Panel Studio then offers Hide for maximized windows.
void PanelWindowCapabilityTest::windowScriptIsLoadedWhenKWinComesUpLate()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.scripting.accepting = false;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    QVERIFY(bus.scripting.refusals >= 1);
    QVERIFY(!window.nativePanelVisibilityStatus(QStringLiteral("bottom"))
                 .value(QStringLiteral("watcherAvailable")).toBool());
    const QStringList before = studioVisibilityChoices(window, QStringLiteral("bottom"));
    QVERIFY(before.contains(QStringLiteral("auto-hide")));
    QVERIFY(!before.contains(QStringLiteral("cover")));

    bus.scripting.accepting = true;
    QTRY_VERIFY(bus.scripting.loads > 0);
    const QVariantMap status = window.nativePanelVisibilityStatus(QStringLiteral("bottom"));
    QVERIFY(status.value(QStringLiteral("watcherAvailable")).toBool());
    QVERIFY(status.value(QStringLiteral("supportedModes")).toStringList()
                .contains(QStringLiteral("cover")));
    QVERIFY(studioVisibilityChoices(window, QStringLiteral("bottom"))
                .contains(QStringLiteral("cover")));
}

// An edge panel moved across, made thicker and set to hide in Plasma's own
// edit mode stays so: while the editing goes on Arch Dock leaves it to
// Plasma (a change of the screen's free area no longer puts it back), and
// when it ends the new edge, thickness and hiding become the panel's own
// settings, its icons following the thickness as in Panel Studio. So do
// filling its edge, and a length of its own again after it.
void PanelWindowCapabilityTest::plasmaEditsOfAPanelAreKept()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    QVERIFY(holdEditedPanel(window, *registry));

    // Outside Plasma's editing, a change Plasma made of the panel is put
    // back when the screen's free area changes.
    bus.shell.host.values.insert(QStringLiteral("height"), 60);
    screenAreaChanges();
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));

    // In Plasma's edit mode it is moved to the left, 92 thick, hiding
    // itself; the screen's free area changes with it, which also starts
    // Arch Dock's recovery passes over its panels (each of which finds the
    // panel and would place it): the panel is left to Plasma through all of
    // them.
    QVERIFY(panelPassesOver(window));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("edge"), 2);
    bus.shell.host.values.insert(QStringLiteral("height"), 92);
    bus.shell.host.values.insert(QStringLiteral("hiding"), 1);
    screenAreaChanges();
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|autohide"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));

    // The editing ends: the panel takes them, its length carried over.
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("left"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 92);
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 720);
    QCOMPARE(bottomValue(*registry, QStringLiteral("iconSize")).toInt(), 68);
    QCOMPARE(bottomValue(*registry, QStringLiteral("dynamic")).toBool(), false);
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("auto-hide"));
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|autohide"));

    // And keeps them.
    QVERIFY(panelPassesOver(window));
    screenAreaChanges();
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|autohide"));

    // Made thicker in Plasma while Panel Studio shows an unsaved change of
    // the panel: the thickness waits for that change, the panel left as
    // Plasma made it meanwhile, and is the panel's once the change is
    // cancelled.
    QVERIFY(panelPassesOver(window));
    QVERIFY(window.previewPanelSettingsEditorDraft(
                      QStringLiteral("bottom"),
                      registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision,
                      {{QStringLiteral("iconSize"), 60}}, {}, QStringLiteral("studio"))
                .value(QStringLiteral("previewShown")).toBool());
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("height"), 100);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTest::qWait(600);
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 92);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|100|autohide"));
    window.clearPanelSettingsPreview();
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 100);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|100|autohide"));

    // Set to fill its edge in Plasma: the panel takes Fill and keeps it, the
    // passes over the panels and a change of the screen's free area asking
    // Plasma for Fill again. Its own length stays, and is Plasma's limits,
    // held to the 600 px side.
    QVERIFY(panelPassesOver(window));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("lengthMode"), 2);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("lengthMode")).toString(), QStringLiteral("fill"));
    QVERIFY(panelPassesOver(window));
    screenAreaChanges();
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.host.values.value(QStringLiteral("lengthMode")), 2);
    QCOMPARE(bottomValue(*registry, QStringLiteral("dynamic")).toBool(), false);
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 720);
    const auto limits = [&bus]
    {
        return QStringLiteral("%1|%2")
            .arg(bus.shell.host.values.value(QStringLiteral("minimumLength")))
            .arg(bus.shell.host.values.value(QStringLiteral("maximumLength")));
    };
    QCOMPARE(limits(), QStringLiteral("600|600"));

    // Set to a length of its own again in Plasma: the panel takes it and
    // keeps its own 720 px, longer than the side, so Plasma's limits are
    // the side.
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("lengthMode"), 1);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("lengthMode")).toString(), QStringLiteral("fixed"));
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 720);
    QCOMPARE(bus.shell.host.values.value(QStringLiteral("lengthMode")), 1);
    QCOMPARE(limits(), QStringLiteral("600|600"));
}

// What Plasma's own settings change that Arch Dock has no setting for
// (Windows go below) and a thickness under the smallest Arch Dock takes are
// put back when the editing ends: the panel keeps its own settings, its
// thickness and icons made the smallest (an alignment changed with them is
// the panel's own). So is a hiding set before Arch Dock read where the
// editing began.
void PanelWindowCapabilityTest::plasmaEditsArchDockDoesNotTakeArePutBack()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    QVERIFY(holdEditedPanel(window, *registry));

    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("alignment"), 0);
    bus.shell.host.values.insert(QStringLiteral("hiding"), 3);
    bus.shell.host.values.insert(QStringLiteral("height"), 40);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|48|none"));
    QCOMPARE(bus.shell.host.values.value(QStringLiteral("alignment")), 0);
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 48);
    QCOMPARE(bottomValue(*registry, QStringLiteral("iconSize")).toInt(), 24);
    QCOMPARE(bottomValue(*registry, QStringLiteral("alignment")).toString(), QStringLiteral("start"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("always"));

    // The passes over the panels the thickness taken above started are over
    // first, as each of them would put back what the next editing changes.
    QVERIFY(panelPassesOver(window));

    // As thin as a panel may be, with icons chosen by hand, and made
    // thinner still: the panel keeps its thickness and its icons.
    QVERIFY(registry->updatePanelChecked(QStringLiteral("bottom"), {{QStringLiteral("iconSize"), 40}}));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("height"), 30);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|48|none"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 48);
    QCOMPARE(bottomValue(*registry, QStringLiteral("iconSize")).toInt(), 40);

    // Moved to a side edge, which its look is not drawn along, made thicker
    // there and set to hide: the move is put back, and the thickness set
    // with it; the hiding is taken.
    QVERIFY(registry->updatePanelChecked(
        QStringLiteral("bottom"),
        {{QStringLiteral("panelThemeId"), QStringLiteral("metallic-shelf")},
         {QStringLiteral("completeThemeId"), QStringLiteral("metallic-shelf")}}));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("edge"), 2);
    bus.shell.host.values.insert(QStringLiteral("height"), 64);
    bus.shell.host.values.insert(QStringLiteral("hiding"), 1);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(coverPanelMode(*registry), QStringLiteral("auto-hide"));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|48|autohide"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 48);
    // Where along the edge it stands and how long, as the panel's settings
    // say: at the start, 8 px in, at least 720 long, and as long as its
    // widgets ask (736 here) up to 8 px from the screen's end.
    QCOMPARE(bus.shell.place(), QStringLiteral("left|8|custom|720|784|736"));

    // Set to Always visible in Plasma just as its edit mode opens, before
    // Arch Dock has read where the editing began (as when a pass over the
    // panels holds that up): not taken, and put back, although the hiding
    // Arch Dock itself last set is the panel's own. The passes the hiding
    // taken above started are over first, as each of them would put it back.
    QVERIFY(panelPassesOver(window));
    bus.shell.host.values.insert(QStringLiteral("hiding"), 0);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|48|autohide"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("auto-hide"));
}

// Arch Dock's own hiding is never taken for Plasma's: a panel set to Hide
// for maximized windows, hidden over a maximized window, goes through an
// editing in Plasma's own settings; a change of the windows meanwhile leaves
// it to Plasma, and afterwards it keeps its setting and follows the windows
// again. A switched-off panel stays off, whatever Plasma's settings set.
void PanelWindowCapabilityTest::ownHidingIsNotTakenForAPlasmaEdit()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(registry && windows);
    QVERIFY(holdEditedPanel(window, *registry, {{QStringLiteral("visibilityMode"), QStringLiteral("cover")}}));
    WindowItem big = coverTestWindow(QStringLiteral("big"), true, true);
    windows->setWindows({big});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));

    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    const int writes = bus.shell.hidingWrites;
    big.minimized = true;
    windows->setWindows({big});
    QTest::qWait(600);
    QCOMPARE(bus.shell.hidingWrites, writes);
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));

    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(bottomValue(*registry, QStringLiteral("visible")).toBool());

    // Hidden over the maximized window again, then switched off and on in
    // Panel Studio while the editing goes on: the hiding Arch Dock gives it
    // meanwhile (shown, while it is edited) is not taken for one Plasma's
    // settings set, and the panel follows the windows again afterwards.
    big.minimized = false;
    windows->setWindows({big});
    QTRY_COMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    for (const bool on : {false, true})
    {
        QVERIFY(window.applyPanelSettingsTransaction(
                          QStringLiteral("bottom"),
                          registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision,
                          {{QStringLiteral("visible"), on}})
                    .value(QStringLiteral("success")).toBool());
    }
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    // The passes switching it off and on started are over first, the panel
    // left to Plasma through them; then the editing ends.
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));

    // Switched off: hidden whatever the windows say; Plasma's settings set
    // it to Always visible meanwhile.
    QVERIFY(registry->updatePanelChecked(QStringLiteral("bottom"),
                                         {{QStringLiteral("visible"), false}}));
    big.minimized = false;
    windows->setWindows({big, coverTestWindow(QStringLiteral("other"), false, false)});
    QTRY_COMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    QVERIFY(panelPassesOver(window));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("hiding"), 0);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    QTRY_COMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    QCOMPARE(coverPanelMode(*registry), QStringLiteral("cover"));
    QVERIFY(!bottomValue(*registry, QStringLiteral("visible")).toBool());
}

// A change Plasma's own settings make of a panel waits while Panel Studio
// shows an unsaved change of the panel, a preset is tried on it or it is
// being removed, and Arch Dock leaves the panel as Plasma made it meanwhile.
// When the change in Panel Studio is cancelled, the trial is not kept or the
// removal is undone, what Plasma changed is the panel's (also when the edit
// mode opened while the removal waited). An edge or a thickness Panel
// Studio's Apply or a kept trial gives the panel meanwhile comes after
// Plasma's change, so the panel keeps that.
void PanelWindowCapabilityTest::plasmaEditsWaitForStudioTrialsAndRemovals()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *trials = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && trials);
    QVERIFY(holdEditedPanel(window, *registry));
    const QString bottom = QStringLiteral("bottom");
    const auto showDraft = [&](const QVariantMap &values)
    {
        return window.previewPanelSettingsEditorDraft(
                   bottom, registry->panelDefinition(bottom)->settingsRevision, values, {},
                   QStringLiteral("studio"))
            .value(QStringLiteral("previewShown")).toBool();
    };
    // Panel Studio shows the panel 84 thick; in Plasma's edit mode it is
    // moved to the left, 92 thick. While the change in Panel Studio is
    // shown, the panel stays as Plasma made it, even when the change
    // becomes 88 thick; cancelled, the panel takes what Plasma changed.
    QVERIFY(showDraft({{QStringLiteral("height"), 84}}));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|84|none"));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 2}, {QStringLiteral("height"), 92}}));
    QVERIFY(showDraft({{QStringLiteral("height"), 88}}));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|none"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    window.clearPanelSettingsPreview();
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("left"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 92);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|none"));

    // The change in Panel Studio cancelled while Plasma's edit mode is still
    // open: the panel is left as Plasma has it, and takes that once the
    // edit mode closes.
    QVERIFY(panelPassesOver(window));
    QVERIFY(showDraft({{QStringLiteral("width"), 100}}));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("left|100|none"));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 1}, {QStringLiteral("height"), 70}}, false));
    window.clearPanelSettingsPreview();
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|70|none"));
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 70);
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 720);

    // Made 90 thick in Plasma while Panel Studio shows a change of the
    // icons; Panel Studio's Apply then makes the panel 80 thick. Applied
    // after Plasma's change, 80 is what the panel keeps.
    QVERIFY(panelPassesOver(window));
    QVERIFY(showDraft({{QStringLiteral("iconSize"), 40}}));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("height"), 90}}));
    const QVariantMap applied{{QStringLiteral("iconSize"), 40}, {QStringLiteral("height"), 80}};
    QVERIFY(showDraft(applied));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|90|none"));
    const QVariantMap studioApply = window.applyPanelSettingsTransaction(
        bottom, registry->panelDefinition(bottom)->settingsRevision, applied);
    QVERIFY2(studioApply.value(QStringLiteral("success")).toBool(),
             qPrintable(studioApply.value(QStringLiteral("errorCode")).toString()));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|80|none"));
    QTest::qWait(600);
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 80);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|80|none"));

    // A preset tried on the panel (it places the panel along the bottom, 76
    // thick); meanwhile the panel is moved to the left in Plasma, 96 thick,
    // and the trial made 84 thick. The trial ended without being kept, the
    // panel takes what Plasma changed.
    QVERIFY(panelPassesOver(window));
    bus.shell.panelType = bottomValue(*registry, QStringLiteral("type")).toString();
    const QVariantMap preset{{QStringLiteral("kind"), QStringLiteral("panel")},
                             {QStringLiteral("presetId"), QStringLiteral("obsidian-glass-dock")},
                             {QStringLiteral("panelId"), bottom}};
    QVariantMap trial = trials->beginPreview(preset);
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    // A failed check below still ends the trial.
    const auto endTrial = qScopeGuard([&] {
        if (trials->active())
        {
            trials->cancel();
        }
    });
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 2}, {QStringLiteral("height"), 96}}));
    trial = trials->updateDraft({{QStringLiteral("height"), 84}});
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|96|none"));
    // The trial left the panel's dock another type, as a preset of another
    // type does: that, unlike the placement, is put back.
    bus.shell.panelType = QStringLiteral("launcher");
    trial = trials->cancel();
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("left"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 96);
    QCOMPARE(bus.shell.panelType, QStringLiteral("hybrid"));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|96|none"));

    // Tried again (along the bottom again) and made 100 thick in Plasma
    // meanwhile, then kept: keeping the trial comes after Plasma's change,
    // so the panel keeps the preset's 76.
    QVERIFY(panelPassesOver(window));
    trial = trials->beginPreview(preset);
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("height"), 100}}));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|100|none"));
    trial = trials->applyAsActive();
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    QTest::qWait(600);
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 76);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));

    // Moved to the top in Plasma's edit mode and removed there, the edit
    // mode closed, then brought back with Plasma's Undo: the panel takes the
    // move at once (the removal's own check comes only every 5 s). So it
    // does when Undo comes while the edit mode is still open, and when the
    // edit mode opened while the removal waited.
    QVERIFY(panelPassesOver(window));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 0}}, false));
    window.panelRemovalRequested(bottom, true);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTest::qWait(600);
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bus.shell.held(), QStringLiteral("top|76|none"));
    window.panelRemovalRequested(bottom, false);
    QTRY_COMPARE_WITH_TIMEOUT(bottomValue(*registry, QStringLiteral("edge")).toString(),
                              QStringLiteral("top"), 1000);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("top|76|none"));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 1}}, false));
    window.panelRemovalRequested(bottom, true);
    window.panelRemovalRequested(bottom, false);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    window.panelRemovalRequested(bottom, true);
    QVERIFY(editInPlasma(window, bus.shell, {}, false));
    window.panelRemovalRequested(bottom, false);
    bus.shell.host.values.insert(QStringLiteral("edge"), 0);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE_WITH_TIMEOUT(bottomValue(*registry, QStringLiteral("edge")).toString(),
                              QStringLiteral("top"), 1000);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("top|76|none"));
}

// A change Plasma's own settings make of a panel outlives the panel's Arch
// Dock widget, which Plasma deletes once its removal can no longer be
// undone: the widget is put back at once, and the editing goes on until
// the new widget says whether Plasma's edit mode is still open, or for a
// while, also when it says so while it is being put in. Where Plasma
// refuses the widget, the editing ends then, and a recovery puts the
// widget back once the editing is taken, also when it took nothing. A
// Plasma restart ends an editing: what it changed is put back from the
// panel's settings after the restart, and the new Plasma's widget
// reporting the edit mode closed takes nothing.
void PanelWindowCapabilityTest::plasmaEditsOutliveTheirWidgetNotPlasma()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    // A removal reported here is not taken for one reported while Plasma
    // or Arch Dock was starting, which is only watched for a while.
    qputenv("ARCHDOCK_START_GRACE_MS", "1");
    const auto startGrace = qScopeGuard([] { qunsetenv("ARCHDOCK_START_GRACE_MS"); });
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    QVERIFY(holdEditedPanel(window, *registry));
    const QString bottom = QStringLiteral("bottom");
    const auto edge = [&registry]
    {
        return bottomValue(*registry, QStringLiteral("edge")).toString();
    };
    const auto editModeHeld = [&window, &bottom]
    {
        return window.panelInteractionGuards(bottom).value(QStringLiteral("editMode")).toBool();
    };
    // The widget removed in Plasma's edit mode and deleted by Plasma; the
    // removal is looked at every 5 s.
    const auto widgetDeleted = [&window, &bus, &bottom]
    {
        window.panelRemovalRequested(bottom, true);
        bus.shell.dockPresent = false;
    };
    const auto showDraft = [&window, &registry, &bottom]
    {
        return window.previewPanelSettingsEditorDraft(
                   bottom, registry->panelDefinition(bottom)->settingsRevision,
                   {{QStringLiteral("iconSize"), 40}}, {}, QStringLiteral("studio"))
            .value(QStringLiteral("previewShown")).toBool();
    };

    // Moved to the left in Plasma's edit mode, the pointer over the panel,
    // and its widget deleted while the edit mode stays open: the widget is
    // put back at once, and the editing goes on, the panel holding only the
    // edit mode of what the old widget held; the new widget reports the
    // edit mode open. A move to the top meanwhile stays, through the
    // screen's free area changing, the recovery the removal's check asked
    // for and the while a new widget is waited for. The edit mode closed,
    // the panel takes the move.
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 2}}, false));
    QVERIFY(window.reportPanelInteractionGuards(
        bottom, {{QStringLiteral("editMode"), true}, {QStringLiteral("pointerInside"), true}}));
    widgetDeleted();
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.dockAttaches, 1, 10000);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeDockAppletId")).toInt(), 43);
    QVERIFY(editModeHeld());
    QVERIFY(!window.panelInteractionGuards(bottom).value(QStringLiteral("pointerInside")).toBool());
    QVERIFY(window.reportPanelInteractionGuards(bottom, plasmaEditing));
    bus.shell.host.values.insert(QStringLiteral("edge"), 0);
    screenAreaChanges();
    QTest::qWait(11000);
    QCOMPARE(bus.shell.held(), QStringLiteral("top|76|none"));
    QCOMPARE(edge(), bottom);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE(edge(), QStringLiteral("top"));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("top|76|none"));

    // Moved to the left, its widget deleted, and the new widget never
    // reports: after a while the editing is over as far as Arch Dock can
    // know, and the panel takes the move.
    QVERIFY(panelPassesOver(window));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 2}}, false));
    widgetDeleted();
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.dockAttaches, 2, 10000);
    QTest::qWait(600);
    QCOMPARE(edge(), QStringLiteral("top"));
    QVERIFY(editModeHeld());
    QTRY_COMPARE_WITH_TIMEOUT(edge(), QStringLiteral("left"), 15000);
    QVERIFY(!editModeHeld());
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|76|none"));

    // Moved to the top in Plasma's edit mode, and Plasma restarts before
    // the edit mode closes: the recovery after the restart puts the panel
    // back on the left, and the new Plasma's widget reporting the edit
    // mode closed takes nothing.
    QVERIFY(panelPassesOver(window));
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 0}}, false));
    QVERIFY(bus.plasmaLeaves());
    QVERIFY(bus.plasmaReturns());
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.held(), QStringLiteral("left|76|none"), 8000);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTest::qWait(600);
    QCOMPARE(edge(), QStringLiteral("left"));
    QCOMPARE(bus.shell.held(), QStringLiteral("left|76|none"));

    // Panel Studio shows a change of the panel's icons. Moved to the bottom
    // in Plasma's edit mode and its widget deleted: the widget is put back
    // at once all the same. The new widget reports the edit mode closed,
    // and the move waits for Panel Studio, then is taken.
    QVERIFY(panelPassesOver(window));
    QVERIFY(showDraft());
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 1}}, false));
    widgetDeleted();
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.dockAttaches, 3, 10000);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTest::qWait(600);
    QCOMPARE(edge(), QStringLiteral("left"));
    window.clearPanelSettingsPreview();
    QTRY_COMPARE(edge(), bottom);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));

    // Plasma refuses the widget put back while Panel Studio shows a change
    // of the panel, the editing having changed nothing (only the widget
    // was removed): the editing ends then, and waits for Panel Studio past
    // the recovery the removal's check asked for, which leaves the panel
    // alone meanwhile. Taken once Panel Studio's change is cancelled, it
    // takes nothing, so nothing else asks for a recovery: the one asked
    // for the refused widget puts it back.
    QVERIFY(panelPassesOver(window));
    QVERIFY(showDraft());
    QVERIFY(editInPlasma(window, bus.shell, {}, false));
    bus.shell.refusesDock = true;
    widgetDeleted();
    QTRY_VERIFY_WITH_TIMEOUT(!editModeHeld(), 10000);
    bus.shell.refusesDock = false;
    QTest::qWait(5600);
    QCOMPARE(bus.shell.dockAttaches, 3);
    window.clearPanelSettingsPreview();
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.dockAttaches, 4, 10000);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeDockAppletId")).toInt(), 46);
    QCOMPARE(edge(), bottom);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));

    // Moved to the left in Plasma's edit mode, its widget deleted, and the
    // new widget reporting the edit mode open while it is being put in, as
    // when the removal's check runs inside a recovery pass, during which
    // Arch Dock answers its calls: the editing goes on all the same, past
    // the while a new widget is waited for. The edit mode closed, the
    // panel takes the move.
    QVERIFY(panelPassesOver(window));
    bool reportedWhilePutIn = false;
    bus.shell.whileDockPutIn = [&window, &bottom, &reportedWhilePutIn]
    {
        reportedWhilePutIn = window.reportPanelInteractionGuards(bottom, plasmaEditing);
    };
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 2}}, false));
    widgetDeleted();
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.dockAttaches, 5, 10000);
    bus.shell.whileDockPutIn = {};
    QVERIFY(reportedWhilePutIn);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeDockAppletId")).toInt(), 47);
    QTest::qWait(11000);
    QVERIFY(editModeHeld());
    QCOMPARE(edge(), bottom);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|76|none"));
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE(edge(), QStringLiteral("left"));
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|76|none"));
}

// A change Plasma's own settings make of a panel, in an editing whose
// beginning was read, waits while a profile is applied or waits to be
// recovered, and is taken once profiles are settled (an editing that
// begins meanwhile is read only then, so what it changed before is put
// back). An update under way does not hold it up (Arch Dock following
// Plasma is no change made in Arch Dock), and the update's restart waits
// while Arch Dock asks Plasma about it.
void PanelWindowCapabilityTest::plasmaEditsWaitForProfilesNotForUpdates()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    QVERIFY(registry && profiles);
    QVERIFY(holdEditedPanel(window, *registry));
    const QString bottom = QStringLiteral("bottom");

    // The record of a profile apply cut short is found while Plasma's edit
    // mode is open: putting it right is refused while the edit mode is
    // open, so profiles wait to be recovered. Meanwhile the panel is moved
    // to the left in Plasma, 92 thick, and the edit mode closes: the
    // change waits too. With the record gone, the recovery finds nothing
    // to put right, profiles are settled, and the panel takes the change.
    const QString journal = ArchDock::ProfileApplyTransaction::defaultJournalPath();
    const auto dropJournal = qScopeGuard([&journal] { QFile::remove(journal); });
    const QVariantMap panel = registry->panelDefinition(bottom)->toPersistedMap();
    const QVariantMap cutShort{
        {QStringLiteral("format"), QStringLiteral("org.archdock.profile-apply")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("state"), QStringLiteral("APPLYING")},
        {QStringLiteral("sessionId"), QStringLiteral("6f9619ff-8b86-d011-b42d-00c04fc964ff")},
        {QStringLiteral("profileId"), QStringLiteral("cut-short")},
        {QStringLiteral("backup"),
         QVariantList{QVariantMap{{QStringLiteral("definition"), panel},
                                  {QStringLiteral("hostState"), QVariantMap{}},
                                  {QStringLiteral("removed"), false},
                                  {QStringLiteral("touched"), false}}}},
        {QStringLiteral("candidates"), QVariantList{panel}},
        {QStringLiteral("created"), QVariantMap{}},
        {QStringLiteral("errorCode"), QString()},
        {QStringLiteral("rollbackErrors"), QVariantList{}},
        {QStringLiteral("diagnostics"), QVariantList{}},
    };
    QVERIFY(QDir().mkpath(QFileInfo(journal).absolutePath()));
    QFile written(journal);
    QVERIFY(written.open(QIODevice::WriteOnly));
    QVERIFY(written.write(QJsonDocument::fromVariant(cutShort).toJson(QJsonDocument::Compact)) > 0);
    written.close();
    QVERIFY(editInPlasma(window, bus.shell, {}, false));
    const QVariantMap refused = profiles->recoverInterruptedApply();
    QCOMPARE(refused.value(QStringLiteral("errorCode")).toString(), QStringLiteral("edit-mode-active"));
    QVERIFY(profiles->active());
    bus.shell.host.values.insert(QStringLiteral("edge"), 2);
    bus.shell.host.values.insert(QStringLiteral("height"), 92);
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTest::qWait(600);
    QCOMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|none"));
    QVERIFY(QFile::remove(journal));
    const QVariantMap recovered = profiles->recoverInterruptedApply();
    QVERIFY2(recovered.value(QStringLiteral("success")).toBool(),
             qPrintable(recovered.value(QStringLiteral("errorCode")).toString()));
    QVERIFY(!profiles->active());
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("left"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("width")).toInt(), 92);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("left|92|none"));

    // Update Now pressed while Plasma's edit mode is open: the panel moved
    // back to the bottom there, 84 thick, still takes that, and while
    // Arch Dock asks Plasma about it a change is counted as under way.
    QVERIFY(panelPassesOver(window));
    QVERIFY(editInPlasma(window, bus.shell, {}, false));
    ArchDock::Updates::UpdateHold::take();
    const auto release = qScopeGuard([] { ArchDock::Updates::UpdateHold::release(); });
    bus.shell.host.values.insert(QStringLiteral("edge"), 1);
    bus.shell.host.values.insert(QStringLiteral("height"), 84);
    bus.shell.mostChangesUnderWay = 0;
    QVERIFY(window.reportPanelInteractionGuards(bottom, {}));
    QTRY_COMPARE(bottomValue(*registry, QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("height")).toInt(), 84);
    QVERIFY(bus.shell.mostChangesUnderWay > 0);
    QCOMPARE(ArchDock::Updates::UpdateHold::changesUnderWay(), 0);
    QTest::qWait(600);
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|84|none"));
}

namespace
{
// Plasma's edit mode open on the panel the stand-in holds, as a row of
// plasmaEditsKeepTheSpotAndLength changes it meanwhile: through Plasma's own
// setters on the stand-in (Plasma's panel played), and through Panel
// Studio's Apply.
struct PlasmaEditing
{
    PanelWindow &window;
    PanelRegistry &registry;
    StandInPlasmaShell &shell;

    // Panel Studio applies `values` to the panel.
    bool apply(const QVariantMap &values)
    {
        const auto definition = registry.panelDefinition(shell.heldPanel);
        return definition &&
            window.applyPanelSettingsTransaction(shell.heldPanel, definition->settingsRevision, values)
                .value(QStringLiteral("success")).toBool();
    }
};
// A row of plasmaEditsKeepTheSpotAndLength: what it changes while Plasma's
// edit mode is open, and a preset tried on the panel meanwhile (none for
// most rows): started before the edit mode opens, as Arch Dock starts none
// while it is open, and kept once it has closed, what the editing changed
// waiting for the trial to end.
struct PlasmaEditingSteps
{
    std::function<bool(PlasmaEditing &)> change;
    QString presetKept;
};

// Whether `seen` is `expected`, both "a|b|c", a part of `expected` that is
// "*" matching whatever is there.
bool sameButAny(const QString &seen, const QString &expected)
{
    const QStringList have = seen.split(QLatin1Char('|'));
    const QStringList want = expected.split(QLatin1Char('|'));
    if (have.size() != want.size())
    {
        return false;
    }
    for (qsizetype index = 0; index < want.size(); ++index)
    {
        if (want.at(index) != QLatin1String("*") && want.at(index) != have.at(index))
        {
            return false;
        }
    }
    return true;
}

// The top panel held by the stand-in's Plasma panel, along the top edge,
// 600 long, centred and its length its own (`values` change any of that),
// with Plasma's own panel played; the bottom panel a bar of Arch Dock's own
// at the start of the bottom edge, 76 long, so that Arch Dock's usual place
// at that corner counts the bar (92 px in from the corner: 8 + 76 + 8) and
// a centred panel's counts nothing (8). Plasma's panel is then as long as
// its widgets ask, as Plasma's own binding makes it. Returns once Arch
// Dock's passes over its panels are over.
bool holdTopPanelInPlasma(PanelWindow &window, PanelRegistry &registry, StandInPlasmaShell &shell,
                          const QVariantMap &values)
{
    shell.playsPlacement = true;
    shell.host.playsPlasma = true;
    shell.heldPanel = QStringLiteral("top");
    QVariantMap own{{QStringLiteral("edge"), QStringLiteral("top")}, {QStringLiteral("width"), 600}};
    own.insert(values);
    if (!registry.updatePanelChecked(QStringLiteral("bottom"), {{QStringLiteral("visible"), false},
                                                                {QStringLiteral("alignment"), QStringLiteral("start")},
                                                                {QStringLiteral("width"), 76}}) ||
        !window.showEdgePanelAsBar(QStringLiteral("bottom")) ||
        !holdEditedPanel(window, registry, own, QStringLiteral("top")))
    {
        return false;
    }
    shell.host.setEditMode(false);
    return panelPassesOver(window);
}

// An edge panel's settings (the top panel's, say): its edge, alignment, own
// offset, width, height and whether it fits its content (true), fills its
// edge (fill) or has a length of its own (false),
// "top|start|92|600|76|false".
QString edgePanelSettings(PanelRegistry &registry, const QString &panelId)
{
    const auto definition = registry.panelDefinition(panelId);
    if (!definition)
    {
        return {};
    }
    const ArchDock::PanelPlacementDefinition &placement = definition->placement;
    return QStringLiteral("%1|%2|%3|%4|%5|%6")
        .arg(placement.edge, placement.alignment,
             placement.offset ? QString::number(*placement.offset) : QStringLiteral("none"))
        .arg(placement.width)
        .arg(placement.height)
        .arg(placement.dynamic ? QStringLiteral("true")
             : placement.lengthMode.value_or(QString()) == QLatin1String("fill") ? QStringLiteral("fill")
                                                                                  : QStringLiteral("false"));
}
}

// What Plasma's own edit mode and panel settings change of where a panel
// stands along its edge and how long it is, played as Plasma 6.8 does it: the
// panel keeps the place and length Plasma shows when the editing ends (its
// alignment, its exact spot as its own offset past the usual place, its
// length set, fitting its content or filling its edge), and Arch Dock then
// places Plasma's panel there itself. A panel set to a length is placed
// with that length as Plasma's shorter limit and the room ahead of it, up
// to 8 px from the screen's end or another panel, as the longer one, so it
// grows with its widgets: only the shorter limit's handle sets its length
// then, and a move to another edge sets none. A move to another screen is
// put back.
// Panel Studio or a preset changing the same thing during the editing
// wins over the editing's earlier change of it, and only of it. Each row
// starts afresh: the panel, then Plasma's edit mode opened, the row's
// changes, closed. Plasma's alignments are left, center and right (0-2), its
// lengths fit, custom and fill (0-2).
void PanelWindowCapabilityTest::plasmaEditsKeepTheSpotAndLength_data()
{
    QTest::addColumn<QVariantMap>("start");
    QTest::addColumn<PlasmaEditingSteps>("edit");
    QTest::addColumn<QString>("settings");
    QTest::addColumn<QString>("plasma");

    using Host = ArchDockTest::FakePlasmaHost;
    const auto inPlasma = [](const std::function<void(Host &)> &change, const QString &presetKept = {})
    {
        return PlasmaEditingSteps{[change](PlasmaEditing &editing) {
            change(editing.shell.host);
            return true;
        }, presetKept};
    };
    const auto thenStudio = [](const std::function<void(Host &)> &change, const QVariantMap &values)
    {
        return PlasmaEditingSteps{[change, values](PlasmaEditing &editing) {
            change(editing.shell.host);
            return editing.apply(values);
        }, {}};
    };
    const auto studioThen = [](const QVariantMap &values, const std::function<void(Host &)> &change)
    {
        return PlasmaEditingSteps{[values, change](PlasmaEditing &editing) {
            const bool applied = editing.apply(values);
            change(editing.shell.host);
            return applied;
        }, {}};
    };
    // Plasma's change, then Panel Studio's Applies one after another, with
    // `between` played in Plasma after the one numbered `betweenAfter` (the
    // first is 0).
    const auto thenStudioAgain = [](const std::function<void(Host &)> &change, const QList<QVariantMap> &applies,
                                    const std::function<void(Host &)> &between = {}, qsizetype betweenAfter = 0)
    {
        return PlasmaEditingSteps{[change, applies, between, betweenAfter](PlasmaEditing &editing) {
            change(editing.shell.host);
            bool applied = true;
            for (qsizetype index = 0; index < applies.size(); ++index)
            {
                applied = editing.apply(applies.at(index)) && applied;
                if (index == betweenAfter && between)
                {
                    between(editing.shell.host);
                }
            }
            return applied;
        }, {}};
    };
    const QVariantMap centred;
    const QVariantMap atTheStart{{"alignment", "start"}};
    const QVariantMap pastTheUsualPlace{{"alignment", "start"}, {"offset", 92}};
    // 177 px in from the corner: the panel, 446 px long while Plasma's edit
    // mode is open (its widgets, the configure button's room and the
    // floating gap), has its middle at the edge's middle.
    const QVariantMap nextToTheMiddle{{"alignment", "start"}, {"offset", 169}};
    const QVariantMap fitting{{"dynamic", true}};
    const QVariantMap fittingAtTheStart{{"alignment", "start"}, {"dynamic", true}};

    // The settings, then Plasma's panel: "edge|thickness|alignment|offset|
    // length mode|lower and upper length limits|length shown".
    // Some rows drag Plasma's position handle to a place no person's drag
    // reaches, one only a script sets (rows 2, 11, 12, 18, 19, 24, 26, 28,
    // 31, 35, 36, 37, 42, 50, 52 and 53): a 600 px panel 100 px from the
    // start of the 800 px edge would have its middle at the edge's middle,
    // where Plasma's ruler centres the panel, and one whose middle would lie
    // further past it is named from the other end. There the stand-in's
    // drag moves at most the longer length limit, as Plasma's offset setter
    // does for a script's setting of the place too; that sets no length, and
    // Arch Dock puts the limit back to the room ahead of the panel.
    QTest::newRow("1 alignment alone") << centred << inPlasma([](Host &host) { host.chooseAlignment(0); })
        << "top|start|none|600|76|false" << "top|76|left|8|custom|600|784|600";
    QTest::newRow("2 position at the start") << atTheStart
        << inPlasma([](Host &host) { host.dragPositionHandle(0, 100); })
        << "top|start|92|600|76|false" << "top|76|left|100|custom|600|692|600";
    QTest::newRow("3 position at the end, then fill") << centred
        << inPlasma([](Host &host) { host.dragPositionHandle(2, 50); host.setLengthMode(2); })
        << "top|end|42|600|76|fill" << "top|76|right|50|fill|600|600|800";
    QTest::newRow("4 to the middle") << pastTheUsualPlace << inPlasma([](Host &host) { host.snapToMiddle(); })
        << "top|center|none|600|76|false" << "top|76|center|8|custom|600|784|600";
    QTest::newRow("5 fit content") << centred << inPlasma([](Host &host) { host.setLengthMode(0); })
        << "top|center|none|600|76|true" << "top|76|center|8|fit|48|4096|416";
    QTest::newRow("6 a length of its own") << fitting << inPlasma([](Host &host) { host.setLengthMode(1); })
        << "top|center|none|416|76|false" << "top|76|center|8|custom|416|784|416";
    // A limit moved on Plasma's ruler. The shorter one sets the panel's
    // length, even where Plasma shows the panel no shorter as its widgets
    // ask more; the longer one sets none and goes back to the room ahead of
    // the panel.
    QTest::newRow("7 longer limit further in, the panel within it") << centred
        << inPlasma([](Host &host) { host.setMaximumLength(700); })
        << "top|center|none|600|76|false" << "top|76|center|8|custom|600|784|600";
    QTest::newRow("8 shorter limit further in") << centred
        << inPlasma([](Host &host) { host.setMinimumLength(300); })
        << "top|center|none|300|76|false" << "top|76|center|8|custom|300|784|416";
    // Moved across: a move sets no length, so the panel keeps its own
    // 720 px, and Plasma is asked for the whole 600 px side, as for any
    // length longer than its side (row 82).
    QTest::newRow("9 moved across") << QVariantMap{{"width", 720}}
        << inPlasma([](Host &host) { host.setLocation(2); })
        << "left|center|none|76|720|false" << "left|76|center|0|custom|600|600|600";
    QTest::newRow("10 moved along, to the bar's edge") << atTheStart
        << inPlasma([](Host &host) { host.setLocation(1); })
        << "bottom|start|-84|600|76|false" << "bottom|76|left|92|custom|600|700|600";
    // A move to another screen goes back whole, a position given with it
    // too.
    QTest::newRow("11 moved to another screen") << centred
        << inPlasma([](Host &host) { host.dragPositionHandle(0, 100); host.values.insert("screen", 1); })
        << "top|center|none|600|76|false" << "top|76|center|8|custom|600|784|600";
    QTest::newRow("12 position, then the alignment") << atTheStart
        << inPlasma([](Host &host) { host.dragPositionHandle(0, 100); host.chooseAlignment(2); })
        << "top|end|-8|600|76|false" << "top|76|right|0|custom|600|792|600";
    // Plasma's position handle cannot take a panel that fitted its content
    // to the middle (its upper limit, 4096, holds it), so the menu's Centre
    // does, which before any drag sets the alignment alone.
    QTest::newRow("13 a length of its own, then the middle") << fittingAtTheStart
        << inPlasma([](Host &host) { host.setLengthMode(1); host.chooseAlignment(1); })
        << "top|center|none|416|76|false" << "top|76|center|8|custom|416|784|416";
    // The preset stands in the middle of the bottom edge, where it would
    // stand over the bar at the start: it leaves the middle for the room
    // past the bar and, longer than that room, stands at its far end, 8 px
    // from the screen's end, over the bar as little as it can.
    QTest::newRow("16 alignment, then a preset kept") << pastTheUsualPlace
        << inPlasma([](Host &host) { host.chooseAlignment(2); }, QStringLiteral("obsidian-glass-dock"))
        << "bottom|center|none|720|76|false" << "bottom|76|left|72|custom|720|720|720";
    QTest::newRow("17 longer limit further in, then Studio's alignment") << centred
        << thenStudio([](Host &host) { host.setMaximumLength(500); }, {{"alignment", "end"}})
        << "top|end|none|500|76|false" << "top|76|right|8|custom|500|784|500";
    QTest::newRow("18 position, then Studio's thickness") << atTheStart
        << thenStudio([](Host &host) { host.dragPositionHandle(0, 100); }, {{"height", 90}})
        << "top|start|92|600|90|false" << "top|90|left|100|custom|600|692|600";
    // Panel Studio first, then Plasma: Plasma's later change of the place
    // wins where it moved the panel, measured from the side Plasma measures
    // it from.
    QTest::newRow("19 Studio's alignment, then a position") << atTheStart
        << studioThen({{"alignment", "end"}}, [](Host &host) { host.dragPositionHandle(0, 150); })
        << "top|start|142|600|76|false" << "top|76|left|150|custom|600|642|600";
    // Studio's place or length set after a move in Plasma: the move is taken,
    // Studio's setting kept on the new edge.
    QTest::newRow("21 moved along, then Studio's offset") << atTheStart
        << thenStudio([](Host &host) { host.setLocation(1); }, {{"offset", 40}})
        << "bottom|start|40|600|76|false" << "bottom|76|left|132|custom|600|660|600";
    QTest::newRow("22 moved across, then Studio's width") << QVariantMap{{"width", 720}}
        << thenStudio([](Host &host) { host.setLocation(2); }, {{"width", 500}})
        << "left|center|none|76|500|false" << "left|76|center|8|custom|500|584|500";
    // Moved across where Plasma keeps a length for side edges that happens to
    // be the panel's old thickness: a move sets no length, so the panel
    // keeps its own 720 px, not that one.
    QTest::newRow("25 moved across, as long there as it was thick") << QVariantMap{{"width", 720}}
        << inPlasma([](Host &host) {
               host.stored["Vertical600"].insert("maxLength", 76);
               host.stored["Vertical600"].insert("minLength", 76);
               host.setLocation(2);
           })
        << "left|center|none|76|720|false" << "left|76|center|0|custom|600|600|600";
    // Studio's edge chosen after a change in Plasma along the edge Plasma
    // still holds the panel on: the change is kept on the edge chosen, as on
    // a move along. After Plasma moved the panel to another edge, chosen
    // that very edge, the panel keeps what Plasma gave it there.
    QTest::newRow("26 position, then Studio's edge") << atTheStart
        << thenStudio([](Host &host) { host.dragPositionHandle(0, 100); }, {{"edge", "bottom"}})
        << "bottom|start|8|600|76|false" << "bottom|76|left|100|custom|600|692|600";
    QTest::newRow("28 moved along, position, then Studio's same edge") << atTheStart
        << thenStudio([](Host &host) { host.setLocation(1); host.dragPositionHandle(0, 150); },
                      {{"edge", "bottom"}})
        << "bottom|start|58|600|76|false" << "bottom|76|left|150|custom|600|642|600";
    QTest::newRow("29 moved across, a length on the ruler, then Studio's same edge") << QVariantMap{{"width", 720}}
        << thenStudio([](Host &host) { host.setLocation(2); host.setMaximumLength(400); }, {{"edge", "left"}})
        << "left|center|none|76|400|false" << "left|76|center|8|custom|400|584|416";
    // Two of Studio's edges in one editing: the last one chosen says it.
    // Chosen yet another edge first and then the one Plasma moved the panel
    // to, the panel keeps the length and the spot Plasma gave it there.
    QTest::newRow("30 moved across, a length on the ruler, Studio's other edge, then Plasma's")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.setMaximumLength(400); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "left"}}})
        << "left|center|none|76|400|false" << "left|76|center|8|custom|400|584|416";
    // Taken back to the edge the editing began on before the last edge is
    // chosen, and moved or given a length along it there: the panel takes
    // that, as it does where Studio chose no edge before the last.
    QTest::newRow("37 moved across, Studio's other edge, moved back, a position, then a third edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); host.dragPositionHandle(0, 150); })
        << "bottom|start|58|600|76|false" << "bottom|76|left|150|custom|600|642|600";
    QTest::newRow("38 moved across, Studio's other edge, moved back, a length on the ruler, then a third edge")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); host.setMaximumLength(500); })
        << "bottom|center|none|500|76|false" << "bottom|76|center|8|custom|500|616|500";
    // 400 px long, so that it fits along a side edge (600 px here) with room
    // to spare: Plasma's top end there is Arch Dock's End, and 150 px down
    // from it is 142 past the usual place (a place only a script sets:
    // dragged there, the panel's middle would pass the edge's middle, and
    // Plasma's ruler names such a place from the bottom end).
    QTest::newRow("35 moved across, a position, Studio's other edge, then Plasma's")
        << QVariantMap{{"alignment", "start"}, {"width", 400}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.dragPositionHandle(0, 150); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "left"}}})
        << "left|end|142|76|400|false" << "left|76|left|150|custom|400|442|416";
    // Studio's spot set between its two edges wins over Plasma's earlier
    // one, the edge Plasma moved the panel to chosen last or not; so does
    // Studio's spot set while Plasma held the panel on another edge, where
    // Plasma then took the panel back to the edge the editing began on and
    // Studio chose yet another one. Plasma's panel then stands that far past
    // the usual place, where the old code never placed it.
    QTest::newRow("36 moved across, a position, Studio's other edge and offset, then Plasma's")
        << QVariantMap{{"alignment", "start"}, {"width", 400}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.dragPositionHandle(0, 150); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"offset", 40}},
                            QVariantMap{{"edge", "left"}}})
        << "left|start|40|76|400|false" << "left|76|right|48|custom|400|544|416";
    QTest::newRow("34 moved across, Studio's offset, moved back, then Studio's other edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"offset", 40}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); })
        << "bottom|start|40|600|76|false" << "bottom|76|left|132|custom|600|660|600";
    // So it does where Studio also chose another edge before Plasma took the
    // panel back: the spot set aside then was read along the other edge,
    // and does not come back on the edge the editing began on.
    QTest::newRow("39 moved across, Studio's offset and other edge, moved back, then a third edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"offset", 40}}, QVariantMap{{"edge", "right"}},
                            QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); }, 1)
        << "bottom|start|40|600|76|false" << "bottom|76|left|132|custom|600|660|600";
    // A spot Plasma gave the panel after Studio's, along the edge it moved
    // the panel to and between two of Studio's other edges, says nothing of
    // the edge chosen last: Studio's spot stays.
    QTest::newRow("42 moved across, Studio's offset and other edge, a position, then a third edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"offset", 40}}, QVariantMap{{"edge", "right"}},
                            QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); }, 1)
        << "bottom|start|40|600|76|false" << "bottom|76|left|132|custom|600|660|600";
    // A length set on Plasma's ruler, Studio's Fit content, then the ruler
    // back to the length the panel's settings give it: the length set last
    // is kept and Fit content ends, though the panel's own length is that
    // one already.
    QTest::newRow("44 a length on the ruler, Studio's fit content, then the ruler back") << centred
        << thenStudioAgain([](Host &host) { host.setMaximumLength(500); }, {QVariantMap{{"dynamic", true}}},
                           [](Host &host) { host.setMinimumLength(600); })
        << "top|center|none|600|76|false" << "top|76|center|8|custom|600|784|600";
    // Plasma's ruler moves both length limits when the panel leaves the
    // middle, the length it shows staying as it was: that is no length set,
    // so Studio's length set before it stays. A length set on the ruler after
    // Studio's is taken.
    QTest::newRow("45 shorter limit further in, Studio's width, then a position from the middle") << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(300); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("47 Studio's width, then a length on the ruler") << centred
        << studioThen({{"width", 500}}, [](Host &host) { host.setMaximumLength(450); })
        << "top|center|none|450|76|false" << "top|76|center|8|custom|450|784|450";
    // Studio's Fit content, then a move to another edge: a move sets no
    // length, so Fit content stays.
    QTest::newRow("48 Studio's fit content, then moved across") << centred
        << studioThen({{"dynamic", true}}, [](Host &host) { host.setLocation(2); })
        << "left|center|none|76|600|true" << "left|76|center|8|fit|48|4096|416";
    // Two other edges chosen in Studio before the one Plasma moved the panel
    // to: what the first of them set aside comes back, so the panel keeps
    // the length and the spot Plasma gave it there.
    QTest::newRow("49 moved across, a length on the ruler, Studio's two other edges, then Plasma's")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.setMaximumLength(400); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}},
                            QVariantMap{{"edge", "left"}}})
        << "left|center|none|76|400|false" << "left|76|center|8|custom|400|584|416";
    QTest::newRow("50 moved across, a position, Studio's two other edges, then Plasma's")
        << QVariantMap{{"alignment", "start"}, {"width", 400}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.dragPositionHandle(0, 150); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}},
                            QVariantMap{{"edge", "left"}}})
        << "left|end|142|76|400|false" << "left|76|left|150|custom|400|442|416";
    // Moved along, then Studio's other edge and the one Plasma moved the
    // panel to: the panel stays where Plasma shows it there, as on a move
    // along alone.
    QTest::newRow("51 moved along, Studio's other edge, then Plasma's") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(1); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}}})
        << "bottom|start|-84|600|76|false" << "bottom|76|left|92|custom|600|700|600";
    // Studio's spot set while Plasma held the panel on another edge, a drag
    // after Plasma took the panel back to the edge the editing began on,
    // then Studio's other edge and that first edge last: the drag is kept.
    QTest::newRow("52 moved across, Studio's offset, moved back, a position, Studio's other edge, then the first")
        << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"offset", 40}}, QVariantMap{{"edge", "right"}},
                            QVariantMap{{"edge", "top"}}},
                           [](Host &host) { host.setLocation(0); host.dragPositionHandle(0, 150); })
        << "top|start|142|600|76|false" << "top|76|left|150|custom|600|642|600";
    // Arch Dock does not read Plasma's own moves: what Studio's other edge
    // read along the edge the editing began on stays read there while Plasma
    // moves the panel away and back, so a drag or a length set there
    // afterwards is taken onto the edge chosen last.
    QTest::newRow("53 Studio's offset on another edge, its other edge on the first, moved away and back, a position, "
                  "then a third edge")
        << atTheStart
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               editing.shell.host.setLocation(2);
               const bool offset = editing.apply(QVariantMap{{"offset", 40}});
               editing.shell.host.setLocation(0);
               const bool right = editing.apply(QVariantMap{{"edge", "right"}});
               editing.shell.host.setLocation(1);
               editing.shell.host.setLocation(0);
               editing.shell.host.dragPositionHandle(0, 150);
               return editing.apply(QVariantMap{{"edge", "bottom"}}) && offset && right;
           }, {}}
        << "bottom|start|58|600|76|false" << "bottom|76|left|150|custom|600|642|600";
    QTest::newRow("54 Studio's width on another edge, its other edge on the first, moved away and back, a length on "
                  "the ruler, then a third edge")
        << QVariantMap{{"width", 720}}
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               editing.shell.host.setLocation(2);
               const bool width = editing.apply(QVariantMap{{"width", 500}});
               editing.shell.host.setLocation(0);
               const bool right = editing.apply(QVariantMap{{"edge", "right"}});
               editing.shell.host.setLocation(1);
               editing.shell.host.setLocation(0);
               editing.shell.host.setMaximumLength(400);
               return editing.apply(QVariantMap{{"edge", "bottom"}}) && width && right;
           }, {}}
        << "bottom|center|none|400|76|false" << "bottom|76|center|8|custom|400|616|416";
    // Studio's Fit content, then another length on Plasma's ruler: that
    // length is kept, Fit content off.
    QTest::newRow("55 Studio's fit content, then a length on the ruler") << centred
        << studioThen({{"dynamic", true}}, [](Host &host) { host.setMaximumLength(500); })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    // Studio's Fit content, then a move: Plasma reads back the length limits
    // it keeps for the side edges (300 here, from an earlier time there), or
    // holds the panel to the side's 600, but a move sets no length, so Fit
    // content stays, the panel's own length going with it.
    QTest::newRow("56 Studio's fit content, then moved across to where Plasma keeps another length") << centred
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               editing.shell.host.stored[QStringLiteral("Vertical600")] = {{QStringLiteral("minLength"), 300},
                                                                           {QStringLiteral("maxLength"), 300}};
               const bool fits = editing.apply(QVariantMap{{"dynamic", true}});
               editing.shell.host.setLocation(2);
               return fits;
           }, {}}
        << "left|center|none|76|600|true" << "left|76|center|8|fit|48|4096|416";
    QTest::newRow("57 Studio's fit content, then moved across to a shorter side") << QVariantMap{{"width", 720}}
        << studioThen({{"dynamic", true}}, [](Host &host) { host.setLocation(2); })
        << "left|center|none|76|720|true" << "left|76|center|8|fit|48|4096|416";
    QTest::newRow("58 Studio's width and fit content, then moved along") << centred
        << thenStudioAgain([](Host &) {}, {QVariantMap{{"width", 500}}, QVariantMap{{"dynamic", true}}},
                           [](Host &host) { host.setLocation(1); }, 1)
        << "bottom|center|none|500|76|true" << "bottom|76|center|8|fit|48|4096|416";
    // Plasma's ruler moves both limits towards the length the panel has in
    // its edit mode, the room for its configure button with it: where the
    // lower limit is near the panel's content, the length Plasma shows then
    // changes once the edit mode closes. That is no length set either, as
    // the panel leaves the middle or comes back to it.
    QTest::newRow("59 shorter limit near the content, Studio's width, then a position from the middle")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("60 shorter limit near the content, Studio's fit content, then a position from the middle")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"dynamic", true}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); })
        << "top|start|142|600|76|true" << "top|76|left|150|fit|48|4096|416";
    // (Snapped to the middle from next to it: from further out, the ruler's
    // doubling of the room ahead of the panel would pass the screen's end,
    // where what Plasma does depends on the drag.)
    QTest::newRow("61 shorter limit near the content, Studio's width, then the middle snapped back")
        << nextToTheMiddle
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) { host.snapToMiddle(); })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    // Studio's width, then moved along, Studio's other edge and the one
    // Plasma moved the panel to: what that other edge set aside comes back
    // as read on the edge the editing began on, so the length Plasma shows
    // after the move is taken over Studio's earlier one, as on a move alone.
    QTest::newRow("63 Studio's width, moved along, Studio's other edge, then Plasma's") << centred
        << thenStudioAgain([](Host &) {}, {QVariantMap{{"width", 500}}, QVariantMap{{"edge", "right"}},
                                           QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(1); })
        << "bottom|center|none|600|76|false" << "bottom|76|center|8|custom|600|616|600";
    // A length set aside as read along the edge the editing began on comes
    // back as it was read: the ruler's move of the limits since, as the panel
    // left the middle along another edge, which Plasma keeps back on the
    // first edge, is no length set either.
    QTest::newRow("64 shorter limit near the content, Studio's width, moved along, a position, Studio's other edge, "
                  "moved back, then a third edge")
        << centred
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               editing.shell.host.setMinimumLength(420);
               const bool width = editing.apply(QVariantMap{{"width", 500}});
               editing.shell.host.setLocation(1);
               editing.shell.host.dragPositionHandle(0, 50);
               const bool right = editing.apply(QVariantMap{{"edge", "right"}});
               editing.shell.host.setLocation(0);
               return editing.apply(QVariantMap{{"edge", "left"}}) && width && right;
           }, {}}
        << "left|start|42|76|500|false" << "left|76|right|50|custom|500|542|500";
    // Plasma's ruler moves both length limits each time its position handle
    // takes the panel out of the middle or back to it, and the alignment the
    // panel ends with says nothing of how often; the Alignment menu's own
    // moves of the panel move no limit. Here: off the middle after the menu
    // centred the panel; a lower limit an odd number of pixels from the
    // panel, the half Plasma works out losing its fraction; the menu's
    // centre chosen after a position, which Plasma's ruler turns into a
    // second halving of the limits, leaving the panel where it was (and the
    // panel dragged to that place again); twice back to the middle, the menu
    // taking the panel to the end between (with limits short enough for
    // Plasma's position handle to reach the middle both times). None of it
    // is a length set.
    QTest::newRow("65 shorter limit near the content, Studio's width, Plasma's centre, then a position")
        << pastTheUsualPlace
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) {
                               host.chooseAlignment(1);
                               host.dragPositionHandle(0, 150);
                           })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("70 a limit an odd distance from the panel, Studio's width, then a position from the middle")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(421); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("67 shorter limit near the content, Studio's width, a position, then Plasma's centre")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) {
                               host.dragPositionHandle(0, 150);
                               host.chooseAlignment(1);
                           })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("71 shorter limit near the content, Studio's width, a position, Plasma's centre, then a "
                  "position again")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) {
                               host.dragPositionHandle(0, 150);
                               host.chooseAlignment(1);
                               host.dragPositionHandle(0, 150);
                           })
        << "top|start|142|500|76|false" << "top|76|left|150|custom|500|642|500";
    QTest::newRow("72 limits near the content, Studio's width, the middle, Plasma's start, then the middle again")
        << pastTheUsualPlace
        << thenStudioAgain(
               [](Host &host) {
                   host.setMinimumLength(420);
                   host.setMaximumLength(520);
               },
               {QVariantMap{{"width", 500}}},
               [](Host &host) {
                   host.snapToMiddle();
                   host.chooseAlignment(0);
                   host.snapToMiddle();
               })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    // Arch Dock's own length sets both of Plasma's limits to it, which the
    // ruler cannot move: a few pixels less on the ruler is a length set, and
    // so is a pixel or two.
    QTest::newRow("73 a few pixels shorter on the ruler") << centred
        << inPlasma([](Host &host) { host.setMaximumLength(596); })
        << "top|center|none|596|76|false" << "top|76|center|8|custom|596|784|596";
    QTest::newRow("74 a pixel or two shorter on the ruler") << centred
        << inPlasma([](Host &host) { host.setMaximumLength(598); })
        << "top|center|none|598|76|false" << "top|76|center|8|custom|598|784|598";
    // A thickness set in Plasma on a move to an edge of the other kind is the
    // panel's own, even one equal to the length it had: Plasma gives its
    // sizes for the edge the panel is on.
    QTest::newRow("75 moved to a side edge, as thick as it was long")
        << QVariantMap{{"width", 300}}
        << inPlasma([](Host &host) {
               host.setLocation(2);
               host.values.insert(QStringLiteral("height"), 300);
           })
        << "left|center|none|300|300|false" << "left|300|center|8|custom|300|584|416";
    // Plasma lets a side panel be thicker than it is long, up to half the
    // screen's width. Moved back to the top in Plasma, it keeps its thickness
    // and its length there, and icons of a size chosen by hand stay that size.
    QTest::newRow("76 a thick side panel moved back to the top")
        << QVariantMap{{"edge", "left"}, {"width", 300}, {"height", 200}, {"iconSize", 48}}
        << inPlasma([](Host &host) { host.setLocation(0); })
        << "top|center|none|200|300|false" << "top|300|center|8|custom|200|784|416";
    // What the old code does as well: what the new rules must not change.
    QTest::newRow("14 alignment, then Studio's") << centred
        << thenStudio([](Host &host) { host.chooseAlignment(0); }, {{"alignment", "end"}})
        << "top|end|none|600|76|false" << "top|76|right|8|custom|600|784|600";
    QTest::newRow("15 longer limit further in, then Studio's fit content") << centred
        << thenStudio([](Host &host) { host.setMaximumLength(300); }, {{"dynamic", true}})
        << "top|center|none|600|76|true" << "top|76|center|8|fit|48|4096|416";
    // Plasma's position handle snapped to the middle after Studio's
    // alignment, where Plasma still holds the panel centred, moves nothing:
    // Studio's alignment stays.
    QTest::newRow("20 Studio's alignment, then the middle snapped back") << centred
        << studioThen({{"alignment", "start"}}, [](Host &host) { host.snapToMiddle(); })
        << "top|start|none|600|76|false" << "top|76|left|8|custom|600|784|600";
    // Plasma's configure button makes the panel longer while the edit mode is
    // open, which is no change of its length.
    QTest::newRow("23 shorter limit further in, then Studio's width") << centred
        << thenStudio([](Host &host) { host.setMinimumLength(300); }, {{"width", 700}})
        << "top|center|none|700|76|false" << "top|76|center|8|custom|700|784|700";
    // A move to another screen goes back whole where Studio's edge is set
    // meanwhile, a position given with it too.
    QTest::newRow("24 position on another screen, then Studio's edge") << centred
        << thenStudio([](Host &host) { host.dragPositionHandle(0, 100); host.values.insert("screen", 1); },
                      {{"edge", "bottom"}})
        << "bottom|center|none|600|76|false" << "bottom|76|center|8|custom|600|616|600";
    // After Plasma moved the panel to another edge, what Plasma gave it
    // along that edge says nothing of another edge Studio chose; nor does a
    // spot Plasma gave it there between two of Studio's other edges. (On the
    // bottom edge the 720 px panel stands past the bar, as in row 16.)
    QTest::newRow("27 moved across, then Studio's edge") << QVariantMap{{"width", 720}}
        << thenStudio([](Host &host) { host.setLocation(2); }, {{"edge", "bottom"}})
        << "bottom|center|none|720|76|false" << "bottom|76|left|72|custom|720|720|720";
    QTest::newRow("31 moved across, Studio's other edge, a position, then a third edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.dragPositionHandle(0, 150); })
        << "bottom|start|none|600|76|false" << "bottom|76|left|92|custom|600|700|600";
    // Studio's length set between its two edges wins over Plasma's earlier
    // one, the edge Plasma moved the panel to chosen last or not.
    QTest::newRow("32 moved across, a length on the ruler, Studio's other edge and length, then Plasma's")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.setMaximumLength(400); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"height", 500}},
                            QVariantMap{{"edge", "left"}}})
        << "left|center|none|76|500|false" << "left|76|center|8|custom|500|584|500";
    // So does Studio's length set while Plasma held the panel on another
    // edge, where Plasma then took the panel back to the edge the editing
    // began on and Studio chose yet another one.
    QTest::newRow("33 moved across, Studio's width, moved back, then Studio's other edge")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); host.setMaximumLength(400); },
                           {QVariantMap{{"width", 500}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); })
        << "bottom|center|none|500|76|false" << "bottom|76|center|8|custom|500|616|500";
    // Taken back to the edge the editing began on after Studio chose another
    // edge, and left there as it was: the panel takes nothing of it, and
    // keeps a length Studio set there before.
    QTest::newRow("40 moved across, Studio's other edge, moved back, then a third edge") << atTheStart
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"edge", "right"}}, QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setLocation(0); })
        << "bottom|start|none|600|76|false" << "bottom|76|left|92|custom|600|700|600";
    QTest::newRow("41 Studio's width, moved across, Studio's other edge, moved back, then a third edge")
        << QVariantMap{{"width", 720}}
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               const bool width = editing.apply(QVariantMap{{"width", 500}});
               editing.shell.host.setLocation(2);
               const bool right = editing.apply(QVariantMap{{"edge", "right"}});
               editing.shell.host.setLocation(0);
               return editing.apply(QVariantMap{{"edge", "bottom"}}) && width && right;
           }, {}}
        << "bottom|center|none|500|76|false" << "bottom|76|center|8|custom|500|616|500";
    // A length set on Plasma's ruler after Studio's, along the edge Plasma
    // moved the panel to and between two of Studio's other edges, says
    // nothing of the edge chosen last: Studio's length stays.
    QTest::newRow("43 moved across, Studio's width and other edge, a length on the ruler, then a third edge")
        << QVariantMap{{"width", 720}}
        << thenStudioAgain([](Host &host) { host.setLocation(2); },
                           {QVariantMap{{"width", 500}}, QVariantMap{{"edge", "right"}},
                            QVariantMap{{"edge", "bottom"}}},
                           [](Host &host) { host.setMaximumLength(400); }, 1)
        << "bottom|center|none|500|76|false" << "bottom|76|center|8|custom|500|616|500";
    // The upper limit moved out on Plasma's ruler after Studio's length, the
    // length Plasma shows staying as it was: no length set, Studio's stays.
    QTest::newRow("46 Studio's width, then the upper limit further out") << centred
        << studioThen({{"width", 500}}, [](Host &host) { host.setMaximumLength(700); })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    // Studio's width read the length once the panel had left the middle,
    // its place still read as centred: back in the middle, the limits the
    // ruler doubled are compared with those read then.
    QTest::newRow("62 shorter limit near the content, a position from the middle, Studio's width, then the "
                  "middle snapped back")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(420); host.dragPositionHandle(0, 150); },
                           {QVariantMap{{"width", 500}}}, [](Host &host) { host.snapToMiddle(); })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    // The ruler's moves where the panel ends in the middle again, which the
    // old code leaves alone too: Plasma's Alignment menu to the start, then
    // the middle snapped back; out and back with a pixel lost to the half
    // Plasma works out, for a panel set to a length and for one that fits
    // its content.
    // (Both limits near the content, as in row 72: the room ahead of the
    // panel, doubled as the ruler takes it back to the middle, would pass
    // the screen's end.)
    QTest::newRow("66 limits near the content, Studio's width, Plasma's start, then the middle snapped back")
        << centred
        << thenStudioAgain(
               [](Host &host) {
                   host.setMinimumLength(420);
                   host.setMaximumLength(520);
               },
               {QVariantMap{{"width", 500}}},
               [](Host &host) {
                   host.chooseAlignment(0);
                   host.snapToMiddle();
               })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    QTest::newRow("68 a limit an odd distance from the panel, Studio's width, a position, then the middle")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(421); }, {QVariantMap{{"width", 500}}},
                           [](Host &host) {
                               host.dragPositionHandle(0, 150);
                               host.snapToMiddle();
                           })
        << "top|center|none|500|76|false" << "top|76|center|8|custom|500|784|500";
    QTest::newRow("69 a limit an odd distance from the panel, Studio's fit content, a position, then the middle")
        << centred
        << thenStudioAgain([](Host &host) { host.setMinimumLength(421); }, {QVariantMap{{"dynamic", true}}},
                           [](Host &host) {
                               host.dragPositionHandle(0, 150);
                               host.snapToMiddle();
                           })
        << "top|center|none|600|76|true" << "top|76|center|8|fit|48|4096|416";
    // Filling its edge, chosen in Plasma or in Panel Studio, is kept: Plasma
    // is asked to fill the edge, its length limits the panel's own length
    // (where Plasma's Custom would then show it). From filling, Plasma's
    // Custom gives the panel a length of its own again, the length Plasma
    // shows, and its Fit content fits the content.
    const QVariantMap filling{{"lengthMode", "fill"}};
    QTest::newRow("77 fill") << centred << inPlasma([](Host &host) { host.setLengthMode(2); })
        << "top|center|none|600|76|fill" << "top|76|center|8|fill|600|600|800";
    QTest::newRow("78 a length of its own, from filling") << filling
        << inPlasma([](Host &host) { host.setLengthMode(1); })
        << "top|center|none|600|76|false" << "top|76|center|8|custom|600|784|600";
    QTest::newRow("79 fit content, from filling") << filling << inPlasma([](Host &host) { host.setLengthMode(0); })
        << "top|center|none|600|76|true" << "top|76|center|8|fit|48|4096|416";
    QTest::newRow("80 Studio's fill") << centred
        << PlasmaEditingSteps{[](PlasmaEditing &editing) {
               return editing.apply(QVariantMap{{"lengthMode", "fill"}});
           }, {}}
        << "top|center|none|600|76|fill" << "top|76|center|8|fill|600|600|800";
    // Filling its edge while its screen is made wider: Plasma fills the
    // wider edge, and Arch Dock asks it to fill it again.
    QTest::newRow("81 filling, its screen made wider") << filling
        << inPlasma([](Host &host) { host.screenWidth = 1000; })
        << "top|center|none|600|76|fill" << "top|76|center|8|fill|600|600|1000";
    // A length of its own longer than its screen's side: Plasma is asked for
    // the side, so the panel ends at the screen's end; the panel keeps its
    // own length.
    QTest::newRow("82 longer than its screen's side") << QVariantMap{{"alignment", "start"}, {"width", 1000}}
        << inPlasma([](Host &) {})
        << "top|start|none|1000|76|false" << "top|76|left|0|custom|800|800|800";
}

void PanelWindowCapabilityTest::plasmaEditsKeepTheSpotAndLength()
{
    QFETCH(QVariantMap, start);
    QFETCH(PlasmaEditingSteps, edit);
    QFETCH(QString, settings);
    QFETCH(QString, plasma);

    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *trials = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && trials);
    QVERIFY(holdTopPanelInPlasma(window, *registry, bus.shell, start));
    const QString top = QStringLiteral("top");
    if (!edit.presetKept.isEmpty())
    {
        // The trial reads the type of the panel's dock, as Plasma holds it.
        bus.shell.panelType = registry->panelValue(top, QStringLiteral("type")).toString();
        const QVariantMap began =
            trials->beginPreview({{"kind", "panel"}, {"presetId", edit.presetKept}, {"panelId", top}});
        QVERIFY2(began.value("success").toBool(), qPrintable(began.value("errorCode").toString()));
    }

    // Plasma's edit mode opens on the panel (its configure button making it
    // longer meanwhile), the row changes it, and edit mode closes.
    bus.shell.host.setEditMode(true);
    QVERIFY(window.reportPanelInteractionGuards(top, plasmaEditing));
    QTest::qWait(100);
    PlasmaEditing editing{window, *registry, bus.shell};
    QVERIFY(edit.change(editing));
    // Every step of Plasma's ruler and menu the row makes is one the
    // stand-in follows as Plasma's own ruler does.
    QVERIFY2(bus.shell.host.stepsNotFollowed.isEmpty(),
             qPrintable(bus.shell.host.stepsNotFollowed.join(QStringLiteral("; "))));
    bus.shell.host.setEditMode(false);
    QVERIFY(window.reportPanelInteractionGuards(top, {}));
    if (!edit.presetKept.isEmpty())
    {
        const QVariantMap kept = trials->applyAsActive();
        QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    }
    QVERIFY(panelPassesOver(window));

    // Both told at once where either differs.
    const QString kept = edgePanelSettings(*registry, top);
    const QString shown = bus.shell.held().section(QLatin1Char('|'), 0, 1) + QLatin1Char('|') + bus.shell.place();
    QVERIFY2(sameButAny(kept, settings) && sameButAny(shown, plasma),
             qPrintable(QStringLiteral("settings %1, not %2; Plasma %3, not %4").arg(kept, settings, shown, plasma)));
    // Each panel ends on the screen it began on: a move to another screen
    // goes back whole.
    const int screen = bus.shell.host.values.value(QStringLiteral("screen"));
    QVERIFY2(screen == 0, qPrintable(QStringLiteral("Plasma's panel on screen %1, not 0").arg(screen)));
    // A row that starts with icons of a size chosen by hand keeps them: none
    // of those rows changes the panel's thickness.
    if (start.contains(QStringLiteral("iconSize")))
    {
        const int icons = registry->panelValue(top, QStringLiteral("iconSize")).toInt();
        const int chosen = start.value(QStringLiteral("iconSize")).toInt();
        QVERIFY2(icons == chosen, qPrintable(QStringLiteral("icons %1, not %2").arg(icons).arg(chosen)));
    }
}

// Panel Studio's Offset reaches Plasma's panel at once: applied, it is
// placed with the Apply; drawn as a draft, Plasma's panel follows it and goes
// back on Cancel, while the place Arch Dock reports as the panel's saved one
// stays the saved one; the placement draft asks for it. An Apply that fails
// in another part is undone in Plasma too, its offset with it. And a
// placement draft putting the panel in the middle leaves it no offset of its
// own. The top panel stands at the start of the top edge, 600 long, 8 px in.
void PanelWindowCapabilityTest::studioOffsetReachesPlasmaAtOnce_data()
{
    QTest::addColumn<QVariantMap>("start");
    QTest::addColumn<QString>("action");
    QTest::addColumn<QVariantMap>("change");
    QTest::addColumn<QString>("expected");

    const QVariantMap atTheStart{{"alignment", "start"}};
    QTest::newRow("applied") << atTheStart << "apply" << QVariantMap{{"offset", 40}} << "Plasma 48, placed";
    QTest::newRow("drawn as a draft") << atTheStart << "draft" << QVariantMap{{"offset", 40}}
                                      << "Plasma 48, then 8";
    QTest::newRow("placement draft") << atTheStart << "placement draft" << QVariantMap{{"offset", 40}}
                                     << "Plasma 48, asked 48";
    QTest::newRow("placement draft to the middle") << QVariantMap{{"alignment", "start"}, {"offset", 92}}
                                                   << "placement draft" << QVariantMap{{"alignment", "center"}}
                                                   << "Plasma 8, asked 8, offset none";
    // While a draft is drawn, the place the panel's settings hold is still
    // the saved one.
    QTest::newRow("drawn as a draft, the saved place") << atTheStart << "draft, saved place"
                                                       << QVariantMap{{"offset", 40}} << "Plasma 48, saved 8";
    // What the old code does as well: what the new rules must not change.
    QTest::newRow("applied, then undone")
        << atTheStart << "apply, another part failing"
        << QVariantMap{{"offset", 40}, {"visibilityMode", "auto-hide"}} << "Plasma 8";
}

void PanelWindowCapabilityTest::studioOffsetReachesPlasmaAtOnce()
{
    QFETCH(QVariantMap, start);
    QFETCH(QString, action);
    QFETCH(QVariantMap, change);
    QFETCH(QString, expected);

    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    QVERIFY(holdTopPanelInPlasma(window, *registry, bus.shell, start));
    const QString top = QStringLiteral("top");
    const qulonglong revision = registry->panelDefinition(top)->settingsRevision;
    const auto offset = [&bus] { return bus.shell.host.values.value(QStringLiteral("offset")); };

    QString seen;
    if (action == QLatin1String("apply") || action == QLatin1String("apply, another part failing"))
    {
        if (action != QLatin1String("apply"))
        {
            // Counted from here: Arch Dock's passes over the panel have set
            // its hiding already.
            bus.shell.host.mutationCounts.remove(QStringLiteral("hiding"));
            bus.shell.host.failFirstMutationProperty = QStringLiteral("hiding");
        }
        const QVariantMap applied = window.applyPanelSettingsTransaction(top, revision, change);
        bool placed = false;
        for (const QVariant &host : applied.value("hostResults").toList())
            placed = placed || (host.toMap().value("component").toString() == QLatin1String("native-placement")
                                && host.toMap().value("required").toBool() && host.toMap().value("success").toBool());
        seen = QStringLiteral("Plasma %1").arg(offset());
        if (action == QLatin1String("apply"))
            seen += placed ? QStringLiteral(", placed") : QStringLiteral(", not placed");
    }
    else if (action == QLatin1String("draft"))
    {
        // Plasma follows a draft a moment later, once the panel settles. A
        // wait that runs out is no failure in itself: what Plasma then
        // holds shows in the comparison below.
        QVariantMap draft = window.panelSettingsEditorSnapshot(top, "studio").value("panelValues").toMap();
        draft.insert(change);
        window.previewPanelSettingsEditorDraft(top, revision, draft, {}, "studio");
        (void)QTest::qWaitFor([&] { return offset() != 8; }, 5000);
        const int drawn = offset();
        window.clearPanelSettingsPreview();
        (void)QTest::qWaitFor([&] { return offset() != drawn; }, 5000);
        seen = QStringLiteral("Plasma %1, then %2").arg(drawn).arg(offset());
    }
    else if (action == QLatin1String("draft, saved place"))
    {
        QVariantMap draft = window.panelSettingsEditorSnapshot(top, "studio").value("panelValues").toMap();
        draft.insert(change);
        window.previewPanelSettingsEditorDraft(top, revision, draft, {}, "studio");
        (void)QTest::qWaitFor([&] { return offset() != 8; }, 5000);
        const QVariant saved =
            window.nativePanelPlacementStatus(top).value("savedIntent").toMap().value("offset");
        seen = QStringLiteral("Plasma %1, saved %2").arg(offset()).arg(saved.toString());
        window.clearPanelSettingsPreview();
    }
    else if (action == QLatin1String("placement draft"))
    {
        const QVariantMap status = window.applyNativePanelPlacementDraft(top, change);
        seen = QStringLiteral("Plasma %1, asked %2").arg(offset())
                   .arg(status.value("requested").toMap().value("offset").toString());
        if (change.contains("alignment"))
        {
            const auto own = registry->panelDefinition(top)->placement.offset;
            seen += own ? QStringLiteral(", offset %1").arg(*own) : QStringLiteral(", offset none");
        }
    }
    QCOMPARE(seen, expected);
    // No row makes a step of Plasma's ruler or menu the stand-in leaves
    // undone.
    QVERIFY2(bus.shell.host.stepsNotFollowed.isEmpty(),
             qPrintable(bus.shell.host.stepsNotFollowed.join(QStringLiteral("; "))));
}

// Two panels Plasma holds at the start of the bottom edge: the bottom panel,
// listed first, 300 px long and 48 thick, and the top panel moved there, 300
// px long, standing past it. In one editing in Plasma's edit mode the first
// is made thicker and longer (64 thick, both its length limits 340) and the
// second moved along to 400 px in. Each keeps what the editing left: the
// second stays where Plasma showed it, its own offset counted past the first
// panel as the editing left that, whether the first panel's editing ends
// after the second's or both end at once. Arch Dock keeps the editings in a
// hash: where both end at once, the row makes the hash list the second
// panel first, the order that moved it.
void PanelWindowCapabilityTest::plasmaEditsOfTwoPanelsOnOneEdgeAreKept_data()
{
    QTest::addColumn<bool>("together");

    QTest::newRow("the first panel's editing ends later") << false;
    QTest::newRow("both editings end at once") << true;
}

void PanelWindowCapabilityTest::plasmaEditsOfTwoPanelsOnOneEdgeAreKept()
{
    QFETCH(bool, together);

    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    // A hash takes its order from the seed it is made with. For the row
    // where both editings end at once, a seed under which a hash of the two
    // panels' names, made as Arch Dock's is (the first panel's editing
    // begins first), lists the second panel's first; each new seed gives
    // that order about every other time. The program's own seed is put back
    // afterwards (fixed or random, as it was).
    const bool seedWasFixed = QHashSeed::globalSeed() == 0;
    const auto seedBack = qScopeGuard([seedWasFixed]
    {
        if (seedWasFixed)
        {
            QHashSeed::setDeterministicGlobalSeed();
        }
        else
        {
            QHashSeed::resetRandomGlobalSeed();
        }
    });
    if (together)
    {
        const auto secondListedFirst = []
        {
            QHash<QString, int> editings;
            editings.insert(QStringLiteral("bottom"), 0);
            editings.insert(QStringLiteral("top"), 0);
            return editings.keys().constFirst() == QLatin1String("top");
        };
        for (int tries = 0; tries < 64 && !secondListedFirst(); ++tries)
        {
            QHashSeed::resetRandomGlobalSeed();
        }
        QVERIFY(secondListedFirst());
    }
    bus.shell.playsPlacement = true;
    bus.shell.host.playsPlasma = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString first = QStringLiteral("bottom");
    const QString second = QStringLiteral("top");
    QVERIFY(holdEditedPanel(window, *registry,
                            {{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("width"), 300},
                             {QStringLiteral("height"), 48}, {QStringLiteral("iconSize"), 40}}));
    QVERIFY(holdSecondEditedPanel(window, *registry, bus.shell, second,
                                  {{QStringLiteral("alignment"), QStringLiteral("start")},
                                   {QStringLiteral("width"), 300}}));
    // Plasma's panels as long as their widgets ask, as Plasma's own binding
    // makes them; their widgets ask no more than their lengths.
    bus.shell.host.content = 284;
    bus.shell.second.host.content = 284;
    bus.shell.host.setEditMode(false);
    bus.shell.second.host.setEditMode(false);
    QVERIFY(panelPassesOver(window));

    // Plasma's edit mode opens on both panels; the first is made thicker and
    // longer, as a person drags its length handles, and the second is moved
    // along.
    bus.shell.host.setEditMode(true);
    bus.shell.second.host.setEditMode(true);
    QVERIFY(window.reportPanelInteractionGuards(first, plasmaEditing));
    QVERIFY(window.reportPanelInteractionGuards(second, plasmaEditing));
    QTest::qWait(100);
    bus.shell.host.values.insert(QStringLiteral("height"), 64);
    bus.shell.host.setMaximumLength(340);
    bus.shell.host.setMinimumLength(340);
    bus.shell.second.host.dragPositionHandle(0, 400);
    // Edit mode closes: Arch Dock hears of the second panel's editing ending
    // first, and of the first panel's later, or of both at once.
    bus.shell.host.setEditMode(false);
    bus.shell.second.host.setEditMode(false);
    QVERIFY(window.reportPanelInteractionGuards(second, {}));
    if (!together)
    {
        QVERIFY(panelPassesOver(window));
    }
    QVERIFY(window.reportPanelInteractionGuards(first, {}));
    QVERIFY(panelPassesOver(window));
    // The panels are placed from their settings again when the screen's free
    // area changes.
    screenAreaChanges();
    QVERIFY(panelPassesOver(window));

    const auto plasma = [](const ArchDockTest::FakePlasmaHost &panel)
    {
        return StandInPlasmaShell::held(panel).section(QLatin1Char('|'), 0, 1) + QLatin1Char('|') +
            StandInPlasmaShell::place(panel);
    };
    // Each may grow up to 8 px from what is ahead of it: the second panel,
    // or the screen's end.
    QCOMPARE(plasma(bus.shell.second.host), QStringLiteral("bottom|76|left|400|custom|300|392|300"));
    QCOMPARE(plasma(bus.shell.host), QStringLiteral("bottom|64|left|8|custom|340|384|340"));
    QCOMPARE(edgePanelSettings(*registry, second), QStringLiteral("bottom|start|44|300|76|false"));
    QCOMPARE(edgePanelSettings(*registry, first), QStringLiteral("bottom|start|none|340|64|false"));
    QVERIFY(bus.shell.host.stepsNotFollowed.isEmpty() && bus.shell.second.host.stepsNotFollowed.isEmpty());
}

// A preset tried on a panel set to a length, with Plasma's own panel played,
// and not kept. Where Plasma holds the panel is put back, its two length
// limits and the way its length is set with it, but not Plasma's own length
// of the panel: Plasma binds that to what the panel's widgets ask, which
// grew meanwhile here. The trial ends, and the panel shows as long as its
// widgets now ask, within its limits.
void PanelWindowCapabilityTest::presetTrialLeavesAGrownPanelsLengthToPlasma()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.host.playsPlasma = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *trials = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && trials);
    // The lengths below hang on the screen's size, the one Plasma is played
    // on.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().size(), QSize(800, 600));
    const QString bottom = QStringLiteral("bottom");
    // At the start of the bottom edge, 300 long and 60 thick (the preset
    // tried makes it 76), its widgets asking Plasma for 484.
    QVERIFY(holdEditedPanel(window, *registry,
                            {{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("width"), 300},
                             {QStringLiteral("height"), 60}}));
    bus.shell.host.content = 484;
    bus.shell.host.setEditMode(false);
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|60|none"));

    bus.shell.panelType = bottomValue(*registry, QStringLiteral("type")).toString();
    QVariantMap trial = trials->beginPreview({{QStringLiteral("kind"), QStringLiteral("panel")},
                                              {QStringLiteral("presetId"), QStringLiteral("obsidian-glass-dock")},
                                              {QStringLiteral("panelId"), bottom}});
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    // A failed check below still ends the trial.
    const auto endTrial = qScopeGuard([&] {
        if (trials->active())
        {
            trials->cancel();
        }
    });
    QTRY_COMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    // Meanwhile the panel's widgets come to ask for 40 px more.
    bus.shell.host.content = 524;
    bus.shell.host.setEditMode(false);
    trial = trials->cancel();
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(bus.shell.trialKeysWritten,
             QStringList({QStringLiteral("location"), QStringLiteral("screen"), QStringLiteral("alignment"),
                          QStringLiteral("offset"), QStringLiteral("height"), QStringLiteral("maximumLength"),
                          QStringLiteral("minimumLength"), QStringLiteral("lengthMode")}));
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|60|none"));
    QCOMPARE(bus.shell.place(), QStringLiteral("left|8|custom|300|784|540"));
    QCOMPARE(edgePanelSettings(*registry, bottom), QStringLiteral("bottom|start|none|300|60|false"));
}

// Two panels set to a length at the start of the bottom edge, with Plasma's
// own panels played: the bottom panel, listed first, 300 long, and the top
// panel moved there, 200 long, past it. The first panel's icons come to need
// 500 px: the second panel moves along past it, keeping its own length, and
// Plasma is asked to let the first grow to that. Once Plasma shows it so,
// nothing moves again, and neither panel's settings change.
void PanelWindowCapabilityTest::plasmaPanelsMoveOnWhenAnEarlierOneGrows()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.host.playsPlasma = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    // The lengths below hang on the screen's size, the one Plasma is played
    // on.
    const QRect screen = QGuiApplication::primaryScreen()->geometry();
    QCOMPARE(screen.size(), QSize(800, 600));
    const QString first = QStringLiteral("bottom");
    const QString second = QStringLiteral("top");
    QVERIFY(holdEditedPanel(window, *registry,
                            {{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("width"), 300}}));
    QVERIFY(holdSecondEditedPanel(window, *registry, bus.shell, second,
                                  {{QStringLiteral("alignment"), QStringLiteral("start")},
                                   {QStringLiteral("width"), 200}}));
    // Plasma's panels as long as their widgets ask, as Plasma's own binding
    // makes them: each 16 px longer than that, floating.
    bus.shell.host.content = 284;
    bus.shell.second.host.content = 184;
    bus.shell.host.setEditMode(false);
    bus.shell.second.host.setEditMode(false);
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.place(), QStringLiteral("left|8|custom|300|300|300"));
    QCOMPARE(StandInPlasmaShell::place(bus.shell.second.host), QStringLiteral("left|316|custom|200|476|200"));

    // The first panel's widgets come to ask for 200 px more, which its upper
    // length limit does not give them yet; its window as KWin shows it, and
    // its dock telling Arch Dock what its icons lack.
    bus.shell.host.content = 484;
    bus.shell.host.setEditMode(false);
    QCOMPARE(bus.shell.place(), QStringLiteral("left|8|custom|300|300|300"));
    const QRectF frame(8, screen.height() - 76, 300, 76);
    window.windowWatcherForTesting().reportNativePanelForTesting(QStringLiteral("first-window"), frame);
    QVERIFY(window.nativePanelHostState(first, {{QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
                                                {QStringLiteral("width"), frame.width()},
                                                {QStringLiteral("height"), frame.height()},
                                                {QStringLiteral("natural"), 484}, {QStringLiteral("slot"), 284}})
                .value(QStringLiteral("available")).toBool());
    QTRY_COMPARE(StandInPlasmaShell::place(bus.shell.second.host), QStringLiteral("left|516|custom|200|276|200"));
    QTRY_COMPARE(bus.shell.place(), QStringLiteral("left|8|custom|300|500|500"));

    // Plasma shows it 500 long, its dock with the room it asked for.
    const QRectF grown(8, screen.height() - 76, 500, 76);
    window.windowWatcherForTesting().reportNativePanelForTesting(QStringLiteral("first-window"), grown);
    QVERIFY(window.nativePanelHostState(first, {{QStringLiteral("x"), grown.x()}, {QStringLiteral("y"), grown.y()},
                                                {QStringLiteral("width"), grown.width()},
                                                {QStringLiteral("height"), grown.height()},
                                                {QStringLiteral("natural"), 484}, {QStringLiteral("slot"), 484}})
                .value(QStringLiteral("available")).toBool());
    QTest::qWait(600);
    QVERIFY(panelPassesOver(window));
    QVERIFY(!window.edgePlanDueForTesting());
    QCOMPARE(StandInPlasmaShell::place(bus.shell.second.host), QStringLiteral("left|516|custom|200|276|200"));
    QCOMPARE(bus.shell.place(), QStringLiteral("left|8|custom|300|500|500"));
    QCOMPARE(edgePanelSettings(*registry, first), QStringLiteral("bottom|start|none|300|76|false"));
    QCOMPARE(edgePanelSettings(*registry, second), QStringLiteral("bottom|start|none|200|76|false"));
    QVERIFY(bus.shell.host.stepsNotFollowed.isEmpty() && bus.shell.second.host.stepsNotFollowed.isEmpty());
}

// Two Always visible panels on one edge can both come to keep Plasma's room
// there (Plasma asks a panel only after that panel itself moved), and KWin
// then shows one of them further in, past the other. Plasma is asked about
// both again, once, and not where a panel stands as it is held or is only
// passing there.
void PanelWindowCapabilityTest::plasmaIsAskedAgainWhichPanelKeepsTheEdgesRoom()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.host.playsPlasma = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QRect screen = QGuiApplication::primaryScreen()->geometry();
    const QString first = QStringLiteral("bottom");
    const QString second = QStringLiteral("top");
    QVERIFY(holdEditedPanel(window, *registry,
                            {{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("width"), 300}}));
    QVERIFY(holdSecondEditedPanel(window, *registry, bus.shell, second,
                                  {{QStringLiteral("alignment"), QStringLiteral("start")},
                                   {QStringLiteral("width"), 200}}));
    QVERIFY(panelPassesOver(window));
    bus.shell.roomAsked.clear();

    // Where KWin shows a panel's window and where its dock says Plasma holds
    // it.
    const auto show = [&window](const QString &name, const QRectF &frame)
    {
        window.windowWatcherForTesting().reportNativePanelForTesting(name, frame);
    };
    const auto dockTells = [&window](const QString &panel, const QRectF &held)
    {
        return window.nativePanelHostState(panel, {{QStringLiteral("x"), held.x()}, {QStringLiteral("y"), held.y()},
                                                   {QStringLiteral("width"), held.width()},
                                                   {QStringLiteral("height"), held.height()}})
            .value(QStringLiteral("available")).toBool();
    };
    const QRectF firstHeld(8, screen.height() - 76, 300, 76);
    const QRectF secondHeld(316, screen.height() - 76, 200, 76);
    show(QStringLiteral("first-window"), firstHeld);
    QVERIFY(dockTells(first, firstHeld));

    // Passing further in while Plasma moves it.
    show(QStringLiteral("second-window"), secondHeld.translated(0, -76));
    QVERIFY(!dockTells(second, secondHeld));
    QTest::qWait(300);
    show(QStringLiteral("second-window"), secondHeld);
    QVERIFY(dockTells(second, secondHeld));
    QTest::qWait(900);
    QCOMPARE(bus.shell.roomAsked, QStringList{});

    // Staying there: both panels are asked about, once.
    show(QStringLiteral("second-window"), secondHeld.translated(0, -76));
    QVERIFY(!dockTells(second, secondHeld));
    QTRY_COMPARE(bus.shell.roomAsked.size(), 2);
    QVERIFY(bus.shell.roomAsked.contains(first) && bus.shell.roomAsked.contains(second));
    QVERIFY(!dockTells(second, secondHeld));
    QTest::qWait(900);
    QCOMPARE(bus.shell.roomAsked.size(), 2);

    // Back at the edge and further in once more, by less than half its
    // depth: asked about again.
    show(QStringLiteral("second-window"), secondHeld);
    QVERIFY(dockTells(second, secondHeld));
    show(QStringLiteral("second-window"), secondHeld.translated(0, -30));
    (void)dockTells(second, secondHeld);
    QTRY_COMPARE(bus.shell.roomAsked.size(), 4);
}

// Where a panel of Plasma's own stands, no Arch Dock panel is put: not added
// there, moved there by Panel Studio, a script, Plasma's own edit mode or a
// preset, switched on there, nor put there by a profile. A panel that stands
// there already stays and can be changed. Where Plasma cannot say what
// stands where, nothing is refused.
void PanelWindowCapabilityTest::noPanelIsPutOnAnEdgeOfPlasmasOwnPanel()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    auto *trials = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && profiles && trials);
    const QString panel = QStringLiteral("bottom");
    const QString refusal = QStringLiteral("plasma-panel-on-edge");
    QVERIFY(holdEditedPanel(window, *registry));

    const auto apply = [&](const QString &id, const QVariantMap &values)
    {
        return window.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const auto edgeOf = [&](const QString &id)
    {
        return registry->panelValue(id, QStringLiteral("edge")).toString();
    };
    // The edges Panel Studio offers; its answer is kept until KWin tells of
    // a Plasma panel's window that changed.
    int told = 0;
    const auto offered = [&](const QString &id)
    {
        window.windowWatcherForTesting().reportNativePanelForTesting(QStringLiteral("plasmas-own"),
                                                                     QRectF(0, 0, 100, 40 + ++told));
        return fieldByKey(window.panelSettingsEditorSnapshot(id, QStringLiteral("studio"))
                              .value(QStringLiteral("panelFields")).toList(), QStringLiteral("edge"))
            .value(QStringLiteral("choices")).toStringList();
    };

    // Plasma's own panel comes to the edge the panel stands on: the panel
    // stays, keeps its edge in the list and takes other changes.
    bus.shell.plasmasEdges = {QStringLiteral("bottom")};
    QCOMPARE(offered(panel), QStringList({QStringLiteral("top"), QStringLiteral("bottom"),
                                          QStringLiteral("left"), QStringLiteral("right")}));
    QVERIFY(apply(panel, {{QStringLiteral("iconSize"), 44}}).value(QStringLiteral("success")).toBool());
    QVERIFY(panelPassesOver(window));
    QCOMPARE(edgeOf(panel), QStringLiteral("bottom"));

    // It leaves for the left edge and cannot come back: not from Panel
    // Studio, whose list no longer has the edge and whose draft says why,
    // nor from a script.
    QVERIFY(apply(panel, {{QStringLiteral("edge"), QStringLiteral("left")}})
                .value(QStringLiteral("success")).toBool());
    QVERIFY(panelPassesOver(window));
    QCOMPARE(offered(panel), QStringList({QStringLiteral("top"), QStringLiteral("left"), QStringLiteral("right")}));
    const QVariantMap back = apply(panel, {{QStringLiteral("edge"), QStringLiteral("bottom")}});
    QVERIFY(!back.value(QStringLiteral("success")).toBool());
    QCOMPARE(back.value(QStringLiteral("errorCode")).toString(), refusal);
    QVERIFY(back.value(QStringLiteral("errorMessage")).toString().contains(QStringLiteral("bottom edge")));
    const QVariantMap draft = window.previewPanelSettingsEditorDraft(
        panel, registry->panelDefinition(panel)->settingsRevision,
        {{QStringLiteral("edge"), QStringLiteral("bottom")}}, {}, QStringLiteral("studio"));
    QVERIFY(!draft.value(QStringLiteral("previewShown")).toBool());
    QVERIFY(!draft.value(QStringLiteral("previewRefusal")).toString().isEmpty());
    window.clearPanelSettingsPreview();
    QCOMPARE(window.applyNativePanelPlacementDraft(panel, {{QStringLiteral("edge"), QStringLiteral("bottom")}})
                 .value(QStringLiteral("errorCode")).toString(), refusal);
    QVERIFY(panelPassesOver(window));
    QCOMPARE(edgeOf(panel), QStringLiteral("left"));

    // Moved there in Plasma's own edit mode, it goes back once that closes,
    // and takes the hiding set with it.
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("edge"), 1}, {QStringLiteral("hiding"), 1}}));
    QTRY_COMPARE(bus.shell.held().section(QLatin1Char('|'), 0, 0), QStringLiteral("left"));
    QTRY_COMPARE(coverPanelMode(*registry), QStringLiteral("auto-hide"));
    QCOMPARE(edgeOf(panel), QStringLiteral("left"));
    QVERIFY(panelPassesOver(window));

    // No panel is added there; one beside it is, and cannot move there.
    const QStringList before = registry->panelIds();
    QVERIFY(window.createBar(QStringLiteral("bottom"), QStringLiteral("launcher")).isEmpty());
    QVERIFY(window.createNativePanel(QStringLiteral("bottom"), QStringLiteral("launcher")).isEmpty());
    QCOMPARE(registry->panelIds(), before);
    const QString bar = window.createBar(QStringLiteral("right"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(!offered(bar).contains(QStringLiteral("bottom")));
    QCOMPARE(apply(bar, {{QStringLiteral("edge"), QStringLiteral("bottom")}})
                 .value(QStringLiteral("errorCode")).toString(), refusal);

    // A preset made for the bottom edge leaves the panel on its own edge,
    // and takes a new one to the top; with Plasma's panels on both there is
    // no place for a new one.
    QVariantMap request{{QStringLiteral("kind"), QStringLiteral("panel")},
                        {QStringLiteral("presetId"), QStringLiteral("obsidian-glass-dock")},
                        {QStringLiteral("panelId"), panel}};
    bus.shell.panelType = bottomValue(*registry, QStringLiteral("type")).toString();
    QVERIFY(panelPassesOver(window));
    QVariantMap trial = trials->beginPreview(request);
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    // A failed check below still ends the trial.
    const auto endTrial = qScopeGuard([&]
    {
        if (trials->active())
            trials->cancel();
    });
    QCOMPARE(trials->previewDefinition(panel)->placement.edge, QStringLiteral("left"));
    QVERIFY(trials->cancel().value(QStringLiteral("success")).toBool());
    // The same with the bottom edge free: a preset leaves a panel on its edge.
    bus.shell.plasmasEdges.clear();
    trial = trials->beginPreview(request);
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(trials->previewDefinition(panel)->placement.edge, QStringLiteral("left"));
    QVERIFY(trials->cancel().value(QStringLiteral("success")).toBool());
    bus.shell.plasmasEdges = {QStringLiteral("bottom")};
    request.insert(QStringLiteral("newPanel"), true);
    trial = trials->beginPreview(request);
    QVERIFY2(trial.value(QStringLiteral("success")).toBool(),
             qPrintable(trial.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(trials->previewDefinition(trials->status().value(QStringLiteral("panelId")).toString())->placement.edge,
             QStringLiteral("top"));
    QVERIFY(trials->cancel().value(QStringLiteral("success")).toBool());
    bus.shell.plasmasEdges = {QStringLiteral("top"), QStringLiteral("bottom")};
    trial = trials->beginPreview(request);
    QVERIFY(!trial.value(QStringLiteral("success")).toBool());
    QCOMPARE(trial.value(QStringLiteral("errorCode")).toString(), refusal);

    // Switched off, the bar is not switched on again where Plasma's own
    // panel came meanwhile, until that has gone.
    QVERIFY(window.setPanelVisible(bar, false));
    bus.shell.plasmasEdges = {QStringLiteral("right")};
    QVERIFY(!window.setPanelVisible(bar, true));
    QCOMPARE(apply(bar, {{QStringLiteral("visible"), true}}).value(QStringLiteral("errorCode")).toString(), refusal);
    QVERIFY(!registry->panelValue(bar, QStringLiteral("visible")).toBool());
    bus.shell.plasmasEdges.clear();
    QVERIFY(window.setPanelVisible(bar, true));

    // A profile that has the bar on the top edge is not applied while a
    // panel of Plasma's own stands there, and says which panel and where;
    // nothing changes.
    auto kept = *registry->panelDefinition(bar);
    kept.placement.edge = QStringLiteral("top");
    QString error;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Top bar"), {kept}, &error);
    QVERIFY2(profile, qPrintable(error));
    const auto removeProfile = qScopeGuard([&]
    {
        if (const auto stored = ArchDock::ProfileStore().load(profile->id))
            QVERIFY(ArchDock::ProfileStore().remove(profile->id, stored->revision));
    });
    bus.shell.plasmasEdges = {QStringLiteral("top")};
    QVERIFY(panelPassesOver(window));
    const QVariantMap applied = profiles->applyProfile(profile->id, profile->revision);
    QVERIFY(!applied.value(QStringLiteral("success")).toBool());
    QCOMPARE(applied.value(QStringLiteral("errorCode")).toString(), refusal);
    QVERIFY(applied.value(QStringLiteral("diagnostics")).toStringList()
                .contains(refusal + QStringLiteral(":top:") + kept.identity.name));
    QVERIFY(!profiles->active());
    QCOMPARE(edgeOf(bar), QStringLiteral("right"));

    // Plasma not saying what stands where refuses nothing.
    bus.shell.tellsPlasmasEdges = false;
    QVERIFY(offered(bar).contains(QStringLiteral("top")));
    QVERIFY(apply(bar, {{QStringLiteral("edge"), QStringLiteral("top")}})
                .value(QStringLiteral("success")).toBool());
    QCOMPARE(edgeOf(bar), QStringLiteral("top"));
}

// An edge panel Plasma holds, switched off or removed in any way, is gone
// from Plasma at once, its record and settings kept; switched on again it is
// made in Plasma again at once, on its own edge from the start, with its
// settings. Picked again as a freed edge on Panel Studio's new-panel page, a
// removed panel comes back as the Plasma panel it was, not as a bar.
void PanelWindowCapabilityTest::switchedOffPanelsGiveTheirEdgeBack_data()
{
    QTest::addColumn<QString>("way");
    QTest::newRow("Panel Studio's Visible") << "Visible";
    QTest::newRow("Remove Panel, its edge picked again") << "Remove Panel";
    QTest::newRow("a call on the session bus") << "call";
}

void PanelWindowCapabilityTest::switchedOffPanelsGiveTheirEdgeBack()
{
    QFETCH(QString, way);
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.removesAndMakes = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panel = QStringLiteral("bottom");
    QVERIFY(holdEditedPanel(window, *registry, {{QStringLiteral("alignment"), QStringLiteral("end")},
                                                {QStringLiteral("width"), 640}}));
    QCOMPARE(bus.shell.removals, 0);
    const auto switched = [&](bool on)
    {
        if (way == QLatin1String("call"))
        {
            return window.setPanelVisible(panel, on);
        }
        if (way == QLatin1String("Remove Panel"))
        {
            return on ? window.showEdgePanelAsBar(panel)
                      : window.removePanel(panel).value(QStringLiteral("success")).toBool();
        }
        const QVariantMap applied = window.applyPanelSettingsTransaction(
            panel, registry->panelDefinition(panel)->settingsRevision, {{QStringLiteral("visible"), on}});
        // The revision told is the record's own after its Plasma panel went
        // or came: the next change of the panel names it.
        return applied.value(QStringLiteral("success")).toBool() &&
            applied.value(QStringLiteral("revision")).toULongLong() ==
                quint64(registry->panelDefinition(panel)->settingsRevision);
    };
    const auto settings = [&] { return edgePanelSettings(*registry, panel); };
    const QString before = settings();

    // Gone from Plasma without a recovery pass waited for.
    QVERIFY(switched(false));
    QCOMPARE(bus.shell.removals, 1);
    QVERIFY(!bus.shell.panelPresent);
    auto definition = registry->panelDefinition(panel);
    QVERIFY(definition);
    QVERIFY(!definition->visibility.visible);
    QCOMPARE(definition->host.nativePanelId, -1);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QVERIFY(bottomValue(*registry, QStringLiteral("nativeOwnershipToken")).toString().isEmpty());
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeRecoveryState")).toString(), QStringLiteral("detached"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("switched-off"));
    QCOMPARE(settings(), before);
    const QVariantMap status = window.nativePanelVisibilityStatus(panel);
    QVERIFY(status.value(QStringLiteral("success")).toBool());
    QCOMPARE(status.value(QStringLiteral("status")).toString(), QStringLiteral("switched-off"));
    QVERIFY(!window.occupiedScreenEdges().contains(panel));
    // No pass makes it again while it is switched off.
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.removals, 1);
    QVERIFY(bus.shell.madeOn.isEmpty());

    QVERIFY(switched(true));
    QCOMPARE(bus.shell.madeOn, QStringList{panel});
    definition = registry->panelDefinition(panel);
    QVERIFY(definition);
    QVERIFY(definition->visibility.visible);
    QCOMPARE(definition->host.nativePanelId, 51);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeDockAppletId")).toInt(), 52);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeOwnershipToken")).toString(), bus.shell.ownersMark);
    QCOMPARE(bottomValue(*registry, QStringLiteral("edgeHost")).toString(), QStringLiteral("plasma"));
    QCOMPARE(settings(), before);
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.state(), QStringLiteral("none|0"));
    QCOMPARE(bus.shell.held(), QStringLiteral("bottom|76|none"));
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeRecoveryState")).toString(), QStringLiteral("ready"));
    QCOMPARE(bus.shell.madeOn.size(), 1);
    QCOMPARE(bus.shell.removals, 1);
}

// Where Plasma does not remove a panel switched off (its layout is locked,
// say), the panel is hidden, stays off, and is removed by a later pass once
// Plasma does. One that was only hidden when Arch Dock started, as before,
// is removed by the passes of the start.
void PanelWindowCapabilityTest::aPanelPlasmaDoesNotRemoveIsHidden()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panel = QStringLiteral("bottom");
    QVERIFY(holdEditedPanel(window, *registry));

    QVERIFY(window.setPanelVisible(panel, false));
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    QVERIFY(!bottomValue(*registry, QStringLiteral("visible")).toBool());
    QCOMPARE(registry->panelDefinition(panel)->host.nativePanelId, 41);
    // Neither do the passes that follow, and nothing else changes.
    QVERIFY(panelPassesOver(window));
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|1"));
    QCOMPARE(registry->panelDefinition(panel)->host.nativePanelId, 41);
    QVERIFY(bus.shell.panelPresent);

    // Plasma starts again, its layout no longer locked.
    bus.shell.removesAndMakes = true;
    QVERIFY(bus.plasmaLeaves());
    QVERIFY(bus.plasmaReturns());
    QTRY_COMPARE_WITH_TIMEOUT(bus.shell.removals, 1, 10000);
    QVERIFY(panelPassesOver(window));
    QCOMPARE(registry->panelDefinition(panel)->host.nativePanelId, -1);
    QCOMPARE(bottomValue(*registry, QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("switched-off"));
    QVERIFY(bus.shell.madeOn.isEmpty());
}

// A panel switched off while it was edited or open, whose widget still
// reports so as it goes, does not hold Profiles up; and a preset cannot be
// tried on it until it is switched on.
void PanelWindowCapabilityTest::switchedOffPanelsHoldNothingUp()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.removesAndMakes = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    auto *trials = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(registry && profiles && trials);
    const QString panel = QStringLiteral("bottom");
    QVERIFY(holdEditedPanel(window, *registry));
    const auto made = [&](const QString &name)
    {
        const QVariantMap result = profiles->createProfile(name);
        if (result.value(QStringLiteral("success")).toBool())
        {
            const auto stored = ArchDock::ProfileStore().load(result.value(QStringLiteral("profileId")).toString());
            if (!stored || !ArchDock::ProfileStore().remove(stored->id, stored->revision))
            {
                return QStringLiteral("not taken away again");
            }
        }
        return result.value(QStringLiteral("errorCode")).toString();
    };

    const QVariantMap open{{QStringLiteral("popupOpen"), true}};
    QVERIFY(window.reportPanelInteractionGuards(panel, open));
    QCOMPARE(made(QStringLiteral("While it is open")), QStringLiteral("popup-open"));
    QVERIFY(window.setPanelVisible(panel, false));
    QCOMPARE(bus.shell.removals, 1);
    QCOMPARE(made(QStringLiteral("Switched off")), QString());
    (void)window.reportPanelInteractionGuards(panel, open);
    QCOMPARE(made(QStringLiteral("Its widget reports once more")), QString());
    (void)window.reportPanelInteractionGuards(panel, {});

    QVERIFY(panelPassesOver(window));
    const QVariantMap trial = trials->beginPreview({{QStringLiteral("kind"), QStringLiteral("panel")},
                                                    {QStringLiteral("presetId"), QStringLiteral("obsidian-glass-dock")},
                                                    {QStringLiteral("panelId"), panel}});
    const auto endTrial = qScopeGuard([&]
    {
        if (trials->active())
            trials->cancel();
    });
    QVERIFY(!trial.value(QStringLiteral("success")).toBool());
    QCOMPARE(trial.value(QStringLiteral("errorCode")).toString(), QStringLiteral("panel-switched-off"));
    QVERIFY(!registry->panelValue(panel, QStringLiteral("visible")).toBool());

    // Its settings can be changed meanwhile, its Visibility too, which its
    // new Plasma panel has once it is switched on.
    QVERIFY(window.applyPanelSettingsTransaction(
                      panel, registry->panelDefinition(panel)->settingsRevision,
                      {{QStringLiteral("visibilityMode"), QStringLiteral("auto-hide")},
                       {QStringLiteral("iconSize"), 44}})
                .value(QStringLiteral("success")).toBool());
    QVERIFY(bus.shell.madeOn.isEmpty());
    QVERIFY(window.setPanelVisible(panel, true));
    QCOMPARE(bus.shell.madeOn, QStringList{panel});
    QCOMPARE(bus.shell.state(), QStringLiteral("autohide|0"));
}

// A decoration that rises past its band makes the Plasma panel as thick as
// its dock says it needs, at most half the screen; the thickness set stays
// the panel's own. While that is not known (Arch Dock or the dock just
// started, another decoration being made) the panel stays as thick as it is.
// Dragged in Plasma's edit mode the thickness set follows, and without the
// decoration the panel is as thick as set. A skin does the same.
void PanelWindowCapabilityTest::aTallDecorationMakesItsPlasmaPanelThicker()
{
    CoverHidingBus bus;
    if (const QString why = bus.setUp(); !why.isEmpty())
    {
        QSKIP(qPrintable(why));
    }
    bus.shell.playsPlacement = true;
    bus.shell.host.playsPlasma = true;
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QRect screen = QGuiApplication::primaryScreen()->geometry();
    QCOMPARE(screen.size(), QSize(800, 600));
    const QString panel = QStringLiteral("bottom");
    const QString hull = QStringLiteral("raptor-hull");
    const auto thickness = [&bus] { return bus.shell.host.values.value(QStringLiteral("height")); };
    // As Plasma kept it from before Arch Dock started.
    bus.shell.host.values.insert(QStringLiteral("height"), 148);
    QVERIFY(holdEditedPanel(window, *registry,
                            {{QStringLiteral("width"), 400}, {QStringLiteral("panelDecoration"), hull}}));
    QVERIFY(panelPassesOver(window));
    QCOMPARE(thickness(), 148);

    const auto dockTells = [&](int thick, const QString &wearing)
    {
        const QRectF held(200, screen.height() - thickness(), 400, thickness());
        (void)window.nativePanelHostState(panel, {{QStringLiteral("x"), held.x()}, {QStringLiteral("y"), held.y()},
                                                  {QStringLiteral("width"), held.width()},
                                                  {QStringLiteral("height"), held.height()},
                                                  {QStringLiteral("thick"), thick},
                                                  {QStringLiteral("wearing"), wearing}});
    };
    const auto settled = [&window]
    {
        return QTest::qWaitFor([&window] { return !window.edgePlanDueForTesting(); }, 5000) && panelPassesOver(window);
    };
    dockTells(164, hull);
    QTRY_COMPARE(thickness(), 164);
    QCOMPARE(edgePanelSettings(*registry, panel), QStringLiteral("bottom|center|none|400|76|false"));
    // Not known: the decoration being made anew, or another one measured.
    dockTells(-1, hull);
    QVERIFY(settled());
    QCOMPARE(thickness(), 164);
    dockTells(120, QStringLiteral("starship-hull"));
    QVERIFY(settled());
    QCOMPARE(thickness(), 164);
    // No thicker than half the screen, whatever it asks for.
    dockTells(400, hull);
    QTRY_COMPARE(thickness(), 300);
    dockTells(164, hull);
    QTRY_COMPARE(thickness(), 164);

    // Dragged thicker in Plasma: the thickness set and the icons follow, and
    // the dock then asks for what its larger decoration needs.
    QVERIFY(editInPlasma(window, bus.shell, {{QStringLiteral("height"), 205}}));
    QTRY_COMPARE(edgePanelSettings(*registry, panel), QStringLiteral("bottom|center|none|400|89|false"));
    QCOMPARE(registry->panelValue(panel, QStringLiteral("iconSize")).toInt(), 65);
    dockTells(204, hull);
    QTRY_COMPARE(thickness(), 204);

    // Without a decoration, as thick as set.
    QVERIFY(registry->updatePanelChecked(panel, {{QStringLiteral("panelDecoration"), QString()}}));
    dockTells(0, QString());
    QTRY_COMPARE(thickness(), 89);

    // A skin in its place makes the panel as thick as its icons need inside
    // it. The dock tells back what it was told it wears; what the panel wore
    // before tells nothing of it.
    const auto worn = [&window, &panel]
    {
        return window.panelRendererConfiguration(panel).value(QStringLiteral("wornLook")).toString();
    };
    QCOMPARE(worn(), QString());
    QVERIFY(registry->updatePanelChecked(panel, {{QStringLiteral("rendererTier"), QStringLiteral("skinned2d")},
                                                 {QStringLiteral("panelThemeId"), QStringLiteral("sci-fi-chassis-dark")}}));
    QCOMPARE(worn(), QStringLiteral("theme:sci-fi-chassis-dark"));
    dockTells(150, hull);
    QVERIFY(settled());
    QCOMPARE(thickness(), 89);
    dockTells(150, worn());
    QTRY_COMPARE(thickness(), 150);
    QCOMPARE(edgePanelSettings(*registry, panel), QStringLiteral("bottom|center|none|400|89|false"));
    // Another theme: as thick as it is until the dock has told of it.
    QVERIFY(registry->updatePanelChecked(panel, {{QStringLiteral("panelThemeId"), QStringLiteral("energy-frame-cyan")}}));
    QVERIFY(settled());
    QCOMPARE(thickness(), 150);
    dockTells(0, worn());
    QTRY_COMPARE(thickness(), 89);
    QVERIFY(bus.shell.host.stepsNotFollowed.isEmpty());
}

// The live applet's resting presentation state is
// observable, and an explicit request reaches it. The first is how a harness
// proves a real applet collapsed without injecting input; the second is the
// producer the `manual` trigger lacked, which had left a collapsed manual
// panel with no way to open.
void PanelWindowCapabilityTest::presentationStateAndRequestsAreObservableThroughTheBackend()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);

    const QVariantMap initial = window.panelPresentationState(
        QStringLiteral("bottom"));
    QCOMPARE(initial.value(QStringLiteral("reported")).toBool(), false);
    QVERIFY(initial.value(QStringLiteral("surfaceState")).toString().isEmpty());

    // Only the controller's vocabulary is accepted, and only for owned panels.
    QVERIFY(!window.reportPanelPresentationState(
        QStringLiteral("bottom"),
        {{QStringLiteral("surfaceState"), QStringLiteral("sideways")}}));
    QVERIFY(!window.reportPanelPresentationState(
        QStringLiteral("not-a-panel"),
        {{QStringLiteral("surfaceState"), QStringLiteral("collapsed")}}));
    QCOMPARE(window.panelPresentationState(QStringLiteral("bottom"))
                 .value(QStringLiteral("reported")).toBool(),
             false);

    QVERIFY(window.reportPanelPresentationState(
        QStringLiteral("bottom"),
        {{QStringLiteral("surfaceState"), QStringLiteral("Collapsed")}}));
    const QVariantMap reported = window.panelPresentationState(
        QStringLiteral("bottom"));
    QCOMPARE(reported.value(QStringLiteral("reported")).toBool(), true);
    QCOMPARE(reported.value(QStringLiteral("surfaceState")).toString(),
             QStringLiteral("collapsed"));
    QCOMPARE(reported.value(QStringLiteral("transitionState")).toString(),
             QStringLiteral("idle"));
    QCOMPARE(reported.value(QStringLiteral("hostPhase")).toString(),
             QStringLiteral("revealed"));

    // Requests: invalid vocabulary and unknown panels change nothing.
    const qulonglong revisionBefore = window.presentationRequestRevision();
    QVERIFY(!window.requestPanelPresentation(
        QStringLiteral("bottom"), QStringLiteral("explode")));
    QVERIFY(!window.requestPanelPresentation(
        QStringLiteral("not-a-panel"), QStringLiteral("open")));
    QCOMPARE(window.presentationRequestRevision(), revisionBefore);
    QCOMPARE(window.takePanelPresentationRequest(QStringLiteral("bottom"))
                 .value(QStringLiteral("pending")).toBool(),
             false);

    // A valid request advances the revision the applet listens to, and is
    // taken exactly once. The most recent request wins if several queue up.
    QVERIFY(window.requestPanelPresentation(
        QStringLiteral("bottom"), QStringLiteral("collapse")));
    QVERIFY(window.requestPanelPresentation(
        QStringLiteral("bottom"), QStringLiteral("Open")));
    QCOMPARE(window.presentationRequestRevision(), revisionBefore + 2);
    const QVariantMap taken = window.takePanelPresentationRequest(
        QStringLiteral("bottom"));
    QCOMPARE(taken.value(QStringLiteral("pending")).toBool(), true);
    QCOMPARE(taken.value(QStringLiteral("request")).toString(),
             QStringLiteral("open"));
    QCOMPARE(window.takePanelPresentationRequest(QStringLiteral("bottom"))
                 .value(QStringLiteral("pending")).toBool(),
             false);

    // Requests are per panel: another panel's queue is untouched.
    QVERIFY(window.requestPanelPresentation(
        QStringLiteral("top"), QStringLiteral("open")));
    QCOMPARE(window.takePanelPresentationRequest(QStringLiteral("bottom"))
                 .value(QStringLiteral("pending")).toBool(),
             false);
    QCOMPARE(window.takePanelPresentationRequest(QStringLiteral("top"))
                 .value(QStringLiteral("request")).toString(),
             QStringLiteral("open"));
}

// A free panel's content type decides what it shows, its
// entries are panel-specific and ordered, the order is committed as a
// revision and survives a registry reload, and free ids never enter the
// shared application reorder.
void PanelWindowCapabilityTest::freePanelContentFollowsItsRecordAndOrdersItsOwnEntries()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    QTemporaryDir files;
    QVERIFY(files.isValid());
    const auto writeDesktop = [&files](const QString &name, const QString &title)
    {
        QFile file(files.filePath(name));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            return QString{};
        }
        file.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=%1\n"
                                  "Icon=applications-system\nExec=/bin/true\n")
                       .arg(title).toUtf8());
        file.close();
        return QFileInfo(file.fileName()).absoluteFilePath();
    };
    const QString alphaPath = writeDesktop(QStringLiteral("alpha.desktop"), QStringLiteral("Alpha"));
    const QString betaPath = writeDesktop(QStringLiteral("beta.desktop"), QStringLiteral("Beta"));
    QVERIFY(!alphaPath.isEmpty() && !betaPath.isEmpty());
    const QString folderPath = files.filePath(QStringLiteral("Folder"));
    QVERIFY(QDir().mkpath(folderPath));
    const QUrl alphaUrl = QUrl::fromLocalFile(alphaPath);
    const QUrl betaUrl = QUrl::fromLocalFile(betaPath);
    const QUrl folderUrl = QUrl::fromLocalFile(folderPath);
    const QString alphaId = ArchDock::PanelContent::urlEntryId(alphaUrl.toString());
    const QString betaId = ArchDock::PanelContent::urlEntryId(betaUrl.toString());
    const QString folderId = ArchDock::PanelContent::urlEntryId(folderUrl.toString());

    const QString panelId = registry->addFreePanel();
    QVERIFY(!panelId.isEmpty());
    QCOMPARE(registry->panelDefinition(panelId)->content.type, QStringLiteral("empty"));

    // An edge panel that is not Empty never accepts panel-specific content.
    QVERIFY(!window.addPanelEntries(QStringLiteral("bottom"), {alphaUrl.toString()}));
    QVERIFY(!window.movePanelEntryBefore(QStringLiteral("bottom"), alphaId, QString{}));

    // An Empty panel holds the entries added to it and shows them.
    const quint64 revisionBefore = registry->panelDefinition(panelId)->settingsRevision;
    QVERIFY(window.addPanelEntries(panelId, {alphaUrl.toString(), folderUrl.toString()}));
    QCOMPARE(window.panelEntryOrder(panelId), QStringList({alphaId, folderId}));
    QCOMPARE(registry->panelDefinition(panelId)->settingsRevision, revisionBefore + 1);
    QCOMPARE(window.dockEntriesForPanel(panelId, QStringLiteral("hybrid")).size(), 2);
    // Missing files and unknown application ids add nothing and spend no revision.
    QVERIFY(!window.addPanelEntries(panelId, {QStringLiteral("file:///nonexistent/x.desktop"),
                                             QStringLiteral("org.example.unknown")}));
    QCOMPARE(registry->panelDefinition(panelId)->settingsRevision, revisionBefore + 1);

    const auto setType = [&window, registry, &panelId](const QString &type)
    {
        const QVariantMap result = window.applyPanelSettingsTransaction(
            panelId,
            registry->panelDefinition(panelId)->settingsRevision,
            {{QStringLiteral("type"), type}});
        return result.value(QStringLiteral("success")).toBool();
    };
    const auto shownIds = [&window, &panelId]
    {
        QStringList ids;
        for (const QVariant &value : window.dockEntriesForPanel(panelId, QStringLiteral("empty")))
        {
            ids.append(value.toMap().value(QStringLiteral("appId")).toString());
        }
        return ids;
    };

    // Launcher shows the panel's own ordered entries and ignores the applet's
    // requested type.
    QVERIFY(setType(QStringLiteral("launcher")));
    QCOMPARE(shownIds(), QStringList({alphaId, folderId}));
    const QVariantMap alphaEntry = window.dockEntriesForPanel(
        panelId, QStringLiteral("empty")).constFirst().toMap();
    QCOMPARE(alphaEntry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Alpha"));
    QCOMPARE(alphaEntry.value(QStringLiteral("panelEntryId")).toString(), alphaId);
    QVERIFY(alphaEntry.value(QStringLiteral("pinned")).toBool());
    QVERIFY(!alphaEntry.value(QStringLiteral("running")).toBool());
    QVERIFY(alphaEntry.value(QStringLiteral("iconPropertiesSupported")).toBool());

    // Reordering is a panel operation, refuses unknown ids, and persists.
    QVERIFY(window.addPanelEntries(panelId, {betaUrl.toString()}));
    QVERIFY(window.movePanelEntryBefore(panelId, betaId, alphaId));
    QCOMPARE(shownIds(), QStringList({betaId, alphaId, folderId}));
    QVERIFY(!window.movePanelEntryBefore(panelId, QStringLiteral("free-url:file:///nope"), alphaId));
    QVERIFY(!window.setPanelEntryOrder(panelId, {alphaId, betaId}));
    QVERIFY(window.setPanelEntryOrder(panelId, {folderId, alphaId, betaId}));
    QCOMPARE(shownIds(), QStringList({folderId, alphaId, betaId}));
    QVERIFY(!window.moveDockEntryBefore(alphaId, betaId));
    {
        PanelRegistry reloaded;
        QCOMPARE(reloaded.panelDefinition(panelId)->content.entryOrder,
                 QStringList({folderId, alphaId, betaId}));
    }

    // Tasks shows running applications only; nothing runs here, so nothing
    // is shown and the panel's own entries stay stored.
    QVERIFY(setType(QStringLiteral("tasks")));
    QVERIFY(shownIds().isEmpty());
    QCOMPARE(window.panelEntryOrder(panelId), QStringList({folderId, alphaId, betaId}));

    // Hybrid shows the panel's entries and would append running-only apps.
    QVERIFY(setType(QStringLiteral("hybrid")));
    QCOMPARE(shownIds(), QStringList({folderId, alphaId, betaId}));

    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(windows);
    WindowItem first;
    first.internalId = QStringLiteral("alpha-one");
    first.desktopFileName = alphaUrl.toLocalFile();
    first.caption = QStringLiteral("First Alpha document");
    first.canActivate = true;
    WindowItem second = first;
    second.internalId = QStringLiteral("alpha-two");
    second.caption = QStringLiteral("Second Alpha document");
    second.minimized = true;
    windows->setWindows({first, second});
    const auto alphaSnapshot = [&window, &panelId, &alphaId] {
        for (const QVariant &value : window.dockEntriesForPanel(panelId, QStringLiteral("hybrid")))
        {
            const auto entry = value.toMap();
            if (entry.value(QStringLiteral("appId")).toString() == alphaId)
                return entry;
        }
        return QVariantMap{};
    };
    auto merged = alphaSnapshot();
    QCOMPARE(merged.value("iconName"), alphaEntry.value("iconName"));
    QCOMPARE(merged.value("baseIconName"), alphaEntry.value("baseIconName"));
    QCOMPARE(merged.value("resolvedGlyph"), alphaEntry.value("resolvedGlyph"));
    QCOMPARE(merged.value("panelEntryId").toString(), alphaId);
    QVERIFY(!merged.value("runningAppId").toString().isEmpty());
    QCOMPARE(merged.value("windowPreviews").toList().size(), 2);
    QCOMPARE(merged.value("windowPreviews").toList().at(1).toMap()
                 .value("windowId").toString(), second.internalId);
    // Empty shows the panel's own entries alone and never an open
    // application: Alpha, open twice, is shown as it was, not running.
    QVERIFY(setType(QStringLiteral("empty")));
    QCOMPARE(shownIds(), QStringList({folderId, alphaId, betaId}));
    const QVariantMap quiet = alphaSnapshot();
    QVERIFY(!quiet.value("running").toBool());
    QVERIFY(quiet.value("runningAppId").toString().isEmpty());
    QVERIFY(quiet.value("windowPreviews").toList().isEmpty());
    QVERIFY(setType(QStringLiteral("hybrid")));
    second.caption = QStringLiteral("Renamed Alpha document");
    QVERIFY(windows->updateWindow(second));
    QCOMPARE(alphaSnapshot().value("windowPreviews").toList().at(1).toMap()
                 .value("title").toString(), second.caption);
    windows->clearWindows();
    QVERIFY(alphaSnapshot().value("windowPreviews").toList().isEmpty());
    QCOMPARE(alphaSnapshot().value("iconName"), alphaEntry.value("iconName"));
    QCOMPARE(shownIds(), QStringList({folderId, alphaId, betaId}));

    // Removal drops exactly one entry and is also refused for unknown ids.
    QVERIFY(!window.removePanelEntry(panelId, QStringLiteral("free-url:file:///nope")));
    QVERIFY(window.removePanelEntry(panelId, alphaId));
    QCOMPARE(shownIds(), QStringList({folderId, betaId}));
    QVERIFY(window.removePanelContent(panelId, folderId));
    QCOMPARE(window.panelEntryOrder(panelId), QStringList({betaId}));
}

// The rotation controls exist only where the resolver says
// the host can turn the scene. A native edge panel never sees them; a free
// radial panel does, with the static angle carrying the resolved degree range
// and the speed keeping its own schema bounds.
void PanelWindowCapabilityTest::wholePanelRotationFieldsAreGatedByTheResolver()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    PanelRegistry *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()
            ->contextProperty(QStringLiteral("panelRegistry"))
            .value<QObject *>());
    QVERIFY(registry);

    const auto fieldMap = [](const QVariantMap &snapshot)
    {
        QHash<QString, QVariantMap> fields;
        for (const QVariant &value : snapshot.value(QStringLiteral("panelFields")).toList())
        {
            const QVariantMap field = value.toMap();
            fields.insert(field.value(QStringLiteral("key")).toString(), field);
        }
        return fields;
    };
    const QStringList rotationKeys{
        QStringLiteral("panelRotationMode"),
        QStringLiteral("panelRotationSpeed"),
        QStringLiteral("panelRotationTrigger"),
        QStringLiteral("panelMotionTarget"),
        QStringLiteral("panelTravelSpeed"),
        QStringLiteral("scrollSensitivity"),
    };

    const QHash<QString, QVariantMap> nativeFields = fieldMap(
        window.panelSettingsEditorSnapshot(QStringLiteral("bottom"), QStringLiteral("studio")));
    for (const QString &key : rotationKeys)
    {
        QVERIFY2(!nativeFields.contains(key),
                 qPrintable(QStringLiteral("native panel exposes %1").arg(key)));
    }
    QVERIFY(!nativeFields.contains(QStringLiteral("layoutAngle")));

    const QString panelId = registry->addFreePanel();
    QVERIFY(!panelId.isEmpty());
    registry->setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("ring"));
    const QHash<QString, QVariantMap> freeFields = fieldMap(
        window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio")));
    for (const QString &key : rotationKeys)
    {
        QVERIFY2(freeFields.contains(key),
                 qPrintable(QStringLiteral("free ring panel lacks %1").arg(key)));
    }
    QVERIFY(freeFields.contains(QStringLiteral("layoutAngle")));
    QCOMPARE(freeFields.value(QStringLiteral("layoutAngle"))
                 .value(QStringLiteral("minimumValue")).toReal(), -180.0);
    QCOMPARE(freeFields.value(QStringLiteral("panelRotationSpeed"))
                 .value(QStringLiteral("minimumValue")).toReal(), 1.0);
    QCOMPARE(freeFields.value(QStringLiteral("panelRotationSpeed"))
                 .value(QStringLiteral("maximumValue")).toReal(), 180.0);
    QCOMPARE(freeFields.value(QStringLiteral("panelRotationMode"))
                 .value(QStringLiteral("choices")).toStringList(),
             QStringList({QStringLiteral("none"), QStringLiteral("clockwise"),
                          QStringLiteral("counter-clockwise")}));

    // A linear free layout has no centre to turn about: no rotation controls.
    registry->setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("horizontal"));
    const QHash<QString, QVariantMap> linearFields = fieldMap(
        window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio")));
    for (const QString &key : rotationKeys)
    {
        QVERIFY2(!linearFields.contains(key),
                 qPrintable(QStringLiteral("linear free panel exposes %1").arg(key)));
    }

    // The values persist through the ordinary transaction and reach the
    // renderer configuration the applet consumes.
    registry->setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("ring"));
    const QVariantMap result = window.applyPanelSettingsTransaction(
        panelId,
        registry->panelDefinition(panelId)->settingsRevision,
        {{QStringLiteral("panelRotationMode"), QStringLiteral("Counter-Clockwise")},
         {QStringLiteral("panelRotationSpeed"), 999},
         {QStringLiteral("panelRotationTrigger"), QStringLiteral("hover")}});
    QVERIFY2(result.value(QStringLiteral("success")).toBool(),
             qPrintable(result.value(QStringLiteral("errorMessage")).toString()));
    const QVariantMap configuration = window.panelRendererConfiguration(panelId);
    QCOMPARE(configuration.value(QStringLiteral("panelRotationMode")).toString(),
             QStringLiteral("counter-clockwise"));
    QCOMPARE(configuration.value(QStringLiteral("panelRotationSpeed")).toReal(), 180.0);
    QCOMPARE(configuration.value(QStringLiteral("panelRotationTrigger")).toString(),
             QStringLiteral("hover"));
    QVERIFY(configuration.value(QStringLiteral("capabilityResolution")).toMap()
                .value(QStringLiteral("rotation")).toMap()
                .value(QStringLiteral("available")).toBool());

    // What motion moves, the item travel
    // speed and the scroll sensitivity. A new free panel moves its items.
    QCOMPARE(registry->panelDefinition(panelId)->layout.motionTarget, QStringLiteral("items"));
    const auto motionFields = [&]() {
        return fieldMap(window.panelSettingsEditorSnapshot(panelId, QStringLiteral("studio")));
    };
    const auto set = [&](const QVariantMap &values) {
        const QVariantMap outcome = window.applyPanelSettingsTransaction(
            panelId, registry->panelDefinition(panelId)->settingsRevision, values);
        QVERIFY2(outcome.value(QStringLiteral("success")).toBool(),
                 qPrintable(outcome.value(QStringLiteral("errorMessage")).toString()));
    };
    auto fields = motionFields();
    QCOMPARE(fields.value(QStringLiteral("panelMotionTarget")).value(QStringLiteral("choices")).toStringList(),
             QStringList({QStringLiteral("items"), QStringLiteral("panel"), QStringLiteral("both")}));
    QStringList labels;
    for (const QVariant &option : fields.value(QStringLiteral("panelMotionTarget"))
             .value(QStringLiteral("options")).toList())
        labels.append(option.toMap().value(QStringLiteral("label")).toString());
    QCOMPARE(labels, QStringList({QStringLiteral("Items along the path"), QStringLiteral("Whole panel"),
                                  QStringLiteral("Both")}));
    QCOMPARE(fields.value(QStringLiteral("panelMotionTarget")).value(QStringLiteral("label")).toString(),
             QStringLiteral("Continuous motion moves"));
    QCOMPARE(fields.value(QStringLiteral("panelMotionTarget")).value(QStringLiteral("section")).toString(),
             QStringLiteral("panels-animations"));
    QCOMPARE(fields.value(QStringLiteral("scrollSensitivity")).value(QStringLiteral("minimumValue")).toReal(), 0.25);
    QCOMPARE(fields.value(QStringLiteral("scrollSensitivity")).value(QStringLiteral("maximumValue")).toReal(), 4.0);
    QCOMPARE(fields.value(QStringLiteral("scrollSensitivity")).value(QStringLiteral("section")).toString(),
             QStringLiteral("panels-animations"));
    QCOMPARE(fields.value(QStringLiteral("panelTravelSpeed")).value(QStringLiteral("label")).toString(),
             QStringLiteral("Item travel speed"));
    QCOMPARE(fields.value(QStringLiteral("panelRotationSpeed")).value(QStringLiteral("label")).toString(),
             QStringLiteral("Panel rotation speed"));
    // The speeds and the trigger act while continuous motion runs, each
    // speed on what it moves; what moves and the sensitivity always act,
    // because the wheel follows them.
    const auto inactive = [&](const QString &key) {
        return motionFields().value(key).value(QStringLiteral("inactive")).toBool();
    };
    set({{QStringLiteral("panelRotationMode"), QStringLiteral("none")}});
    for (const QString &key : {QStringLiteral("panelRotationSpeed"), QStringLiteral("panelRotationTrigger"),
                               QStringLiteral("panelTravelSpeed")})
        QVERIFY2(inactive(key), qPrintable(key + QStringLiteral(" acts without continuous motion")));
    for (const QString &key : {QStringLiteral("panelMotionTarget"), QStringLiteral("scrollSensitivity"),
                               QStringLiteral("panelRotationMode")})
        QVERIFY2(!inactive(key), qPrintable(key + QStringLiteral(" is hidden")));
    set({{QStringLiteral("panelRotationMode"), QStringLiteral("clockwise")},
         {QStringLiteral("panelMotionTarget"), QStringLiteral("items")}});
    QVERIFY(!inactive(QStringLiteral("panelTravelSpeed")));
    QVERIFY(inactive(QStringLiteral("panelRotationSpeed")));
    QVERIFY(!inactive(QStringLiteral("panelRotationTrigger")));
    set({{QStringLiteral("panelMotionTarget"), QStringLiteral("panel")}});
    QVERIFY(inactive(QStringLiteral("panelTravelSpeed")));
    QVERIFY(!inactive(QStringLiteral("panelRotationSpeed")));
    set({{QStringLiteral("panelMotionTarget"), QStringLiteral("both")}});
    QVERIFY(!inactive(QStringLiteral("panelTravelSpeed")));
    QVERIFY(!inactive(QStringLiteral("panelRotationSpeed")));
    // Saved, held to their ranges, and handed to the applet.
    set({{QStringLiteral("panelMotionTarget"), QStringLiteral("Both")},
         {QStringLiteral("panelTravelSpeed"), 99},
         {QStringLiteral("scrollSensitivity"), 0.01}});
    const QVariantMap moved = window.panelRendererConfiguration(panelId);
    QCOMPARE(moved.value(QStringLiteral("panelMotionTarget")).toString(), QStringLiteral("both"));
    QCOMPARE(moved.value(QStringLiteral("panelTravelSpeed")).toReal(), 5.0);
    QCOMPARE(moved.value(QStringLiteral("scrollSensitivity")).toReal(), 0.25);
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(panelId)->layout.motionTarget, QStringLiteral("both"));
    QCOMPARE(reloaded.panelDefinition(panelId)->layout.scrollSensitivity, 0.25);
    // An unknown choice falls back to the default, as an unknown trigger does.
    set({{QStringLiteral("panelMotionTarget"), QStringLiteral("sideways")}});
    QCOMPARE(window.panelRendererConfiguration(panelId).value(QStringLiteral("panelMotionTarget")).toString(),
             QStringLiteral("items"));
}

// Not a check: pictures of Appearance's Panel decorations section with a
// decoration worn - the tree open at it, and only the settings it has - for
// design reviews, saved only when ARCHDOCK_STUDIO_SNAPSHOT_DIR names a folder.
void PanelWindowCapabilityTest::studioDecorationPictures()
{
    const QString folder = qEnvironmentVariable("ARCHDOCK_STUDIO_SNAPSHOT_DIR");
    if (folder.isEmpty())
        QSKIP("Studio pictures only on request");
    QVERIFY(QDir().mkpath(folder));
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}, {"layout", "horizontal"}}).value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    for (const char *decoration : {"starship-red-core", "carina-nebula", "crimson-gold-banner"}) {
        QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
            {{"panelDecoration", QString::fromLatin1(decoration)}}).value("success").toBool());
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->resize(1100, 1500);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        QQuickItem *form = visibleItem(window, "studio-page-form");
        QQuickItem *tree = visibleItem(window, "studio-tree-panelDecoration");
        QVERIFY(form && tree);
        QVERIFY(QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(tree))));
        // The open subgroup's thumbnails are lit off the window's thread.
        QTest::qWait(4000);
        // The tree is open at the decoration worn.
        const QString state = QString::fromUtf8(QJsonDocument::fromVariant(QVariantList{
            tree->property("openGroups").value<QJSValue>().toVariant(),
            tree->property("openSubgroups").value<QJSValue>().toVariant(),
            tree->property("current"), tree->property("opened")}).toJson(QJsonDocument::Compact));
        QVERIFY2(visibleItem(window, QStringLiteral("studio-tree-item-") + QLatin1String(decoration)), qPrintable(state));
        if (QLatin1String(decoration) == QLatin1String("starship-red-core")) {
            // The materials its body can be made of, a subgroup open.
            QQuickItem *group = visibleItem(window, "studio-tree-material-group-Stones");
            QVERIFY(group);
            QVERIFY(QMetaObject::invokeMethod(group, "clicked"));
            QTest::qWait(300);
            QQuickItem *subgroup = visibleItem(window, "studio-tree-material-subgroup-Marble and Obsidian");
            QVERIFY(subgroup);
            QVERIFY(QMetaObject::invokeMethod(subgroup, "clicked"));
            QTest::qWait(300);
            QVERIFY(QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(group))));
            QTest::qWait(4000);
            QVERIFY(window->grabWindow().save(folder + "/decorations-materials.png"));
        }
        QVERIFY(window->grabWindow().save(folder + "/decorations-" + QLatin1String(decoration) + ".png"));
        window->close();
    }
}

// Not a check: pictures of what the follow-up of the Update button changes
// (renderer names, switched-off buttons, Plasma's line after an update),
// each with the places of its parts for cropping, saved only when
// ARCHDOCK_STUDIO_SNAPSHOT_DIR names a folder.
void PanelWindowCapabilityTest::studioFollowUpPictures()
{
    const QString folder = qEnvironmentVariable("ARCHDOCK_STUDIO_SNAPSHOT_DIR");
    if (folder.isEmpty())
        QSKIP("Studio pictures only on request");
    QVERIFY(QDir().mkpath(folder));
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    StandInUpdater standIn;
    standIn.state = QStringLiteral("up-to-date");
    standIn.attention = false;
    backend.setUpdatesForTesting(&standIn);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QObject *settings = engine.rootContext()->contextProperty("dockSettings").value<QObject *>();
    QVERIFY(registry && settings);
    const auto classic = qScopeGuard([settings] { settings->setProperty("studioTheme", QStringLiteral("classic")); });
    const QString panel = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // One picture of Studio on a page, with the places of the named parts.
    const auto picture = [&](const QString &name, const QString &panelId, int section, int page, QSize size,
                             const QStringList &parts, const QString &scrollTo = {}) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", panelId}, {"mainTabIndex", section}, {"subTabIndex", page}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->resize(size);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        if (!scrollTo.isEmpty()) {
            QQuickItem *form = visibleItem(window, QStringLiteral("studio-page-form"));
            QQuickItem *target = visibleItem(window, scrollTo);
            if (form && target)
                QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(target)));
            QTest::qWait(2500);
        }
        QVERIFY(window->grabWindow().save(folder + QLatin1Char('/') + name + QStringLiteral(".png")));
        QJsonObject places;
        for (const QString &part : parts) {
            if (QQuickItem *item = visibleItem(window, part)) {
                const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                places.insert(part, QJsonArray{r.x(), r.y(), r.width(), r.height()});
            }
        }
        QFile file(folder + QLatin1Char('/') + name + QStringLiteral(".json"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(places).toJson());
        window->close();
    };

    // Renderer names: the row under the preview, a panel preset card, an icon
    // preset card and a decoration card.
    picture(QStringLiteral("names-preview-row"), panel, 0, 0, {1280, 900},
            {QStringLiteral("panel-studio-preview-status"), QStringLiteral("panel-studio-preview-title")});
    picture(QStringLiteral("names-panel-preset"), QStringLiteral("bottom"), 1, 6, {1280, 2400},
            {QStringLiteral("preset-card-sci-fi-chassis-dark")});
    picture(QStringLiteral("names-icon-preset"), panel, 2, 4, {1280, 2400},
            {QStringLiteral("preset-card-dark-orb")});
    picture(QStringLiteral("names-decoration"), panel, 1, 2, {1280, 1400},
            {QStringLiteral("studio-decoration-obsidian-glass")});

    // Switched-off buttons, in a dark and the light theme: while an update
    // downloads, with nothing to apply, and the UI theme in use.
    for (const char *theme : {"classic", "alien-white"}) {
        QVERIFY(settings->setProperty("studioTheme", QString::fromLatin1(theme)));
        const QString suffix = QLatin1Char('-') + QString::fromLatin1(theme);
        standIn.state = QStringLiteral("updating");
        standIn.step = QStringLiteral("download");
        standIn.received = 9437184;
        standIn.canStop = true;
        standIn.hold(true);
        picture(QStringLiteral("off-updating") + suffix, panel, 7, 0, {1280, 900},
                {QStringLiteral("studio-section-icon-0"), QStringLiteral("studio-section-icon-7"),
                 QStringLiteral("studio-apply"), QStringLiteral("studio-cancel")});
        standIn.state = QStringLiteral("up-to-date");
        standIn.step.clear();
        standIn.canStop = false;
        standIn.hold(false);
        picture(QStringLiteral("off-nothing-to-apply") + suffix, panel, 0, 0, {1280, 900},
                {QStringLiteral("studio-apply"), QStringLiteral("studio-cancel")});
        picture(QStringLiteral("off-ui-themes") + suffix, panel, 6, 0, {1280, 2200},
                {QStringLiteral("studio-theme-use-") + QString::fromLatin1(theme),
                 QStringLiteral("studio-theme-use-teal-glass")});
    }
    QVERIFY(settings->setProperty("studioTheme", QStringLiteral("classic")));

    // The Updates page just after Plasma's panels did not come back: before
    // the line, Restarting; with it, the line and no Restart yet; later the
    // Restart button.
    standIn.state = QStringLiteral("restarting");
    standIn.attention = false;
    Q_EMIT standIn.changed();
    picture(QStringLiteral("plasma-restarting"), panel, 7, 0, {1280, 900}, {});
    standIn.state = QStringLiteral("finish");
    standIn.lineCode = QStringLiteral("L27");
    standIn.line = QStringLiteral("Plasma's panels did not come back after the Arch Dock update. Log out and in.");
    standIn.attention = true;
    standIn.setProperty("canRestart", false);
    Q_EMIT standIn.changed();
    picture(QStringLiteral("plasma-line-at-once"), panel, 7, 0, {1280, 900}, {});
    standIn.setProperty("canRestart", true);
    Q_EMIT standIn.changed();
    picture(QStringLiteral("plasma-line-later"), panel, 7, 0, {1280, 900}, {});
}

// Animations lists free-panel motion in the order it is
// decided and says what the wheel moves; Layout offers Direction for the open
// shapes as presets of the layout angle, which stays below it.
// Not a check: pictures of Panel Studio's real pages for design reviews
//, saved only when
// ARCHDOCK_STUDIO_SNAPSHOT_DIR names a folder.
namespace
{
// Whether a setting read back after a reload is the one written.
bool sameSetting(const QVariant &written, const QVariant &read)
{
    if (written.typeId() == QMetaType::Bool || read.typeId() == QMetaType::Bool)
        return written.toBool() == read.toBool();
    bool writtenNumber = false, readNumber = false;
    const double x = written.toDouble(&writtenNumber), y = read.toDouble(&readNumber);
    if (writtenNumber && readNumber && written.typeId() != QMetaType::QString)
        return std::abs(x - y) <= 1e-6 * std::max(1.0, std::abs(x));
    return written.toString().compare(read.toString(), Qt::CaseInsensitive) == 0;
}

// The other values a setting can take: every other choice, the other state
// of a switch, a number halfway to the far end of its range, a colour.
QVariantList otherSettingValues(const QVariantMap &field, const QVariant &current)
{
    const QStringList choices = field.value("choices").toStringList();
    QVariantList values;
    if (!choices.isEmpty())
    {
        for (const QString &choice : choices)
            if (choice.compare(current.toString(), Qt::CaseInsensitive) != 0)
                values.append(choice);
        return values;
    }
    const QString type = field.value("type").toString();
    if (type == QStringLiteral("boolean"))
        return {!current.toBool()};
    if ((type == QStringLiteral("integer") || type == QStringLiteral("real"))
        && field.value("minimumValue").isValid() && field.value("maximumValue").isValid())
    {
        const double low = field.value("minimumValue").toDouble(), high = field.value("maximumValue").toDouble();
        const double now = current.isValid() ? current.toDouble() : field.value("defaultValue").toDouble();
        double pick = now < (low + high) / 2 ? (now + high) / 2 : (now + low) / 2;
        if (type == QStringLiteral("integer"))
            pick = std::round(pick);
        if (std::abs(pick - now) < 1e-9)
            pick = std::abs(now - high) < 1e-9 ? low : high;
        return {type == QStringLiteral("integer") ? QVariant(qint64(pick)) : QVariant(pick)};
    }
    if (field.value("control").toString() == QStringLiteral("color"))
        return {QStringLiteral("#3366cc")};
    return {};
}
}

// An audit on request (ARCHDOCK_SETTINGS_AUDIT_FILE): every setting Panel
// Studio offers on a flat free panel, a 3D free panel and the bottom panel
// is given each of its other values; the report says which are refused,
// which do not come back after a reload, which no Studio page shows and
// which choices have no plain name. It reports; it does not fail.
void PanelWindowCapabilityTest::settingsAudit()
{
    const QString output = qEnvironmentVariable("ARCHDOCK_SETTINGS_AUDIT_FILE");
    if (output.isEmpty())
        QSKIP("Settings audit only on request");
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values);
    };
    const QString flat = registry->addFreePanel();
    QVERIFY(apply(flat, {{"type", "launcher"}, {"layout", "ring"}}).value("success").toBool());
    const QString solid = registry->addFreePanel();
    QVERIFY(apply(solid, {{"type", "launcher"}, {"layout", "ring"}, {"rendererTier", "true3d"}}).value("success").toBool());
    registry->setPanelValue("bottom", "visible", true);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QJsonArray findings;
    int tried = 0;
    const auto note = [&](const QString &panel, const QString &kind, const QString &key, const QVariant &value,
                          const QString &detail) {
        findings.append(QJsonObject{{"panel", panel}, {"kind", kind}, {"key", key},
                                    {"value", QJsonValue::fromVariant(value)}, {"detail", detail}});
    };
    for (const QString &panel : {flat, solid, QStringLiteral("bottom")})
    {
        const QVariantList fields = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
        // What the Studio's pages show for this panel.
        QSet<QString> shown;
        {
            std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
            QVERIFY(popup);
            for (int section = 0; section <= 4; ++section)
            {
                popup->setProperty("mainTabIndex", section);
                const int count = qMax(1, int(popup->property("currentSubtabs").value<QJSValue>().property("length").toInt()));
                for (int subtab = 0; subtab < count; ++subtab)
                {
                    QVariant offered;
                    QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
                        Q_ARG(QVariant, section), Q_ARG(QVariant, subtab));
                    if (!offered.toBool()) continue;
                    popup->setProperty("subTabIndex", subtab);
                    QVariant rows;
                    QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
                    for (const QVariant &row : rows.value<QJSValue>().toVariant().toList())
                        shown.insert(row.toMap().value("key").toString());
                }
            }
        }
        for (const QVariant &value : fields)
        {
            const QVariantMap field = value.toMap();
            const QString key = field.value("key").toString();
            if (field.value("inactive").toBool())
                continue;
            if (!shown.contains(key))
                note(panel, "not-on-any-page", key, {}, field.value("section").toString());
            for (const QVariant &option : field.value("options").toList())
            {
                const QVariantMap map = option.toMap();
                const QString label = map.value("label").toString().trimmed();
                if (label.isEmpty() || label == map.value("value").toString())
                    note(panel, "choice-without-plain-name", key, map.value("value"), label);
            }
            const QVariant current = registry->panelValue(panel, key);
            const QVariantList others = otherSettingValues(field, current);
            if (others.isEmpty())
                note(panel, "not-tried", key, current, field.value("type").toString() + "/" + field.value("control").toString());
            for (const QVariant &other : others)
            {
                ++tried;
                const QVariantMap result = apply(panel, {{key, other}});
                if (!result.value("success").toBool())
                {
                    note(panel, "refused", key, other, result.value("errorCode").toString());
                    continue;
                }
                PanelRegistry reloaded;
                const QVariant back = reloaded.panelValue(panel, key);
                if (!sameSetting(other, back))
                    note(panel, "not-kept-after-reload", key, other, back.toString());
                apply(panel, {{key, current}});
            }
        }
    }
    QFile file(output);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(QJsonObject{{"tried", tried}, {"findings", findings}}).toJson());
    qInfo("Settings audit: %d values tried, %d findings", tried, int(findings.size()));
}

void PanelWindowCapabilityTest::studioPagePictures()
{
    const QString folder = qEnvironmentVariable("ARCHDOCK_STUDIO_SNAPSHOT_DIR");
    if (folder.isEmpty())
        QSKIP("Studio pictures only on request");
    QVERIFY(QDir().mkpath(folder));
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}, {"layout", "ring"}, {"panelGlow", 0.5}}).value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    struct Page { int section; int page; const char *name; };
    for (const Page &page : {Page{1, 0, "panels-general"}, Page{1, 2, "panels-appearance"},
                             Page{1, 4, "panels-layout"}, Page{1, 6, "panels-presets"},
                             Page{2, 0, "icons-appearance"}, Page{2, 7, "icons-3d"}, Page{3, 0, "icon-tiles"},
                             Page{4, 0, "pedestals"}, Page{4, 2, "pedestals-3d"}}) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", page.section}, {"subTabIndex", page.page}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1200);
        QVERIFY(window->grabWindow().save(folder + QLatin1Char('/') + QLatin1String(page.name) + ".png"));
        if (QLatin1String(page.name) == QLatin1String("panels-layout")) {
            // The Dock layout list, opened: the shapes a free panel can take.
            QQuickItem *layouts = visibleItem(window, "studio-combo-layout");
            QVERIFY(layouts);
            auto *list = layouts->property("popup").value<QObject *>();
            QVERIFY(list);
            QVERIFY(QMetaObject::invokeMethod(list, "open"));
            QTest::qWait(1200);
            QVERIFY(window->grabWindow().save(folder + "/panels-layout-list.png"));
            QMetaObject::invokeMethod(list, "close");
        }
        if (QLatin1String(page.name) == QLatin1String("panels-presets")) {
            // Further down the same page: where the presets end and the
            // decorations begin: they are on Appearance, under the panelpaper.
            studio->setProperty("subTabIndex", 2);
            QTest::qWait(1200);
            QQuickItem *form = visibleItem(window, "studio-page-form");
            QQuickItem *first = visibleItem(window, "studio-decoration-obsidian-glass");
            QVERIFY(form && first);
            QVERIFY(QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(first))));
            QTest::qWait(1500);
            QVERIFY(window->grabWindow().save(folder + "/panels-appearance-decorations.png"));
        }
        window->close();
    }
    // Every UI theme on Appearance, Presets and the UI Themes page; the
    // theme in use goes back to Classic afterwards.
    {
        QObject *settings = engine.rootContext()->contextProperty("dockSettings").value<QObject *>();
        QVERIFY(settings);
        const auto classic = qScopeGuard([settings] { settings->setProperty("studioTheme", QStringLiteral("classic")); });
        for (const char *theme : {"classic", "teal-glass", "teal-hud", "amber-hud",
                                  "alien-white", "alien-black", "alien-green"}) {
            QVERIFY(settings->setProperty("studioTheme", QString::fromLatin1(theme)));
            for (const Page &page : {Page{1, 2, "appearance"}, Page{1, 3, "behavior"}, Page{1, 6, "presets"},
                                     Page{6, 0, "ui-themes"}}) {
                std::unique_ptr<QObject> studio(component.createWithInitialProperties({
                    {"selectedPanelId", panel}, {"mainTabIndex", page.section}, {"subTabIndex", page.page}}));
                auto *window = qobject_cast<QQuickWindow *>(studio.get());
                QVERIFY(window);
                window->show();
                QVERIFY(QTest::qWaitForWindowExposed(window));
                QTest::qWait(1200);
                const QString name = folder + "/theme-" + QLatin1String(theme) + "-" + QLatin1String(page.name);
                QVERIFY(window->grabWindow().save(name + ".png"));
                if (page.section == 6) {
                    // The later themes, further down the page.
                    QQuickItem *scroll = visibleItem(window, "studio-page-scroll");
                    QVERIFY(scroll);
                    auto *flick = scroll->property("contentItem").value<QQuickItem *>();
                    QVERIFY(flick);
                    flick->setProperty("contentY",
                        qMax(0.0, flick->property("contentHeight").toReal() - flick->height()));
                    QTest::qWait(600);
                    QVERIFY(window->grabWindow().save(name + "-2.png"));
                }
                window->close();
            }
        }
    }
    // The pages with pictures imported: the panel's look, its stands' and
    // its tiles', from a copy Arch Dock makes of a KDE wallpaper
    // (or of the test picture where the wallpaper is not installed).
    {
        const QString wallpaper = QStringLiteral("/usr/share/wallpapers/ColorfulCups/contents/images/2560x1600.jpg");
        const QString source = QFile::exists(wallpaper) ? wallpaper : QFINDTESTDATA("fixtures/pictures/red-blue.png");
        const QVariantMap copy = registry->importPicture(QUrl::fromLocalFile(source));
        QVERIFY2(copy.value("success").toBool(), qPrintable(copy.value("message").toString()));
        const QString picture = copy.value("url").toString();
        const QVariantMap applied = backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision,
            {{"panelPicture", picture}, {"appearance", "picture"}, {"pedestalShape", "disc"},
             {"pedestalPicture", picture}, {"pedestalMaterial", "picture"}});
        QVERIFY2(applied.value("success").toBool(), qPrintable(QJsonDocument::fromVariant(applied).toJson()));
        for (const Page &page : {Page{1, 2, "pictures-panels-appearance"}, Page{4, 0, "pictures-pedestals"}}) {
            std::unique_ptr<QObject> studio(component.createWithInitialProperties({
                {"selectedPanelId", panel}, {"mainTabIndex", page.section}, {"subTabIndex", page.page}}));
            auto *window = qobject_cast<QQuickWindow *>(studio.get());
            QVERIFY(window);
            window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            QTest::qWait(1500);
            QVERIFY(window->grabWindow().save(folder + QLatin1Char('/') + QLatin1String(page.name) + ".png"));
            if (page.section != 1) {
                // Again with the page scrolled to its Picture row.
                const QString key = QStringLiteral("pedestalPicture");
                QQuickItem *scroll = visibleItem(window, "studio-page-scroll");
                QQuickItem *row = visibleItem(window, "studio-picture-import-" + key);
                QVERIFY(scroll && row);
                auto *flick = scroll->property("contentItem").value<QQuickItem *>();
                QVERIFY(flick);
                auto *content = flick->property("contentItem").value<QQuickItem *>();
                QVERIFY(content);
                const qreal y = row->mapToItem(content, QPointF(0, 0)).y();
                flick->setProperty("contentY", qBound(0.0, y - flick->height() / 3,
                    qMax(0.0, flick->property("contentHeight").toReal() - flick->height())));
                QTest::qWait(600);
                QVERIFY(window->grabWindow().save(folder + QLatin1Char('/') + QLatin1String(page.name) + "-2.png"));
            }
            window->close();
        }
    }
    // The Profiles page with a saved profile, and that profile's panel open
    // in Panel Studio.
    {
        QString error;
        const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Work"),
            {*registry->panelDefinition(panel), *registry->panelDefinition(QStringLiteral("bottom"))}, &error);
        QVERIFY2(profile, qPrintable(error));
        const auto removeProfile = qScopeGuard([&] {
            if (const auto left = ArchDock::ProfileStore().load(profile->id))
                QVERIFY(ArchDock::ProfileStore().remove(profile->id, left->revision));
        });
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 5}, {"subTabIndex", 0}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1200);
        QVERIFY(window->grabWindow().save(folder + "/profiles.png"));
        QVariant opened;
        QVERIFY(QMetaObject::invokeMethod(studio.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
            Q_ARG(QVariant, profile->id), Q_ARG(QVariant, panel)));
        QVERIFY(opened.toBool());
        QTest::qWait(1200);
        QVERIFY(window->grabWindow().save(folder + "/profile-panel-general.png"));
        studio->setProperty("subTabIndex", 2);
        QTest::qWait(1200);
        QVERIFY(window->grabWindow().save(folder + "/profile-panel-appearance.png"));
        // Its decorations, on Appearance.
        {
            QQuickItem *form = visibleItem(window, "studio-page-form");
            QQuickItem *first = visibleItem(window, "studio-decoration-obsidian-glass");
            QVERIFY(form && first);
            QVERIFY(QMetaObject::invokeMethod(form, "scrollTo", Q_ARG(QVariant, QVariant::fromValue<QObject *>(first))));
        }
        QTest::qWait(1500);
        QVERIFY(window->grabWindow().save(folder + "/profile-panel-decorations.png"));
        window->close();
    }
    // A 3D panel's Appearance and 3D pages: its look, and how it stands.
    const QString platformPanel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(platformPanel,
        registry->panelDefinition(platformPanel)->settingsRevision,
        {{"type", "launcher"}, {"layout", "ring"}, {"rendererTier", "true3d"},
         {"scene3DMaterial", "lightning"}, {"scene3DTexture", "lightning"}}).value("success").toBool());
    for (const Page &page : {Page{1, 2, "panels-appearance-3d"}, Page{1, 10, "panels-3d"}}) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", platformPanel}, {"mainTabIndex", page.section}, {"subTabIndex", page.page}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        QVERIFY(window->grabWindow().save(folder + QLatin1Char('/') + QLatin1String(page.name) + ".png"));
        window->close();
    }
    // The same 3D panel wearing a picture in relief, scrolled to its Picture
    // row and Relief depth.
    {
        const QString wallpaper = QStringLiteral("/usr/share/wallpapers/Grey/contents/images/2560x1600.jpg");
        const QString source = QFile::exists(wallpaper) ? wallpaper : QFINDTESTDATA("fixtures/pictures/red-blue.png");
        const QVariantMap copy = registry->importPicture(QUrl::fromLocalFile(source));
        QVERIFY2(copy.value("success").toBool(), qPrintable(copy.value("message").toString()));
        const QVariantMap applied = backend.applyPanelSettingsTransaction(platformPanel,
            registry->panelDefinition(platformPanel)->settingsRevision,
            {{"panelPicture", copy.value("url")}, {"scene3DMaterial", "picture"}, {"scene3DTexture", "picture"},
             {"panelPictureDepth", 0.8}});
        QVERIFY2(applied.value("success").toBool(), qPrintable(QJsonDocument::fromVariant(applied).toJson()));
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", platformPanel}, {"mainTabIndex", 1}, {"subTabIndex", 2}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        QQuickItem *scroll = visibleItem(window, "studio-page-scroll");
        QQuickItem *row = visibleItem(window, "studio-picture-import-panelPicture");
        QVERIFY(scroll && row);
        auto *flick = scroll->property("contentItem").value<QQuickItem *>();
        QVERIFY(flick);
        auto *content = flick->property("contentItem").value<QQuickItem *>();
        QVERIFY(content);
        const qreal y = row->mapToItem(content, QPointF(0, 0)).y();
        flick->setProperty("contentY", qBound(0.0, y - flick->height() / 3,
            qMax(0.0, flick->property("contentHeight").toReal() - flick->height())));
        QTest::qWait(800);
        QVERIFY(window->grabWindow().save(folder + "/pictures-panels-appearance-3d.png"));
        window->close();
    }
    // Its stands wearing a picture of their own, in relief: the Pedestals
    // page scrolled to their Picture row, with the relief rows under it.
    {
        const QVariantMap copy = registry->importPicture(
            QUrl::fromLocalFile(QFINDTESTDATA("fixtures/pictures/red-blue.png")));
        QVERIFY2(copy.value("success").toBool(), qPrintable(copy.value("message").toString()));
        const QVariantMap applied = backend.applyPanelSettingsTransaction(platformPanel,
            registry->panelDefinition(platformPanel)->settingsRevision,
            {{"pedestalShape", "disc"}, {"pedestalPicture", copy.value("url")}, {"pedestalMaterial", "picture"}});
        QVERIFY2(applied.value("success").toBool(), qPrintable(QJsonDocument::fromVariant(applied).toJson()));
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", platformPanel}, {"mainTabIndex", 4}, {"subTabIndex", 0}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        QQuickItem *scroll = visibleItem(window, "studio-page-scroll");
        QQuickItem *row = visibleItem(window, "studio-picture-import-pedestalPicture");
        QVERIFY(scroll && row);
        auto *flick = scroll->property("contentItem").value<QQuickItem *>();
        QVERIFY(flick);
        auto *content = flick->property("contentItem").value<QQuickItem *>();
        QVERIFY(content);
        const qreal y = row->mapToItem(content, QPointF(0, 0)).y();
        flick->setProperty("contentY", qBound(0.0, y - flick->height() / 3,
            qMax(0.0, flick->property("contentHeight").toReal() - flick->height())));
        QTest::qWait(800);
        QVERIFY(window->grabWindow().save(folder + "/pictures-pedestals-3d.png"));
        window->close();
    }
    // The same 3D panel as a river, then as magma: its 3D page, where a 3D
    // panel's Panelpaper row is.
    for (const QString &look : {QStringLiteral("river"), QStringLiteral("magma")})
    {
        const QVariantMap applied = backend.applyPanelSettingsTransaction(platformPanel,
            registry->panelDefinition(platformPanel)->settingsRevision,
            {{"scene3DMaterial", look}, {"scene3DTexture", "theme"}});
        QVERIFY2(applied.value("success").toBool(), qPrintable(QJsonDocument::fromVariant(applied).toJson()));
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", platformPanel}, {"mainTabIndex", 1}, {"subTabIndex", 10}}));
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(1500);
        QVERIFY(window->grabWindow().save(folder + "/panels-3d-" + look + ".png"));
        window->close();
    }
}

void PanelWindowCapabilityTest::studioMotionAndDirectionRows()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values).value("success").toBool();
    };
    QVERIFY(set({{"type", "launcher"}, {"layout", "fan"}, {"panelRotationMode", "none"}}));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&]() {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 9}}));
    };
    const auto rows = [](QObject *studio, int subtab) {
        studio->setProperty("mainTabIndex", 1);
        studio->setProperty("subTabIndex", subtab);
        QVariant value;
        QMetaObject::invokeMethod(studio, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
        QVariantList result;
        for (const QVariant &row : value.toList())
            result.append(row.toMap());
        return result;
    };
    const auto keys = [](const QVariantList &page) {
        QStringList result;
        for (const QVariant &row : page) {
            const QString key = row.toMap().value("key").toString();
            if (!key.isEmpty()) result.append(key);
        }
        return result;
    };
    const auto notices = [](const QVariantList &page) {
        QStringList result;
        for (const QVariant &row : page)
            if (row.toMap().value("kind").toString() == QStringLiteral("notice"))
                result.append(row.toMap().value("text").toString());
        return result.join(QLatin1Char('\n'));
    };
    {
        auto studio = open(); QVERIFY(studio);
        const QVariantList animations = rows(studio.get(), 9);
        QCOMPARE(keys(animations), QStringList({"panelRotationMode", "panelMotionTarget", "scrollSensitivity"}));
        // No notes on the page.
        QVERIFY2(notices(animations).isEmpty(), qPrintable(notices(animations)));
    }
    QVERIFY(set({{"panelRotationMode", "clockwise"}}));
    {
        auto studio = open(); QVERIFY(studio);
        QCOMPARE(keys(rows(studio.get(), 9)), QStringList({"panelRotationMode", "panelMotionTarget",
            "panelTravelSpeed", "panelRotationTrigger", "scrollSensitivity"}));
    }
    QVERIFY(set({{"panelMotionTarget", "both"}}));
    {
        auto studio = open(); QVERIFY(studio);
        const QVariantList animations = rows(studio.get(), 9);
        QCOMPARE(keys(animations), QStringList({"panelRotationMode", "panelMotionTarget",
            "panelTravelSpeed", "panelRotationSpeed", "panelRotationTrigger", "scrollSensitivity"}));
        QVERIFY2(notices(animations).isEmpty(), qPrintable(notices(animations)));
    }
    QVERIFY(set({{"panelMotionTarget", "items"}, {"panelRotationMode", "none"}}));

    // Direction on Layout, beside the fine angle.
    const auto layoutPage = [&](QObject *studio) {
        for (int subtab = 0; subtab < 11; ++subtab) {
            const QVariantList page = rows(studio, subtab);
            if (keys(page).contains(QStringLiteral("layoutRadius")))
                return page;
        }
        return QVariantList{};
    };
    const auto directions = [](const QVariantList &page) {
        QVariantMap direction;
        int angles = 0;
        for (const QVariant &value : page) {
            const QVariantMap row = value.toMap();
            if (row.value("key").toString() != QStringLiteral("layoutAngle")) continue;
            ++angles;
            if (row.value("kind").toString() == QStringLiteral("combo")) direction = row;
        }
        QVariantMap result;
        for (const QVariant &option : direction.value("options").toList())
            result.insert(option.toMap().value("label").toString(), option.toMap().value("value"));
        result.insert(QStringLiteral("rows"), angles);
        result.insert(QStringLiteral("row"), direction);
        return result;
    };
    for (const auto &[layout, up] : std::initializer_list<std::pair<const char *, double>>{
             {"fan", 0}, {"arc", 0}, {"semicircle", 0}, {"radial", -90}}) {
        QVERIFY(set({{"layout", QString::fromLatin1(layout)}, {"layoutAngle", 0}}));
        auto studio = open(); QVERIFY(studio);
        const QVariantMap options = directions(layoutPage(studio.get()));
        QCOMPARE(options.value("rows").toInt(), 2);
        const auto wrapped = [](double angle) {
            const double value = std::fmod(std::fmod(angle, 360.0) + 540.0, 360.0) - 180.0;
            return value == -180.0 ? 180.0 : value;
        };
        QCOMPARE(options.value("Up").toDouble(), wrapped(up));
        QCOMPARE(options.value("Right").toDouble(), wrapped(up + 90));
        QCOMPARE(options.value("Down").toDouble(), wrapped(up + 180));
        QCOMPARE(options.value("Left").toDouble(), wrapped(up - 90));
        // Choosing a side stages that layout angle, held until Apply.
        const QVariant row = options.value("row");
        QVERIFY(QMetaObject::invokeMethod(studio.get(), "setFieldValue",
            Q_ARG(QVariant, row), Q_ARG(QVariant, options.value("Left"))));
        QCOMPARE(studio->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap()
                     .value("layoutAngle").toDouble(), wrapped(up - 90));
        QCOMPARE(registry->panelDefinition(panel)->layout.angle, 0.0);
        // A fine angle between the sides is shown as it is.
        QVERIFY(QMetaObject::invokeMethod(studio.get(), "setFieldValue",
            Q_ARG(QVariant, row), Q_ARG(QVariant, 37)));
        QVERIFY(directions(layoutPage(studio.get())).contains(QStringLiteral("Custom (37°)")));
    }
    QVERIFY(set({{"layout", "circular"}}));
    auto studio = open(); QVERIFY(studio);
    QCOMPARE(directions(layoutPage(studio.get())).value("rows").toInt(), 1);
}

// Package declarations govern available options;
// editable native controls stage values, and Apply alone persists them.
void PanelWindowCapabilityTest::studioIconAppearanceOptionsAreTransactional()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values).value("success").toBool();
    };
    const auto fields = [&]() {
        return backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList();
    };
    QVERIFY(set({{"type", "launcher"}, {"layout", "circular"}, {"iconTilesEnabled", true}}));
    for (const QString &style : {QStringLiteral("plain-original"), QStringLiteral("metallic-blue"),
             QStringLiteral("metallic-red"), QStringLiteral("neon-green"),
             QStringLiteral("neon-orange"), QStringLiteral("dark-orb")}) {
        QVERIFY(set({{"iconStyle", style}}));
        const QVariantList offered = fields();
        QVERIFY2(fieldKeys(offered).contains("iconShape"), qPrintable(style));
        QVERIFY(fieldKeys(offered).contains("iconDiameter"));
        QVERIFY(fieldKeys(offered).contains("iconLogoSize"));
        QCOMPARE(fieldKeys(offered).contains("iconPedestalEnabled"), style == "dark-orb");
        QCOMPARE(fieldKeys(offered).contains("iconBodyColor"), style != "plain-original");
    }
    QVERIFY(fieldByKey(fields(), "iconPedestalHeight").value("inactive").toBool());
    QVERIFY(set({{"iconPedestalEnabled", true}}));
    QVERIFY(!fieldByKey(fields(), "iconPedestalHeight").value("inactive").toBool());
    QVERIFY(set({{"iconOutlineWidth", 0}}));
    QVERIFY(fieldByKey(fields(), "iconOutlineColor").value("inactive").toBool());
    QVERIFY(set({{"iconTileMode", "custom"}}));
    for (const QString &key : {QStringLiteral("iconBodyColor"), QStringLiteral("iconGlowColor"),
             QStringLiteral("iconOutlineWidth"), QStringLiteral("iconPedestalEnabled")})
        QVERIFY2(!fieldKeys(fields()).contains(key), qPrintable(key));
    QVERIFY(set({{"iconTileMode", "style"}, {"iconPedestalEnabled", false}, {"iconOutlineWidth", -1}}));

    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&]() {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 2}, {"subTabIndex", 0}}));
    };
    const auto rows = [](QObject *studio) {
        QVariant value;
        QMetaObject::invokeMethod(studio, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
        QVariantList result;
        for (const QVariant &row : value.toList()) result.append(row.toMap());
        return result;
    };
    const auto draft = [](QObject *studio) {
        return studio->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
    };
    auto popup = open(); QVERIFY(popup);
    auto *window = qobject_cast<QQuickWindow *>(popup.get()); QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(QQuickTest::qWaitForPolish(window));
    auto *diameter = visibleItem(window, "studio-spin-iconDiameter"); QVERIFY(diameter);
    auto *outline = visibleItem(window, "studio-spin-iconOutlineWidth"); QVERIFY(outline);
    QCOMPARE(diameter->property("displayText").toString(), QStringLiteral("100%"));
    QCOMPARE(outline->property("displayText").toString(), QStringLiteral("Style default"));
    auto *input = qvariant_cast<QQuickItem *>(diameter->property("contentItem")); QVERIFY(input);
    input->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char key : QByteArray("74%")) QTest::keyClick(window, key);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(draft(popup.get()).value("iconDiameter").toInt(), 74);
    QCOMPARE(registry->panelDefinition(panel)->iconStyle.diameter, 100);
    input->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char key : QByteArray("invalid")) QTest::keyClick(window, key);
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(draft(popup.get()).value("iconDiameter").toInt(), 74);

    // The style's own pedestal is on Pedestals, the shape under the icons on
    // Icon Tiles (one page per setting).
    popup->setProperty("mainTabIndex", 4);
    popup->setProperty("subTabIndex", 0);
    QVERIFY(QQuickTest::qWaitForPolish(window));
    auto *pedestal = visibleItem(window, "studio-switch-iconPedestalEnabled"); QVERIFY(pedestal);
    pedestal->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(draft(popup.get()).value("iconPedestalEnabled").toBool());
    const auto rowFor = [&](const QString &key) {
        for (const auto &[section, subtab] : {std::pair{2, 0}, std::pair{3, 0}, std::pair{4, 0}}) {
            popup->setProperty("mainTabIndex", section);
            popup->setProperty("subTabIndex", subtab);
            const QVariant row = fieldByKey(rows(popup.get()), key);
            if (!row.toMap().isEmpty()) return row;
        }
        return QVariant{};
    };

    const QVariantMap values{{"iconShape", "hexagon"}, {"iconLogoSize", 88},
        {"iconOutlineWidth", 3}, {"iconBodyColor", "#162a39"},
        {"iconOutlineColor", "#90b7dc"}, {"iconGlowColor", "#28d6af"},
        {"iconPedestalEnabled", true}, {"iconPedestalHeight", 32}, {"iconPedestalColor", "#39597e"}};
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const QVariant row = rowFor(it.key());
        QVERIFY2(!row.toMap().isEmpty(), qPrintable(it.key()));
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue", Q_ARG(QVariant, row), Q_ARG(QVariant, it.value())));
    }
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    popup.reset();
    {
        PanelRegistry reloaded;
        const QVariantMap saved = reloaded.panelDefinition(panel)->toPersistedMap();
        QCOMPARE(saved.value("iconDiameter").toInt(), 74);
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            QVERIFY2(sameValue(saved.value(it.key()), it.value()), qPrintable(it.key()));
    }
    popup = open(); QVERIFY(popup);
    QCOMPARE(draft(popup.get()).value("iconDiameter").toInt(), 74);
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
        Q_ARG(QVariant, "reset-icon-style-options"), Q_ARG(QVariant, QVariantMap{})));
    QCOMPARE(draft(popup.get()).value("iconDiameter").toInt(), 100);
    QCOMPARE(draft(popup.get()).value("iconShape").toString(), QStringLiteral("hexagon"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
    QCOMPARE(registry->panelDefinition(panel)->iconStyle.diameter, 74);
    popup.reset();
    popup = open(); QVERIFY(popup);
    QCOMPARE(draft(popup.get()).value("iconPedestalHeight").toInt(), 32);
}

void PanelWindowCapabilityTest::studioTileParametersAreTransactional()
{
    // New tile controls preserve the original custom
    // shape/fill/border/opacity, stage before Apply, and survive reopening.
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const QVariantMap original{{"type", "launcher"}, {"layout", "circular"}, {"iconTileMode", "custom"},
        {"iconShape", "hexagon"}, {"iconTileColor", "#294b63"}, {"iconTileBorderColor", "#aabbcc"},
        {"iconTileBorderWidth", 3.0}, {"iconTileOpacity", 0.65}};
    QVERIFY(backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
        original).value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto open = [&]() {
        return std::unique_ptr<QObject>(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 3}}));
    };
    const auto rows = [](QObject *popup) {
        QVariant value;
        QMetaObject::invokeMethod(popup, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
        QVariantList result;
        for (const QVariant &row : value.toList()) result.append(row.toMap());
        return result;
    };
    const auto draft = [](QObject *popup) {
        return popup->property("selectedRendererCandidate").value<QJSValue>().toVariant().toMap();
    };
    auto popup = open(); QVERIFY(popup);
    auto *window = qobject_cast<QQuickWindow *>(popup.get()); QVERIFY(window);
    window->show(); QVERIFY(QTest::qWaitForWindowExposed(window)); QVERIFY(QQuickTest::qWaitForPolish(window));
    QVERIFY(visibleItem(window, "studio-combo-iconShape"));
    const QSet<QString> offered = fieldKeys(rows(popup.get()));
    for (const QString &key : {QStringLiteral("iconTileTexture"), QStringLiteral("iconTileThickness"),
            QStringLiteral("iconTileIconOffsetX"), QStringLiteral("iconTileIconOffsetY"), QStringLiteral("iconTileIconScale")})
        QVERIFY2(offered.contains(key), qPrintable(key));
    for (const QString &key : {QStringLiteral("iconTileBevel"), QStringLiteral("iconTileMaterial"), QStringLiteral("iconTileElevation"),
            QStringLiteral("iconTileForm")})
        QVERIFY2(!offered.contains(key), qPrintable(key + " must wait for a 3D renderer"));
    auto *texture = visibleItem(window, "studio-combo-iconTileTexture"); QVERIFY(texture);
    // End picks the last of the tile looks.
    texture->forceActiveFocus(); QTest::keyClick(window, Qt::Key_End);
    QTRY_COMPARE(draft(popup.get()).value("iconTileTexture").toString(), QStringLiteral("magma"));
    const QVariantMap values{{"iconTileTexture", "pedestal"}, {"iconTileThickness", 8.0},
        {"iconTileIconOffsetX", -9.0}, {"iconTileIconOffsetY", 6.0}, {"iconTileIconScale", 85}};
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const QVariant row = fieldByKey(rows(popup.get()), it.key());
        QVERIFY(!row.toMap().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue", Q_ARG(QVariant, row), Q_ARG(QVariant, it.value())));
    }
    QCOMPARE(registry->panelDefinition(panel)->iconStyle.tileThickness, 0.0);
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    popup.reset();
    {
        PanelRegistry reloaded;
        const auto saved = reloaded.panelDefinition(panel)->toPersistedMap();
        for (const auto &map : {original, values})
            for (auto it = map.cbegin(); it != map.cend(); ++it)
                QVERIFY2(sameValue(saved.value(it.key()), it.value()), qPrintable(it.key()));
    }
    popup = open(); QVERIFY(popup);
    QCOMPARE(draft(popup.get()).value("iconTileThickness").toDouble(), 8.0);
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
        Q_ARG(QVariant, "reset-icon-tile-options"), Q_ARG(QVariant, QVariantMap{})));
    QCOMPARE(draft(popup.get()).value("iconTileThickness").toDouble(), 0.0);
    QCOMPARE(draft(popup.get()).value("iconTileTexture").toString(), QStringLiteral("none"));
    for (auto it = original.cbegin(); it != original.cend(); ++it)
        QVERIFY2(sameValue(draft(popup.get()).value(it.key()), it.value()), qPrintable(it.key()));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "cancelStudioChanges"));
    QCOMPARE(registry->panelDefinition(panel)->iconStyle.tileThickness, 8.0);
}

// Fan opening, Stack length and Ring size stand on Behavior
// right under Folder layout, each only while its own layout is chosen and
// only on a free panel; Ring size only where the dock has a radius.
void PanelWindowCapabilityTest::studioFolderShapeRows()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id,
            registry->panelDefinition(id)->settingsRevision, values).value("success").toBool();
    };
    const auto set = [&](const QVariantMap &values) { return setOn(panel, values); };
    QVERIFY(set({{"type", "launcher"}, {"layout", "circular"}, {"panelRotationMode", "none"}}));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto keys = [](const QVariantList &page) {
        QStringList result;
        for (const QVariant &row : page) {
            const QString key = row.toMap().value("key").toString();
            if (!key.isEmpty()) result.append(key);
        }
        return result;
    };
    // The Behavior page, wherever it is: the one with Folder layout.
    const auto behaviourOf = [&](const QString &id) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 1}, {"subTabIndex", 0}}));
        for (int subtab = 0; studio && subtab < 11; ++subtab) {
            studio->setProperty("subTabIndex", subtab);
            QVariant value;
            QMetaObject::invokeMethod(studio.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
            if (keys(value.toList()).contains(QStringLiteral("folderLayout")))
                return keys(value.toList());
        }
        return QStringList{};
    };
    const auto behaviour = [&]() { return behaviourOf(panel); };
    const QStringList shapeKeys{"folderFanOpening", "folderRingSize", "folderTrackReach"};
    const QList<QPair<QString, QString>> cases{{"track", "folderTrackReach"}, {"fan", "folderFanOpening"},
        {"grid", ""}, {"arc", ""}, {"ring", "folderRingSize"}};
    for (const auto &[layout, setting] : cases) {
        QVERIFY(set({{"folderLayout", layout}}));
        const QStringList page = behaviour();
        QVERIFY2(!page.isEmpty(), qPrintable(layout));
        QStringList shown;
        for (const QString &key : page)
            if (shapeKeys.contains(key)) shown.append(key);
        QCOMPARE(shown, setting.isEmpty() ? QStringList{} : QStringList{setting});
        if (!setting.isEmpty())
            QCOMPARE(page.indexOf(setting), page.indexOf(QStringLiteral("folderLayout")) + 1);
    }
    const QVariantMap snapshot = backend.panelSettingsEditorSnapshot(panel, QStringLiteral("studio"));
    const QVariantList fields = snapshot.value(QStringLiteral("panelFields")).toList();
    const QVariantMap ringSize = fieldByKey(fields, QStringLiteral("folderRingSize"));
    QStringList labels;
    for (const QVariant &option : ringSize.value(QStringLiteral("options")).toList())
        labels.append(option.toMap().value(QStringLiteral("label")).toString());
    QCOMPARE(labels, QStringList({QStringLiteral("Small"), QStringLiteral("Same as panel")}));
    const QVariantMap opening = fieldByKey(fields, QStringLiteral("folderFanOpening"));
    QCOMPARE(opening.value(QStringLiteral("minimumValue")).toInt(), 40);
    QCOMPARE(opening.value(QStringLiteral("maximumValue")).toInt(), 160);
    QCOMPARE(opening.value(QStringLiteral("defaultValue")).toInt(), 90);
    // The values reach the applet.
    QVERIFY(set({{"folderFanOpening", 120}, {"folderRingSize", "panel"}}));
    const QVariantMap configuration = backend.panelRendererConfiguration(panel);
    QCOMPARE(configuration.value(QStringLiteral("folderFanOpening")).toInt(), 120);
    QCOMPARE(configuration.value(QStringLiteral("folderRingSize")).toString(), QStringLiteral("panel"));
    // A row of icons has no radius: Small is its only ring, not a choice.
    QVERIFY(set({{"layout", "horizontal"}}));
    QVERIFY(!behaviour().contains(QStringLiteral("folderRingSize")));
    // An edge panel's or a bar's folders open a popup. Every layout that
    // opens there as a fan offers Fan opening right under Folder layout, as a
    // free panel's Fan does; Grid, Ring and a saved Möbius do not, and Ring
    // size and how far a folder opens along the dock are never offered.
    const auto edgeShapeRows = [&](const QString &edgePanel, int opening) {
        for (const QString &layout : {QStringLiteral("fan"), QStringLiteral("track"), QStringLiteral("arc"),
                                      QStringLiteral("grid"), QStringLiteral("ring"), QStringLiteral("mobius")}) {
            const QString tag = edgePanel + QLatin1Char('/') + layout;
            QVERIFY2(setOn(edgePanel, {{"folderLayout", layout}}), qPrintable(tag));
            const QStringList page = behaviourOf(edgePanel);
            QVERIFY2(!page.isEmpty(), qPrintable(tag));
            QStringList shown;
            for (const QString &key : page)
                if (shapeKeys.contains(key)) shown.append(key);
            const bool fan = layout == QStringLiteral("fan") || layout == QStringLiteral("track")
                || layout == QStringLiteral("arc");
            QVERIFY2(shown == (fan ? QStringList{QStringLiteral("folderFanOpening")} : QStringList{}),
                     qPrintable(tag + QStringLiteral(": ") + shown.join(QLatin1Char(','))));
            if (fan)
                QCOMPARE(page.indexOf(QStringLiteral("folderFanOpening")),
                         page.indexOf(QStringLiteral("folderLayout")) + 1);
        }
        QVERIFY(setOn(edgePanel, {{"folderLayout", "fan"}}));
        const QVariantList edgeFields = backend.panelSettingsEditorSnapshot(edgePanel, QStringLiteral("studio"))
            .value(QStringLiteral("panelFields")).toList();
        const QVariantMap edgeOpening = fieldByKey(edgeFields, QStringLiteral("folderFanOpening"));
        QCOMPARE(edgeOpening.value(QStringLiteral("minimumValue")).toInt(), 40);
        QCOMPARE(edgeOpening.value(QStringLiteral("maximumValue")).toInt(), 160);
        QCOMPARE(edgeOpening.value(QStringLiteral("defaultValue")).toInt(), 90);
        QVERIFY2(fieldByKey(edgeFields, QStringLiteral("folderRingSize")).isEmpty(), qPrintable(edgePanel));
        QVERIFY2(fieldByKey(edgeFields, QStringLiteral("folderTrackReach")).isEmpty(), qPrintable(edgePanel));
        QCOMPARE(fieldByKey(edgeFields, QStringLiteral("folderLayout")).value(QStringLiteral("choices")).toStringList(),
                 QStringList({QStringLiteral("fan"), QStringLiteral("grid"), QStringLiteral("ring")}));
        // The value reaches the panel's applet.
        QVERIFY2(setOn(edgePanel, {{"folderFanOpening", opening}}), qPrintable(edgePanel));
        QCOMPARE(backend.panelRendererConfiguration(edgePanel).value(QStringLiteral("folderFanOpening")).toInt(),
                 opening);
    };
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    for (const QString &edgePanel : {QStringLiteral("bottom"), bar}) {
        edgeShapeRows(edgePanel, 140);
        if (QTest::currentTestFailed()) return;
    }
    // An Empty edge panel and an Empty bar hold the folders dropped on them
    // and open them in the same popup: the same rows.
    const QString emptyTop = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!emptyTop.isEmpty());
    QVERIFY(setOn(bar, {{"type", "empty"}}));
    for (const QString &edgePanel : {emptyTop, bar}) {
        edgeShapeRows(edgePanel, 125);
        if (QTest::currentTestFailed()) return;
    }
}

void PanelWindowCapabilityTest::edgeFolderPopupsTakeTheirSettings()
{
    // An edge panel's or a bar's folder popup opens its Fan Fan opening wide,
    // its ends clear of the dock's icons drawn past their cells (on stands or
    // in a hologram's light), and stands its children on Folder item stands;
    // a free panel's popup keeps its half circle and has no stands.
    const QString applet = sourceText(QStringLiteral("plasma-dock-widget/contents/ui/main.qml")).simplified();
    const QString host = sourceText(QStringLiteral("plasma-dock-widget/contents/ui/FolderExpansionHost.qml"))
        .simplified();
    QVERIFY(!applet.isEmpty() && !host.isEmpty());
    const qsizetype start = applet.indexOf(QStringLiteral("FolderExpansionHost {"));
    const qsizetype end = applet.indexOf(QStringLiteral("FolderTrackHost {"), start);
    QVERIFY(start >= 0 && end > start);
    const QString popup = applet.mid(start, end - start);
    for (const QString &code : {
             QStringLiteral("fanOpening: Number(root.configuration.folderFanOpening || 90)"),
             QStringLiteral("dockReaches: panelScene.pedestalHeadroom"),
             QStringLiteral("standAppearance: panelScene.appearance")})
        QVERIFY2(popup.contains(code), qPrintable(code));
    // Its children stand on Folder item stands, as a free panel's opening's
    // do, with the same settings.
    QCOMPARE(applet.count(QStringLiteral("pedestalSettings: root.folderStandsSeenAt(panelScene.standSeenAngle)")), 2);
    QVERIFY(popup.contains(QStringLiteral("pedestalSettings: root.folderStandsSeenAt(panelScene.standSeenAngle)")));
    for (const QString &code : {
             QStringLiteral("fanOpening: root.panelEdge === \"free\" ? 0 : root.fanOpening"),
             QStringLiteral("fanClearance: root.panelEdge === \"free\" ? 0 "
                            ": Math.max(0, root.dockReach + 4 - root.folderGap - content.padding)"),
             QStringLiteral("pedestalSettings: root.panelEdge === \"free\" ? ({}) : root.pedestalSettings"),
             QStringLiteral("standAppearance: root.standAppearance")})
        QVERIFY2(host.contains(code), qPrintable(code));
}

// An Empty free panel holds the folders, files and applications dropped on
// it, so its Behavior page offers the drop and folder settings, flat and in
// 3D. A panel whose Behavior page would hold nothing has no Behavior tab.
void PanelWindowCapabilityTest::emptyFreePanelShowsItsBehaviorPage()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(!panel.isEmpty());
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values).value("success").toBool();
    };
    QVERIFY(set({{"type", "empty"}, {"layout", "circular"}, {"panelRotationMode", "none"},
                 {"folderLayout", "track"}}));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    struct Page { bool offered = false; QStringList keys; };
    const auto behaviorPageOf = [&](const QString &id) {
        Page result;
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 1}, {"subTabIndex", 3}}));
        if (!studio) return result;
        QVariant offered;
        QVariant rows;
        QMetaObject::invokeMethod(studio.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, 1), Q_ARG(QVariant, 3));
        QMetaObject::invokeMethod(studio.get(), "panelBehaviorRows", Q_RETURN_ARG(QVariant, rows));
        result.offered = offered.toBool();
        for (const QVariant &row : rows.toList()) {
            const QString key = row.toMap().value(QStringLiteral("key")).toString();
            if (!key.isEmpty()) result.keys.append(key);
        }
        return result;
    };
    const auto behaviorPage = [&]() { return behaviorPageOf(panel); };
    const QStringList expected{"acceptDrops", "folderLayout", "folderTrackReach", "folderSpeed",
        "folderEasing", "folderExpandOnClick", "folderShowNames"};
    for (const QString &tier : {QStringLiteral("procedural2d"), QStringLiteral("true3d")}) {
        QVERIFY2(set({{"rendererTier", tier}}), qPrintable(tier));
        const Page page = behaviorPage();
        QVERIFY2(page.offered, qPrintable(tier));
        QCOMPARE(page.keys, expected);
    }
    // Each folder shape's own row follows the chosen shape on the Empty panel too.
    QVERIFY(set({{"folderLayout", "fan"}}));
    QVERIFY(behaviorPage().keys.contains(QStringLiteral("folderFanOpening")));
    QVERIFY(!behaviorPage().keys.contains(QStringLiteral("folderTrackReach")));
    // The settings reach the applet that opens the folders.
    QVERIFY(set({{"folderSpeed", 400}, {"acceptDrops", false}}));
    const QVariantMap configuration = backend.panelRendererConfiguration(panel);
    QCOMPARE(configuration.value(QStringLiteral("folderSpeed")).toInt(), 400);
    QCOMPARE(configuration.value(QStringLiteral("acceptDrops")).toBool(), false);
    // A free panel of running applications takes no drops and opens no
    // folders: its Behavior page would be empty, so it has no Behavior tab.
    QVERIFY(set({{"type", "tasks"}}));
    const Page tasks = behaviorPage();
    QVERIFY(!tasks.offered);
    QVERIFY(tasks.keys.isEmpty());
    // Panels along the screen edges keep their Behavior page as it was.
    const QVariantList bottom = backend.panelSettingsEditorSnapshot(QStringLiteral("bottom"),
        QStringLiteral("studio")).value(QStringLiteral("panelFields")).toList();
    QVERIFY(!fieldByKey(bottom, QStringLiteral("visibilityMode")).isEmpty());

    // An Empty edge panel and an Empty bar hold the folders, files and
    // applications added to them too: the same drop and folder settings, with
    // their popup's Fan opening, beside how the panel hides.
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const QString top = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!top.isEmpty());
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(setOn(bar, {{"type", "empty"}}).value("success").toBool());
    const QStringList edgeExpected{"acceptDrops", "folderLayout", "folderFanOpening", "folderSpeed",
        "folderEasing", "folderExpandOnClick", "folderShowNames"};
    const auto withoutHiding = [](QStringList keys) {
        keys.removeAll(QStringLiteral("visible"));
        keys.removeAll(QStringLiteral("visibilityMode"));
        return keys;
    };
    QStringList tiers{QStringLiteral("procedural2d")};
    if (ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT)
        tiers.append(QStringLiteral("true3d"));
    for (const QString &id : {top, bar}) {
        for (const QString &tier : tiers) {
            const QString tag = id + QLatin1Char('/') + tier;
            QVERIFY2(setOn(id, {{"rendererTier", tier}, {"folderLayout", "fan"}}).value("success").toBool(),
                     qPrintable(tag));
            const Page page = behaviorPageOf(id);
            QVERIFY2(page.offered, qPrintable(tag));
            QVERIFY2(withoutHiding(page.keys) == edgeExpected,
                     qPrintable(tag + QStringLiteral(": ") + page.keys.join(QLatin1Char(','))));
        }
    }
    const Page topPage = behaviorPageOf(top);
    QVERIFY(topPage.keys.contains(QStringLiteral("visible")));
    QVERIFY(topPage.keys.contains(QStringLiteral("visibilityMode")));
    // The same rows as a Launcher panel's.
    QVERIFY(setOn(QStringLiteral("bottom"), {{"type", "launcher"}, {"folderLayout", "fan"}}).value("success").toBool());
    QCOMPARE(withoutHiding(behaviorPageOf(QStringLiteral("bottom")).keys), edgeExpected);
    for (const QString &id : {top, bar}) {
        // Plasma's own Configure dialog offers them as for a Launcher panel.
        const QSet<QString> native = fieldKeys(backend.panelSettingsEditorSnapshot(id, QStringLiteral("native"))
            .value(QStringLiteral("panelFields")).toList());
        for (const QString &key : {QStringLiteral("acceptDrops"), QStringLiteral("folderLayout"),
                                   QStringLiteral("folderSpeed"), QStringLiteral("folderEasing"),
                                   QStringLiteral("folderExpandOnClick"), QStringLiteral("folderShowNames")})
            QVERIFY2(native.contains(key), qPrintable(id + QStringLiteral(": ") + key));
        QVERIFY2(!native.contains(QStringLiteral("folderFanOpening")), qPrintable(id));
        QVERIFY2(!native.contains(QStringLiteral("showBadges")), qPrintable(id));
        // Changed behind the Studio's back, the settings still take changes
        // and reach the applet.
        registry->setPanelValue(id, QStringLiteral("acceptDrops"), false);
        const QVariantMap applied = setOn(id, {{"acceptDrops", true}, {"folderLayout", "grid"}, {"folderSpeed", 400}});
        QVERIFY2(applied.value("success").toBool(), qPrintable(id + QStringLiteral(": ")
            + applied.value("errorCode").toString()));
        QVariantMap configuration = backend.panelRendererConfiguration(id);
        QCOMPARE(configuration.value(QStringLiteral("acceptDrops")).toBool(), true);
        QCOMPARE(configuration.value(QStringLiteral("folderLayout")).toString(), QStringLiteral("grid"));
        QCOMPARE(configuration.value(QStringLiteral("folderSpeed")).toInt(), 400);
        QVERIFY2(backend.setDockConfiguration(id, QStringLiteral("acceptDrops"), false), qPrintable(id));
        configuration = backend.panelRendererConfiguration(id);
        QCOMPARE(configuration.value(QStringLiteral("acceptDrops")).toBool(), false);
    }
    // A saved profile's copy of the Empty top panel takes them too, and the
    // desktop's panel stays as it is.
    QString error;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Edges"),
        {*registry->panelDefinition(top)}, &error);
    QVERIFY2(profile, qPrintable(error));
    const QString profileId = profile->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    const QVariantMap desktopTop = registry->panelDefinition(top)->toPersistedMap();
    QVERIFY(!fieldByKey(backend.profilePanelEditorSnapshot(profileId, top, QStringLiteral("studio"))
        .value(QStringLiteral("panelFields")).toList(), QStringLiteral("acceptDrops")).isEmpty());
    const QVariantMap kept = backend.applyProfilePanelSettings(profileId, top, profile->revision,
        {{"folderLayout", "ring"}});
    QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, top)->content.folderLayout, QStringLiteral("ring"));
    QCOMPARE(registry->panelDefinition(top)->toPersistedMap(), desktopTop);
    // A panel of running applications along an edge takes no drops: its
    // Behavior page holds how it hides alone, and a drop setting is refused.
    QVERIFY(setOn(QStringLiteral("bottom"), {{"type", "tasks"}}).value("success").toBool());
    QCOMPARE(behaviorPageOf(QStringLiteral("bottom")).keys,
             QStringList({QStringLiteral("visible"), QStringLiteral("visibilityMode")}));
    QCOMPARE(setOn(QStringLiteral("bottom"), {{"acceptDrops", false}}).value("errorCode").toString(),
             QStringLiteral("unavailable-panel-field"));
}

// What an application reports (a count, its progress, a short launch status)
// shows on its icon. An Empty panel, along an edge, a bar or free, offers
// Icons > Notifications while it holds an application among its own items,
// and the settings act on that icon; with folders and files alone it offers
// none.
void PanelWindowCapabilityTest::emptyPanelsOfferNotificationsWhileHoldingApplications()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString folder = files.filePath(QStringLiteral("Projects"));
    QVERIFY(QDir().mkpath(folder));
    QFile note(files.filePath(QStringLiteral("note.txt")));
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("note");
    note.close();
    QFile desktop(files.filePath(QStringLiteral("archdock-notify.desktop")));
    QVERIFY(desktop.open(QIODevice::WriteOnly));
    desktop.write("[Desktop Entry]\nType=Application\nName=Notify fixture\nExec=/bin/true\n");
    desktop.close();
    const QString desktopUrl = QUrl::fromLocalFile(desktop.fileName()).toString();
    const QString desktopEntry = ArchDock::PanelContent::urlEntryId(desktopUrl);
    auto *overlays = backend.findChild<ArchDock::OverlayModel *>();
    QVERIFY(overlays);
    const QString sender = QDBusConnection::sessionBus().isConnected()
        ? QDBusConnection::sessionBus().baseService() : QStringLiteral(":1.42");
    QVERIFY(overlays->ingest(sender, QStringLiteral("archdock-notify.desktop"),
        {{"count", 3LL}, {"count-visible", true}, {"progress", 0.5}, {"progress-visible", true}}, 0));
    QVERIFY(overlays->available());
    const QStringList three{QStringLiteral("showBadges"), QStringLiteral("showProgress"),
                            QStringLiteral("showTemporaryStatus")};
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    const auto offeredKeys = [&](const QString &id) {
        const QSet<QString> keys = fieldKeys(backend.panelSettingsEditorSnapshot(id, QStringLiteral("studio"))
            .value(QStringLiteral("panelFields")).toList());
        QStringList offered;
        for (const QString &key : three)
            if (keys.contains(key)) offered.append(key);
        return offered;
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    struct Page { bool offered = false; QStringList keys; };
    const auto notificationsPage = [&](const QString &id) {
        Page result;
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 2}, {"subTabIndex", 3}}));
        if (!studio) return result;
        QVariant offered;
        QVariant rows;
        QMetaObject::invokeMethod(studio.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, 2), Q_ARG(QVariant, 3));
        QMetaObject::invokeMethod(studio.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        result.offered = offered.toBool();
        for (const QVariant &row : rows.toList()) {
            const QString key = row.toMap().value(QStringLiteral("key")).toString();
            if (!key.isEmpty()) result.keys.append(key);
        }
        return result;
    };
    const auto notifyEntry = [&](const QString &id) {
        for (const QVariant &value : backend.dockEntriesForPanel(id, QStringLiteral("empty"))) {
            const QVariantMap entry = value.toMap();
            if (entry.value(QStringLiteral("panelEntryId")).toString() == desktopEntry)
                return entry;
        }
        return QVariantMap{};
    };

    const QString top = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!top.isEmpty());
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(setOn(bar, {{"type", "empty"}}).value("success").toBool());
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    QCOMPARE(registry->panelDefinition(free)->content.type, QStringLiteral("empty"));
    // A link shortcut is a desktop entry too, but no application.
    QFile link(files.filePath(QStringLiteral("archdock-link.desktop")));
    QVERIFY(link.open(QIODevice::WriteOnly));
    link.write("[Desktop Entry]\nType=Link\nName=Example\nURL=https://example.org/\nIcon=text-html\n");
    link.close();
    for (const QString &id : {top, bar, free}) {
        // Folders, files and links alone: nothing of theirs reports.
        QVERIFY2(backend.pinPanelUrls(id, {QUrl::fromLocalFile(folder).toString(),
                                           QUrl::fromLocalFile(note.fileName()).toString(),
                                           QUrl::fromLocalFile(link.fileName()).toString()}), qPrintable(id));
        QVERIFY2(offeredKeys(id).isEmpty(), qPrintable(id + QStringLiteral(": ") + offeredKeys(id).join(',')));
        QVERIFY2(!notificationsPage(id).offered, qPrintable(id));
        QCOMPARE(setOn(id, {{"showBadges", false}}).value("errorCode").toString(),
                 QStringLiteral("unavailable-panel-field"));
        // An application among them.
        QVERIFY2(backend.pinPanelUrls(id, {desktopUrl}), qPrintable(id));
        QVERIFY2(offeredKeys(id) == three, qPrintable(id + QStringLiteral(": ") + offeredKeys(id).join(',')));
        const Page page = notificationsPage(id);
        QVERIFY2(page.offered, qPrintable(id));
        QVERIFY2(page.keys == three, qPrintable(id + QStringLiteral(": ") + page.keys.join(',')));
        // What it reports shows on its icon, and each setting acts on it.
        QVariantMap entry = notifyEntry(id);
        QVERIFY2(!entry.isEmpty(), qPrintable(id));
        QCOMPARE(entry.value(QStringLiteral("badgeText")).toString(), QStringLiteral("3"));
        QCOMPARE(entry.value(QStringLiteral("progress")).toDouble(), 0.5);
        QVERIFY2(setOn(id, {{"showBadges", false}}).value("success").toBool(), qPrintable(id));
        QCOMPARE(notifyEntry(id).value(QStringLiteral("badgeText")).toString(), QString{});
        QVERIFY2(setOn(id, {{"showProgress", false}}).value("success").toBool(), qPrintable(id));
        QCOMPARE(notifyEntry(id).value(QStringLiteral("progress")).toDouble(), -1.0);
        overlays->setTemporaryStatus(QStringLiteral("archdock-notify.desktop"),
                                     QStringLiteral("Launch request accepted"));
        QCOMPARE(notifyEntry(id).value(QStringLiteral("temporaryStatus")).toString(),
                 QStringLiteral("Launch request accepted"));
        QVERIFY2(setOn(id, {{"showTemporaryStatus", false}}).value("success").toBool(), qPrintable(id));
        QCOMPARE(notifyEntry(id).value(QStringLiteral("temporaryStatus")).toString(), QString{});
        // Taken off the panel again, the rows go; the panel keeps its values.
        QVERIFY2(backend.removePanelContent(id, desktopEntry), qPrintable(id));
        QVERIFY2(offeredKeys(id).isEmpty(), qPrintable(id));
        QCOMPARE(registry->panelValue(id, QStringLiteral("showBadges")).toBool(), false);
    }
    // Panels whose content is applications offer them as before, whatever
    // they hold.
    for (const QString &type : {QStringLiteral("launcher"), QStringLiteral("tasks")}) {
        QVERIFY(setOn(QStringLiteral("bottom"), {{"type", type}}).value("success").toBool());
        QCOMPARE(offeredKeys(QStringLiteral("bottom")), three);
    }
    const QString freeLauncher = registry->addFreePanel();
    QVERIFY(!freeLauncher.isEmpty());
    QVERIFY(setOn(freeLauncher, {{"type", "launcher"}}).value("success").toBool());
    QVERIFY(backend.pinPanelUrls(freeLauncher, {QUrl::fromLocalFile(folder).toString()}));
    QCOMPARE(offeredKeys(freeLauncher), three);
}

// Running marks show on the entries of an edge panel's or a bar's own row that
// run: running tasks, both kinds, and a Launcher's pinned applications. So
// Icons > Indicators is offered there, and not on an Empty panel, whose own
// items never run, nor on a free panel, which draws no marks.
void PanelWindowCapabilityTest::launcherEdgePanelsAndBarsOfferIndicators()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto indicatorsOffered = [&](const QString &id) {
        return fieldKeys(backend.panelSettingsEditorSnapshot(id, QStringLiteral("studio"))
            .value(QStringLiteral("globalFields")).toList()).contains(QStringLiteral("showIndicators"));
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto indicatorsPage = [&](const QString &id, QStringList *keys) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 2}, {"subTabIndex", 2}}));
        if (!studio) return false;
        QVariant offered;
        QVariant rows;
        QMetaObject::invokeMethod(studio.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, 2), Q_ARG(QVariant, 2));
        QMetaObject::invokeMethod(studio.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &row : rows.toList()) {
            const QString key = row.toMap().value(QStringLiteral("key")).toString();
            if (!key.isEmpty()) keys->append(key);
        }
        return offered.toBool();
    };
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    for (const QString &type : {QStringLiteral("launcher"), QStringLiteral("tasks"), QStringLiteral("hybrid"),
                                QStringLiteral("empty")}) {
        for (const QString &id : {QStringLiteral("bottom"), bar, free}) {
            const QString tag = id + QLatin1Char('/') + type;
            QVERIFY2(setOn(id, {{"type", type}}), qPrintable(tag));
            QVERIFY2(indicatorsOffered(id) == (id != free && type != QStringLiteral("empty")), qPrintable(tag));
        }
    }
    for (const QString &id : {QStringLiteral("bottom"), bar}) {
        QVERIFY2(setOn(id, {{"type", "launcher"}}), qPrintable(id));
        QStringList keys;
        QVERIFY2(indicatorsPage(id, &keys), qPrintable(id));
        QCOMPARE(keys, QStringList{QStringLiteral("showIndicators")});
    }
    // A Launcher's pinned application that runs is marked running, which is
    // what the mark is drawn for, and the switch reaches the applet.
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QFile alpha(files.filePath(QStringLiteral("alpha.desktop")));
    QVERIFY(alpha.open(QIODevice::WriteOnly));
    alpha.write("[Desktop Entry]\nType=Application\nName=Alpha\nExec=/bin/true\n");
    alpha.close();
    const QUrl alphaUrl = QUrl::fromLocalFile(alpha.fileName());
    QVERIFY(backend.pinDockUrls({alphaUrl.toString()}));
    auto *windows = qobject_cast<WindowModel *>(engine.rootContext()
        ->contextProperty(QStringLiteral("windowModel")).value<QObject *>());
    QVERIFY(windows);
    WindowItem running;
    running.internalId = QStringLiteral("alpha-one");
    running.desktopFileName = alphaUrl.toLocalFile();
    running.caption = QStringLiteral("Alpha document");
    running.canActivate = true;
    windows->setWindows({running});
    for (const QString &id : {QStringLiteral("bottom"), bar}) {
        bool marked = false;
        QStringList seen;
        for (const QVariant &value : backend.dockEntriesForPanel(id, QStringLiteral("launcher"))) {
            const QVariantMap entry = value.toMap();
            seen.append(entry.value(QStringLiteral("displayName")).toString() + QLatin1Char('=')
                + entry.value(QStringLiteral("appId")).toString() + QLatin1Char('/')
                + entry.value(QStringLiteral("running")).toString());
            // A running application shows its window's title.
            if (entry.value(QStringLiteral("appId")).toString() == QFileInfo(alpha.fileName()).fileName())
                marked = entry.value(QStringLiteral("running")).toBool();
        }
        QVERIFY2(marked, qPrintable(id + QStringLiteral(": ") + seen.join(QStringLiteral(", "))));
    }
    QVERIFY(backend.applyPanelSettingsTransaction(QStringLiteral("bottom"),
        registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision, {},
        {{"showIndicators", false}}).value("success").toBool());
    QCOMPARE(backend.panelRendererConfiguration(QStringLiteral("bottom")).value(QStringLiteral("showIndicators"))
                 .toBool(), false);
}

// An Empty panel's Notifications go with its last application. A change to
// them pending in Panel Studio when the application is taken off the panel
// on the desktop can no longer be applied: it is dropped, the panel's other
// pending changes are kept, and Apply saves them.
void PanelWindowCapabilityTest::studioDropsAChangeToASettingThatWent()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QFile desktop(files.filePath(QStringLiteral("archdock-went.desktop")));
    QVERIFY(desktop.open(QIODevice::WriteOnly));
    desktop.write("[Desktop Entry]\nType=Application\nName=Went\nExec=/bin/true\n");
    desktop.close();
    const QString desktopUrl = QUrl::fromLocalFile(desktop.fileName()).toString();
    QVERIFY(QDir().mkpath(files.filePath(QStringLiteral("Projects"))));
    const QString top = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!top.isEmpty());
    QVERIFY(backend.pinPanelUrls(top, {desktopUrl,
                                       QUrl::fromLocalFile(files.filePath(QStringLiteral("Projects"))).toString()}));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", top}, {"mainTabIndex", 2}, {"subTabIndex", 3}}));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    const auto set = [&](const QString &key, const QVariant &value) {
        return QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", key}, {"scope", "panel"}})), Q_ARG(QVariant, value));
    };
    const auto pending = [&]() {
        const QVariant session = popup->property("editorSession");
        const QVariantMap values = session.metaType() == QMetaType::fromType<QJSValue>()
            ? session.value<QJSValue>().toVariant().toMap() : session.toMap();
        return values.value(QStringLiteral("panelChanges")).toMap();
    };
    QVERIFY(set(QStringLiteral("showTemporaryStatus"), false));
    QVERIFY(set(QStringLiteral("folderSpeed"), 500));
    QTRY_VERIFY(pending().contains(QStringLiteral("showTemporaryStatus")));
    QVERIFY(pending().contains(QStringLiteral("folderSpeed")));
    // On the desktop, the application is taken off the panel.
    QVERIFY(backend.removePanelContent(top, ArchDock::PanelContent::urlEntryId(desktopUrl)));
    QTRY_VERIFY2(!pending().contains(QStringLiteral("showTemporaryStatus")),
                 qPrintable(popup->property("studioError").toString()));
    QCOMPARE(pending().value(QStringLiteral("folderSpeed")).toInt(), 500);
    QCOMPARE(popup->property("studioError").toString(), QString{});
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    QCOMPARE(registry->panelValue(top, QStringLiteral("folderSpeed")).toInt(), 500);
    QCOMPARE(registry->panelValue(top, QStringLiteral("showTemporaryStatus")).toBool(), true);
}

// A stand's Look list leaves out the panel looks that draw a flat panel as
// a slab (Platform, Plate, Pedestal), since a stand has its own form; a
// stand that wears one keeps it in the list until another is chosen.
void PanelWindowCapabilityTest::standLooksLeaveOutPanelForms()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(!panel.isEmpty());
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values).value("success").toBool();
    };
    const auto choices = [&](const QString &key) {
        const QVariantList fields = backend.panelSettingsEditorSnapshot(panel, QStringLiteral("studio"))
            .value(QStringLiteral("panelFields")).toList();
        return fieldByKey(fields, key).value(QStringLiteral("choices")).toStringList();
    };
    QVERIFY(set({{"pedestalShape", "disc"}}));
    const QStringList forms{QStringLiteral("platform"), QStringLiteral("plate"), QStringLiteral("pedestal")};
    for (const QString &key : {QStringLiteral("pedestalMaterial"), QStringLiteral("pedestalTexture"),
                               QStringLiteral("folderPedestalMaterial"), QStringLiteral("folderPedestalTexture")}) {
        const QStringList offered = choices(key);
        if (key.startsWith(QStringLiteral("pedestal")))
            QVERIFY2(offered.contains(QStringLiteral("neon")), qPrintable(key));
        for (const QString &form : forms)
            QVERIFY2(!offered.contains(form), qPrintable(key + QStringLiteral(" offers ") + form));
    }
    // A stand already wearing Plate keeps it.
    QVERIFY(set({{"pedestalMaterial", "plate"}}));
    QVERIFY(choices(QStringLiteral("pedestalMaterial")).contains(QStringLiteral("plate")));
    QVERIFY(!choices(QStringLiteral("pedestalMaterial")).contains(QStringLiteral("platform")));
    QCOMPARE(registry->panelDefinition(panel)->surface.parameters3D.value("pedestalMaterial").toString(),
             QStringLiteral("plate"));
}

// Icons on a decoration stand bare till a tile is picked for them: Panel
// Studio then offers what picks one, not the settings of a tile that is not
// drawn, and its Overview lists no tiles. In 3D a texture and a thickness
// draw nothing, so they pick none.
void PanelWindowCapabilityTest::tileSettingsFollowTheBareIconsOnADecoration()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    const auto field = [&](const QString &key) {
        return fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList(), key);
    };
    const auto shown = [&](const QString &key) {
        const QVariantMap found = field(key);
        return !found.isEmpty() && !found.value("inactive").toBool();
    };
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto bare = [&]() { return field("iconTileMode").value("bareOnDecoration").toBool(); };
    const QStringList picks{QStringLiteral("iconTilesEnabled"), QStringLiteral("iconTileMode"),
                            QStringLiteral("iconTileTexture"), QStringLiteral("iconTileThickness")};
    const QStringList needATile{QStringLiteral("iconShape"), QStringLiteral("iconTileColor"),
                                QStringLiteral("iconTileOpacity"), QStringLiteral("iconTileBorderColor"),
                                QStringLiteral("iconTileBorderWidth"), QStringLiteral("iconTileIconOffsetX"),
                                QStringLiteral("iconTileIconOffsetY"), QStringLiteral("iconTileIconScale")};
    QVERIFY(apply({{"type", "launcher"}, {"layout", "circular"}, {"iconTilesEnabled", true}}));
    for (const QString &key : picks + needATile)
        QVERIFY2(shown(key), qPrintable(key));
    QVERIFY(!bare());

    QVERIFY(apply({{"panelDecoration", "starship-red-core"}}));
    QVERIFY(bare());
    for (const QString &key : picks)
        QVERIFY2(shown(key), qPrintable(key));
    for (const QString &key : needATile)
        QVERIFY2(!shown(key), qPrintable(key));
    // A shape alone, as panel presets set one, picks no tile.
    QVERIFY(apply({{"iconShape", "circle"}}));
    QVERIFY(bare());
    QVERIFY(!shown("iconTileGlow"));

    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    struct Studio { bool overview = true; QString about; QStringList keys; };
    const auto studio = [&]() {
        Studio result;
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", 3}, {"subTabIndex", 0}}));
        if (!popup) return result;
        QVariant offered, rows;
        QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
            Q_ARG(QVariant, 0), Q_ARG(QVariant, 2));
        QMetaObject::invokeMethod(popup.get(), "iconTileRows", Q_RETURN_ARG(QVariant, rows));
        result.overview = offered.toBool();
        for (const QVariant &row : rows.toList())
        {
            const QString key = row.toMap().value(QStringLiteral("key")).toString();
            if (!key.isEmpty()) result.keys.append(key);
            if (key == QStringLiteral("iconTileMode"))
                result.about = row.toMap().value(QStringLiteral("description")).toString();
        }
        return result;
    };
    Studio page = studio();
    QVERIFY(!page.overview);
    QVERIFY2(page.about.contains(QStringLiteral("bare")) && page.about.contains(QStringLiteral("texture")),
             qPrintable(page.about));
    for (const QString &key : needATile)
        QVERIFY2(!page.keys.contains(key), qPrintable(key));

    // Each way of picking a tile brings its settings back.
    for (const QVariantMap &pick : {QVariantMap{{"iconTileMode", "custom"}}, QVariantMap{{"iconTileTexture", "glass"}},
                                    QVariantMap{{"iconTileThickness", 6.0}}})
    {
        const QString what = pick.firstKey();
        QVERIFY2(apply(pick), qPrintable(what));
        QVERIFY2(!bare(), qPrintable(what));
        QVERIFY2(shown("iconShape") && shown("iconTileIconScale"), qPrintable(what));
        QVERIFY2(studio().overview, qPrintable(what));
        QVERIFY(apply({{"iconTileMode", "style"}, {"iconTileTexture", "none"}, {"iconTileThickness", 0.0}}));
        QVERIFY2(bare(), qPrintable(what));
    }
    // An icon style with a tile of its own is one.
    QVERIFY(apply({{"iconStyle", "metallic-blue"}}));
    QVERIFY(!bare());
    QVERIFY(shown("iconTileIconScale"));
    QVERIFY(apply({{"iconStyle", "plain-original"}}));

    // A texture picks a tile on a flat panel; in 3D, where there is none to
    // pick, the one the panel keeps picks nothing.
    QVERIFY(apply({{"iconTileTexture", "glass"}}));
    QVERIFY(!bare());
    QVERIFY(apply({{"rendererTier", "true3d"}}));
    QVERIFY(bare());
    QVERIFY(!shown("iconTileTexture"));
    QVERIFY(!shown("iconTileElevation"));
    QVERIFY(!studio().about.contains(QStringLiteral("texture")));
    QVERIFY(apply({{"iconTileMode", "custom"}}));
    QVERIFY(!bare());
    QVERIFY(shown("iconTileElevation"));
    QVERIFY(shown("iconTileColor"));

    // Without the decoration tiles are as before.
    QVERIFY(apply({{"iconTileMode", "style"}, {"panelDecoration", ""}}));
    QVERIFY(!bare());
    QVERIFY(shown("iconTileIconScale"));
}

// A free panel's stands wearing its decoration (Same as the panel on a
// panel wearing one, flat or 3D) are in the decoration's own colours, solid
// or as light: their Colour and Opacity rows go, and come back with another
// look and on a projector, which keeps its own finish. An opened folder's
// stands following them wear it too; in a style of their own, their own
// rows go the same way.
void PanelWindowCapabilityTest::standsWearingTheDecorationHideColourAndOpacity()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(!panel.isEmpty());
    const auto shown = [&](const QString &key) {
        const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
            .value("panelFields").toList(), key);
        return !field.isEmpty() && !field.value("inactive").toBool();
    };
    const auto apply = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    QVERIFY(apply({{"layout", "circular"}, {"rendererTier", "true3d"}, {"pedestalShape", "disc"},
                   {"folderPedestalShape", "none"}}));
    QVERIFY(shown(QStringLiteral("pedestalColor")));
    QVERIFY(shown(QStringLiteral("pedestalOpacity")));
    QVERIFY(apply({{"panelDecoration", "collective-hull"}}));
    QVERIFY(!shown(QStringLiteral("pedestalColor")));
    QVERIFY(!shown(QStringLiteral("pedestalOpacity")));
    QVERIFY(apply({{"pedestalMaterial", "neon"}}));
    QVERIFY(shown(QStringLiteral("pedestalColor")));
    QVERIFY(shown(QStringLiteral("pedestalOpacity")));
    QVERIFY(apply({{"pedestalMaterial", "panel"}}));
    QVERIFY(!shown(QStringLiteral("pedestalColor")));
    // Holographic stands wear it as light: no colour of their own either.
    QVERIFY(apply({{"hologramPedestals", true}}));
    QVERIFY(!shown(QStringLiteral("pedestalColor")));
    QVERIFY(!shown(QStringLiteral("pedestalOpacity")));
    QVERIFY(apply({{"hologramPedestals", false}}));
    QVERIFY(apply({{"folderPedestalShape", "same"}, {"folderPedestalOwnStyle", false}}));
    QVERIFY(!shown(QStringLiteral("pedestalColor")));
    QVERIFY(!shown(QStringLiteral("pedestalOpacity")));
    // Folder stands in a style of their own: in the panel's look they wear
    // it, in a look of their own they take a colour.
    QVERIFY(apply({{"folderPedestalOwnStyle", true}, {"folderPedestalMaterial", "panel"}}));
    QVERIFY(!shown(QStringLiteral("folderPedestalColor")));
    QVERIFY(!shown(QStringLiteral("folderPedestalOpacity")));
    QVERIFY(apply({{"folderPedestalMaterial", "metallic"}}));
    QVERIFY(shown(QStringLiteral("folderPedestalColor")));
    QVERIFY(shown(QStringLiteral("folderPedestalOpacity")));
    // A flat free panel wearing it: the same.
    QVERIFY(apply({{"rendererTier", "procedural2d"}}));
    QVERIFY(!shown(QStringLiteral("pedestalColor")));
    QVERIFY(!shown(QStringLiteral("pedestalOpacity")));
    QVERIFY(apply({{"rendererTier", "true3d"}, {"folderPedestalShape", "none"}, {"pedestalShape", "projector"}}));
    QVERIFY(shown(QStringLiteral("pedestalColor")));
}

// The Studio's preview takes no pointer, so on Icons > Behavior an icon
// animation the pointer starts plays on one preview icon shown as under the
// pointer, on a free panel, an edge panel or a bar; on other pages, or with
// another trigger, the preview is as it was.
void PanelWindowCapabilityTest::studioPreviewPlaysHoverAnimations()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(!panel.isEmpty());
    const auto set = [&](const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel,
            registry->panelDefinition(panel)->settingsRevision, values).value("success").toBool();
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // Shown when the Studio says so and its preview really shows its icon
    // as under the pointer (the preview takes no pointer of its own).
    const auto shownFor = [&](const QString &id, int section, int tab) {
        std::unique_ptr<QObject> studio(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", section}, {"subTabIndex", tab}}));
        if (!studio)
            return false;
        auto *preview = studio->findChild<QObject *>(QStringLiteral("panel-studio-live-renderer-preview"));
        const bool hovered = preview && preview->property("iconState").toString() == QStringLiteral("hover");
        const bool told = studio->property("previewShowsHoverAnimation").toBool();
        if (told != hovered)
            qWarning() << "the Studio and its preview disagree:" << told << hovered;
        return told && hovered;
    };
    const auto shown = [&](int section, int tab) { return shownFor(panel, section, tab); };
    QVERIFY(set({{"iconAnimation", "slow-y-turn"}, {"animationTrigger", "hover"}}));
    QVERIFY(shown(2, 1));
    QVERIFY(!shown(2, 0));
    QVERIFY(!shown(1, 3));
    // A panel along a screen edge and a bar show it the same way.
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const QString bottom = QStringLiteral("bottom");
    QVERIFY(setOn(bottom, {{"iconAnimation", "slow-y-turn"}, {"animationTrigger", "hover"}}));
    QVERIFY(shownFor(bottom, 2, 1));
    QVERIFY(!shownFor(bottom, 2, 0));
    QVERIFY(!shownFor(bottom, 1, 3));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(setOn(bar, {{"iconAnimation", "slow-y-turn"}, {"animationTrigger", "hover"}}));
    QVERIFY(shownFor(bar, 2, 1));
    QVERIFY(setOn(bottom, {{"animationTrigger", "idle"}}));
    QVERIFY(!shownFor(bottom, 2, 1));
    QVERIFY(setOn(bottom, {{"iconAnimation", "none"}, {"animationTrigger", "hover"}}));
    QVERIFY(!shownFor(bottom, 2, 1));
    QVERIFY(set({{"animationTrigger", "idle"}}));
    QVERIFY(!shown(2, 1));
    QVERIFY(set({{"iconAnimation", "none"}, {"animationTrigger", "hover"}}));
    QVERIFY(!shown(2, 1));
}

namespace
{
// Two applications pinned to the shared launchers, for previews of real icons.
QStringList pinPreviewApplications(PanelWindow &backend, const QTemporaryDir &files, int count = 2)
{
    QStringList urls;
    const QList<QPair<QString, QString>> applications{
        {QStringLiteral("terminal"), QStringLiteral("utilities-terminal")},
        {QStringLiteral("system"), QStringLiteral("applications-system")},
        {QStringLiteral("files"), QStringLiteral("system-file-manager")},
        {QStringLiteral("browser"), QStringLiteral("applications-internet")},
        {QStringLiteral("editor"), QStringLiteral("accessories-text-editor")},
        {QStringLiteral("mail"), QStringLiteral("internet-mail")}};
    for (const auto &[name, icon] : applications.mid(0, std::clamp(count, 0, int(applications.size()))))
    {
        QFile file(files.filePath(QStringLiteral("archdock-preview-%1.desktop").arg(name)));
        if (!file.open(QIODevice::WriteOnly))
            return {};
        file.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Preview %1\nIcon=%2\nExec=/bin/true\n")
            .arg(name, icon).toUtf8());
        file.close();
        urls.append(QUrl::fromLocalFile(file.fileName()).toString());
    }
    return backend.pinDockUrls(urls) ? urls : QStringList{};
}

// How many animations the preview's icon at `index` plays now (-1: no icon).
qsizetype previewIconAnimations(QObject *scene, int index)
{
    QVariant item;
    QMetaObject::invokeMethod(scene, "entryItemAt", Q_RETURN_ARG(QVariant, item), Q_ARG(QVariant, index));
    QObject *delegate = item.value<QObject *>();
    QObject *motion = delegate ? delegate->property("motionController").value<QObject *>() : nullptr;
    if (!motion)
        return -1;
    const QVariant ids = motion->property("activeProfileIds");
    return ids.metaType() == QMetaType::fromType<QJSValue>()
        ? ids.value<QJSValue>().toVariant().toList().size() : ids.toList().size();
}

QVariantList jsList(const QVariant &value)
{
    return value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant().toList() : value.toList();
}
}

// On Icons > Behavior the Studio's preview shows one of an edge panel's or a
// bar's real icons as under the pointer, and that icon alone plays the
// animation the pointer starts, as on a free panel's preview.
void PanelWindowCapabilityTest::studioEdgePreviewPlaysTheHoveredIconsAnimation()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QStringList urls = pinPreviewApplications(backend, files);
    QCOMPARE(urls.size(), 2);
    const auto setOn = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    const QString free = registry->addFreePanel();
    QVERIFY(!free.isEmpty());
    QVERIFY(backend.pinPanelUrls(free, urls));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    for (const QString &id : {QStringLiteral("bottom"), bar, free})
    {
        QVERIFY2(setOn(id, {{"iconAnimation", "slow-y-turn"}, {"animationTrigger", "hover"}}), qPrintable(id));
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", id}, {"mainTabIndex", 2}, {"subTabIndex", 1}, {"width", 980}, {"height", 820}}));
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QObject *preview = popup->findChild<QObject *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QVERIFY(preview);
        QTRY_VERIFY2(jsList(preview->property("effectiveEntries")).size() >= 2, qPrintable(id));
        // Real icons, not the bare panel's places.
        QVERIFY2(!jsList(preview->property("effectiveEntries")).at(1).toMap().value("placeholder").toBool(),
                 qPrintable(id));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QVERIFY(scene);
        QTRY_VERIFY2(previewIconAnimations(scene, 1) > 0, qPrintable(id));
        QCOMPARE(previewIconAnimations(scene, 0), qsizetype(0));
    }
}

// The same on a 3D edge panel, drawn with real graphics (edge-panel-3d-smoke
// runs it in the private session).
void PanelWindowCapabilityTest::studioEdge3DPreviewPlaysHoverAnimations()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Drawn with real graphics in edge-panel-3d-smoke");
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError|Binding loop|Cannot read property")));
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QCOMPARE(pinPreviewApplications(backend, files).size(), 2);
    QVERIFY(backend.applyPanelSettingsTransaction(QStringLiteral("bottom"),
        registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision,
        {{"rendererTier", "true3d"}, {"iconAnimation", "slow-y-turn"}, {"animationTrigger", "hover"}})
        .value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", QStringLiteral("bottom")}, {"mainTabIndex", 2}, {"subTabIndex", 1},
        {"width", 980}, {"height", 820}}));
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
    QObject *preview = popup->findChild<QObject *>(QStringLiteral("panel-studio-live-renderer-preview"));
    QVERIFY(preview);
    QObject *scene = preview->property("panelSceneItem").value<QObject *>();
    QVERIFY(scene);
    QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
    QTRY_VERIFY_WITH_TIMEOUT(previewIconAnimations(scene, 1) > 0, 10000);
    QCOMPARE(previewIconAnimations(scene, 0), qsizetype(0));
}

// A 3D edge panel's 3D page, drawn with real graphics: its tilt and the
// quality it is drawn at, Medium unless chosen, as a free panel's, and none
// of a free panel's turning, lighting or bending. A quality chosen there is
// the panel's on Apply.
void PanelWindowCapabilityTest::studioEdge3DPageOffersRenderQuality()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Drawn with real graphics in edge-panel-3d-smoke");
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError|Binding loop|Cannot read property")));
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QVERIFY(backend.applyPanelSettingsTransaction(QStringLiteral("bottom"),
        registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision, {{"rendererTier", "true3d"}})
        .value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", QStringLiteral("bottom")}, {"mainTabIndex", 1}, {"subTabIndex", 10},
        {"width", 980}, {"height", 820}}));
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
    const QStringList freeOnly{QStringLiteral("scene3DCameraYaw"), QStringLiteral("scene3DRoll"),
        QStringLiteral("scene3DFieldOfView"), QStringLiteral("scene3DThickness"), QStringLiteral("scene3DKeyLight"),
        QStringLiteral("scene3DFillLight"), QStringLiteral("scene3DTransitions"), QStringLiteral("scene3DFloat"),
        QStringLiteral("scene3DBand"), QStringLiteral("scene3DBend"), QStringLiteral("scene3DFold")};
    for (const char *rowsOf : {"panel3DRows", "rowsForCurrentPage"})
    {
        QVariant value;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), rowsOf, Q_RETURN_ARG(QVariant, value)));
        QStringList keys;
        QStringList actions;
        QVariantMap qualityRow;
        for (const QVariant &item : jsList(value))
        {
            const QVariantMap row = item.toMap();
            const QString key = row.value("key").toString();
            if (!key.isEmpty())
                keys.append(key);
            if (key == QStringLiteral("scene3DQuality"))
                qualityRow = row;
            for (const QVariant &action : jsList(row.value("actions")))
                actions.append(action.toMap().value("action").toString());
        }
        const QString page = QString::fromLatin1(rowsOf) + QStringLiteral(": ") + keys.join(',');
        for (const QString &key : {QStringLiteral("rendererTier"), QStringLiteral("scene3DCameraPitch"),
                                   QStringLiteral("scene3DQuality")})
            QVERIFY2(keys.contains(key), qPrintable(page));
        QVERIFY2(keys.indexOf(QStringLiteral("scene3DCameraPitch")) < keys.indexOf(QStringLiteral("scene3DQuality")),
                 qPrintable(page));
        for (const QString &key : freeOnly)
            QVERIFY2(!keys.contains(key), qPrintable(page));
        QVERIFY2(!actions.contains(QStringLiteral("reset-3d-transform"))
                 && !actions.contains(QStringLiteral("edit-3d-on-desktop")), qPrintable(actions.join(',')));
        QStringList labels;
        for (const QVariant &option : jsList(qualityRow.value("options")))
            labels.append(option.toMap().value("label").toString());
        QCOMPARE(labels, QStringList({QStringLiteral("Low"), QStringLiteral("Medium"), QStringLiteral("High")}));
    }
    QVariant shown;
    QMetaObject::invokeMethod(popup.get(), "panelValue", Q_RETURN_ARG(QVariant, shown),
                              Q_ARG(QVariant, QStringLiteral("scene3DQuality")), Q_ARG(QVariant, QString{}));
    QCOMPARE(shown.toString(), QStringLiteral("medium"));
    // The preview's 3D view draws at the chosen quality before Apply.
    QObject *preview = popup->findChild<QObject *>(QStringLiteral("panel-studio-live-renderer-preview"));
    QVERIFY(preview);
    const auto drawnQuality = [&]() {
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QObject *renderer = scene ? scene->property("activeSurfaceRenderer").value<QObject *>() : nullptr;
        return renderer ? renderer->property("effectiveQuality").toString() : QString{};
    };
    QCOMPARE(drawnQuality(), QStringLiteral("medium"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "scene3DQuality"}, {"scope", "panel"}})),
        Q_ARG(QVariant, QStringLiteral("high"))));
    QTRY_COMPARE(drawnQuality(), QStringLiteral("high"));
    QVariant applied;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied)));
    QVERIFY2(applied.toBool(), qPrintable(popup->property("studioError").toString()));
    QTRY_COMPARE(registry->panelDefinition(QStringLiteral("bottom"))->surface.parameters3D.value("quality").toString(),
                 QStringLiteral("high"));
}

// With ARCHDOCK_SCENE_EVIDENCE_DIR set, Panel Studio's pages of an edge
// panel's and a bar's settings (edge-panel fixes, pieces 6 and 15) are saved
// for the report's pictures, on the code before the fixes and after them.
// Nothing is checked here; the other tests check.
void PanelWindowCapabilityTest::studioEdgePagePictures()
{
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (evidence.isEmpty())
        QSKIP("Pictures only, with ARCHDOCK_SCENE_EVIDENCE_DIR set.");
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values, const QVariantMap &globals = {}) {
        backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values, globals);
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // The Studio on a page, as shown; a 3D page once its preview is drawn in
    // 3D; with a list opened where one is named.
    const auto picture = [&](const QString &name, const std::function<void(QObject *)> &open,
                             int section, int tab, const QString &list = {}, int height = 820) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", "bottom"}, {"width", 980}, {"height", height}}));
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        if (!window)
            return;
        open(popup.get());
        popup->setProperty("mainTabIndex", section);
        popup->setProperty("subTabIndex", tab);
        window->show();
        if (!QTest::qWaitForWindowExposed(window))
            return;
        QElapsedTimer drawn;
        drawn.start();
        while (popup->property("scene3DControlsAvailable").toBool()
               && !popup->property("scene3DQualityVisible").toBool() && drawn.elapsed() < 8000)
            QTest::qWait(100);
        QTest::qWait(1200);
        if (!list.isEmpty())
        {
            if (QQuickItem *combo = visibleItem(window, list))
            {
                if (QObject *menu = combo->property("popup").value<QObject *>())
                    QMetaObject::invokeMethod(menu, "open");
                QTest::qWait(600);
            }
        }
        window->grabWindow().save(QDir(evidence).filePath(name + QStringLiteral(".png")));
    };
    const auto select = [](const QString &id) {
        return [id](QObject *popup) { popup->setProperty("selectedPanelId", id); };
    };
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QVERIFY(QDir().mkpath(files.filePath(QStringLiteral("Projects"))));
    QFile desktop(files.filePath(QStringLiteral("archdock-notify.desktop")));
    QVERIFY(desktop.open(QIODevice::WriteOnly));
    desktop.write("[Desktop Entry]\nType=Application\nName=Notify\nIcon=utilities-terminal\nExec=/bin/true\n");
    desktop.close();
    // Two applications on the edge panels, so that their previews show icons.
    QCOMPARE(pinPreviewApplications(backend, files).size(), 2);

    // Piece 15: the bottom panel's Size page with its Length list open, then
    // the panel filling its edge, its Size and General pages.
    picture(QStringLiteral("p15-size-bottom-length-list"), select(QStringLiteral("bottom")), 1, 1,
            QStringLiteral("studio-combo-lengthMode"));
    apply(QStringLiteral("bottom"), {{"lengthMode", "fill"}, {"dynamic", false}});
    picture(QStringLiteral("p15-size-bottom-filling"), select(QStringLiteral("bottom")), 1, 1);
    picture(QStringLiteral("p15-general-bottom-filling"), select(QStringLiteral("bottom")), 1, 0);
    apply(QStringLiteral("bottom"), {{"lengthMode", "fixed"}});

    // Fault 16: an Empty top panel's Behavior page.
    const QString top = registry->addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!top.isEmpty());
    backend.pinPanelUrls(top, {QUrl::fromLocalFile(files.filePath(QStringLiteral("Projects"))).toString()});
    picture(QStringLiteral("p6-16-empty-top-behavior"), select(top), 1, 3);
    // Fault 31: the same panel holding an application that reports a count,
    // on Icons > Notifications; the bottom panel as Launcher on Icons >
    // Indicators.
    backend.pinPanelUrls(top, {QUrl::fromLocalFile(desktop.fileName()).toString()});
    if (auto *overlays = backend.findChild<ArchDock::OverlayModel *>())
        overlays->ingest(QDBusConnection::sessionBus().isConnected()
            ? QDBusConnection::sessionBus().baseService() : QStringLiteral(":1.42"),
            QStringLiteral("archdock-notify.desktop"), {{"count", 3LL}, {"count-visible", true}}, 0);
    picture(QStringLiteral("p6-31-empty-top-notifications"), select(top), 2, 3);
    apply(QStringLiteral("bottom"), {{"type", "launcher"}});
    picture(QStringLiteral("p6-31-launcher-bottom-indicators"), select(QStringLiteral("bottom")), 2, 2);
    // Fault 32: the bottom panel in Neon, its Appearance page.
    apply(QStringLiteral("bottom"), {{"appearance", "neon"}});
    picture(QStringLiteral("p6-32-neon-bottom-appearance"), select(QStringLiteral("bottom")), 1, 2);
    // Fault 33: Icons > Behavior with an animation the pointer starts.
    apply(QStringLiteral("bottom"), {{"appearance", "glass"}, {"iconAnimation", "slow-y-turn"},
                                     {"animationTrigger", "hover"}});
    picture(QStringLiteral("p6-33-bottom-icon-behavior"), select(QStringLiteral("bottom")), 2, 1);
    apply(QStringLiteral("bottom"), {{"iconAnimation", "none"}});
    // Faults 18, 35, 34: the bottom panel in 3D in Lightning: Appearance, the
    // 3D page, and Pedestals > 3D with Auto stands.
    apply(QStringLiteral("bottom"), {{"appearance", "lightning"}});
    apply(QStringLiteral("bottom"), {{"rendererTier", "true3d"}});
    picture(QStringLiteral("p6-18-3d-bottom-appearance"), select(QStringLiteral("bottom")), 1, 2);
    picture(QStringLiteral("p6-35-3d-bottom-3d-page"), select(QStringLiteral("bottom")), 1, 10);
    apply(QStringLiteral("bottom"), {{"pedestalShape", "auto"}});
    picture(QStringLiteral("p6-34-3d-bottom-stands-3d"), select(QStringLiteral("bottom")), 4, 2);
    // Fault 39: a saved profile's left panel, which hides, edited from the
    // Profiles page while it is not on the desktop: its Behavior page with
    // the hiding list open.
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    QVERIFY(!left.isEmpty());
    apply(left, {{"visibilityMode", "auto-hide"}});
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Away"), {*registry->panelDefinition(left)},
                                                        &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto kept = ArchDock::ProfileStore().load(profileId))
            ArchDock::ProfileStore().remove(profileId, kept->revision);
    });
    registry->removePanel(left);
    picture(QStringLiteral("p6-39-profile-left-behavior"), [&](QObject *popup) {
        popup->setProperty("mainTabIndex", 5);
        QMetaObject::invokeMethod(popup, "editProfilePanel", Q_ARG(QVariant, profileId), Q_ARG(QVariant, left));
    }, 1, 3, QStringLiteral("studio-combo-visibilityMode"), 1060);
}

namespace
{
// A JavaScript value read off a QML object, as a map.
QVariantMap jsMap(const QVariant &value)
{
    return value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
}

// Panel Studio, shown on a page of a panel, at the size the owner uses it.
std::unique_ptr<QObject> openStudio(QQmlComponent &component, const QString &id, int section = 0, int tab = 0,
                                    const QVariantMap &more = {})
{
    QVariantMap properties{{"selectedPanelId", id}, {"mainTabIndex", section}, {"subTabIndex", tab},
                           {"width", 980}, {"height", 820}};
    for (auto it = more.cbegin(); it != more.cend(); ++it)
        properties.insert(it.key(), it.value());
    std::unique_ptr<QObject> popup(component.createWithInitialProperties(properties));
    if (auto *window = qobject_cast<QQuickWindow *>(popup.get()))
    {
        window->show();
        QTest::qWaitForWindowExposed(window);
    }
    return popup;
}

// The icon a preview's scene draws at `index`.
QQuickItem *previewIcon(QObject *scene, int index)
{
    QObject *repeater = scene->property("iconDelegates").value<QObject *>();
    QQuickItem *slot = nullptr;
    if (repeater)
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, slot), Q_ARG(int, index));
    return slot ? slot->property("delegateItem").value<QQuickItem *>() : nullptr;
}

// How thick an edge panel is, across its edge.
double panelThicknessOf(PanelRegistry *registry, const QString &id)
{
    const auto definition = registry->panelDefinition(id);
    const QString edge = definition->placement.edge;
    return edge == QStringLiteral("left") || edge == QStringLiteral("right")
        ? definition->placement.width : definition->placement.height;
}

// Whether a rectangle of `item` lies inside `frame`, as drawn (half a pixel).
bool insideItem(QQuickItem *item, const QRectF &rect, QQuickItem *frame)
{
    const QRectF mapped = item->mapRectToItem(frame, rect);
    return mapped.left() >= -0.5 && mapped.top() >= -0.5
        && mapped.right() <= frame->width() + 0.5 && mapped.bottom() <= frame->height() + 0.5;
}
}

namespace
{
// A folder and a file a test pins to a panel, and the ids the panel gives
// them.
struct OwnItems
{
    QTemporaryDir files;
    QStringList urls;
    QString folderId;
    QString noteId;

    bool make()
    {
        const QString folder = files.filePath(QStringLiteral("Projects"));
        QFile note(files.filePath(QStringLiteral("note.txt")));
        if (!files.isValid() || !QDir().mkpath(folder) || !note.open(QIODevice::WriteOnly))
            return false;
        note.write("note");
        note.close();
        urls = {QUrl::fromLocalFile(folder).toString(), QUrl::fromLocalFile(note.fileName()).toString()};
        folderId = ArchDock::PanelContent::urlEntryId(urls.first());
        noteId = ArchDock::PanelContent::urlEntryId(urls.last());
        return true;
    }
    QStringList ids() const { return {folderId, noteId}; }
};

// The ids of the entries that are not status pills.
QStringList ownIds(const QVariantList &entries)
{
    QStringList ids;
    for (const QVariant &value : entries)
    {
        const QVariantMap entry = value.toMap();
        if (!entry.value(QStringLiteral("isStatus")).toBool())
            ids.append(entry.value(QStringLiteral("appId")).toString());
    }
    return ids;
}

// Those entries as "id@segment".
QStringList placedIn(const QVariantList &entries)
{
    QStringList placed;
    for (const QVariant &value : entries)
    {
        const QVariantMap entry = value.toMap();
        if (!entry.value(QStringLiteral("isStatus")).toBool())
            placed.append(entry.value(QStringLiteral("appId")).toString() + QLatin1Char('@')
                          + entry.value(QStringLiteral("segmentId")).toString());
    }
    return placed;
}

// What Panel Studio's preview of a panel draws on its places ("bare" for an
// empty place, an item's id, "" for a stand-in icon), and whether it shows
// the panel bare. A new Studio each time: a Studio reads a panel's items
// again only when it is shown again.
std::pair<QStringList, bool> studioPreviewOf(QQmlComponent &component, const QString &id)
{
    std::unique_ptr<QObject> popup = openStudio(component, id);
    QStringList shown;
    if (!popup)
        return {shown, false};
    if (auto *preview = popup->findChild<QObject *>(QStringLiteral("panel-studio-live-renderer-preview")))
    {
        for (const QVariant &value : jsList(preview->property("effectiveEntries")))
        {
            const QVariantMap entry = value.toMap();
            shown.append(entry.value(QStringLiteral("placeholder")).toBool() ? QStringLiteral("bare")
                                                                             : entry.value(QStringLiteral("appId")).toString());
        }
    }
    const bool bare = popup->property("previewShowsBarePanel").toBool();
    if (auto *window = qobject_cast<QQuickWindow *>(popup.get()))
        window->close();
    return {shown, bare};
}
}

// Panel Studio's preview draws an edge panel or a bar as the dock does: on
// the edge it stands on, as thick as it is, in its host's look, its stands
// and holographic icons away from that edge and whole in the picture, its
// row laid out as the dock widget lays it out; a side panel's card is tall
// enough for it. A free panel's is as before.
void PanelWindowCapabilityTest::studioPreviewDrawsEdgePanelsAsTheyAre()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QCOMPARE(pinPreviewApplications(backend, files, 6).size(), 6);
    const QString side = registry->addPanel(QStringLiteral("right"), QStringLiteral("launcher"));
    const QString topBar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString leftBar = backend.createBar(QStringLiteral("left"), QStringLiteral("launcher"));
    const QString free = registry->addFreePanel();
    QVERIFY(!side.isEmpty() && !topBar.isEmpty() && !leftBar.isEmpty() && !free.isEmpty());
    const auto apply = [&](const QString &id, const QVariantMap &values, const QVariantMap &globals = {}) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values,
                                                     globals).value("success").toBool();
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QList<QPair<QString, QString>> panels{{QStringLiteral("bottom"), QStringLiteral("plasma")},
        {QStringLiteral("top"), QStringLiteral("plasma")}, {side, QStringLiteral("plasma")},
        {topBar, QStringLiteral("bar")}, {leftBar, QStringLiteral("bar")}, {free, QString{}}};
    const auto cardHeight = [](QObject *popup) {
        auto *card = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-preview-card"));
        return card ? card->height() : -1.0;
    };
    for (const auto &[id, host] : panels)
    {
        std::unique_ptr<QObject> popup = openStudio(component, id);
        QVERIFY2(popup, qPrintable(id));
        auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QVERIFY2(preview, qPrintable(id));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QVERIFY2(scene, qPrintable(id));
        QCOMPARE(preview->property("edgeHost").toString(), host);
        if (host.isEmpty())
        {
            QCOMPARE(scene->property("panelThickness").toDouble(), 0.0);
            QTRY_COMPARE(cardHeight(popup.get()), 210.0);
            continue;
        }
        const QString edge = registry->panelDefinition(id)->placement.edge;
        const double thick = panelThicknessOf(registry, id);
        QVERIFY(thick > 0);
        QCOMPARE(scene->property("screenEdge").toString(), edge);
        if (host == QStringLiteral("plasma"))
        {
            QCOMPARE(scene->property("panelThickness").toDouble(), thick);
            QObject *surface = scene->findChild<QObject *>(QStringLiteral("procedural-surface-fallback"));
            QVERIFY2(surface, qPrintable(id));
            QTRY_VERIFY2(surface->property("item").value<QObject *>(), qPrintable(id));
            QVERIFY2(jsMap(surface->property("item").value<QObject *>()->property("geometry"))
                         .value("bandToEnds").toBool(), qPrintable(id));
        }
        else
        {
            QCOMPARE(scene->property("surfaceSpanThickness").toDouble(), thick);
            QVERIFY2(scene->property("surfaceSpanned").toBool(), qPrintable(id));
        }
        const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
        if (standing)
        {
            // A side panel's card is tall enough to show it at a fair size.
            QTRY_VERIFY2(cardHeight(popup.get()) > 210, qPrintable(id));
            QVERIFY2(cardHeight(popup.get()) <= 410, qPrintable(id));
            const double fit = preview->property("sceneFitScale").toDouble();
            QVERIFY2(fit >= 0.55, qPrintable(QStringLiteral("%1: drawn at %2").arg(id).arg(fit)));
            QVERIFY2(jsMap(scene->property("layoutGeometry")).value("iconSize").toDouble() * fit >= 30,
                     qPrintable(id));
        }
        else
        {
            QTRY_COMPARE(cardHeight(popup.get()), 210.0);
        }
    }
    // Stands point away from the panel's edge and fit its thickness;
    // holographic icons stay whole in the picture.
    for (const auto &[id, host] : panels)
    {
        if (host.isEmpty())
            continue;
        QVERIFY2(apply(id, {{"pedestalShape", "column"}}), qPrintable(id));
        std::unique_ptr<QObject> popup = openStudio(component, id);
        auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        const QString edge = registry->panelDefinition(id)->placement.edge;
        const QString away = edge == QStringLiteral("top") ? QStringLiteral("down")
            : edge == QStringLiteral("bottom") ? QStringLiteral("up")
            : edge == QStringLiteral("left") ? QStringLiteral("right") : QStringLiteral("left");
        QTRY_VERIFY2(previewIcon(scene, 0), qPrintable(id));
        for (int index = 0; index < 6; ++index)
        {
            QQuickItem *icon = previewIcon(scene, index);
            QVERIFY2(icon, qPrintable(QStringLiteral("%1 icon %2").arg(id).arg(index)));
            QCOMPARE(jsMap(icon->property("standDirection")).value("name").toString(), away);
            QCOMPARE(icon->property("panelThickness").toDouble(), panelThicknessOf(registry, id));
        }
        QVERIFY2(apply(id, {{"pedestalShape", "none"}}), qPrintable(id));
    }
    for (const QString &id : {QStringLiteral("bottom"), QStringLiteral("top"), topBar})
    {
        QVERIFY2(apply(id, {{"hologramIcons", true}, {"hologramBeamHeight", 1.5}}), qPrintable(id));
        std::unique_ptr<QObject> popup = openStudio(component, id);
        auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QTRY_VERIFY2(previewIcon(scene, 0), qPrintable(id));
        for (int index = 0; index < 6; ++index)
        {
            QQuickItem *icon = previewIcon(scene, index);
            QVERIFY(icon);
            QVERIFY2(insideItem(icon, icon->property("restingIconRect").toRectF(), preview),
                     qPrintable(QStringLiteral("%1: hologram icon %2 is cut").arg(id).arg(index)));
        }
        QTRY_COMPARE(cardHeight(popup.get()), 210.0);
        QVERIFY2(apply(id, {{"hologramIcons", false}}), qPrintable(id));
    }
    // The row as the dock widget lays it out (its own harness), with
    // Magnification and an animation that hops, and with the default one.
    QVERIFY(apply(QStringLiteral("bottom"), {}, {{"magnificationEnabled", true}}));
    for (const QString &animation : {QStringLiteral("bounce"), QStringLiteral("scale")})
    {
        for (const QString &id : {QStringLiteral("bottom"), side})
        {
            QVERIFY2(apply(id, {{"iconAnimation", animation}}), qPrintable(id + QLatin1Char('/') + animation));
            std::unique_ptr<QObject> popup = openStudio(component, id);
            auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
            const QVariantMap drawn = jsMap(preview->property("resolvedPanelDefinition"));
            const bool standing = id == side;
            TruthFrame frame(engine, false, standing, backend.panelRendererConfiguration(id));
            QVERIFY2(frame.error().isEmpty(), qPrintable(frame.error()));
            const QVariantMap dock = jsMap(frame.item()->property("scenePanelDefinition"));
            const QString tag = id + QLatin1Char('/') + animation;
            for (const char *key : {"iconSize", "layoutPadding", "layoutScale", "layoutAngle"})
                QVERIFY2(qFuzzyCompare(1.0 + drawn.value(key).toDouble(), 1.0 + dock.value(key).toDouble()),
                         qPrintable(QStringLiteral("%1 %2: preview %3, dock %4").arg(tag, QString::fromLatin1(key))
                             .arg(drawn.value(key).toDouble()).arg(dock.value(key).toDouble())));
            for (const char *key : {"layout", "edge", "screenEdge"})
                QVERIFY2(drawn.value(key).toString() == dock.value(key).toString(),
                         qPrintable(QStringLiteral("%1 %2: preview %3, dock %4").arg(tag, QString::fromLatin1(key),
                             drawn.value(key).toString(), dock.value(key).toString())));
        }
    }
}

// The preview follows the draft's Edge: a panel moved to a side in Panel
// Studio is drawn on that side, as thick as it stays, before Apply; dropped,
// it is drawn as it was.
void PanelWindowCapabilityTest::studioPreviewFollowsTheDraftedEdge()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const double thick = panelThicknessOf(registry, QStringLiteral("top"));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // On Overview, where the preview card is shown; the Edge is drafted
    // from there as General's row drafts it.
    std::unique_ptr<QObject> popup = openStudio(component, QStringLiteral("top"));
    QVERIFY(popup);
    auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
    QVERIFY(preview);
    QObject *scene = preview->property("panelSceneItem").value<QObject *>();
    auto *card = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-preview-card"));
    QVERIFY(scene && card);
    QCOMPARE(popup->property("previewMode").toString(), QStringLiteral("horizontal"));
    QCOMPARE(scene->property("screenEdge").toString(), QStringLiteral("top"));
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "edge"}, {"scope", "panel"}})), Q_ARG(QVariant, QStringLiteral("left"))));
    QTRY_COMPARE(popup->property("previewMode").toString(), QStringLiteral("vertical"));
    QTRY_COMPARE(scene->property("screenEdge").toString(), QStringLiteral("left"));
    QTRY_COMPARE(scene->property("panelThickness").toDouble(), thick);
    QTRY_VERIFY(card->height() > 210);
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "discardStudioChanges"));
    QTRY_COMPARE(popup->property("previewMode").toString(), QStringLiteral("horizontal"));
    QTRY_COMPARE(scene->property("screenEdge").toString(), QStringLiteral("top"));
    QTRY_COMPARE(card->height(), 210.0);
}

// A saved profile's bar and a preset tried on a new panel (always a bar)
// are drawn on their edges, by their hosts.
void PanelWindowCapabilityTest::studioPreviewDrawsProfileAndTrialPanelsOnTheirEdges()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && session);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // A profile's copy of a top bar.
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Bars"), {*registry->panelDefinition(bar)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto kept = ArchDock::ProfileStore().load(profileId))
            ArchDock::ProfileStore().remove(profileId, kept->revision);
    });
    {
        std::unique_ptr<QObject> popup = openStudio(component, QStringLiteral("bottom"), 5, 0);
        QVERIFY(popup);
        QVariant opened;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
                                          Q_ARG(QVariant, profileId), Q_ARG(QVariant, bar)));
        QVERIFY(opened.toBool());
        auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QTRY_COMPARE(preview->property("edgeHost").toString(), QStringLiteral("bar"));
        QTRY_COMPARE(scene->property("screenEdge").toString(), QStringLiteral("top"));
        QCOMPARE(scene->property("surfaceSpanThickness").toDouble(),
                 double(storedProfilePanel(profileId, bar)->placement.height));
        // The copy keeps no shared settings; its row keeps the room the
        // desktop's Magnification needs, as the dock draws it once applied.
        const QVariantMap desktop = backend.dockConfiguration(bar);
        QVERIFY(desktop.value("magnificationEnabled").toBool());
        const QVariantMap row = jsMap(preview->property("dockRow"));
        QVERIFY2(row.value("padding").toDouble() >= row.value("cell").toDouble()
                     * (desktop.value("magnification").toDouble() - 1) - 0.5,
                 qPrintable(QStringLiteral("padding %1, cell %2").arg(row.value("padding").toDouble())
                                .arg(row.value("cell").toDouble())));
    }
    // A preset tried on a new panel (always a bar). One tried on a Plasma
    // panel needs Plasma to hold it and cannot be tried here; the preview
    // takes its host by the same rule (editedPanelHost).
    for (const bool newPanel : {true})
    {
        const QVariantMap began = session->beginPreview({{"kind", "panel"}, {"presetId", "obsidian-glass-dock"},
                                                         {"panelId", "bottom"}, {"newPanel", newPanel}});
        QVERIFY2(began.value("success").toBool(), qPrintable(began.value("errorCode").toString()));
        const auto cancelTrial = qScopeGuard([&] {
            if (session->active())
                session->cancel();
        });
        std::unique_ptr<QObject> popup = openStudio(component, QStringLiteral("bottom"), 1, 6,
                                                    {{"selectedPresetId", "obsidian-glass-dock"}});
        QVERIFY(popup);
        QVariant loaded;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "loadAuditionEditor", Q_RETURN_ARG(QVariant, loaded)));
        QVERIFY(loaded.toBool());
        // The Presets page with the tried preset picked shows the draft.
        popup->setProperty("selectedPresetId", QStringLiteral("obsidian-glass-dock"));
        QTRY_VERIFY2(popup->property("showingAuditionDraft").toBool(), qPrintable(QStringLiteral(
            "page %1,%2 audition %3 picked %4").arg(popup->property("mainTabIndex").toInt())
            .arg(popup->property("subTabIndex").toInt()).arg(popup->property("auditionActive").toBool())
            .arg(popup->property("selectedPresetId").toString())));
        QQuickItem *preview = nullptr;
        QTRY_VERIFY((preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-preset-preview"))));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QVERIFY(scene);
        const QVariantMap drafted = jsMap(preview->property("panelDefinition"));
        const QString edge = drafted.value("edge").toString();
        const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
        const double thick = drafted.value(standing ? "width" : "height").toDouble();
        QVERIFY(thick > 0);
        QTRY_COMPARE(preview->property("edgeHost").toString(),
                     newPanel ? QStringLiteral("bar") : QStringLiteral("plasma"));
        QTRY_COMPARE(scene->property("screenEdge").toString(), edge);
        if (newPanel)
        {
            QVERIFY(scene->property("inBar").toBool());
            QCOMPARE(scene->property("surfaceSpanThickness").toDouble(), thick);
        }
        else
        {
            QCOMPARE(scene->property("panelThickness").toDouble(), thick);
        }
    }
}

// The same panels drawn in 3D, with real graphics (edge-panel-3d-smoke): the
// preview's 3D view stands on the panel's own edge, its plate as thick as
// the panel, its hinge there.
void PanelWindowCapabilityTest::studioEdge3DPreviewStandsOnItsOwnEdge()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Drawn with real graphics in edge-panel-3d-smoke");
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError|Binding loop|Cannot read property")));
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QCOMPARE(pinPreviewApplications(backend, files, 4).size(), 4);
    const QString side = registry->addPanel(QStringLiteral("right"), QStringLiteral("launcher"));
    QVERIFY(!side.isEmpty());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // A bar is drawn flat (barsAreNotOffered3D).
    for (const QString &id : {QStringLiteral("top"), side, QStringLiteral("bottom")})
    {
        QVERIFY2(backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision,
            {{"rendererTier", "true3d"}}).value("success").toBool(), qPrintable(id));
        std::unique_ptr<QObject> popup = openStudio(component, id);
        QVERIFY(popup);
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("scene3DQualityVisible").toBool(), 10000);
        auto *preview = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-live-renderer-preview"));
        QObject *scene = preview->property("panelSceneItem").value<QObject *>();
        QObject *renderer = scene->property("activeSurfaceRenderer").value<QObject *>();
        QVERIFY2(renderer, qPrintable(id));
        const QString edge = registry->panelDefinition(id)->placement.edge;
        const double thick = panelThicknessOf(registry, id);
        QTRY_COMPARE(renderer->property("screenEdge").toString(), edge);
        QCOMPARE(renderer->property("panelThickness").toDouble(), thick);
        QCOMPARE(renderer->property("edgeAcross").toDouble(), thick);
        const QVector3D pivot = jsMap(renderer->property("edgeFrame")).value("pivot").value<QVector3D>();
        if (edge == QStringLiteral("top"))
            QVERIFY2(pivot.y() > 0, qPrintable(id));
        else if (edge == QStringLiteral("bottom"))
            QVERIFY2(pivot.y() < 0, qPrintable(id));
        else if (edge == QStringLiteral("right"))
            QVERIFY2(pivot.x() > 0, qPrintable(id));
        // The 3D picture keeps its own fit; a side panel's card is taller.
        QCOMPARE(preview->property("sceneShiftX").toDouble(), 0.0);
        QCOMPARE(preview->property("sceneShiftY").toDouble(), 0.0);
        auto *card = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-preview-card"));
        QVERIFY(card);
        if (edge == QStringLiteral("right"))
            QTRY_VERIFY2(card->height() > 210, qPrintable(id));
        else
            QTRY_COMPARE(card->height(), 210.0);
    }
}

// With ARCHDOCK_SCENE_EVIDENCE_DIR set, Panel Studio's preview of edge
// panels and bars (edge-panel fixes, piece 7) is saved for the report's
// pictures, on the code before the fixes and after them. Nothing is checked.
void PanelWindowCapabilityTest::studioEdgePreviewPictures()
{
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (evidence.isEmpty())
        QSKIP("Pictures only, with ARCHDOCK_SCENE_EVIDENCE_DIR set.");
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QTemporaryDir files;
    QVERIFY(files.isValid());
    QCOMPARE(pinPreviewApplications(backend, files, 6).size(), 6);
    const QString side = registry->addPanel(QStringLiteral("right"), QStringLiteral("launcher"));
    const QString topBar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString bottomBar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!side.isEmpty() && !topBar.isEmpty() && !bottomBar.isEmpty());
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // The Overview page's preview card, once its picture is drawn (in 3D
    // once its 3D view is).
    const auto picture = [&](const QString &name, const QString &id) {
        std::unique_ptr<QObject> popup = openStudio(component, id);
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        if (!window)
            return;
        QElapsedTimer drawn;
        drawn.start();
        while (popup->property("scene3DControlsAvailable").toBool()
               && !popup->property("scene3DQualityVisible").toBool() && drawn.elapsed() < 8000)
            QTest::qWait(100);
        QTest::qWait(1500);
        auto *card = popup->findChild<QQuickItem *>(QStringLiteral("panel-studio-preview-card"));
        QImage image = window->grabWindow();
        if (card)
        {
            const QRectF area = card->mapRectToScene(QRectF(0, 0, card->width(), card->height()));
            image = image.copy(area.toAlignedRect());
        }
        image.save(QDir(evidence).filePath(name + QStringLiteral(".png")));
    };
    const QVariantMap plain{{"pedestalShape", "none"}, {"hologramIcons", false}, {"panelGlow", 0.0},
                            {"iconAnimation", "none"}, {"rendererTier", "procedural2d"}};
    for (const QString &id : {QStringLiteral("top"), side, topBar, QStringLiteral("bottom"), bottomBar})
        apply(id, plain);
    // Which way stands point: Column stands, flat glass.
    for (const QString &id : {QStringLiteral("top"), side, topBar})
        apply(id, {{"pedestalShape", "column"}});
    picture(QStringLiteral("p7-17-stands-top"), QStringLiteral("top"));
    picture(QStringLiteral("p7-17-stands-right"), side);
    picture(QStringLiteral("p7-17-stands-top-bar"), topBar);
    for (const QString &id : {QStringLiteral("top"), side, topBar})
        apply(id, {{"pedestalShape", "none"}});
    // Holographic icons in their light, 1.5 high.
    for (const QString &id : {QStringLiteral("bottom"), QStringLiteral("top")})
        apply(id, {{"hologramIcons", true}, {"hologramBeamHeight", 1.5}});
    picture(QStringLiteral("p7-17-holograms-bottom"), QStringLiteral("bottom"));
    picture(QStringLiteral("p7-17-holograms-top"), QStringLiteral("top"));
    for (const QString &id : {QStringLiteral("bottom"), QStringLiteral("top")})
        apply(id, {{"hologramIcons", false}});
    // The look along the panel, icons only.
    picture(QStringLiteral("p7-17-look-bottom"), QStringLiteral("bottom"));
    picture(QStringLiteral("p7-17-look-bottom-bar"), bottomBar);
    // A side panel's size.
    picture(QStringLiteral("p7-17-side-right"), side);
    // In 3D at Tilt 25.
    for (const QString &id : {QStringLiteral("top"), side})
        apply(id, {{"rendererTier", "true3d"}});
    picture(QStringLiteral("p7-17-3d-top"), QStringLiteral("top"));
    picture(QStringLiteral("p7-17-3d-right"), side);

    // An Empty side panel and an Empty bar, each holding a test folder and a
    // test file: flat, the bar with a skin, the side panel in 3D.
    OwnItems items;
    QVERIFY(items.make());
    const QString emptySide = registry->addPanel(QStringLiteral("right"), QStringLiteral("empty"));
    const QString emptyBar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!emptySide.isEmpty() && !emptyBar.isEmpty());
    for (const QString &id : {emptySide, emptyBar})
    {
        QVERIFY(backend.pinPanelUrls(id, items.urls));
        apply(id, plain);
    }
    picture(QStringLiteral("p7-17-empty-side-items"), emptySide);
    apply(emptyBar, backend.panelThemeCandidate(emptyBar, QStringLiteral("sci-fi-chassis-red"))
                        .value("values").toMap());
    picture(QStringLiteral("p7-17-empty-bar-skinned-items"), emptyBar);
    apply(emptySide, {{"rendererTier", "true3d"}});
    picture(QStringLiteral("p7-17-empty-side-3d-items"), emptySide);

    // The bottom panel split into its main segment and a Solid capsule
    // holding its last application: its preview, and Panels > Segments.
    // A whole Studio page, 1060 high, its form scrolled down by `scrolled`.
    const auto page = [&](const QString &name, const QString &id, int section, int tab, qreal scrolled) {
        std::unique_ptr<QObject> popup = openStudio(component, id, section, tab, {{"height", 1060}});
        auto *window = qobject_cast<QQuickWindow *>(popup.get());
        if (!window)
            return;
        QTest::qWait(500);
        auto *scroll = popup->findChild<QQuickItem *>(QStringLiteral("studio-page-scroll"));
        if (QObject *flick = scroll ? scroll->property("contentItem").value<QObject *>() : nullptr)
            flick->setProperty("contentY", scrolled);
        QTest::qWait(1000);
        window->grabWindow().save(QDir(evidence).filePath(name + QStringLiteral(".png")));
    };
    const QVariantList bottomEntries = backend.dockEntries(
        registry->panelDefinition(QStringLiteral("bottom"))->content.type);
    QVERIFY(!bottomEntries.isEmpty());
    ArchDock::PanelSegmentDefinition main;
    ArchDock::PanelSegmentDefinition held;
    held.id = QStringLiteral("files");
    held.source = QStringLiteral("custom");
    held.order = 1;
    held.entryIds = {bottomEntries.last().toMap().value(QStringLiteral("appId")).toString()};
    held.background = QStringLiteral("solid");
    held.color = QStringLiteral("#883322");
    held.corners = QStringLiteral("capsule");
    apply(QStringLiteral("bottom"), {{"segments", QVariantList{main.toVariantMap(), held.toVariantMap()}}});
    picture(QStringLiteral("p7-20-preview-segmented-bottom"), QStringLiteral("bottom"));
    page(QStringLiteral("p7-20-studio-segments"), QStringLiteral("bottom"), 1, 5, 0);
    page(QStringLiteral("p7-20-studio-segments-solid"), QStringLiteral("bottom"), 1, 5, 520);
}


// An Empty edge panel or bar holds folders, files and applications of its
// own, so its Segments group those: a Custom segment takes one of its items,
// never one the panel does not hold. A saved profile's copy of it does the
// same. Other edge panels and free panels group as before.
void PanelWindowCapabilityTest::emptyEdgePanelSegmentsHoldTheirOwnItems()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    OwnItems items;
    QVERIFY(items.make());
    QTemporaryDir apps;
    QVERIFY(apps.isValid());
    QCOMPARE(pinPreviewApplications(backend, apps, 1).size(), 1);
    const QStringList shared = ownIds(backend.dockEntries(QStringLiteral("launcher")));
    QVERIFY(!shared.isEmpty());
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values);
    };
    // The panel's main segment and a Custom one holding `claimed`.
    const auto twoSegments = [](const ArchDock::PanelDefinition &panel, const QStringList &claimed) {
        ArchDock::PanelSegmentDefinition files;
        files.id = QStringLiteral("files");
        files.source = QStringLiteral("custom");
        files.order = 1;
        files.entryIds = claimed;
        return QVariantList{panel.segments.first().toVariantMap(), files.toVariantMap()};
    };
    // The segment the panel shows an item in.
    const auto segmentOf = [&](const QString &id, const QString &entryId) {
        for (const QVariant &value : backend.dockEntriesForPanel(id, registry->panelDefinition(id)->content.type))
        {
            if (value.toMap().value(QStringLiteral("appId")).toString() == entryId)
                return value.toMap().value(QStringLiteral("segmentId")).toString();
        }
        return QString();
    };
    const QString right = registry->addPanel(QStringLiteral("right"), QStringLiteral("empty"));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!right.isEmpty() && !bar.isEmpty());
    for (const QString &id : {right, bar})
    {
        QVERIFY2(backend.pinPanelUrls(id, items.urls), qPrintable(id));
        QCOMPARE(ownIds(backend.dockEntriesForPanel(id, QStringLiteral("empty"))), items.ids());
        const ArchDock::PanelDefinition before = *registry->panelDefinition(id);
        const QVariantMap applied = apply(id, {{QStringLiteral("segments"), twoSegments(before, {items.noteId})}});
        QVERIFY2(applied.value("success").toBool(),
                 qPrintable(id + QStringLiteral(": ") + applied.value("errorCode").toString()));
        QCOMPARE(registry->panelDefinition(id)->segments.size(), 2);
        QCOMPARE(segmentOf(id, items.noteId), QStringLiteral("files"));
        QCOMPARE(segmentOf(id, items.folderId), QStringLiteral("main"));
        // Nothing the panel does not hold: not an application the edge
        // panels share, not an unknown item.
        const QVariantMap persisted = registry->panelDefinition(id)->toPersistedMap();
        for (const QString &foreign : {shared.first(), QStringLiteral("foreign-entry")})
        {
            const QVariantMap refused = apply(id, {{QStringLiteral("segments"), twoSegments(before, {foreign})}});
            QCOMPARE(refused.value("errorCode").toString(), QStringLiteral("invalid-segment-ownership"));
            QCOMPARE(registry->panelDefinition(id)->toPersistedMap(), persisted);
        }
        QVERIFY2(apply(id, {{QStringLiteral("segments"), QVariantList{before.segments.first().toVariantMap()}}})
                     .value("success").toBool(), qPrintable(id));
        QCOMPARE(segmentOf(id, items.noteId), QStringLiteral("main"));
    }

    // A saved profile's copy of the side panel: grouped there, the desktop's
    // panel stays as it is.
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Empty edge"),
        {*registry->panelDefinition(right)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    const QVariantMap desktop = registry->panelDefinition(right)->toPersistedMap();
    const QVariantMap kept = backend.applyProfilePanelSettings(profileId, right, stored->revision,
        {{QStringLiteral("segments"), twoSegments(*registry->panelDefinition(right), {items.noteId})}});
    QVERIFY2(kept.value("success").toBool(), qPrintable(kept.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, right)->segments.value(1).entryIds, QStringList{items.noteId});
    QCOMPARE(registry->panelDefinition(right)->toPersistedMap(), desktop);

    // An edge panel showing what the edge panels share lists that, as before.
    const QString sharedType = registry->panelDefinition(QStringLiteral("bottom"))->content.type;
    QVERIFY(sharedType != QStringLiteral("empty"));
    const QStringList bottomIds = ownIds(fieldByKey(backend.panelSettingsEditorSnapshot(QStringLiteral("bottom"), "studio")
        .value("panelFields").toList(), QStringLiteral("segments")).value("availableEntries").toList());
    QCOMPARE(bottomIds, ownIds(backend.dockEntries(sharedType)));
    QVERIFY(sharedType == QStringLiteral("tasks") || bottomIds.contains(shared.first()));
    QVERIFY(!bottomIds.contains(items.folderId) && !bottomIds.contains(items.noteId));
    // A free row groups its own items, as before.
    const QString free = registry->addFreePanel();
    QVERIFY(apply(free, {{QStringLiteral("layout"), QStringLiteral("horizontal")},
                         {QStringLiteral("type"), QStringLiteral("launcher")}}).value("success").toBool());
    QVERIFY(backend.pinPanelUrls(free, items.urls));
    QVERIFY(apply(free, {{QStringLiteral("segments"), twoSegments(*registry->panelDefinition(free), {items.noteId})}})
                .value("success").toBool());
    QCOMPARE(segmentOf(free, items.noteId), QStringLiteral("files"));

    // Every place that takes a panel's items asks contentEntries, so none
    // picks them by the panel's host again.
    const QRegularExpression byHost(QStringLiteral("FreeDesktop\\s*\\?\\s*freePanelEntries"));
    const QDir sources(QFINDTESTDATA("../src/panel"));
    QVERIFY(sources.exists());
    for (const QString &name : sources.entryList({QStringLiteral("*.cpp")}, QDir::Files))
    {
        QFile file(sources.filePath(name));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY2(!byHost.match(QString::fromUtf8(file.readAll())).hasMatch(), qPrintable(name));
    }
}

// Panels > Segments of an Empty edge panel or bar lists the items it holds,
// with a switch for each under a Custom segment, as a free panel's does; a
// saved profile's copy lists them too.
void PanelWindowCapabilityTest::studioSegmentsListAnEmptyEdgePanelsOwnItems()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    OwnItems items;
    QVERIFY(items.make());
    QTemporaryDir apps;
    QVERIFY(apps.isValid());
    QCOMPARE(pinPreviewApplications(backend, apps, 1).size(), 1);
    const QStringList shared = ownIds(backend.dockEntries(QStringLiteral("launcher")));
    QVERIFY(!shared.isEmpty());
    const auto segmentsField = [](const QVariantMap &snapshot) {
        return fieldByKey(snapshot.value("panelFields").toList(), QStringLiteral("segments"));
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QString right = registry->addPanel(QStringLiteral("right"), QStringLiteral("empty"));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!right.isEmpty() && !bar.isEmpty());
    for (const QString &id : {right, bar})
    {
        QVERIFY2(backend.pinPanelUrls(id, items.urls), qPrintable(id));
        const QVariantMap field = segmentsField(backend.panelSettingsEditorSnapshot(id, "studio"));
        QVERIFY2(!field.isEmpty(), qPrintable(id));
        const QStringList listed = ownIds(field.value("availableEntries").toList());
        QCOMPARE(listed, items.ids());
        for (const QString &other : shared)
            QVERIFY2(!listed.contains(other), qPrintable(other));
        QCOMPARE(placedIn(field.value("segmentEntries").toList()),
                 (QStringList{items.folderId + QStringLiteral("@main"), items.noteId + QStringLiteral("@main")}));

        // In Panel Studio: a Custom segment, and the note switched into it.
        std::unique_ptr<QObject> popup = openStudio(component, id, 1, 5);
        auto *studio = qobject_cast<QQuickWindow *>(popup.get());
        QVERIFY2(studio, qPrintable(component.errorString()));
        const auto candidate = [&]() { return jsMap(popup->property("selectedRendererCandidate")); };
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "performStudioAction",
            Q_ARG(QVariant, QStringLiteral("segment-add")), Q_ARG(QVariant, QVariantMap{})));
        QTRY_COMPARE(candidate().value("segments").toList().size(), 2);
        QVariant rows;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "panelSegmentRows", Q_RETURN_ARG(QVariant, rows)));
        QStringList switches;
        for (const QVariant &value : jsList(rows))
        {
            const QVariantMap row = value.toMap();
            if (row.value("kind").toString() == QLatin1String("switch") && row.value("segmentIndex").toInt() == 1)
                switches.append(row.value("entryId").toString() + QLatin1Char('=') + row.value("label").toString());
        }
        QCOMPARE(switches, (QStringList{items.folderId + QStringLiteral("=Projects"),
                                        items.noteId + QStringLiteral("=note.txt")}));
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"segmentIndex", 1}, {"entryId", items.noteId}})), Q_ARG(QVariant, true)));
        QTRY_COMPARE(placedIn(candidate().value("segmentEntries").toList()),
                     (QStringList{items.folderId + QStringLiteral("@main"),
                                  items.noteId + QStringLiteral("@segment-1")}));
        QVERIFY(popup->property("studioError").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "applyStudioChanges"));
        QTRY_COMPARE(registry->panelDefinition(id)->segments.size(), 2);
        QCOMPARE(registry->panelDefinition(id)->segments.at(1).entryIds, QStringList{items.noteId});
        studio->close();
    }

    // A saved profile's copy lists the same items.
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Empty edge"),
        {*registry->panelDefinition(right)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    QCOMPARE(ownIds(segmentsField(backend.profilePanelEditorSnapshot(profileId, right, "studio"))
                        .value("availableEntries").toList()), items.ids());
}

// Panel Studio's preview of an Empty edge panel or bar draws the items it
// holds, as the desktop does, and the panel bare while it holds none. Free
// panels' previews are as before.
void PanelWindowCapabilityTest::studioPreviewDrawsAnEmptyEdgePanelsOwnItems()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    OwnItems items;
    QVERIFY(items.make());
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QString right = registry->addPanel(QStringLiteral("right"), QStringLiteral("empty"));
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!right.isEmpty() && !bar.isEmpty());
    for (const QString &id : {right, bar})
    {
        const auto empty = studioPreviewOf(component, id);
        QCOMPARE(empty.first, QStringList(3, QStringLiteral("bare")));
        QVERIFY(empty.second);
        QVERIFY2(backend.pinPanelUrls(id, items.urls), qPrintable(id));
        const auto held = studioPreviewOf(component, id);
        QCOMPARE(held.first, items.ids());
        QVERIFY(!held.second);
    }
    // A free circle has no Segments, so its preview gets none of them; a
    // free row's preview draws its own items.
    const QString circle = registry->addFreePanel();
    QVERIFY(apply(circle, {{QStringLiteral("layout"), QStringLiteral("circular")}}));
    QVERIFY(backend.pinPanelUrls(circle, items.urls));
    QVERIFY(!backend.panelSettingsEditorSnapshot(circle, "studio").contains(QStringLiteral("previewEntries")));
    {
        std::unique_ptr<QObject> popup = openStudio(component, circle);
        QVERIFY(popup);
        QVERIFY(!jsMap(popup->property("selectedRendererCandidate")).value(QStringLiteral("segmentEntries")).isValid());
    }
    const QString row = registry->addFreePanel();
    QVERIFY(apply(row, {{QStringLiteral("layout"), QStringLiteral("horizontal")},
                        {QStringLiteral("type"), QStringLiteral("launcher")}}));
    QVERIFY(backend.pinPanelUrls(row, items.urls));
    QCOMPARE(studioPreviewOf(component, row).first, items.ids());
}

// An Empty edge panel or bar in 3D or with a skin has no Segments page, and
// Panel Studio's preview still draws the items it holds; holding none, it
// shows the stand-in icons as before. Other panels' previews are as before.
void PanelWindowCapabilityTest::studioPreviewOfASkinnedOr3DEmptyEdgePanelDrawsItsItems()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    OwnItems items;
    QVERIFY(items.make());
    QTemporaryDir apps;
    QVERIFY(apps.isValid());
    QCOMPARE(pinPreviewApplications(backend, apps, 1).size(), 1);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        const QVariantMap applied = backend.applyPanelSettingsTransaction(
            id, registry->panelDefinition(id)->settingsRevision, values);
        return applied.value("success").toBool() ? QString()
            : id + QStringLiteral(": ") + applied.value("errorCode").toString();
    };
    const auto skin = [&](const QString &id) {
        return apply(id, backend.panelThemeCandidate(id, QStringLiteral("sci-fi-chassis-red")).value("values").toMap());
    };
    const auto tierOf = [&](const QString &id) {
        return backend.panelRendererConfiguration(id).value("effectiveRendererTier").toString();
    };
    const auto hasPreviewEntries = [&](const QString &id) {
        return backend.panelSettingsEditorSnapshot(id, "studio").contains(QStringLiteral("previewEntries"));
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // No Segments page, the items in the snapshot and in the preview.
    const auto drawsItsItems = [&](const QString &id) {
        const QVariantMap snapshot = backend.panelSettingsEditorSnapshot(id, "studio");
        QVERIFY2(fieldByKey(snapshot.value("panelFields").toList(), QStringLiteral("segments")).isEmpty(),
                 qPrintable(id));
        QCOMPARE(ownIds(snapshot.value("previewEntries").toList()), items.ids());
        const auto shown = studioPreviewOf(component, id);
        QCOMPARE(shown.first, items.ids());
        QVERIFY(!shown.second);
    };
    const QStringList standIns(4, QString());
    const bool threeD = ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT;

    // A bar with a skin.
    const QString skinned = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!skinned.isEmpty());
    QVERIFY(backend.pinPanelUrls(skinned, items.urls));
    const QString skinError = skin(skinned);
    QVERIFY2(skinError.isEmpty(), qPrintable(skinError));
    QCOMPARE(tierOf(skinned), QStringLiteral("skinned2d"));
    QCOMPARE(registry->panelDefinition(skinned)->content.type, QStringLiteral("empty"));
    drawsItsItems(skinned);
    if (QTest::currentTestFailed())
        return;
    // A side panel in 3D (a bar is not offered 3D: barsAreNotOffered3D).
    if (threeD)
    {
        const QString right = registry->addPanel(QStringLiteral("right"), QStringLiteral("empty"));
        QVERIFY(!right.isEmpty());
        QVERIFY(backend.pinPanelUrls(right, items.urls));
        const QString threeDError = apply(right, {{QStringLiteral("rendererTier"), QStringLiteral("true3d")}});
        QVERIFY2(threeDError.isEmpty(), qPrintable(threeDError));
        QCOMPARE(tierOf(right), QStringLiteral("true3d"));
        drawsItsItems(right);
        if (QTest::currentTestFailed())
            return;
    }

    // Holding nothing, the stand-ins as before: a bare 3D preview would draw
    // a stand and a bubble on each empty place.
    QStringList holdingNothing;
    const QString bareSkinned = backend.createBar(QStringLiteral("bottom"), QStringLiteral("empty"));
    QVERIFY(!bareSkinned.isEmpty());
    const QString bareSkinError = skin(bareSkinned);
    QVERIFY2(bareSkinError.isEmpty(), qPrintable(bareSkinError));
    holdingNothing.append(bareSkinned);
    if (threeD)
    {
        const QString bare3D = registry->addPanel(QStringLiteral("left"), QStringLiteral("empty"));
        QVERIFY(!bare3D.isEmpty());
        const QString bare3DError = apply(bare3D, {{QStringLiteral("rendererTier"), QStringLiteral("true3d")}});
        QVERIFY2(bare3DError.isEmpty(), qPrintable(bare3DError));
        holdingNothing.append(bare3D);
    }
    for (const QString &id : holdingNothing)
    {
        QVERIFY2(!hasPreviewEntries(id), qPrintable(id));
        const auto shown = studioPreviewOf(component, id);
        QCOMPARE(shown.first, standIns);
        QVERIFY(!shown.second);
    }
    // The panels showing what the edge panels share, and free panels, get no
    // such items.
    const QString sharedSkinError = skin(QStringLiteral("bottom"));
    QVERIFY2(sharedSkinError.isEmpty(), qPrintable(sharedSkinError));
    QVERIFY(!hasPreviewEntries(QStringLiteral("bottom")));
    if (threeD)
    {
        const QString shared3DError = apply(QStringLiteral("bottom"),
            {{QStringLiteral("rendererTier"), QStringLiteral("true3d")}});
        QVERIFY2(shared3DError.isEmpty(), qPrintable(shared3DError));
        QVERIFY(!hasPreviewEntries(QStringLiteral("bottom")));
        const QString circle = registry->addFreePanel();
        QVERIFY(backend.pinPanelUrls(circle, items.urls));
        const QString circleError = apply(circle, {{QStringLiteral("rendererTier"), QStringLiteral("true3d")}});
        QVERIFY2(circleError.isEmpty(), qPrintable(circleError));
        QVERIFY(!hasPreviewEntries(circle));
    }
}

// Along a Plasma-held edge panel the panel's band runs under its segments,
// so a segment's "Surface motion on hover" moves something only with a Solid
// background of its own, and is offered only there. Bars and free panels
// offer it as before, and a motion kept on a segment where it is no longer
// offered stays through Apply.
void PanelWindowCapabilityTest::studioSegmentMotionOnlyWithABackgroundOfItsOwn()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        const QVariantMap applied = backend.applyPanelSettingsTransaction(
            id, registry->panelDefinition(id)->settingsRevision, values);
        return applied.value("success").toBool() ? QString()
            : id + QStringLiteral(": ") + applied.value("errorCode").toString();
    };
    // The main segment (Inherited, or Solid) and an empty Solid one.
    const auto segments = [](bool mainSolid, const QString &mainMotion = QString()) {
        ArchDock::PanelSegmentDefinition main;
        if (mainSolid)
            main.background = QStringLiteral("solid");
        main.motionProfile = mainMotion;
        ArchDock::PanelSegmentDefinition second;
        second.id = QStringLiteral("second");
        second.source = QStringLiteral("custom");
        second.order = 1;
        second.background = QStringLiteral("solid");
        return QVariantMap{{QStringLiteral("segments"), QVariantList{main.toVariantMap(), second.toVariantMap()}}};
    };
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // The segments the Segments page offers "Surface motion on hover" under.
    const auto motionRows = [](QObject *studio) {
        QVariant rows;
        QMetaObject::invokeMethod(studio, "panelSegmentRows", Q_RETURN_ARG(QVariant, rows));
        QList<int> indices;
        for (const QVariant &value : jsList(rows))
        {
            if (value.toMap().value(QStringLiteral("segmentKey")).toString() == QLatin1String("motionProfile"))
                indices.append(value.toMap().value(QStringLiteral("segmentIndex")).toInt());
        }
        return indices;
    };
    const auto offeredOn = [&](const QString &id) {
        std::unique_ptr<QObject> studio = openStudio(component, id, 1, 5);
        return studio ? motionRows(studio.get()) : QList<int>{-1};
    };
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString free = registry->addFreePanel();
    QVERIFY(!bar.isEmpty() && !free.isEmpty());
    QCOMPARE(apply(free, {{QStringLiteral("layout"), QStringLiteral("horizontal")},
                          {QStringLiteral("type"), QStringLiteral("launcher")}}), QString());
    for (const QString &id : {QStringLiteral("bottom"), bar, free})
        QCOMPARE(apply(id, segments(false)), QString());
    QCOMPARE(offeredOn(QStringLiteral("bottom")), QList<int>{1});
    QCOMPARE(offeredOn(bar), (QList<int>{0, 1}));
    QCOMPARE(offeredOn(free), (QList<int>{0, 1}));
    QCOMPARE(apply(QStringLiteral("bottom"), segments(true)), QString());
    QCOMPARE(offeredOn(QStringLiteral("bottom")), (QList<int>{0, 1}));

    // A saved profile's copies: the Plasma-held panel's as on the desktop,
    // the bar's as a bar's.
    QCOMPARE(apply(QStringLiteral("bottom"), segments(false)), QString());
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Segments"),
        {*registry->panelDefinition(QStringLiteral("bottom")), *registry->panelDefinition(bar)}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    {
        std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"), 5, 0);
        QVERIFY(studio);
        const auto inProfile = [&](const QString &id) {
            QVariant opened;
            QMetaObject::invokeMethod(studio.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
                                      Q_ARG(QVariant, profileId), Q_ARG(QVariant, id));
            return opened.toBool() ? motionRows(studio.get()) : QList<int>{-1};
        };
        QCOMPARE(inProfile(QStringLiteral("bottom")), QList<int>{1});
        QCOMPARE(inProfile(bar), (QList<int>{0, 1}));
    }

    // A motion kept on the Inherited segment stays through an Apply of
    // another change.
    QCOMPARE(apply(QStringLiteral("bottom"), segments(false, QStringLiteral("pulse"))), QString());
    std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"), 1, 5);
    QVERIFY(studio);
    QCOMPARE(motionRows(studio.get()), QList<int>{1});
    QVERIFY(QMetaObject::invokeMethod(studio.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"segmentIndex", 1}, {"segmentKey", "padding"}, {"key", "segments"},
                                     {"scope", "panel"}})), Q_ARG(QVariant, 10)));
    QVERIFY(QMetaObject::invokeMethod(studio.get(), "applyStudioChanges"));
    QTRY_COMPARE(registry->panelDefinition(QStringLiteral("bottom"))->segments.value(1).padding, 10);
    QCOMPARE(registry->panelDefinition(QStringLiteral("bottom"))->segments.first().motionProfile,
             QStringLiteral("pulse"));
}

// An edge panel's or a bar's Icons > Size stops at what its thickness holds
// (its band is the thickness less 8), never below the size it has, and its
// row says why; a drafted thickness moves the stop. A free panel's stop is
// its own, as before.
void PanelWindowCapabilityTest::edgeIconSizeStopsWhereThePanelHoldsIt()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &id, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(id, registry->panelDefinition(id)->settingsRevision, values)
            .value("success").toBool();
    };
    const auto stopOf = [](const QVariantMap &state) {
        return fieldByKey(state.value("panelFields").toList(), QStringLiteral("iconSize"))
            .value("maximumValue").toInt();
    };
    const auto stop = [&](const QString &id) { return stopOf(backend.panelSettingsEditorSnapshot(id, "studio")); };
    QVERIFY(apply(QStringLiteral("bottom"), {{"height", 76}, {"iconSize", 52}}));
    QCOMPARE(stop(QStringLiteral("bottom")), 68);
    // A thicker panel takes its icons along and holds larger ones.
    QVERIFY(apply(QStringLiteral("bottom"), {{"height", 100}}));
    QVERIFY(registry->panelDefinition(QStringLiteral("bottom"))->iconStyle.size > 52);
    QCOMPARE(stop(QStringLiteral("bottom")), 92);
    // A drafted thickness moves the stop before Apply (the draft's icons go
    // along with it, to 36, by the thickness rule).
    const QVariantMap drafted = backend.resolvePanelSettingsEditorDraft(QStringLiteral("bottom"),
        registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision, {{"height", 60}}, {}, "studio");
    QVERIFY2(drafted.value("success").toBool(), qPrintable(drafted.value("errorCode").toString()));
    QCOMPARE(stopOf(drafted), 52);
    // Never below the size the panel has.
    QVERIFY(apply(QStringLiteral("bottom"), {{"height", 76}, {"iconSize", 96}}));
    QCOMPARE(stop(QStringLiteral("bottom")), 96);
    // A thinner panel takes icons set to its old stop no further than its
    // new one.
    QVERIFY(apply(QStringLiteral("bottom"), {{"height", 76}, {"iconSize", 68}}));
    QVERIFY(apply(QStringLiteral("bottom"), {{"height", 48}}));
    QVERIFY(registry->panelDefinition(QStringLiteral("bottom"))->iconStyle.size <= 40);
    QCOMPARE(stop(QStringLiteral("bottom")), 40);
    // A side panel and a bar, by their own thickness.
    const QString side = registry->addPanel(QStringLiteral("right"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!side.isEmpty() && !bar.isEmpty());
    QVERIFY(apply(side, {{"width", 60}, {"iconSize", 40}}));
    QCOMPARE(stop(side), 52);
    QVERIFY(apply(bar, {{"height", 48}, {"iconSize", 32}}));
    QCOMPARE(stop(bar), 40);
    // (A free panel's own stop, where its icons fit, is checked where its
    // rule is: its maximum equals panelMaximumIconSize.)
    const QString free = registry->addFreePanel();
    // The row says why, on edge panels and bars only.
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto description = [&](const QString &id) {
        for (int tab = 0; tab < 8; ++tab)
        {
            std::unique_ptr<QObject> studio = openStudio(component, id, 2, tab);
            if (!studio)
                return QStringLiteral("no studio");
            QVariant rows;
            QMetaObject::invokeMethod(studio.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
            for (const QVariant &value : jsList(rows))
            {
                if (value.toMap().value(QStringLiteral("key")).toString() == QLatin1String("iconSize"))
                    return value.toMap().value(QStringLiteral("description")).toString();
            }
        }
        return QStringLiteral("no row");
    };
    for (const QString &id : {QStringLiteral("bottom"), bar})
        QVERIFY2(description(id).contains(QLatin1String("thickness")), qPrintable(id + QStringLiteral(": ") + description(id)));
    QVERIFY(!description(free).contains(QLatin1String("thickness")));
}

// Pictures only: Icons > Appearance of the bottom panel, 76 px thick, its
// icons at 68 (where the stop now is), for fault 41's before and after.
void PanelWindowCapabilityTest::studioIconSizePictures()
{
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (evidence.isEmpty())
        QSKIP("Pictures only, with ARCHDOCK_SCENE_EVIDENCE_DIR set.");
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QVERIFY(backend.applyPanelSettingsTransaction(QStringLiteral("bottom"),
        registry->panelDefinition(QStringLiteral("bottom"))->settingsRevision,
        {{"height", 76}, {"iconSize", 68}}).value("success").toBool());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"), 2, 0);
    auto *window = qobject_cast<QQuickWindow *>(studio.get());
    QVERIFY(window);
    QTest::qWait(1000);
    QVERIFY(window->grabWindow().save(QDir(evidence).filePath(QStringLiteral("p8-41-icons-appearance-bottom.png"))));
}

// The stands under an opened folder's items: their View angle is offered on a
// flat panel only, since a 3D panel's are seen as its own stands are, and the
// relief of their picture nowhere, since they are drawn flat. On content that
// holds no folders the whole section goes, from Pedestals and from the
// Overview, on free panels, edge panels and bars; the choices are kept.
void PanelWindowCapabilityTest::folderStandSettingsShowOnlyWhereTheyAct()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QVariantMap copy = registry->importPicture(
        QUrl::fromLocalFile(QFINDTESTDATA("fixtures/pictures/red-blue.png")));
    QVERIFY2(copy.value("success").toBool(), qPrintable(copy.value("message").toString()));

    const int standsSection = 4, overviewStands = 3;
    const QString heading = QStringLiteral("Folder item stands");
    const auto headingOn = [&](const QString &panel, int section, int tab) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", section}, {"subTabIndex", tab}}));
        QVariant rows;
        if (popup)
            QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &row : jsList(rows))
            if (row.toMap().value("kind").toString() == QLatin1String("section")
                && row.toMap().value("label").toString() == heading)
                return true;
        return false;
    };
    const auto overviewOffered = [&](const QString &panel) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
        QVariant offered;
        if (popup)
            QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
                                      Q_ARG(QVariant, 0), Q_ARG(QVariant, overviewStands));
        return offered.toBool();
    };

    const QString free = registry->addFreePanel();
    const QString top = registry->addPanel(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("left"), QStringLiteral("launcher"));
    QVERIFY(!free.isEmpty() && !top.isEmpty() && !bar.isEmpty());
    QVERIFY(backend.applyPanelSettingsTransaction(free, registry->panelDefinition(free)->settingsRevision,
                                                  {{"layout", "circular"}}).value("success").toBool());
    for (const QString &panel : {free, top, bar})
    {
        const auto shown = [&](const QString &key) {
            const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
                .value("panelFields").toList(), key);
            return !field.isEmpty() && !field.value("inactive").toBool();
        };
        const auto apply = [&](const QVariantMap &values) {
            return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
                                                         values).value("success").toBool();
        };
        const auto reliefShown = [&]() {
            for (const char *name : {"Depth", "Rise", "Direction", "Level", "Contrast", "Smoothing"})
                if (shown(QStringLiteral("folderPedestalPicture") + QLatin1String(name)))
                    return true;
            return false;
        };
        QVERIFY2(apply({{"rendererTier", "procedural2d"}, {"pedestalShape", "none"}, {"folderPedestalShape", "disc"},
                        {"folderPedestalOwnStyle", true}, {"folderPedestalPicture", copy.value("url")},
                        {"folderPedestalMaterial", "picture"}}), qPrintable(panel));
        QVERIFY2(shown(QStringLiteral("folderPedestalViewAngle")), qPrintable(panel));
        QVERIFY2(shown(QStringLiteral("folderPedestalSize")), qPrintable(panel));
        QVERIFY2(!reliefShown(), qPrintable(panel));
        QVERIFY2(headingOn(panel, standsSection, 0), qPrintable(panel));
        QVERIFY2(overviewOffered(panel), qPrintable(panel));
        QVERIFY2(headingOn(panel, 0, overviewStands), qPrintable(panel));
        // A bar is always drawn flat.
        if (panel != bar && ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT)
        {
            QVERIFY2(apply({{"rendererTier", "true3d"}}), qPrintable(panel));
            QCOMPARE(backend.panelRendererConfiguration(panel).value("effectiveRendererTier").toString(),
                     QStringLiteral("true3d"));
            QVERIFY2(!shown(QStringLiteral("folderPedestalViewAngle")), qPrintable(panel));
            QVERIFY2(shown(QStringLiteral("folderPedestalSize")), qPrintable(panel));
            QVERIFY2(!reliefShown(), qPrintable(panel));
            QVERIFY2(apply({{"rendererTier", "procedural2d"}}), qPrintable(panel));
        }
        // Running applications: no folder to open, so nothing of its stands.
        QVERIFY2(apply({{"type", "tasks"}}), qPrintable(panel));
        for (const char *key : {"folderPedestalShape", "folderPedestalOwnStyle", "folderPedestalSize",
                                "folderPedestalViewAngle", "folderPedestalMaterial"})
            QVERIFY2(!shown(QLatin1String(key)), qPrintable(panel + QLatin1Char(' ') + QLatin1String(key)));
        QVERIFY2(!headingOn(panel, standsSection, 0), qPrintable(panel));
        QVERIFY2(!overviewOffered(panel), qPrintable(panel));
        QCOMPARE(registry->panelValue(panel, QStringLiteral("folderPedestalShape")).toString(), QStringLiteral("disc"));
        QVERIFY2(apply({{"type", panel == free ? "empty" : "launcher"}}), qPrintable(panel));
        QVERIFY2(headingOn(panel, standsSection, 0), qPrintable(panel));
    }
}

// Panels > General of a Plasma-held edge panel offers "Make it an Arch Dock
// bar", where Plasma widgets beside the dock stand inside its look; never on
// a bar, a free panel or a saved profile's copy. With pictures of the page
// when ARCHDOCK_SCENE_EVIDENCE_DIR is set.
void PanelWindowCapabilityTest::edgePanelsOfferTheBarForWidgetsBeside()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto offered = [](QObject *studio) {
        QVariant rows;
        QMetaObject::invokeMethod(studio, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &value : jsList(rows))
        {
            if (value.toMap().value(QStringLiteral("action")).toString() == QLatin1String("move-into-bar"))
                return true;
        }
        return false;
    };
    const auto generalOffers = [&](const QString &id) {
        std::unique_ptr<QObject> studio = openStudio(component, id, 1, 0);
        return studio && offered(studio.get());
    };
    // The page's picture first, before the checks (pictures only).
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (!evidence.isEmpty())
    {
        std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"), 1, 0, {{"height", 1060}});
        auto *window = qobject_cast<QQuickWindow *>(studio.get());
        QVERIFY(window);
        QTest::qWait(1000);
        QVERIFY(window->grabWindow().save(QDir(evidence).filePath(QStringLiteral("p12-42-general-bottom.png"))));
    }
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    const QString free = registry->addFreePanel();
    QVERIFY(!left.isEmpty() && !bar.isEmpty() && !free.isEmpty());
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision, values)
            .value("success").toBool();
    };
    // Shown always and without stands, the offer acts: it asks for the move,
    // which here, with no Plasma panel to move, says that it could not.
    const auto moveAnswers = [&](const QString &id) {
        std::unique_ptr<QObject> studio = openStudio(component, id, 1, 0);
        if (!studio)
            return QStringLiteral("no Panel Studio");
        QMetaObject::invokeMethod(studio.get(), "performStudioAction", Q_ARG(QVariant, "move-into-bar"),
                                  Q_ARG(QVariant, QVariantMap{}));
        return studio->property("studioError").toString();
    };
    for (const QString &id : {QStringLiteral("bottom"), left})
    {
        QVERIFY(apply(id, {{"visible", true}, {"visibilityMode", "always"}, {"pedestalShape", "none"}}));
        QVERIFY(generalOffers(id));
        QCOMPARE(moveAnswers(id), QStringLiteral("%1 could not be made an Arch Dock bar.").arg(registry->panelName(id)));
        // Switched off it has no Plasma panel, and nothing is offered.
        QVERIFY(apply(id, {{"visible", false}}));
        QVERIFY(!generalOffers(id));
        QCOMPARE(moveAnswers(id), QString());
        QVERIFY(apply(id, {{"visible", true}}));
        // Bars that cannot hide take a panel that does not hide only.
        backend.setBarsCanHideForTesting(false);
        QVERIFY(generalOffers(id));
        QVERIFY(apply(id, {{"visibilityMode", "dodge"}}));
        QVERIFY(!generalOffers(id));
        QCOMPARE(moveAnswers(id), QString());
        backend.setBarsCanHideForTesting(true);
        QVERIFY(generalOffers(id));
    }
    QVERIFY(!generalOffers(bar));
    QVERIFY(!generalOffers(free));
    // A saved profile's copy is no panel on the desktop to replace.
    QString error;
    const auto stored = ArchDock::ProfileStore().create(QStringLiteral("Widgets"),
        {*registry->panelDefinition(QStringLiteral("bottom"))}, &error);
    QVERIFY2(stored, qPrintable(error));
    const QString profileId = stored->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto kept = ArchDock::ProfileStore().load(profileId))
            ArchDock::ProfileStore().remove(profileId, kept->revision);
    });
    {
        std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"), 5, 0);
        QVERIFY(studio);
        QVariant opened;
        QVERIFY(QMetaObject::invokeMethod(studio.get(), "editProfilePanel", Q_RETURN_ARG(QVariant, opened),
                                          Q_ARG(QVariant, profileId), Q_ARG(QVariant, QStringLiteral("bottom"))));
        QVERIFY(opened.toBool());
        studio->setProperty("mainTabIndex", 1);
        studio->setProperty("subTabIndex", 0);
        QVERIFY(!offered(studio.get()));
    }
}

// An edge panel's and a bar's stands in the panel's look wear its decoration
// when the panel is flat, as a free panel's do: no colour or opacity of their
// own then. An opened folder's stands in a style of their own keep theirs
// there (only a free panel's opened folders wear it), and so do a 3D edge
// panel's stands, which are drawn in a look of their own.
void PanelWindowCapabilityTest::edgeStandsWearingTheDecorationHideColourAndOpacity()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!left.isEmpty() && !bar.isEmpty());
    for (const QString &panel : {QStringLiteral("bottom"), left, bar})
    {
        const auto shown = [&](const QString &key) {
            const QVariantMap field = fieldByKey(backend.panelSettingsEditorSnapshot(panel, "studio")
                .value("panelFields").toList(), key);
            return !field.isEmpty() && !field.value("inactive").toBool();
        };
        const auto apply = [&](const QVariantMap &values) {
            return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
                                                         values).value("success").toBool();
        };
        QVERIFY2(apply({{"pedestalShape", "disc"}, {"folderPedestalShape", "none"}}), qPrintable(panel));
        QVERIFY2(shown(QStringLiteral("pedestalColor")), qPrintable(panel));
        QVERIFY(apply({{"panelDecoration", "raptor-hull"}}));
        QVERIFY2(!shown(QStringLiteral("pedestalColor")), qPrintable(panel));
        QVERIFY2(!shown(QStringLiteral("pedestalOpacity")), qPrintable(panel));
        // In a look of their own they take a colour.
        QVERIFY(apply({{"pedestalMaterial", "neon"}}));
        QVERIFY2(shown(QStringLiteral("pedestalColor")), qPrintable(panel));
        QVERIFY(apply({{"pedestalMaterial", "panel"}}));
        QVERIFY2(!shown(QStringLiteral("pedestalColor")), qPrintable(panel));
        // An opened folder's stands in a style of their own, in the panel's
        // look: a colour of their own here.
        QVERIFY(apply({{"folderPedestalShape", "same"}, {"folderPedestalOwnStyle", true},
                       {"folderPedestalMaterial", "panel"}}));
        QVERIFY2(shown(QStringLiteral("folderPedestalColor")), qPrintable(panel));
        QVERIFY(apply({{"folderPedestalShape", "none"}}));
        if (panel == bar)
            continue;
        if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
            continue;
        // In 3D they keep a look of their own.
        QVERIFY(apply({{"rendererTier", "true3d"}}));
        QCOMPARE(backend.panelRendererConfiguration(panel).value("effectiveRendererTier").toString(),
                 QStringLiteral("true3d"));
        QVERIFY2(shown(QStringLiteral("pedestalColor")), qPrintable(panel));
        QVERIFY2(shown(QStringLiteral("pedestalOpacity")), qPrintable(panel));
        QVERIFY(apply({{"rendererTier", "procedural2d"}}));
    }
}

// An Arch Dock bar is not offered 3D: its look runs the whole bar, round its
// widgets, which a tilted plate under the dock's icons alone does not. A bar
// set to 3D (an older record, a profile) is drawn in its flat look, with no 3D
// settings; a Plasma-held edge panel is still drawn in 3D.
void PanelWindowCapabilityTest::barsAreNotOffered3D()
{
    if (!(ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT))
        QSKIP("Qt Quick 3D is not built in");
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        return backend.applyPanelSettingsTransaction(panel, registry->panelDefinition(panel)->settingsRevision,
                                                     values);
    };
    const auto tier = [&](const QString &panel) {
        return backend.panelRendererConfiguration(panel).value("effectiveRendererTier").toString();
    };
    const auto threeDFields = [&](const QString &panel) {
        QStringList keys;
        for (const QVariant &value : backend.panelSettingsEditorSnapshot(panel, "studio").value("panelFields").toList())
        {
            const QString key = value.toMap().value("key").toString();
            if (key == QLatin1String("scene3DCameraPitch") || key == QLatin1String("scene3DQuality"))
                keys.append(key);
        }
        return keys;
    };
    for (const QString &edge : {QStringLiteral("bottom"), QStringLiteral("left")})
    {
        const QString bar = backend.createBar(edge, QStringLiteral("launcher"));
        QVERIFY(!bar.isEmpty());
        QVERIFY(apply(bar, {{"rendererTier", "true3d"}}).value("success").toBool());
        QCOMPARE(registry->panelDefinition(bar)->surface.rendererTier, QStringLiteral("true3d"));
        QCOMPARE(tier(bar), QStringLiteral("procedural2d"));
        QVERIFY2(threeDFields(bar).isEmpty(), qPrintable(threeDFields(bar).join(',')));
        QCOMPARE(apply(bar, {{"scene3DCameraPitch", 40.0}}).value("errorCode").toString(),
                 QStringLiteral("unavailable-panel-field"));
    }
    // A Plasma-held edge panel: 3D as before.
    QVERIFY(apply(QStringLiteral("bottom"), {{"rendererTier", "true3d"}}).value("success").toBool());
    QCOMPARE(tier(QStringLiteral("bottom")), QStringLiteral("true3d"));
    QCOMPARE(threeDFields(QStringLiteral("bottom")).size(), 2);
}

// Panel Studio holds the desktop panel it edits shown while that panel
// hides: the panel's widget reads it from its configuration and a bar's host
// from its record, which it is told of. Another panel, a new panel's page, a
// saved profile's copy, an update holding the settings and a closed Studio
// hold nothing.
void PanelWindowCapabilityTest::studioHoldsTheEditedPanelShown()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    StandInUpdater standIn;
    standIn.state = QStringLiteral("up-to-date");
    standIn.attention = false;
    backend.setUpdatesForTesting(&standIn);
    QSignalSpy recordsChanged(&backend, &PanelWindow::barHostRecordsChanged);
    // Whether the bars' host is told of new records after `change`, once
    // what came before has gone out.
    const auto hostTold = [&](const std::function<void()> &change) {
        QTest::qWait(200);
        recordsChanged.clear();
        change();
        return recordsChanged.count() > 0 || recordsChanged.wait(3000);
    };
    const auto held = [&](const QString &id) {
        return backend.panelRendererConfiguration(id).value(QStringLiteral("studioHoldsShown")).toBool();
    };
    const auto barHeld = [&](const QString &id) {
        const QJsonArray bars = QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array();
        for (const QJsonValue &value : bars)
        {
            if (value.toObject().value(QStringLiteral("id")).toString() == id)
                return value.toObject().value(QStringLiteral("heldShown")).toBool();
        }
        return false;
    };
    const QString bar = backend.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    QVERIFY(!held(QStringLiteral("bottom")) && !held(bar) && !barHeld(bar));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> studio = openStudio(component, QStringLiteral("bottom"));
    auto *window = qobject_cast<QQuickWindow *>(studio.get());
    QVERIFY(window);
    QTRY_VERIFY(held(QStringLiteral("bottom")));
    QVERIFY(!held(bar) && !barHeld(bar));
    QVERIFY(hostTold([&] { studio->setProperty("selectedPanelId", bar); }));
    QTRY_VERIFY(held(bar) && barHeld(bar));
    QVERIFY(!held(QStringLiteral("bottom")));
    QVERIFY(hostTold([&] { studio->setProperty("newPanelEdge", QStringLiteral("free")); }));
    QTRY_VERIFY(!held(bar) && !barHeld(bar));
    QVERIFY(hostTold([&] { studio->setProperty("newPanelEdge", QString()); }));
    QTRY_VERIFY(held(bar) && barHeld(bar));
    QVERIFY(hostTold([&] { studio->setProperty("selectedPanelId", QStringLiteral("bottom")); }));
    QTRY_VERIFY(held(QStringLiteral("bottom")) && !barHeld(bar));
    // A saved profile's copy of the panel is not the desktop panel.
    studio->setProperty("profileId", QStringLiteral("a-saved-profile"));
    QVERIFY(studio->property("profileMode").toBool());
    QTRY_VERIFY(!held(QStringLiteral("bottom")));
    studio->setProperty("profileId", QString());
    QTRY_VERIFY(held(QStringLiteral("bottom")));
    // While an update holds the settings, only its page is open.
    standIn.hold(true);
    QTRY_VERIFY(studio->property("updateHold").toBool());
    QTRY_VERIFY(!held(QStringLiteral("bottom")));
    standIn.hold(false);
    QTRY_VERIFY(held(QStringLiteral("bottom")));
    window->close();
    QTRY_VERIFY(!held(QStringLiteral("bottom")));
}

void PanelWindowCapabilityTest::presentationProfileIsPublishedForLaterPresets()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);

    const QVariantMap configuration = window.panelRendererConfiguration(
        QStringLiteral("bottom"));
    const QVariantMap profile = configuration.value(
        QStringLiteral("presentationProfile")).toMap();
    QVERIFY(!profile.isEmpty());
    QCOMPARE(profile.value(QStringLiteral("restingState")).toString(),
             QStringLiteral("open"));
    QCOMPARE(profile.value(QStringLiteral("mechanism")).toString(),
             QStringLiteral("open"));
    QCOMPARE(profile.value(QStringLiteral("trigger")).toString(),
             QStringLiteral("hover"));
    QCOMPARE(profile.value(QStringLiteral("axis")).toString(),
             QStringLiteral("horizontal"));

    // The id is derived from the resolved values, so two panels that present
    // identically carry the same id and a later preset can compare them.
    QCOMPARE(profile.value(QStringLiteral("id")).toString(),
             QStringLiteral("open:open:horizontal:hover:edge-strip"));

    // Being open is always reachable; a real collapse is not, because the
    // default procedural theme declares no mechanism to perform one.
    const QStringList available = profile.value(
        QStringLiteral("availableMechanisms")).toStringList();
    QVERIFY(available.contains(QStringLiteral("open")));
    QVERIFY(!available.contains(QStringLiteral("split")));
}

void PanelWindowCapabilityTest::profileServicePersistsAndHonorsPanelGuards()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(profiles);
    QVERIFY(registry);
    const auto before = registry->panelDefinitions();
    QVERIFY(profiles->listProfiles().isEmpty());
    const auto created = profiles->createProfile(QStringLiteral("Current arrangement"));
    QVERIFY2(created.value(QStringLiteral("success")).toBool(), qPrintable(created.value(QStringLiteral("errorCode")).toString()));
    const QString id = created.value(QStringLiteral("profileId")).toString();
    const auto saved = ArchDock::ProfileStore().load(id);
    QVERIFY(saved);
    QCOMPARE(saved->panels, ArchDock::ProfileDefinition::capture(saved->name, before).panels);
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"),
        {{QStringLiteral("editMode"), true}, {QStringLiteral("popupOpen"), false}, {QStringLiteral("dragActive"), false}}));
    const auto refused = profiles->applyProfile(id, 1);
    QVERIFY(!refused.value(QStringLiteral("success")).toBool());
    QCOMPARE(refused.value(QStringLiteral("errorCode")).toString(), QStringLiteral("edit-mode-active"));
    QCOMPARE(registry->panelDefinitions(), before);
    QVERIFY(!QFileInfo::exists(ArchDock::ProfileApplyTransaction::defaultJournalPath()));
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"),
        {{QStringLiteral("editMode"), false}, {QStringLiteral("popupOpen"), false}, {QStringLiteral("dragActive"), false}}));
    QVERIFY(profiles->renameProfile(id, 1, QStringLiteral("Renamed arrangement")).value(QStringLiteral("success")).toBool());
    QCOMPARE(ArchDock::ProfileStore().load(id)->name, QStringLiteral("Renamed arrangement"));
    QVERIFY(profiles->deleteProfile(id, 2).value(QStringLiteral("success")).toBool());
    QVERIFY(profiles->listProfiles().isEmpty());
}

void PanelWindowCapabilityTest::profilesWorkAfterABarIsRemovedInEditMode()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(profiles);
    QVERIFY(registry);
    QVERIFY(profiles->listProfiles().isEmpty());
    // The profiles made here, and the copies of the bar that Remove Panel
    // keeps to bring it back, are dropped again whatever happens, so later
    // tests and runs find none of them.
    QStringList made;
    ArchDock::RemovedPanelStore keptPanels;
    const auto keptKeys = [&keptPanels] {
        QStringList keys;
        const QList<ArchDock::RemovedPanelStore::Entry> entries = keptPanels.entries();
        for (const auto &entry : entries) keys.append(entry.key);
        return keys;
    };
    const QStringList keptBefore = keptKeys();
    const auto dropMade = qScopeGuard([&] {
        bool dropped = true;
        for (const QString &id : std::as_const(made))
        {
            if (const auto stored = ArchDock::ProfileStore().load(id))
                dropped = ArchDock::ProfileStore().remove(id, stored->revision) && dropped;
        }
        const QStringList keys = keptKeys();
        for (const QString &key : keys)
        {
            if (!keptBefore.contains(key)) dropped = keptPanels.forget(key) && dropped;
        }
        QVERIFY(dropped);
    });
    const auto create = [&](const QString &name) {
        const QVariantMap result = profiles->createProfile(name);
        if (result.value(QStringLiteral("success")).toBool())
            made.append(result.value(QStringLiteral("profileId")).toString());
        return result;
    };
    const QVariantMap editing{{QStringLiteral("editMode"), true}, {QStringLiteral("popupOpen"), false},
                              {QStringLiteral("dragActive"), false}};

    // A bar in the bars' edit mode holds Profiles up while it stands (its
    // dock reports the edit mode as here).
    const QString bar = window.createBar(QStringLiteral("top"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    const auto kept = registry->panelDefinition(bar);
    QVERIFY(kept);
    QVERIFY(window.reportPanelInteractionGuards(bar, editing));
    const QVariantMap held = create(QStringLiteral("While the bar is edited"));
    QVERIFY(!held.value(QStringLiteral("success")).toBool());
    QCOMPARE(held.value(QStringLiteral("errorCode")).toString(), QStringLiteral("edit-mode-active"));

    // Removed while it is edited, the bar never says that editing is over,
    // and what it says afterwards is not taken. Profiles work again at once.
    QVERIFY(window.removePanel(bar).value(QStringLiteral("success")).toBool());
    QVERIFY(!registry->panelIds().contains(bar));
    QVERIFY(!window.reportPanelInteractionGuards(bar, {}));
    const QVariantMap after = create(QStringLiteral("After the bar"));
    QVERIFY2(after.value(QStringLiteral("success")).toBool(),
             qPrintable(after.value(QStringLiteral("errorCode")).toString()));
    const QString id = after.value(QStringLiteral("profileId")).toString();
    QVERIFY(profiles->renameProfile(id, 1, QStringLiteral("After the bar, renamed"))
                .value(QStringLiteral("success")).toBool());
    QVERIFY(profiles->deleteProfile(id, 2).value(QStringLiteral("success")).toBool());
    made.removeAll(id);

    // A panel whose record goes without Remove Panel (as a new panel that
    // could not be made is taken back) holds nothing either.
    const QString second = window.createBar(QStringLiteral("left"), QStringLiteral("launcher"));
    QVERIFY(!second.isEmpty());
    QVERIFY(window.reportPanelInteractionGuards(second, editing));
    registry->removePanel(second);
    QVERIFY(!registry->panelIds().contains(second));
    const QVariantMap without = create(QStringLiteral("Without the second bar"));
    QVERIFY2(without.value(QStringLiteral("success")).toBool(),
             qPrintable(without.value(QStringLiteral("errorCode")).toString()));

    // The first bar comes back under its own number, the way a profile's
    // panel set brings a panel back: nothing it said before holds anything.
    const QList<ArchDock::PanelDefinition> now = registry->panelDefinitions();
    QList<ArchDock::PanelDefinition> candidate;
    for (ArchDock::PanelDefinition panel : now)
    {
        ++panel.settingsRevision;
        candidate.append(panel.normalized());
    }
    ArchDock::PanelDefinition back = *kept;
    back.settingsRevision = 1;
    candidate.append(back.normalized());
    QString error;
    QVERIFY2(registry->persistPanelSetTransaction(now, candidate, &error), qPrintable(error));
    registry->notifyPanelSettingsTransactionAdopted(true);
    QVERIFY(registry->panelIds().contains(bar));
    const QVariantMap restored = create(QStringLiteral("With the bar back"));
    QVERIFY2(restored.value(QStringLiteral("success")).toBool(),
             qPrintable(restored.value(QStringLiteral("errorCode")).toString()));
    QVERIFY(!window.panelInteractionGuards(bar).value(QStringLiteral("editMode")).toBool());
    QVERIFY(window.removePanel(bar).value(QStringLiteral("success")).toBool());
}

// A profile made on the Profiles page is the one the page then shows and its
// buttons act on, also once the list is read again after an action.
void PanelWindowCapabilityTest::studioPicksTheProfileJustMade()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow window(engine);
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty(QStringLiteral("profileManager")).value<QObject *>());
    QVERIFY(profiles);
    QVERIFY(profiles->listProfiles().isEmpty());
    const auto dropMade = qScopeGuard([] {
        for (const auto &profile : ArchDock::ProfileStore().profiles())
            QVERIFY(ArchDock::ProfileStore().remove(profile.id, profile.revision));
    });
    const QString old = profiles->createProfile(QStringLiteral("Circle"))
                            .value(QStringLiteral("profileId")).toString();
    QVERIFY(!old.isEmpty());
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"},
        {"mainTabIndex", 5}, {"subTabIndex", 0}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *page = popup->findChild<QObject *>(QStringLiteral("panel-studio-profile-page"));
    QVERIFY(page);
    auto *box = page->findChild<QObject *>(QStringLiteral("profile-selection"));
    QVERIFY(box);
    const auto act = [&](const QString &action, const QString &id, const QString &name) {
        const auto stored = ArchDock::ProfileStore().load(id);
        return QMetaObject::invokeMethod(popup.get(), "performProfileAction", Q_ARG(QVariant, action),
            Q_ARG(QVariant, id), Q_ARG(QVariant, stored ? stored->revision : 0), Q_ARG(QVariant, name)) &&
            !popup->property("profileNoticeIsError").toBool();
    };
    const auto picked = [page] {
        return page->property("selected").toMap().value(QStringLiteral("name")).toString();
    };
    const auto shown = [box] { return box->property("currentText").toString(); };
    QCOMPARE(picked(), QStringLiteral("Circle"));
    QCOMPARE(shown(), QStringLiteral("Circle"));

    QVERIFY(act(QStringLiteral("create"), QString(), QStringLiteral("Mine")));
    QCOMPARE(picked(), QStringLiteral("Mine"));
    QCOMPARE(shown(), QStringLiteral("Mine"));
    const QString mine = page->property("selected").toMap().value(QStringLiteral("id")).toString();
    QVERIFY(act(QStringLiteral("save"), mine, QString()));
    QCOMPARE(picked(), QStringLiteral("Mine"));
    QCOMPARE(shown(), QStringLiteral("Mine"));
    // The other one is as it was saved.
    QCOMPARE(ArchDock::ProfileStore().load(old)->revision, 1);

    QVERIFY(act(QStringLiteral("duplicate"), mine, QStringLiteral("Mine too")));
    QCOMPARE(picked(), QStringLiteral("Mine too"));
    QCOMPARE(shown(), QStringLiteral("Mine too"));
}

void PanelWindowCapabilityTest::studioPresetPagesBrowseWithoutChangingAnyPanel()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(qEnvironmentVariable("QML_IMPORT_PATH",
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports")));
    // Warnings raised by Panel Studio's own files. The shared renderer module
    // is held to zero warnings for every preset by preset-library-test.
    QStringList studioWarnings;
    connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings)
        {
            if (warning.url().path().contains(QStringLiteral("/qml/runtime/")))
                studioWarnings.append(warning.toString());
        }
    });
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QObject *library = engine.rootContext()
        ->contextProperty(QStringLiteral("presetLibrary")).value<QObject *>();
    QVERIFY(registry);
    QVERIFY(library);

    // The user preset store lives in this test's own data directory, and it
    // is removed again whatever happens below.
    const QString presetStore = QDir(QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation)).filePath(QStringLiteral("presets"));
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    QVERIFY2(!dataHome.isEmpty() &&
                 presetStore.startsWith(QDir(dataHome).absolutePath() + QLatin1Char('/')),
             "refusing to use a preset store outside the CTest-provided XDG_DATA_HOME");
    const auto removeStore = qScopeGuard([&presetStore] { QDir(presetStore).removeRecursively(); });
    QVERIFY(!QFileInfo::exists(presetStore));

    const QString panelId = QStringLiteral("bottom");
    QVariantMap panelsBefore;
    for (const QString &id : registry->panelIds())
        panelsBefore.insert(id, registry->panelDefinition(id)->toPersistedMap());
    const int revisionBefore = registry->revision();
    const QVariantMap settingsBefore = settingsSnapshot();
    const auto nothingChanged = [&]() {
        QVariantMap panels;
        for (const QString &id : registry->panelIds())
            panels.insert(id, registry->panelDefinition(id)->toPersistedMap());
        return panels == panelsBefore && registry->revision() == revisionBefore &&
            settingsSnapshot() == settingsBefore;
    };

    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {QStringLiteral("selectedPanelId"), panelId}, {QStringLiteral("mainTabIndex"), 1},
        {QStringLiteral("subTabIndex"), 6}}));
    QVERIFY2(popup != nullptr, qPrintable(component.errorString()));
    auto *studio = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(studio);
    studio->show();
    QVERIFY(QTest::qWaitForWindowExposed(studio));
    QVERIFY(QQuickTest::qWaitForPolish(studio));

    const auto plain = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant() : value;
    };
    const auto findVisible = [&](const QString &name) -> QQuickItem * {
        QList<QQuickItem *> pending{studio->contentItem()};
        while (!pending.isEmpty())
        {
            QQuickItem *item = pending.takeLast();
            if (item->objectName() == name && item->isVisible())
                return item;
            pending.append(item->childItems());
        }
        return nullptr;
    };
    const auto openPage = [&](int section, int subtab) {
        popup->setProperty("mainTabIndex", section);
        popup->setProperty("subTabIndex", subtab);
        return QQuickTest::qWaitForPolish(studio);
    };
    const auto cards = [&]() { return plain(popup->property("presetCards")).toList(); };
    const auto browser = QStringLiteral("panel-studio-preset-browser");
    const auto presetPreview = QStringLiteral("panel-studio-preset-preview");

    // The preset pages list two separate catalogs, and selecting a card
    // replaces the panel's preview with the preset's without applying it.
    // The icon preset pages are 2:4 and 2:5
    // since the Icon Styles tab was removed; the bottom edge panel
    // lists the 11 presets made for horizontal edge panels; and a catalog of your own with nothing
    // in it has no tab (owner: "If the tab is empty, there's no need for that
    // tab"). The panel presets, built-in and your own, are on one page,
    // Panels > Presets, with the looks; the two panel preset tabs after it
    // are never offered.
    const auto offered = [&](int section, int subtab) {
        QVariant result;
        return QMetaObject::invokeMethod(popup.get(), "subtabAvailable",
                   Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, section),
                   Q_ARG(QVariant, subtab)) && result.toBool();
    };
    QVERIFY(offered(1, 6));
    QVERIFY(!offered(1, 7));
    QVERIFY(!offered(1, 8));
    QVERIFY(!offered(2, 5));
    struct Page { int section; int subtab; QString kind; QString scope; int count; };
    for (const Page &page : {Page{1, 6, QStringLiteral("panel"), QStringLiteral("all"), 11},
                             Page{2, 4, QStringLiteral("icon"), QStringLiteral("builtin"), 15}})
    {
        QVERIFY(openPage(page.section, page.subtab));
        const QVariantMap current = plain(popup->property("currentPresetPage")).toMap();
        QCOMPARE(current.value(QStringLiteral("kind")).toString(), page.kind);
        QCOMPARE(current.value(QStringLiteral("scope")).toString(), page.scope);
        QQuickItem *list = findVisible(browser);
        QVERIFY(list);
        QCOMPARE(list->property("kind").toString(), page.kind);
        QCOMPARE(list->property("scope").toString(), page.scope);
        QVERIFY(list->property("catalogValid").toBool());
        QCOMPARE(cards().size(), page.count);
        // Opening a page selects nothing: the preview is still the panel's.
        QCOMPARE(popup->property("selectedPresetId").toString(), QString{});
        QVERIFY(!popup->property("presetPreviewActive").toBool());
        QVERIFY(!findVisible(presetPreview));
        // The panel's own preview is on the pages that show the panel, not
        // in Panels.
        QCOMPARE(findVisible(QStringLiteral("panel-studio-live-renderer-preview")) != nullptr, page.section != 1);

        const QVariantList listed = cards();
        for (int index = 0; index < listed.size(); ++index)
        {
            const QVariantMap card = listed.at(index).toMap();
            const QString id = card.value(QStringLiteral("id")).toString();
            QCOMPARE(card.value(QStringLiteral("kind")).toString(), page.kind);
            if (index == 0)
            {
                // The first card is selected the way a person does it.
                QQuickItem *item = findVisible(QStringLiteral("preset-card-") + id);
                QVERIFY2(item, qPrintable(id));
                QTest::mouseClick(studio, Qt::LeftButton, Qt::NoModifier,
                    item->mapToScene(QPointF(40, 20)).toPoint());
            }
            else
            {
                popup->setProperty("selectedPresetId", id);
            }
            QTRY_COMPARE(popup->property("selectedPresetId").toString(), id);
            QTRY_VERIFY2(popup->property("presetPreviewActive").toBool(), qPrintable(id));
            QQuickItem *preview = nullptr;
            QTRY_VERIFY2((preview = findVisible(presetPreview)) != nullptr, qPrintable(id));
            QVERIFY(!findVisible(QStringLiteral("panel-studio-live-renderer-preview")));
            QTRY_COMPARE(preview->property("activeRendererTier").toString(),
                card.value(QStringLiteral("compatibility")).toMap()
                    .value(QStringLiteral("effectiveRendererTier")).toString());
            QVERIFY2(!preview->property("fallbackApplied").toBool(), qPrintable(id));
            QCOMPARE(findVisible(QStringLiteral("panel-studio-preview-title"))->property("text").toString(),
                     QStringLiteral("Preset preview — ") + card.value(QStringLiteral("name")).toString());
            QCOMPARE(findVisible(QStringLiteral("panel-studio-preview-status"))->property("text").toString(),
                     QStringLiteral("Preset preview only — no panel is changed"));
            // A selected preset is not a draft: there is nothing to apply.
            QVERIFY(!popup->property("hasPendingChanges").toBool());
        }
    }
    QVERIFY(nothingChanged());
    QVERIFY(!QFileInfo::exists(presetStore));

    // Leaving a preset page drops the selection and returns the panel's own
    // preview.
    QVERIFY(openPage(1, 0));
    QCOMPARE(popup->property("selectedPresetId").toString(), QString{});
    QVERIFY(!findVisible(browser));
    QVERIFY(!findVisible(presetPreview));
    QVERIFY(!findVisible(QStringLiteral("panel-studio-live-renderer-preview")));
    QVERIFY(openPage(0, 0));
    QVERIFY(findVisible(QStringLiteral("panel-studio-live-renderer-preview")));

    // The decorations are on Appearance, under the panelpaper, nowhere
    // else; Presets holds the panel presets. The icon style is chosen in
    // one place, the Icon style choice on Icons > Appearance; the Icon
    // Styles tab that repeated it is gone.
    QVERIFY(openPage(1, 2));
    QTRY_VERIFY(findVisible(QStringLiteral("theme-live-preview-obsidian-glass")));
    QVERIFY(openPage(1, 6));
    QCOMPARE(plain(popup->property("currentPresetPage")).toMap().value(QStringLiteral("scope")).toString(),
             QStringLiteral("all"));
    QVERIFY(findVisible(browser));
    QVERIFY(!findVisible(QStringLiteral("theme-live-preview-obsidian-glass")));
    QVERIFY(openPage(2, 0));
    QVERIFY(!plain(popup->property("currentSubtabs")).toStringList()
                 .contains(QStringLiteral("Icon Styles")));
    QTRY_VERIFY(findVisible(QStringLiteral("studio-combo-iconStyle")));
    QVERIFY(!findVisible(QStringLiteral("icon-style-live-preview-metallic-blue")));
    QVERIFY(!findVisible(QStringLiteral("theme-live-preview-obsidian-glass")));

    // Duplicate, rename and delete reach only the user's preset store.
    const auto presetAction = [&](const QString &action, const QString &id, const QString &name) {
        return QMetaObject::invokeMethod(popup.get(), "performPresetAction",
            Q_ARG(QVariant, action), Q_ARG(QVariant, id), Q_ARG(QVariant, name));
    };
    // The copy is of a preset made for this edge panel, so it is listed for
    // it, after the built-in ones.
    QVERIFY(openPage(1, 6));
    QVERIFY(presetAction(QStringLiteral("duplicate"), QStringLiteral("obsidian-glass-dock"),
                         QStringLiteral("My Ring")));
    QVERIFY(!popup->property("presetNoticeIsError").toBool());
    QVERIFY(popup->property("presetNoticeText").toString().contains(QStringLiteral("My presets")));
    QCOMPARE(library->property("revision").toInt(), 1);
    QTRY_COMPARE(cards().size(), 12);
    QVERIFY(QFileInfo(presetStore).isDir());
    QVERIFY(!offered(1, 8));
    const auto userCard = [&]() { return cards().last().toMap(); };
    const QString userId = userCard().value(QStringLiteral("id")).toString();
    QVERIFY(userId.startsWith(QStringLiteral("user-")));
    QVERIFY(!userCard().value(QStringLiteral("builtIn")).toBool());
    popup->setProperty("selectedPresetId", userId);
    QTRY_VERIFY(findVisible(presetPreview));
    QVERIFY(presetAction(QStringLiteral("rename"), userId, QStringLiteral("Desk Ring")));
    QVERIFY(!popup->property("presetNoticeIsError").toBool());
    QTRY_COMPARE(userCard().value(QStringLiteral("name")).toString(), QStringLiteral("Desk Ring"));
    QCOMPARE(popup->property("selectedPresetId").toString(), userId);
    // A built-in cannot be renamed or deleted, and the refusal is reported.
    QVERIFY(presetAction(QStringLiteral("rename"), QStringLiteral("obsidian-glass-dock"),
                         QStringLiteral("Mine")));
    QVERIFY(popup->property("presetNoticeIsError").toBool());
    QVERIFY(popup->property("presetNoticeText").toString().contains(QStringLiteral("not-user-preset")));
    QCOMPARE(library->property("revision").toInt(), 2);
    QVERIFY(presetAction(QStringLiteral("remove"), userId, QString{}));
    QVERIFY(!popup->property("presetNoticeIsError").toBool());
    QTRY_COMPARE(cards().size(), 11);
    QCOMPARE(popup->property("selectedPresetId").toString(), QString{});
    QVERIFY(!findVisible(presetPreview));
    QCOMPARE(popup->property("subTabIndex").toInt(), 6);

    QVERIFY(nothingChanged());
    QVERIFY2(studioWarnings.isEmpty(), qPrintable(studioWarnings.join(QLatin1Char('\n'))));
    studio->close();
}

void PanelWindowCapabilityTest::studioPresetListsMatchTheSelectedPanel()
{
    // A free panel has no use for horizontal and vertical panel presets.
    // Built-in Panel
    // Presets lists the presets made for the selected panel: a free panel its
    // free-panel presets, an edge panel the edge presets of its orientation.
    // Icon presets set only icon values, which act on every panel, so every
    // panel lists all of them.
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports"));
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString freePanel = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto listed = [&](const QString &panel, int section, int subtab) {
        const std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {QStringLiteral("selectedPanelId"), panel}, {QStringLiteral("mainTabIndex"), section},
            {QStringLiteral("subTabIndex"), subtab}}));
        QStringList ids;
        if (!popup)
            return ids;
        const QVariant value = popup->property("presetCards");
        const QVariantList cards = value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
        for (const QVariant &card : cards)
            ids.append(card.toMap().value(QStringLiteral("id")).toString());
        ids.sort();
        return ids;
    };
    QCOMPARE(listed(freePanel, 1, 6),
             QStringList({QStringLiteral("circular-blue-ring"), QStringLiteral("holographic-semicircle"),
                          QStringLiteral("octagonal-platform"), QStringLiteral("orange-arc-dock")}));
    QCOMPARE(listed(QStringLiteral("bottom"), 1, 6),
             QStringList({QStringLiteral("energy-frame-cyan"), QStringLiteral("energy-frame-green"),
                          QStringLiteral("energy-frame-orange"), QStringLiteral("energy-frame-purple"),
                          QStringLiteral("mechanical-collapsible-rail"), QStringLiteral("metallic-shelf-dock"),
                          QStringLiteral("minimal-neon-rail"), QStringLiteral("obsidian-glass-dock"),
                          QStringLiteral("sci-fi-chassis-blue"), QStringLiteral("sci-fi-chassis-dark"),
                          QStringLiteral("sci-fi-chassis-red")}));
    registry->setPanelValue(QStringLiteral("bottom"), QStringLiteral("edge"), QStringLiteral("left"));
    QCOMPARE(listed(QStringLiteral("bottom"), 1, 6),
             QStringList({QStringLiteral("minimal-neon-rail"), QStringLiteral("obsidian-glass-dock")}));
    const QStringList icons = listed(freePanel, 2, 4);
    QCOMPARE(icons.size(), 15);
    QCOMPARE(listed(QStringLiteral("bottom"), 2, 4), icons);

    // Panel Themes / Skins likewise: a free
    // panel lists the looks made for free docks, an edge panel those of its
    // orientation; a built-in flat look fits both.
    const auto looks = [&](const QString &panel) {
        const std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {QStringLiteral("selectedPanelId"), panel}, {QStringLiteral("mainTabIndex"), 1}}));
        QStringList ids;
        QVariant rows;
        if (!popup || !QMetaObject::invokeMethod(popup.get(), "panelThemeRows", Q_RETURN_ARG(QVariant, rows)))
            return ids;
        const QVariantList list = rows.metaType() == QMetaType::fromType<QJSValue>()
            ? rows.value<QJSValue>().toVariant().toList() : rows.toList();
        for (const QVariant &row : list)
            for (const QVariant &theme : row.toMap().value(QStringLiteral("themes")).toList())
                ids.append(theme.toMap().value(QStringLiteral("id")).toString());
        return ids;
    };
    const QStringList freeLooks = looks(freePanel);
    // The side panel (moved to the left edge above) takes no horizontal
    // skin; back at the bottom it does.
    const QStringList sideLooks = looks(QStringLiteral("bottom"));
    registry->setPanelValue(QStringLiteral("bottom"), QStringLiteral("edge"), QStringLiteral("bottom"));
    const QStringList edgeLooks = looks(QStringLiteral("bottom"));
    QVERIFY2(!freeLooks.isEmpty() && !edgeLooks.isEmpty(), "both panels list looks");
    for (const QString &skin : {QStringLiteral("sci-fi-chassis-dark"), QStringLiteral("sci-fi-chassis-red"),
                                QStringLiteral("sci-fi-chassis-blue"), QStringLiteral("energy-frame-cyan")}) {
        QVERIFY2(!freeLooks.contains(skin), qPrintable(skin + QStringLiteral(" on a free panel")));
        QVERIFY2(!sideLooks.contains(skin), qPrintable(skin + QStringLiteral(" on the left edge")));
        QVERIFY2(edgeLooks.contains(skin), qPrintable(skin + QStringLiteral(" missing on the bottom panel: ")
                                                      + edgeLooks.join(QLatin1Char(','))));
    }
    QVERIFY2(freeLooks.contains(QStringLiteral("ring-platform-blue")), qPrintable(freeLooks.join(QLatin1Char(','))));
    QVERIFY(!edgeLooks.contains(QStringLiteral("ring-platform-blue")));
    QVERIFY2(std::any_of(freeLooks.cbegin(), freeLooks.cend(),
                         [&](const QString &look) { return edgeLooks.contains(look); }),
             "a flat look that names no orientation fits both panels");
}

void PanelWindowCapabilityTest::presetAuditionGuardsAndInvalidRequestsLeaveNoWrites()
{
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(session);
    const auto before = settingsSnapshot();
    const QVariantMap request{{QStringLiteral("kind"), QStringLiteral("panel")},
        {QStringLiteral("presetId"), QStringLiteral("obsidian-glass-dock")},
        {QStringLiteral("panelId"), QStringLiteral("bottom")}};
    const QList<QPair<QString, QString>> guards{{QStringLiteral("editMode"), QStringLiteral("edit-mode-active")},
        {QStringLiteral("popupOpen"), QStringLiteral("popup-open")}, {QStringLiteral("dragActive"), QStringLiteral("drag-active")}};
    for (const auto &guard : guards)
    {
        QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {{guard.first, true}}));
        const auto result = session->beginPreview(request);
        QVERIFY(!result.value(QStringLiteral("success")).toBool());
        QCOMPARE(result.value(QStringLiteral("errorCode")).toString(), guard.second);
        QCOMPARE(session->state(), QStringLiteral("IDLE"));
        QCOMPARE(settingsSnapshot(), before);
    }
    QVERIFY(window.reportPanelInteractionGuards(QStringLiteral("bottom"), {}));
    auto invalid = request;
    invalid.insert(QStringLiteral("ownerToken"), QStringLiteral("forged"));
    QCOMPARE(session->beginPreview(invalid).value(QStringLiteral("errorCode")).toString(),
        QStringLiteral("invalid-preview-request"));
    invalid = request;
    invalid.insert(QStringLiteral("presetId"), QStringLiteral("../outside"));
    QCOMPARE(session->beginPreview(invalid).value(QStringLiteral("errorCode")).toString(), QStringLiteral("preset-not-found"));
    QCOMPARE(session->state(), QStringLiteral("IDLE"));
    QVERIFY(!session->saveAsCustomPreset(QStringLiteral("No draft")).value(QStringLiteral("success")).toBool());
    QCOMPARE(settingsSnapshot(), before);
    QVERIFY(session->cancel().value(QStringLiteral("success")).toBool());
}

void PanelWindowCapabilityTest::presetDefaultsDoNotRewriteExistingInstances()
{
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const QByteArray previousDataHome = qgetenv("XDG_DATA_HOME");
    const bool hadDataHome = qEnvironmentVariableIsSet("XDG_DATA_HOME");
    const auto restoreDataHome = qScopeGuard([&] {
        if (hadDataHome) qputenv("XDG_DATA_HOME", previousDataHome);
        else qunsetenv("XDG_DATA_HOME");
    });
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    QQmlApplicationEngine engine;
    PanelWindow window(engine);
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty(QStringLiteral("presetAudition")).value<QObject *>());
    QVERIFY(session);
    const auto before = settingsSnapshot();
    const auto bottom = window.panelRendererConfiguration(QStringLiteral("bottom"));
    QVERIFY(session->setAsDefault(QStringLiteral("panel"), QStringLiteral("obsidian-glass-dock"), false)
        .value(QStringLiteral("success")).toBool());
    QVERIFY(session->setAsDefault(QStringLiteral("icon"), QStringLiteral("glass-tile"), false)
        .value(QStringLiteral("success")).toBool());
    const auto defaults = session->defaultSelection();
    QCOMPARE(defaults.value(QStringLiteral("panelPresetId")).toString(), QStringLiteral("obsidian-glass-dock"));
    QCOMPARE(defaults.value(QStringLiteral("iconPresetId")).toString(), QStringLiteral("glass-tile"));
    QCOMPARE(settingsSnapshot(), before);
    QCOMPARE(window.panelRendererConfiguration(QStringLiteral("bottom")), bottom);
    QVERIFY(session->cancel().value(QStringLiteral("success")).toBool());
    QCOMPARE(session->defaultSelection(), defaults);
    QVERIFY(session->setAsDefault(QStringLiteral("panel"), QStringLiteral("obsidian-glass-dock"), true)
        .value(QStringLiteral("success")).toBool());
    QCOMPARE(session->defaultSelection().value(QStringLiteral("panelPresetId")).toString(), QString{});
    QCOMPARE(session->defaultSelection().value(QStringLiteral("iconPresetId")).toString(), QStringLiteral("glass-tile"));
    QCOMPARE(settingsSnapshot(), before);
}

// The free circular panel from the video audit ("Free panel 13": a launcher circle
// whose Width was set to 700). Each Studio page it opens is read as drawn,
// and only controls that act on this panel may be offered, each on one page.
// With ARCHDOCK_STUDIO_CAPTURE_DIR set, every page is also saved as a capture.
void PanelWindowCapabilityTest::ownersFreeCircleOffersOnlyWhatWorks()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QVERIFY(backend.applyPanelSettingsTransaction(panel,
        registry->panelDefinition(panel)->settingsRevision,
        {{"type", "launcher"}, {"layout", "circular"}, {"appearance", "futuristic"},
         {"iconStyle", "dark-orb"}, {"panelRotationMode", "clockwise"},
         // The circle rotated, so the upgrade has it turn as a whole
         //.
         {"panelMotionTarget", "panel"}}).value("success").toBool());
    // Values stored through controls that did nothing there: the
    // Width they typed and a shape Dark Orb's own layers ignore.
    registry->setPanelValue(panel, QStringLiteral("width"), 700);
    registry->setPanelValue(panel, QStringLiteral("iconShape"), QStringLiteral("squircle"));
    QCOMPARE(registry->panelValue(panel, QStringLiteral("width")).toInt(), 700);
    const QString captureDirectory = qEnvironmentVariable("ARCHDOCK_STUDIO_CAPTURE_DIR");
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // A capture shows each whole page, so the window is tall enough for it.
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({
        {"selectedPanelId", panel}, {"mainTabIndex", 1}, {"subTabIndex", 0},
        {"width", 1100}, {"height", captureDirectory.isEmpty() ? 820 : 2200}}));
    QVERIFY(popup);
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));

    struct Page { int section; int subtab; QString name; };
    const QList<Page> pages{
        {1, 0, "panels-general"}, {1, 1, "panels-size"}, {1, 2, "panels-appearance"},
        {1, 3, "panels-behavior"}, {1, 4, "panels-layout"}, {1, 5, "panels-segments"},
        {1, 9, "panels-animations"}, {1, 10, "panels-3d"}, {2, 0, "icons-appearance"},
        {2, 1, "icons-behavior"}, {2, 2, "icons-indicators"}, {2, 3, "icons-notifications"},
        {2, 4, "icons-fifth-tab"}, {3, 0, "icon-tiles"}};
    QHash<QString, QVariantList> rowsByPage;
    QHash<QString, bool> offeredByPage;
    QHash<QString, QString> tabLabelByPage;
    for (const Page &page : pages) {
        popup->setProperty("mainTabIndex", page.section);
        popup->setProperty("subTabIndex", page.subtab);
        QVERIFY(QQuickTest::qWaitForPolish(window));
        QTest::qWait(30);
        QVariant rows;
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows)));
        rowsByPage.insert(page.name, rows.toList());
        // A page is offered when its tab is shown; before the Studio truth rules
        // every tab was shown.
        QVariant offered = true;
        QMetaObject::invokeMethod(popup.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, offered),
                                  Q_ARG(QVariant, page.section), Q_ARG(QVariant, page.subtab));
        offeredByPage.insert(page.name, offered.toBool());
        const QStringList labels = popup->property("currentSubtabs").value<QJSValue>()
            .toVariant().toStringList();
        tabLabelByPage.insert(page.name, page.subtab < labels.size() ? labels.at(page.subtab) : QString{});
        if (!captureDirectory.isEmpty() && offered.toBool()) {
            const QString file = QDir(captureDirectory).filePath(
                QStringLiteral("%1-%2.png").arg(page.section * 100 + page.subtab, 4, 10, QChar('0'))
                    .arg(page.name));
            QVERIFY2(window->grabWindow().save(file), qPrintable(file));
        }
    }
    if (!captureDirectory.isEmpty()) {
        // The same pages as text: each row's kind, key, label and sentence.
        QJsonObject listing;
        for (const Page &page : pages) {
            QJsonArray rows;
            for (const QVariant &value : rowsByPage.value(page.name)) {
                const QVariantMap row = value.toMap();
                rows.append(QJsonObject{{"kind", row.value("kind").toString()},
                    {"key", row.value("key").toString()}, {"label", row.value("label").toString()},
                    {"text", row.value("description").toString() + row.value("text").toString()}});
            }
            listing.insert(page.name, QJsonObject{{"tab", tabLabelByPage.value(page.name)},
                {"offered", offeredByPage.value(page.name)}, {"rows", rows}});
        }
        QFile file(QDir(captureDirectory).filePath(QStringLiteral("pages.json")));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(listing).toJson());
    }

    const auto controls = [&](const QString &page) {
        QStringList keys;
        if (!offeredByPage.value(page))
            return keys;
        for (const QVariant &value : rowsByPage.value(page)) {
            const QVariantMap row = value.toMap();
            const QString kind = row.value("kind").toString();
            if (!row.value("key").toString().isEmpty() && kind != "readonly"
                    && (!row.contains("available") || row.value("available").toBool()))
                keys.append(row.value("key").toString());
        }
        return keys;
    };
    const auto sections = [&](const QString &page) {
        QStringList labels;
        for (const QVariant &value : rowsByPage.value(page))
            if (value.toMap().value("kind").toString() == "section")
                labels.append(value.toMap().value("label").toString());
        return labels;
    };
    const QStringList presentation{"presentationMode", "presentationTrigger", "collapseMechanism",
        "collapseAxis", "revealHandle", "openDelay", "closeDelay"};
    const QStringList rotation{"panelRotationMode", "panelRotationSpeed", "panelRotationTrigger",
        "panelMotionTarget", "scrollSensitivity"};

    // No Alignment (nor any other edge-panel placement) on General.
    for (const QString &key : {QStringLiteral("alignment"), QStringLiteral("edge")})
        QVERIFY2(!controls("panels-general").contains(key), qPrintable(key));
    QVERIFY(controls("panels-general").contains("x") && controls("panels-general").contains("y"));
    // No Width or Height that does nothing. A tab with nothing
    // to change is not shown: a radius-driven circle's size is its
    // Radius on the Layout page, which carries no notes.
    QVERIFY(!offeredByPage.value("panels-size"));
    QVERIFY(controls("panels-layout").contains("layoutRadius"));
    for (const QString &page : rowsByPage.keys())
        for (const QVariant &value : rowsByPage.value(page))
            QVERIFY2(value.toMap().value("kind").toString() != "notice"
                         || value.toMap().value("warning").toBool(),
                     qPrintable(page + ": " + value.toMap().value("text").toString()));
    // Appearance has no Shape.
    QVERIFY(!controls("panels-appearance").contains("shape"));
    // Behavior has no Dynamic and no opening or closing.
    QVERIFY(!controls("panels-behavior").contains("dynamic"));
    QVERIFY(!controls("panels-behavior").contains("visibilityMode"));
    for (const QString &page : rowsByPage.keys())
        for (const QString &key : presentation)
            QVERIFY2(!controls(page).contains(key), qPrintable(page + ": " + key));
    QVERIFY2(!sections("panels-animations").contains("Opening and closing"),
             "Animations offers an opening and closing section on a free panel");
    // Rotation and travel only on Animations. The panel turns
    // as a whole, so its item travel speed is not shown.
    for (const QString &key : rotation) {
        QVERIFY2(!controls("panels-layout").contains(key), qPrintable(key));
        QVERIFY2(controls("panels-animations").contains(key), qPrintable(key));
    }
    for (const QString &page : rowsByPage.keys())
        QVERIFY2(!controls(page).contains("panelTravelSpeed"), qPrintable(page));
    // No Indicators on a free panel.
    QVERIFY(!offeredByPage.value("icons-indicators"));
    for (const QString &page : rowsByPage.keys())
        QVERIFY2(!controls(page).contains("showIndicators"), qPrintable(page));
    // Every notification item says in a sentence what it does.
    for (const QVariant &value : rowsByPage.value("icons-notifications")) {
        const QVariantMap row = value.toMap();
        if (!row.value("key").toString().isEmpty())
            QVERIFY2(row.value("description").toString().endsWith('.'),
                     qPrintable(row.value("key").toString()));
    }
    // One icon style selector, on Icons > Appearance.
    QVERIFY(!(offeredByPage.value("icons-fifth-tab")
              && tabLabelByPage.value("icons-fifth-tab") == QStringLiteral("Icon Styles")));
    QStringList styleSelectors;
    for (const QString &page : rowsByPage.keys())
        if (controls(page).contains("iconStyle"))
            styleSelectors.append(page);
    QCOMPARE(styleSelectors, QStringList{QStringLiteral("icons-appearance")});
    // No setting is offered on two pages.
    QHash<QString, QString> owner;
    for (const QString &page : rowsByPage.keys())
        for (const QString &key : controls(page)) {
            // Shape stands beside Style; the custom tile
            // Shape on its original page. No other duplicate is permitted.
            const bool sharedShape = key == QStringLiteral("iconShape")
                && QSet<QString>{owner.value(key), page}
                    == QSet<QString>{QStringLiteral("icons-appearance"), QStringLiteral("icon-tiles")};
            QVERIFY2(sharedShape || !owner.contains(key) || owner.value(key) == page,
                     qPrintable(key + " on " + owner.value(key) + " and " + page));
            owner.insert(key, page);
        }
}

void PanelWindowCapabilityTest::studioTruthMatrixHarnessIsTheApplet()
{
    // The truth matrix draws a panel through tests/TruthMatrixPanel.qml. Each
    // line of it marked "// applet" is the applet's own, and both build their
    // scene definition with SceneDefinition.js.
    const QString harness = sourceText(QStringLiteral("tests/TruthMatrixPanel.qml"));
    const QString applet = sourceText(QStringLiteral("plasma-dock-widget/contents/ui/main.qml"));
    QVERIFY(!harness.isEmpty() && !applet.isEmpty());
    QSet<QString> appletLines;
    for (const QString &line : applet.split(QLatin1Char('\n')))
        appletLines.insert(line.trimmed());
    int mirrored = 0;
    for (const QString &line : harness.split(QLatin1Char('\n'))) {
        const qsizetype tag = line.indexOf(QStringLiteral("// applet"));
        if (tag < 0)
            continue;
        const QString code = line.left(tag).trimmed();
        QVERIFY2(appletLines.contains(code), qPrintable(QStringLiteral("main.qml no longer has: ") + code));
        ++mirrored;
    }
    QVERIFY(mirrored > 60);
    for (const QString &source : {harness, applet})
        QVERIFY(source.contains(QStringLiteral("SceneDefinition.js\" as SceneDefinition")));
    QVERIFY(applet.contains(QStringLiteral("return SceneDefinition.build(configuration, {")));
}

void PanelWindowCapabilityTest::dockWindowsAndBarPopupsFollowTheirRules()
{
    // Which window draws a dock's stands and holograms, and where a free
    // panel's widget goes, are decided in DockWindowPolicy.js
    // (tst_DockWindowPolicy.qml); the dock widget must ask it, with the
    // panel's Visible. Only a Plasma panel draws its dock in Arch Dock's
    // window over the panel: in a bar that window lay over the bar's widgets
    // and took their clicks, and over a switched-off panel it kept the panel
    // on the screen. A bar's launcher icons are drawn once per widget, not
    // anew each time the bar sends its list of widgets (on every hover).
    const QString applet = sourceText(QStringLiteral("plasma-dock-widget/contents/ui/main.qml")).simplified();
    QVERIFY(!applet.isEmpty());
    for (const QString &code : {
             QStringLiteral("import \"DockWindowPolicy.js\" as DockWindowPolicy"),
             // Plasma editing the panel (its edit mode or the panel's own
             // settings) is the edit guard the backend is told, which leaves
             // the panel to Plasma meanwhile, and lets the panel's drops go.
             QStringLiteral("readonly property bool plasmaEditing: DockWindowPolicy.plasmaEditing(plasmaEditMode, "
                            "plasmaPanel !== null && plasmaPanel.userConfiguring === true)"),
             QStringLiteral("editMode: root.plasmaEditing revealZoneActive: root.revealZoneActive"),
             QStringLiteral("holdsPlasmaPanelDrops: DockWindowPolicy.holdsPanelDropsOff(plasmaPanel !== null, "
                            "plasmaEditing)"),
             // An edge panel's or bar's names stand beside it on the desktop.
             QStringLiteral("nameBesidePanel: !root.freeSurface"),
             // Icons on a decoration stand bare, on free panels too.
             QStringLiteral("panelDecorated: parent.scenePanelDecorated === true"),
             QStringLiteral("panelDecorated: root.barScene !== null && root.barScene.decorationDrawn"),
             // What hangs past an edge panel or bar is the dock's while it is open.
             QStringLiteral("containmentMask: root.freeSurface ? null : shownPastArea"),
             QStringLiteral("return DockWindowPolicy.pointOnDock(point, dockContent.width, dockContent.height, "
                            "overflowHost.shownRects, panelScene.collapseProgress <= 0)"),
             QStringLiteral("readonly property bool dockReachesPastPanel: DockWindowPolicy.overlayWanted( "
                            "plasmaPanel !== null, reachesPastPanel, configuration.visibilityMode, "
                            "configuration.visible)"),
             QStringLiteral("readonly property real barReach: DockWindowPolicy.barReachWanted(drawsBarSurface, "
                            "reachesPastPanel)"),
             QStringLiteral("readonly property bool reachesPastPanel: standsOrHolograms || growthReachesPast "
                            "|| panelGlowsPast"),
             // A Plasma panel is drawn for the edge Plasma holds it at, its
             // stands and decorations facing away from it as its row runs
             // along it, and the window over it lies along that edge: a
             // panel moved in Plasma's own edit mode is drawn where it is.
             QStringLiteral("readonly property string drawnEdge: plasmaPanel !== null && plasmaEdge !== \"\" "
                            "? plasmaEdge : String(configuration.edge || \"bottom\")"),
             QStringLiteral("vertical: vertical, screenEdge: drawnEdge,"),
             QStringLiteral("pedestalOnPath: false screenEdge: root.drawnEdge"),
             QStringLiteral("edge: root.drawnEdge placeholder: representation alongShift: root.nativeAlongShift"),
             // Its folders and window lists open, and its reveal strip lies,
             // for that edge too.
             QStringLiteral("panelEdge: root.freeSurface ? \"free\" : root.drawnEdge "
                            "outwardNormal: representation.folderAnchorData"),
             QStringLiteral("panelEdge: root.freeSurface ? \"free\" : root.drawnEdge "
                            "outwardNormal: representation.previewAnchorData"),
             QStringLiteral("readonly property string edge: root.freeSurface ? \"bottom\" : root.drawnEdge"),
             QStringLiteral("readonly property bool panelGlowsPast: pastPanelAllowed && activeDockRepresentation !== null "
                            "&& activeDockRepresentation.glowsPast === true"),
             QStringLiteral("readonly property bool glowsPast: panelScene.panelGlows"),
             // A bar standing off the screen's edge has its window reach as
             // far as its glow shines there.
             QStringLiteral("readonly property real barEdgeReach: barReach > 0 "
                            "? Math.ceil(activeDockRepresentation.glowPastEdgeSide || 0) : 0"),
             QStringLiteral("readonly property real glowPastEdgeSide: DockWindowPolicy.glowPastEdgeSide( "
                            "root.drawnEdge, panelScene.edgeGlowBounds, panelScene.x, panelScene.y, width, height)"),
             QStringLiteral("roomPastPanel: root.freeSurface || (root.drawsBarSurface ? root.reachesPastPanel "
                            ": overflowHost.hosting)"),
             QStringLiteral("readonly property bool settingsAnswered: configuration.builtInDefaults !== true"),
             QStringLiteral("readonly property bool pastPanelAllowed: settingsAnswered && !freeSurface "
                            "&& (drawsBarSurface || (plasmaPanel !== null && effectiveRendererTier !== \"baked2.5d\" "
                            "&& plasmaEdge === String(configuration.edge || \"bottom\")))"),
             QStringLiteral("readonly property bool growthReachesPast: pastPanelAllowed "
                            "&& DockWindowPolicy.iconReachPast(gateThickness, Math.max(baseCellSize, 2 * tileReach),"),
             QStringLiteral("widest = Math.max(widest, Number(entry.restReach) || 0)"),
             QStringLiteral("* MotionChannels.maximumTurnReach(activeAnimationProfiles, "),
             QStringLiteral("x: overflowHost.hosting ? overflowHost.layerPlace.x : 0"),
             QStringLiteral("y: overflowHost.hosting ? overflowHost.layerPlace.y : 0"),
             QStringLiteral("objectName: \"dock-plasma-menu-area\""),
             QStringLiteral("enabled: overflowHost.hosting && !root.plasmaEditMode acceptedButtons: Qt.RightButton"),
             QStringLiteral("widgetMenu.openedAt = Qt.point(at.x, at.y)"),
             QStringLiteral("widgetMenu.x = mouse.x widgetMenu.y = mouse.y widgetMenu.open()"),
             QStringLiteral("text: moveIntoBarAction.text icon.name: \"transform-move\" "
                            "visible: moveIntoBarAction.visible onTriggered: moveIntoBarAction.trigger()"),
             QStringLiteral("containment.openContextMenu(widgetMenu.openedAt)"),
             QStringLiteral("Binding on gateThickness { when: !root.plasmaEditMode value: root.edgeThickness"),
             QStringLiteral("readonly property bool growthKeptInPanel: !freeSurface "
                            "&& (plasmaPanel !== null ? !dockReachesPastPanel : drawsBarSurface && !reachesPastPanel)"),
             QStringLiteral("growthRoom: root.growthKeptInPanel "
                            "? Math.max(1, root.panelCrossSize / 2 - root.rowShiftAcross) : 0"),
             // A decoration rising past its band, or a skin round icons too
             // large for it, asks Arch Dock for a thicker panel, the band as
             // wide as the thickness set holds it, and the row stands where
             // its scene says.
             QStringLiteral("thick: DockWindowPolicy.thicknessAsked(settingsAnswered, "
                            "activeDockRepresentation.scene.thicknessWanted, plasmaMargin), "
                            "wearing: String(configuration.wornLook || \"\")"),
             QStringLiteral("setThickness: root.freeSurface || root.drawsBarSurface ? 0 : root.setCrossSize"),
             QStringLiteral("panelThickness: root.freeSurface ? 0 : root.bandCrossSize"),
             QStringLiteral(": Number(decorationAlongRoom.offsetX || 0) + rowShift.x + "),
             QStringLiteral(": Number(decorationAlongRoom.offsetY || 0) + rowShift.y + "),
             QStringLiteral("motionKeptInPanel: root.growthKeptInPanel"),
             QStringLiteral("clipsAlong: !root.standsOrHolograms && !root.panelGlowsPast"),
             QStringLiteral("readonly property rect panelWindowRect: Window.window "
                            "? Qt.rect(-Kirigami.ScenePosition.x, -Kirigami.ScenePosition.y, "
                            "Window.window.width, Window.window.height) : Qt.rect(0, 0, 0, 0)"),
             QStringLiteral("hostWindowRect: !root.freeSurface && representation.panelWindowRect.width > 0 "
                            "? Qt.rect(representation.panelWindowRect.x - x, representation.panelWindowRect.y - y, "
                            "representation.panelWindowRect.width, representation.panelWindowRect.height) "
                            ": Qt.rect(0, 0, 0, 0)"),
             QStringLiteral("parent: overflowHost.hosting ? overflowHost.dockLayer : representation"),
             QStringLiteral("const target = DockWindowPolicy.freeTarget(command.requested, "
                            "container.layout.mapToItem(null, 0, 0), command.requested.space);"),
             QStringLiteral("container.x += target.x - position.x;"),
             QStringLiteral("container.y += target.y - position.y;"),
             // A Plasma panel set to a length asks for its whole look at
             // full size (DockWindowPolicy.edgeLengthAsked), so Plasma grows
             // it with its icons; it keeps that request while Arch Dock's
             // service is away, and tells Arch Dock what it asks and how
             // long it is, so the panel gets the room along its edge.
             QStringLiteral("readonly property string plasmaLengthChoice: DockWindowPolicy.plasmaLengthChoice("
                            "plasmaPanel !== null, configuration.dynamic, configuration.lengthMode)"),
             QStringLiteral("readonly property real naturalAlong: (root.vertical ? implicitHeight : implicitWidth) "
                            "+ panelScene.edgeLengthShort"),
             QStringLiteral("Binding on keptNaturalAlong { when: root.ownsEntries || root.entriesAnswered "
                            "value: representation.naturalAlong restoreMode: Binding.RestoreNone }"),
             QStringLiteral("entriesAnswered = false; if (!ownsEntries) entries = [];"),
             QStringLiteral("readonly property real lengthAsked: DockWindowPolicy.edgeLengthAsked("
                            "root.plasmaLengthChoice, root.vertical ? implicitHeight : implicitWidth, "
                            "keptNaturalAlong, root.vertical ? Screen.height : Screen.width)"),
             QStringLiteral("Layout.preferredWidth: root.vertical ? (root.fillsPlasmaPanel ? implicitWidth : -1) "
                            ": lengthAsked"),
             QStringLiteral("Layout.preferredHeight: root.vertical ? lengthAsked "
                            ": (root.fillsPlasmaPanel ? implicitHeight : -1)"),
             QStringLiteral("natural: Math.max(0, Number(activeDockRepresentation.lengthAsked) || 0), "
                            "slot: vertical ? activeDockRepresentation.height : activeDockRepresentation.width"),
             // The panel can hold the dock shorter than it asks, and a row
             // too long for the whole edge is then drawn to fit, also where
             // the panel fits its content.
             QStringLiteral("Layout.minimumWidth: root.plasmaLengthChoice !== \"\" && !root.vertical "
                            "? Math.min(implicitWidth, height) : implicitWidth"),
             QStringLiteral("Layout.minimumHeight: root.plasmaLengthChoice !== \"\" && root.vertical "
                            "? Math.min(implicitHeight, width) : implicitHeight"),
             // For the moment a panel takes to grow, the row keeps its size.
             QStringLiteral("panelLength: !representation.growsNow "
                            "&& (root.fillsPlasmaPanel || representation.heldShort) ? settledLength : 0"),
             // A row drawn to fit an edge panel's length draws its icons as
             // much smaller as their places (PanelScene's sceneRowFit), and
             // keeps the room for a hop as much smaller as the icon.
             QStringLiteral("baseSize: Number(parent.sceneGeometry.iconSize "
                            "|| root.baseCellSize * (Number(parent.sceneRowFit) || 1))"),
             QStringLiteral("growthHop: root.motionHeadroom * (Number(parent.sceneRowFit) || 1)"),
             QStringLiteral("model: root.barWidgetIcons.length")})
        QVERIFY2(applet.contains(code), qPrintable(QStringLiteral("main.qml no longer has: ") + code));
    // Each segment of a Plasma-held edge panel takes its room from that
    // window (tst_PanelScene).
    QVERIFY(sourceText(QStringLiteral("qml/ArchDock/Rendering/PanelScene.qml")).simplified()
                .contains(QStringLiteral("acrossRoom: root.segmentAcrossRoom")));
    // Arch Dock asks for a free panel's place on the screen, where Plasma
    // reports it, and waits for a move to land (FreeGeometrySettleTest).
    const QString presets = sourceText(QStringLiteral("src/panel/PanelWindowPresets.cpp")).simplified();
    QVERIFY(presets.contains(
        QStringLiteral("command.insert(QStringLiteral(\"space\"), QStringLiteral(\"screen\"));")));
    QVERIFY(presets.contains(QStringLiteral("if (ArchDock::freeGeometrySettled(stableSamples, movesPlace, "
                                            "observed && samePlace(*observed, geometry), sinceCommand.elapsed()))")));
    // While a bar's window reaches past the bar, its widgets' popups open
    // against the bar itself: Plasma would place them past all the window
    // takes the pointer in, beyond what hangs past the bar.
    const QString compact = sourceText(QStringLiteral("plasma-bar-shell/contents/applet/CompactApplet.qml")).simplified();
    for (const QString &code : {
             QStringLiteral("floating: root.barReachesPast || Plasmoid.location == PlasmaCore.Types.Floating"),
             QStringLiteral("visualParent: root.barReachesPast ? barAnchor : root.compactRepresentation")})
        QVERIFY2(compact.contains(code), qPrintable(QStringLiteral("CompactApplet.qml no longer has: ") + code));
    // The line where a popup meets its bar is placed by the popup's padding,
    // as in Plasma's own popup container (there are no such margins: the
    // line was never drawn), with a pixel of room beside the content.
    for (const QString &code : {
             QStringLiteral("topMargin: -dialog.topPadding"), QStringLiteral("leftMargin: -dialog.leftPadding"),
             QStringLiteral("rightMargin: -dialog.rightPadding"), QStringLiteral("bottomMargin: -dialog.bottomPadding"),
             QStringLiteral("target: appletParent extraHeight: 1 extraWidth: 0"),
             QStringLiteral("target: appletParent extraHeight: 0 extraWidth: 1")})
        QVERIFY2(compact.contains(code), qPrintable(QStringLiteral("CompactApplet.qml no longer has: ") + code));
    QVERIFY(!compact.contains(QStringLiteral("dialog.topMargin")));
    // A closed popup takes no input, as in Plasma's own popup container.
    QVERIFY(compact.contains(QStringLiteral("enabled: dialog.visible")));

    // The dock reads Visible as saved: a Panel Studio draft that switches the
    // panel off leaves the dock where it is drawn until Apply saves it.
    {
        QQmlApplicationEngine engine;
        PanelWindow backend(engine);
        auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
            ->contextProperty("panelRegistry").value<QObject *>());
        QVERIFY(registry);
        const auto revision = [&] { return registry->panelDefinition("bottom")->settingsRevision; };
        QVERIFY(backend.applyPanelSettingsTransaction("bottom", revision(), {{"visible", true}})
                    .value("success").toBool());
        QCOMPARE(backend.panelRendererConfiguration("bottom").value("visible").toBool(), true);
        QVERIFY(backend.previewPanelSettingsEditorDraft("bottom", revision(), {{"visible", false}}, {}, "studio")
                    .value("success").toBool());
        QCOMPARE(backend.panelRendererConfiguration("bottom").value("visible").toBool(), true);
        backend.clearPanelSettingsPreview();
        QVERIFY(backend.applyPanelSettingsTransaction("bottom", revision(), {{"visible", false}})
                    .value("success").toBool());
        QCOMPARE(backend.panelRendererConfiguration("bottom").value("visible").toBool(), false);
    }
}

void PanelWindowCapabilityTest::studioTruthMatrix_data()
{
    QTest::addColumn<QVariantMap>("combination");
    for (const QVariant &value : truthMatrixFixture().value(QStringLiteral("combinations")).toList()) {
        const QVariantMap combination = value.toMap();
        QTest::newRow(qPrintable(combination.value(QStringLiteral("id")).toString())) << combination;
    }
}

void PanelWindowCapabilityTest::studioTruthMatrix()
{
    QFETCH(QVariantMap, combination);
    const QVariantMap fixture = truthMatrixFixture();
    QVERIFY(!fixture.isEmpty());
    const QVariantMap effects = fixture.value(QStringLiteral("effects")).toMap();
    const bool free = combination.value(QStringLiteral("host")).toString() == QStringLiteral("free");
    const QString layout = combination.value(QStringLiteral("layout")).toString();
    const bool vertical = !free && QStringList{QStringLiteral("left"), QStringLiteral("right")}
        .contains(combination.value(QStringLiteral("edge")).toString());

    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + QStringLiteral("/qml-imports"));
    PanelWindow window(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty(QStringLiteral("panelRegistry")).value<QObject *>());
    QVERIFY(registry);
    const QString panel = free ? registry->addFreePanel() : QStringLiteral("bottom");
    QVariantMap base = fixture.value(QStringLiteral("base")).toMap()
        .value(free ? QStringLiteral("free") : QStringLiteral("edge")).toMap();
    base.insert(combination.value(QStringLiteral("base")).toMap());
    if (free)
        base.insert(QStringLiteral("layout"), layout);
    else
        base.insert(QStringLiteral("edge"), combination.value(QStringLiteral("edge")));
    // A side panel as moving the bottom panel there leaves it: as thick as
    // that is, and as long as that is wide (src/model/PanelEdgeSize.h).
    if (vertical) {
        const auto bottom = registry->panelDefinition(panel);
        QVERIFY(bottom);
        base.insert(QStringLiteral("width"), bottom->placement.height);
        base.insert(QStringLiteral("height"), bottom->placement.width);
    }
    const QString theme = combination.value(QStringLiteral("theme")).toString();
    base.insert(QStringLiteral("rendererTier"), combination.value(QStringLiteral("tier")));
    base.insert(QStringLiteral("panelThemeId"), theme);
    base.insert(QStringLiteral("completeThemeId"), theme);
    QVERIFY2(registry->updatePanelChecked(panel, base), "the base state was refused");
    const QString tier = window.resolvePanelCapabilities(panel).value(QStringLiteral("renderer")).toMap()
        .value(QStringLiteral("effectiveTier")).toString();
    QVERIFY2(!tier.isEmpty(), "the panel resolves to no renderer");

    // What the backend offers, and what Studio shows on its pages.
    const QVariantMap snapshot = window.panelSettingsEditorSnapshot(panel, QStringLiteral("studio"));
    QVERIFY(snapshot.value(QStringLiteral("success")).toBool());
    QHash<QString, QVariantMap> offered;
    for (const QString &scope : {QStringLiteral("panelFields"), QStringLiteral("globalFields")})
        for (const QVariant &value : snapshot.value(scope).toList())
            offered.insert(value.toMap().value(QStringLiteral("key")).toString(), value.toMap());

    QQmlComponent studioComponent(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(studioComponent.isReady(), qPrintable(studioComponent.errorString()));
    std::unique_ptr<QObject> studio(studioComponent.createWithInitialProperties({
        {QStringLiteral("selectedPanelId"), panel}, {QStringLiteral("mainTabIndex"), 0},
        {QStringLiteral("subTabIndex"), 0}}));
    QVERIFY(studio);
    // Studio is read as a person sees it: shown, with its own preview drawn.
    // Its 3D settings appear once that preview draws the panel in 3D.
    auto *studioWindow = qobject_cast<QQuickWindow *>(studio.get());
    QVERIFY(studioWindow);
    studioWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(studioWindow));
    if (tier == QStringLiteral("true3d") && studio->property("scene3DControlsAvailable").toBool())
        QTRY_VERIFY2_WITH_TIMEOUT(studio->property("scene3DQualityVisible").toBool(),
                                  "Studio's preview never drew the 3D panel", 10000);
    QHash<QString, QString> pageOf;
    QStringList failures;
    const auto pageKeys = [&](int section, int subtab) {
        QStringList keys;
        QVariant isOffered;
        QMetaObject::invokeMethod(studio.get(), "subtabAvailable", Q_RETURN_ARG(QVariant, isOffered),
                                  Q_ARG(QVariant, section), Q_ARG(QVariant, subtab));
        if (!isOffered.toBool())
            return keys;
        studio->setProperty("mainTabIndex", section);
        studio->setProperty("subTabIndex", subtab);
        QVariant rows;
        QMetaObject::invokeMethod(studio.get(), "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant &value : rows.toList()) {
            const QVariantMap row = value.toMap();
            const QString key = row.value(QStringLiteral("key")).toString();
            if (!key.isEmpty() && row.value(QStringLiteral("kind")).toString() != QStringLiteral("readonly")
                    && (!row.contains(QStringLiteral("available")) || row.value(QStringLiteral("available")).toBool()))
                keys.append(key);
        }
        return keys;
    };
    // Panels, Icons and Icon Tiles; Pedestals for the page checks only (its
    // settings have no frame probes here).
    QHash<QString, QString> standPageOf;
    for (int section = 1; section <= 4; ++section) {
        const int subtabs = section >= 3 ? 1 : (section == 1 ? 11 : 6);
        for (int subtab = 0; subtab < subtabs; ++subtab) {
            const QString page = QStringLiteral("%1:%2").arg(section).arg(subtab);
            for (const QString &key : pageKeys(section, subtab)) {
                // (c) No setting is shown on two pages; the shape under the
                // icons, once on Icons > Appearance as well, is on Icon Tiles
                // alone.
                const QString earlier = pageOf.value(key, standPageOf.value(key));
                if (!earlier.isEmpty() && earlier != page)
                    failures.append(QStringLiteral("%1 is on %2 and %3").arg(key, earlier, page));
                if (section == 4) standPageOf.insert(key, page);
                else pageOf.insert(key, page);
            }
        }
    }
    studioWindow->hide();
    QStringList shown = pageOf.keys();
    shown.removeAll(QStringLiteral("rendererTier")); // the 3D page's own switch, checked below
    std::sort(shown.begin(), shown.end());
    for (const QString &key : std::as_const(shown)) {
        if (!offered.contains(key))
            failures.append(key + QStringLiteral(" is shown but the backend refuses it"));
        // A setting that draws nothing in the panel's present state is kept
        // by the backend and never shown.
        else if (offered.value(key).value(QStringLiteral("inactive")).toBool())
            failures.append(key + QStringLiteral(" is shown although it draws nothing here"));
    }
    // (c) Each setting named under homes is on its page.
    const QVariantMap homes = fixture.value(QStringLiteral("homes")).toMap();
    for (auto it = homes.cbegin(); it != homes.cend(); ++it) {
        const QString page = pageOf.value(it.key(), standPageOf.value(it.key()));
        if (it.key() != QStringLiteral("why") && !page.isEmpty() && page != it.value().toString())
            failures.append(QStringLiteral("%1 is on %2, not on %3").arg(it.key(), page, it.value().toString()));
    }
    // (b) Nothing forbidden for this host, layout or renderer is offered.
    const QVariantMap forbidden = fixture.value(QStringLiteral("forbidden")).toMap();
    QStringList refused = forbidden.value(QStringLiteral("everywhere")).toMap().value(QStringLiteral("fields")).toStringList();
    refused += forbidden.value(free ? QStringLiteral("free") : QStringLiteral("edge")).toMap()
        .value(QStringLiteral("fields")).toStringList();
    refused += forbidden.value(QStringLiteral("layouts")).toMap().value(layout).toStringList();
    refused += forbidden.value(QStringLiteral("tiers")).toMap().value(tier).toStringList();
    for (const QString &key : std::as_const(refused))
        if (offered.contains(key) || pageOf.contains(key))
            failures.append(key + QStringLiteral(" is offered although it is forbidden here"));

    // (a) Every shown field changes the drawn panel or its documented runtime
    // property.
    const QVariantMap baseConfiguration = window.panelRendererConfiguration(panel);
    TruthFrame frame(engine, free, vertical, baseConfiguration);
    QVERIFY2(frame.error().isEmpty(), qPrintable(frame.error()));
    const QImage baseFrame = frame.reference(baseConfiguration, -1);
    QVERIFY2(!baseFrame.isNull(), "the panel never came to rest");
    QImage baseHoverFrame;
    QHash<QString, QString> sources;
    QJsonArray evidence;
    if (pageOf.contains(QStringLiteral("rendererTier")))
        shown.prepend(QStringLiteral("rendererTier"));
    quint64 revision = snapshot.value(QStringLiteral("revision")).toULongLong();
    for (const QString &key : std::as_const(shown)) {
        const QVariantMap effect = key == QStringLiteral("rendererTier")
            ? QVariantMap{{QStringLiteral("probe"), QStringLiteral("frame")},
                {QStringLiteral("needsShaders"), QStringList{QStringLiteral("true3d")}}}
            : effects.value(key).toMap();
        const QString probe = effect.value(QStringLiteral("probe")).toString();
        if (probe.isEmpty()) {
            failures.append(key + QStringLiteral(" is shown with no documented effect"));
            continue;
        }
        // Each field is restored before the next, so the row's snapshot
        // holds every base value.
        const bool global = offered.value(key).value(QStringLiteral("scope")).toString() == QStringLiteral("global")
            || snapshot.value(QStringLiteral("globalValues")).toMap().contains(key);
        const QVariant original = key == QStringLiteral("rendererTier")
            ? QVariant(tier)
            : snapshot.value(global ? QStringLiteral("globalValues") : QStringLiteral("panelValues")).toMap().value(key);
        const QVariant value = key == QStringLiteral("rendererTier")
            ? (tier == QStringLiteral("true3d") || tier == QStringLiteral("baked2.5d")
                ? QVariant(QStringLiteral("procedural2d")) : QVariant(QStringLiteral("true3d")))
            : truthChangedValue(offered.value(key), original, effect);
        const auto observe = [&]() -> QVariant {
            if (probe == QStringLiteral("runtime")) {
                return effect.value(QStringLiteral("source")).toString() == QStringLiteral("dock")
                    ? window.dockConfiguration(panel).value(key)
                    : window.panelRendererConfiguration(panel).value(key);
            }
            if (probe == QStringLiteral("placement"))
                return window.nativePanelPlacementStatus(panel).value(QStringLiteral("savedIntent")).toMap().value(key);
            if (probe == QStringLiteral("visibility"))
                return window.nativePanelVisibilityStatus(panel).value(QStringLiteral("requestedMode"));
            if (probe == QStringLiteral("conceal"))
                return window.shouldConcealPanel(panel);
            return {};
        };
        const QVariant before = observe();
        const auto apply = [&](const QVariant &next) {
            QVariantMap changedValues{{key, next}};
            if (key == QStringLiteral("rendererTier")) {
                // Platform presentation is the action now shown even
                // when the consumer cannot draw true 3D. Legacy bases here
                // have no saved flat look; off clears their platform IDs.
                // Restore the complete base after testing that action.
                if (next == original)
                    changedValues = snapshot.value(QStringLiteral("panelValues")).toMap();
                else if (next.toString() == QStringLiteral("procedural2d")) {
                    changedValues.insert(QStringLiteral("panelThemeId"), QString{});
                    changedValues.insert(QStringLiteral("completeThemeId"), QString{});
                    changedValues.insert(QStringLiteral("previousFlatLook"), QVariantMap{});
                }
            }
            const QVariantMap result = window.applyPanelSettingsTransaction(panel, revision,
                global ? QVariantMap{} : changedValues,
                global ? QVariantMap{{key, next}} : QVariantMap{});
            if (result.value(QStringLiteral("success")).toBool())
                revision = result.value(QStringLiteral("revision")).toULongLong();
            return result;
        };
        const QVariantMap applied = apply(value);
        if (!applied.value(QStringLiteral("success")).toBool()) {
            failures.append(QStringLiteral("%1 = %2 could not be applied: %3 %4").arg(key,
                QString::fromUtf8(QJsonDocument(QJsonArray{QJsonValue::fromVariant(value)}).toJson(QJsonDocument::Compact)),
                applied.value(QStringLiteral("errorCode")).toString(), applied.value(QStringLiteral("errorMessage")).toString()));
            continue;
        }
        bool changed = false;
        bool deferred = false;
        QString detail;
        if (probe == QStringLiteral("frame") || probe == QStringLiteral("hoverFrame")) {
            const int hovered = probe == QStringLiteral("hoverFrame") ? 1 : -1;
            if (hovered >= 0 && baseHoverFrame.isNull())
                baseHoverFrame = frame.reference(baseConfiguration, hovered);
            const QImage after = frame.draw(window.panelRendererConfiguration(panel), hovered,
                                            hovered >= 0 ? baseHoverFrame : baseFrame);
            changed = !after.isNull() && after != (hovered >= 0 ? baseHoverFrame : baseFrame);
            const QString diagnostics = qEnvironmentVariable("ARCHDOCK_TRUTH_MATRIX_OUTPUT");
            if (!changed && !diagnostics.isEmpty()) {
                const QString stem = QDir(diagnostics).filePath(
                    combination.value(QStringLiteral("id")).toString() + QLatin1Char('-') + key);
                if (after.isNull()) {
                    frame.unsettled().first.save(stem + QStringLiteral("-unsettled-a.png"));
                    frame.unsettled().second.save(stem + QStringLiteral("-unsettled-b.png"));
                } else {
                    (hovered >= 0 ? baseHoverFrame : baseFrame).save(stem + QStringLiteral("-before.png"));
                    after.save(stem + QStringLiteral("-after.png"));
                }
            }
            detail = after.isNull() ? QStringLiteral("never came to rest")
                : QStringLiteral("%1x%2").arg(after.width()).arg(after.height());
            // A shader-drawn effect cannot appear under the software
            // renderer; studio-truth-matrix-smoke requires it with the real
            // graphics backend.
            if (!changed && !after.isNull() && frame.softwareRenderer()
                    && effect.value(QStringLiteral("needsShaders")).toStringList().contains(tier)) {
                deferred = true;
                detail += QStringLiteral(" drawn by a shader: proved by studio-truth-matrix-smoke");
            }
        } else {
            const QVariant after = observe();
            changed = !sameValue(before, after);
            detail = QString::fromUtf8(QJsonDocument(QJsonArray{QJsonValue::fromVariant(before),
                QJsonValue::fromVariant(after)}).toJson(QJsonDocument::Compact));
            for (const QVariant &consumer : effect.value(QStringLiteral("consumers")).toList()) {
                const QStringList pair = consumer.toStringList();
                if (!sources.contains(pair.value(0)))
                    sources.insert(pair.value(0), sourceText(pair.value(0)));
                if (!sources.value(pair.value(0)).contains(pair.value(1))) {
                    changed = false;
                    detail += QStringLiteral(" consumer missing in ") + pair.value(0);
                }
            }
        }
        if (!changed && !deferred)
            failures.append(QStringLiteral("%1 (%2) changes nothing: %3").arg(key, probe, detail));
        evidence.append(QJsonObject{{QStringLiteral("field"), key}, {QStringLiteral("page"), pageOf.value(key)},
            {QStringLiteral("probe"), probe}, {QStringLiteral("changed"), changed},
            {QStringLiteral("deferred"), deferred},
            {QStringLiteral("value"), QJsonValue::fromVariant(value)}, {QStringLiteral("detail"), detail},
            {QStringLiteral("proof"), effect.value(QStringLiteral("proof")).toString()}});
        // Back to the base state for the next field.
        const QVariantMap restored = apply(original);
        QVERIFY2(restored.value(QStringLiteral("success")).toBool(),
                 qPrintable(key + QStringLiteral(" could not be restored: ") + restored.value(QStringLiteral("errorCode")).toString()));
        // Back means the values Studio shows are the base ones again; a value
        // set back to its default may now be stored where it was absent.
        const QVariantMap restoredSnapshot = window.panelSettingsEditorSnapshot(panel, QStringLiteral("studio"));
        QVariantMap now = restoredSnapshot.value(QStringLiteral("panelValues")).toMap();
        now.insert(restoredSnapshot.value(QStringLiteral("globalValues")).toMap());
        QVariantMap then = snapshot.value(QStringLiteral("panelValues")).toMap();
        then.insert(snapshot.value(QStringLiteral("globalValues")).toMap());
        QStringList differing;
        for (const QString &name : QSet<QString>(now.keyBegin(), now.keyEnd()) + QSet<QString>(then.keyBegin(), then.keyEnd()))
            if (!sameValue(now.value(name), then.value(name)))
                differing.append(name + QLatin1Char('=') + QString::fromUtf8(QJsonDocument(QJsonArray{
                    QJsonValue::fromVariant(then.value(name)), QJsonValue::fromVariant(now.value(name))})
                    .toJson(QJsonDocument::Compact)));
        QVERIFY2(differing.isEmpty(), qPrintable(key + QStringLiteral(" did not restore the panel: ") + differing.join(QLatin1Char(' '))));
    }

    const QString output = qEnvironmentVariable("ARCHDOCK_TRUTH_MATRIX_OUTPUT");
    if (!output.isEmpty()) {
        QJsonArray absent;
        QStringList all = effects.keys();
        all.removeAll(QStringLiteral("about"));
        for (const QString &key : std::as_const(all))
            if (!pageOf.contains(key))
                absent.append(key);
        QDir().mkpath(output);
        QFile file(QDir(output).filePath(combination.value(QStringLiteral("id")).toString() + QStringLiteral(".json")));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(QJsonObject{{QStringLiteral("combination"), QJsonObject::fromVariantMap(combination)},
            {QStringLiteral("effectiveTier"), tier}, {QStringLiteral("shown"), evidence},
            {QStringLiteral("absent"), absent}, {QStringLiteral("failures"), QJsonArray::fromStringList(failures)}})
            .toJson());
        frame.draw(baseConfiguration, -1).save(QDir(output).filePath(combination.value(QStringLiteral("id")).toString() + QStringLiteral(".png")));
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("\n"))));
}

int main(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
    {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    }
    // cover-hiding-test brings a private bus of its own (dbus-run-session).
    if (qEnvironmentVariableIsEmpty("ARCHDOCK_PRIVATE_INTERACTION_TEST") &&
        !qEnvironmentVariableIsSet("ARCHDOCK_TEST_PRIVATE_BUS"))
    {
        qputenv(
            "DBUS_SESSION_BUS_ADDRESS",
            QByteArrayLiteral("unix:path=/nonexistent/archdock-phase-b-session-bus"));
    }
    // Every engine this run creates collects in one go, as Arch Dock's programs do.
    const ArchDock::QmlGarbageCollector::WholeCollections wholeCollections;
    QGuiApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ArchDockTests"));
    QCoreApplication::setApplicationName(QStringLiteral("PanelWindowCapabilityTest"));
    PanelWindowCapabilityTest test;
    return QTest::qExec(&test, argc, argv);
}

// A switched-off control looks switched off in every UI theme: its words in
// the theme's faint colour, while working controls keep theirs. Apply with
// nothing to apply; while an update holds the settings, the other sections.
void PanelWindowCapabilityTest::studioSwitchedOffControlsLookSwitchedOff()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    StandInUpdater standIn;
    standIn.state = QStringLiteral("up-to-date");
    standIn.attention = false;
    backend.setUpdatesForTesting(&standIn);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QObject *settings = engine.rootContext()->contextProperty("dockSettings").value<QObject *>();
    QVERIFY(registry && settings);
    const auto classic = qScopeGuard([settings] { settings->setProperty("studioTheme", QStringLiteral("classic")); });
    const QString panel = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    // A button's words are its content item's colour; a label's, its own.
    const auto words = [](QQuickItem *item) {
        QObject *content = item->property("contentItem").value<QObject *>();
        return (content ? content : static_cast<QObject *>(item))->property("color").value<QColor>();
    };
    const auto themeColor = [&](const char *key) {
        const QVariant theme = popup->property("studioTheme");
        QString value = theme.value<QJSValue>().property(QString::fromLatin1(key)).toString();
        if (value.isEmpty() || value == QLatin1String("undefined"))
            value = theme.toMap().value(QString::fromLatin1(key)).toString();
        return QColor(value);
    };
    QQuickItem *apply = visibleItem(window, "studio-apply");
    QQuickItem *cancel = visibleItem(window, "studio-cancel");
    QVERIFY(apply && cancel);
    for (const char *theme : {"classic", "teal-glass", "teal-hud", "amber-hud",
                              "alien-white", "alien-black", "alien-green"}) {
        QVERIFY(settings->setProperty("studioTheme", QString::fromLatin1(theme)));
        QTRY_COMPARE(words(cancel), themeColor("controlText"));
        QVERIFY(!apply->isEnabled());
        QCOMPARE(words(apply), themeColor("textMuted"));
    }
    QVERIFY(settings->setProperty("studioTheme", QStringLiteral("classic")));
    QTRY_COMPARE(words(cancel), themeColor("controlText"));

    // A change to apply: Apply works and looks it.
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "panelGlow"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.8)));
    QTRY_VERIFY(apply->isEnabled());
    QCOMPARE(words(apply), themeColor("controlText"));
    QVariant ignored;
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "discardStudioChanges", Q_RETURN_ARG(QVariant, ignored)));

    // While an update holds the settings, the other sections' names are
    // faint; Updates' is not.
    standIn.hold(true);
    QTRY_COMPARE(popup->property("mainTabIndex").toInt(), 7);
    QQuickItem *overview = visibleItem(window, "studio-section-name-0");
    QQuickItem *updates = visibleItem(window, "studio-section-name-7");
    QVERIFY(overview && updates);
    QCOMPARE(words(overview), themeColor("textMuted"));
    QCOMPARE(words(updates), themeColor("sidebarTextActive"));
    standIn.hold(false);
    QTRY_COMPARE(words(overview), themeColor("sidebarText"));
}

// Panel Studio's Updates section follows the updater: hidden and refused in
// a build without a release and a key; offered through a stand-in, with no
// setting rows, the unapplied-changes dialog before any look, and every other
// entry and Apply/OK disabled while the hold is held. A bar's hiding choice
// shows only while the bars can hide; otherwise one orange line stands there.
void PanelWindowCapabilityTest::studioUpdatesFollowTheUpdater()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    const QString panel = registry->addFreePanel();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto call = [](QObject *popup, const char *method, const QVariant &argument = {}) {
        QVariant value;
        if (argument.isValid())
            QMetaObject::invokeMethod(popup, method, Q_RETURN_ARG(QVariant, value), Q_ARG(QVariant, argument));
        else
            QMetaObject::invokeMethod(popup, method, Q_RETURN_ARG(QVariant, value));
        return value;
    };
    const auto rows = [](QObject *popup) {
        QVariant value;
        QMetaObject::invokeMethod(popup, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, value));
        QVariantList result;
        for (const QVariant &row : value.toList()) result.append(row.toMap());
        return result;
    };

    // This build has no release and no key: no Updates.
    {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
        QVERIFY(popup);
        QVERIFY(!call(popup.get(), "sectionOffered", 7).toBool());
        call(popup.get(), "setMainTab", 7);
        QVERIFY(popup->property("mainTabIndex").toInt() != 7);
    }

    StandInUpdater standIn;
    backend.setUpdatesForTesting(&standIn);
    std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", panel}}));
    QVERIFY(popup);
    auto *window = qobject_cast<QQuickWindow *>(popup.get());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(call(popup.get(), "sectionOffered", 7).toBool());
    call(popup.get(), "setMainTab", 7);
    QCOMPARE(popup->property("mainTabIndex").toInt(), 7);
    QVERIFY(rows(popup.get()).isEmpty());
    QTRY_VERIFY(visibleItem(window, "panel-studio-updates-page"));

    // Update Now with changes not applied: the dialog first, no look on GitHub.
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "panelGlow"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.8)));
    QVERIFY(popup->property("hasPendingChanges").toBool());
    call(popup.get(), "requestUpdate");
    QCOMPARE(popup->property("pendingSwitch").toString(), QStringLiteral("update"));
    QCOMPARE(standIn.updates, 0);
    QCOMPARE(standIn.looks, 0);
    call(popup.get(), "discardStudioChanges");
    popup->setProperty("pendingSwitch", QString());
    QVERIFY(!popup->property("hasPendingChanges").toBool());
    call(popup.get(), "requestUpdate");
    QCOMPARE(standIn.updates, 1);

    // Restart Arch Dock closes Studio too: the same dialog first.
    QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
        Q_ARG(QVariant, (QVariantMap{{"key", "panelGlow"}, {"scope", "panel"}})), Q_ARG(QVariant, 0.6)));
    call(popup.get(), "requestRestart");
    QCOMPARE(popup->property("pendingSwitch").toString(), QStringLiteral("restart"));
    QCOMPARE(standIn.restarts, 0);
    call(popup.get(), "discardStudioChanges");
    call(popup.get(), "continueSwitch", QStringLiteral("restart"));
    popup->setProperty("pendingSwitch", QString());
    QCOMPARE(standIn.restarts, 1);

    // While the hold is held: only Updates, with Apply disabled.
    call(popup.get(), "setMainTab", 1);
    QCOMPARE(popup->property("mainTabIndex").toInt(), 1);
    standIn.hold(true);
    QTRY_COMPARE(popup->property("mainTabIndex").toInt(), 7);
    QVERIFY(!call(popup.get(), "sectionOffered", 1).toBool());
    call(popup.get(), "setMainTab", 1);
    QCOMPARE(popup->property("mainTabIndex").toInt(), 7);
    auto *apply = popup->findChild<QQuickItem *>(QStringLiteral("studio-apply"));
    QVERIFY(apply);
    QVERIFY(!apply->isEnabled());
    // Every way to another page leads back to Updates, which stays shown.
    call(popup.get(), "openNewPanelPage", QStringLiteral("free"));
    QCOMPARE(popup->property("mainTabIndex").toInt(), 7);
    QCOMPARE(popup->property("newPanelEdge").toString(), QString());
    call(popup.get(), "editPanel", panel);
    QCOMPARE(popup->property("mainTabIndex").toInt(), 7);
    QTRY_VERIFY(visibleItem(window, "panel-studio-updates-page"));
    auto *form = popup->findChild<QQuickItem *>(QStringLiteral("studio-page-form"));
    QVERIFY(form);
    QVERIFY(!form->isEnabled());
    // A Studio opened while the hold is held starts on Updates.
    {
        std::unique_ptr<QObject> opened(component.createWithInitialProperties({{"selectedPanelId", panel}}));
        QVERIFY(opened);
        QCOMPARE(opened->property("mainTabIndex").toInt(), 7);
    }
    standIn.hold(false);
    QVERIFY(call(popup.get(), "sectionOffered", 1).toBool());

    // A bar's hiding choice and the bars' answer.
    const QString bar = backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher"));
    QVERIFY(!bar.isEmpty());
    std::unique_ptr<QObject> barStudio(component.createWithInitialProperties({{"selectedPanelId", bar},
        {"mainTabIndex", 1}, {"subTabIndex", 3}}));
    QVERIFY(barStudio);
    const auto hiding = [&]() {
        bool choice = false;
        bool line = false;
        for (const QVariant &row : rows(barStudio.get())) {
            const QVariantMap map = row.toMap();
            if (map.value("key").toString() == QLatin1String("visibilityMode"))
                choice = true;
            if (map.value("kind").toString() == QLatin1String("notice")
                && map.value("text").toString().contains(QLatin1String("bars cannot hide")))
                line = true;
        }
        return QStringLiteral("%1/%2").arg(choice ? "choice" : "no-choice", line ? "line" : "no-line");
    };
    QCOMPARE(hiding(), QStringLiteral("choice/no-line"));
    backend.setBarsCanHideForTesting(false);
    QTRY_COMPARE(hiding(), QStringLiteral("no-choice/line"));
    backend.setBarsCanHideForTesting(true);
    QTRY_COMPARE(hiding(), QStringLiteral("choice/no-line"));
}

// While an update holds the settings, every writing path refuses with
// "update-active", whoever calls it (Studio, a panel menu, a profile
// shortcut and D-Bus all reach these same slots); once the hold is released
// the same calls work again. Changes under way are counted.
void PanelWindowCapabilityTest::updateGuardHoldsEveryChange()
{
    using ArchDock::Updates::UpdateHold;
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    auto *profiles = qobject_cast<ArchDock::ProfileManager *>(engine.rootContext()
        ->contextProperty("profileManager").value<QObject *>());
    auto *previews = qobject_cast<ArchDock::PresetPreviewSession *>(engine.rootContext()
        ->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && profiles && previews);
    const QString panel = registry->addFreePanel();
    const auto revision = [&] { return registry->panelDefinition(panel)->settingsRevision; };
    const auto refused = [](const QVariantMap &answer) {
        return !answer.value("success").toBool() && answer.value("errorCode").toString() == QLatin1String("update-active");
    };

    // Top hidden, as showEdgePanelAsBar would turn it into a bar.
    registry->setPanelValue(QStringLiteral("top"), QStringLiteral("visible"), false);
    const QVariant topHost = registry->panelValue(QStringLiteral("top"), QStringLiteral("edgeHost"));
    QCOMPARE(topHost.toString(), QStringLiteral("plasma"));

    UpdateHold::take();
    const auto release = qScopeGuard([] { UpdateHold::release(); });
    QVERIFY(refused(backend.applyPanelSettingsTransaction(panel, revision(), {{"panelGlow", 0.4}})));
    QVERIFY(refused(backend.createFreePanel()));
    QVERIFY(refused(backend.removePanel(panel)));
    QVERIFY(backend.createBar(QStringLiteral("bottom"), QStringLiteral("launcher")).isEmpty());
    QVERIFY(!backend.setDockStringConfiguration(panel, QStringLiteral("layout"), QStringLiteral("arc")));
    QVERIFY(!backend.setDockBooleanConfiguration(panel, QStringLiteral("magnification"), false));
    QVERIFY(!backend.addPanelEntries(panel, {QStringLiteral("applications:org.kde.konsole.desktop")}));
    QVERIFY(!backend.setPanelVisible(panel, false));
    QVERIFY(refused(profiles->applyProfile(QStringLiteral("any"), 0)));
    QVERIFY(refused(profiles->saveProfile(QStringLiteral("any"), 0)));
    QVERIFY(refused(profiles->deleteProfile(QStringLiteral("any"), 0)));
    QVERIFY(refused(previews->beginPreview({{"kind", "scene3d"}, {"panelId", panel}})));
    QVERIFY(refused(previews->restoreBuiltInDefaults()));
    // Saved profiles, their panels and their shortcuts.
    QVERIFY(refused(profiles->createProfile(QStringLiteral("held"))));
    QVERIFY(refused(profiles->renameProfile(QStringLiteral("any"), 0, QStringLiteral("other"))));
    QVERIFY(refused(profiles->duplicateProfile(QStringLiteral("any"), 0, QStringLiteral("other"))));
    QVERIFY(refused(profiles->renameProfilePanel(QStringLiteral("any"), 0, panel, QStringLiteral("other"))));
    QVERIFY(refused(profiles->removeProfilePanel(QStringLiteral("any"), 0, panel)));
    QVERIFY(refused(profiles->setShortcutsEnabled(true)));
    QVERIFY(refused(profiles->setProfileShortcut(QStringLiteral("any"), QStringLiteral("Meta+F9"))));
    QVERIFY(refused(profiles->clearProfileShortcut(QStringLiteral("any"))));
    // A widget from Plasma's Add Widgets, and a hidden edge shown as a bar:
    // refused before anything is written.
    QVERIFY(refused(backend.adoptFreePanelApplet(1, 2)));
    QVERIFY(!backend.showEdgePanelAsBar(QStringLiteral("top")));
    QCOMPARE(registry->panelValue(QStringLiteral("top"), QStringLiteral("edgeHost")), topHost);
    QVERIFY(!registry->panelValue(QStringLiteral("top"), QStringLiteral("visible")).toBool());
    QCOMPARE(registry->panelIds().count(panel), 1);
    // The bus call that previews a Plasma widget adds it to the panel's list.
    // A viewer that does nothing stands first on PATH, so without the hold the
    // call would get as far as the write, and the real viewer never opens.
    QTemporaryDir viewerFolder;
    QVERIFY(viewerFolder.isValid());
    QFile viewer(viewerFolder.filePath(QStringLiteral("plasmoidviewer")));
    QVERIFY(viewer.open(QIODevice::WriteOnly));
    viewer.write("#!/bin/sh\nexit 0\n");
    viewer.close();
    QVERIFY(viewer.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", QFile::encodeName(viewerFolder.path()) + ':' + path);
    const auto restorePath = qScopeGuard([path] { qputenv("PATH", path); });
    QCOMPARE(QStandardPaths::findExecutable(QStringLiteral("plasmoidviewer")), viewer.fileName());
    const QVariant widgets = registry->panelValue(panel, QStringLiteral("kdeWidgets"));
    const auto beforePreview = revision();
    QVERIFY(!backend.openKdeWidgetPreview(panel, QStringLiteral("org.kde.plasma.digitalclock")));
    QCOMPARE(registry->panelValue(panel, QStringLiteral("kdeWidgets")), widgets);
    QCOMPARE(revision(), beforePreview);

    // Released: the same change goes through.
    UpdateHold::release();
    QVERIFY(backend.applyPanelSettingsTransaction(panel, revision(), {{"panelGlow", 0.4}}).value("success").toBool());

    // Changes under way are counted while they live.
    QCOMPARE(UpdateHold::changesUnderWay(), 0);
    {
        const ArchDock::Updates::ChangeUnderWay first;
        const ArchDock::Updates::ChangeUnderWay second;
        QCOMPARE(UpdateHold::changesUnderWay(), 2);
    }
    QCOMPARE(UpdateHold::changesUnderWay(), 0);
}

// /Control, /Profiles and /PresetAudition export every public slot and
// property. None of them starts, stops or restarts an update, or sets or
// lifts the update hold: the names that could are those from before the
// Update button, none of which reaches the updater.
void PanelWindowCapabilityTest::updateControlsStayOffTheBus()
{
    static const QRegularExpression risky(QStringLiteral("updat|restart|install|hold|quit|stop"),
                                          QRegularExpression::CaseInsensitiveOption);
    QStringList exported;
    for (const QMetaObject *object : {&PanelWindow::staticMetaObject, &ArchDock::ProfileManager::staticMetaObject,
                                      &ArchDock::PresetPreviewSession::staticMetaObject})
    {
        for (int index = QObject::staticMetaObject.methodCount(); index < object->methodCount(); ++index)
        {
            const QMetaMethod method = object->method(index);
            if (method.methodType() == QMetaMethod::Slot && method.access() == QMetaMethod::Public
                && risky.match(QString::fromLatin1(method.name())).hasMatch())
                exported.append(QStringLiteral("%1::%2()").arg(QLatin1String(object->className()), QLatin1String(method.name())));
        }
        for (int index = QObject::staticMetaObject.propertyCount(); index < object->propertyCount(); ++index)
        {
            const QMetaProperty property = object->property(index);
            if (property.isWritable() && risky.match(QString::fromLatin1(property.name())).hasMatch())
                exported.append(QStringLiteral("%1::%2").arg(QLatin1String(object->className()), QLatin1String(property.name())));
        }
    }
    // Arch Dock's Quit (before the password it stops an update, after it
    // refuses), and two drafts that are no update: a 3D scene's and a preview's.
    const QStringList known = {QStringLiteral("PanelWindow::quit()"), QStringLiteral("PanelWindow::updateSceneEditDraft()"),
                               QStringLiteral("ArchDock::PresetPreviewSession::updateDraft()")};
    QVERIFY2(exported == known, qPrintable(exported.join(QStringLiteral(", "))));

    // The updater itself is never put on the bus.
    QFile source(QFINDTESTDATA("../src/panel/PanelWindow.cpp"));
    QVERIFY(source.open(QIODevice::ReadOnly));
    for (const QString &line : QString::fromUtf8(source.readAll()).split(u'\n'))
        if (line.contains(QLatin1String("registerObject")))
            QVERIFY2(!line.contains(QLatin1String("m_updates")) && !line.contains(QLatin1String("Invokables"))
                         && !line.contains(QLatin1String("ExportAllContents")),
                     qPrintable(line));
}

// While an update installs, quit() refuses (L32) with a notice, and the stop
// record that `arch-dock --quit` writes before it asks is removed again.
void PanelWindowCapabilityTest::quitWaitsForTheUpdate()
{
    using ArchDock::Updates::ArchDockUpdates;
    // An own runtime folder: neither the stop record nor the marker touches the login's.
    QTemporaryDir runtime;
    QVERIFY(runtime.isValid());
    QVERIFY(QFile::setPermissions(runtime.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    const QByteArray loginRuntime = qgetenv("XDG_RUNTIME_DIR");
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtime.path()));
    const auto restoreRuntime = qScopeGuard([loginRuntime]
    {
        if (loginRuntime.isNull())
            qunsetenv("XDG_RUNTIME_DIR");
        else
            qputenv("XDG_RUNTIME_DIR", loginRuntime);
    });

    // The previous run's install still goes on: its marker, and its helper running.
    QFile marker(runtime.filePath(QStringLiteral("arch-dock-update.json")));
    QVERIFY(marker.open(QIODevice::WriteOnly));
    marker.write(QJsonDocument(QJsonObject{{"format", 1}, {"from", "0.1.1-55"}, {"to", "0.1.1-56"}, {"phase", "installing"},
                                           {"session", ArchDock::IntentionalStop::sessionIdentity()}}).toJson());
    marker.close();
    struct InstalledArchDock final : ArchDock::Updates::CommandRunner
    {
        Result run(const QString &program, const QStringList &arguments, const QByteArray &) override
        {
            Result result;
            if (program.endsWith(QLatin1String("/pacman")) && arguments == QStringList{"-Q", "arch-dock"})
            {
                result.started = true;
                result.exitCode = 0;
                result.output = "arch-dock 0.1.1-55\n";
            }
            return result;
        }
    } runner;
    ArchDockUpdates::Environment environment;
    environment.runner = &runner;
    environment.runtimeFolder = runtime.path();
    environment.cacheFolder = runtime.filePath(QStringLiteral("cache"));
    environment.stateFolder = runtime.filePath(QStringLiteral("state"));
    environment.toolFolder = runtime.filePath(QStringLiteral("tools"));
    environment.release = QStringLiteral("0.1.1-55");
    environment.offered = true;
    environment.processRuns = [](const QString &name, bool) { return name == QLatin1String("arch-dock-insta"); };
    QStringList notices;
    environment.notice = [&notices](const QString &event, const QString &title, const QString &text, const QString &)
    { notices.append(event + QStringLiteral(" | ") + title + QStringLiteral(" | ") + text); };
    ArchDockUpdates::setSystemForTesting(environment);
    const auto restoreUpdater = qScopeGuard([] { ArchDockUpdates::setSystemForTesting(std::nullopt); });

    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    QObject *updates = engine.rootContext()->contextProperty("archDockUpdates").value<QObject *>();
    QVERIFY(updates);
    QCOMPARE(updates->property("state").toString(), QStringLiteral("updating"));
    QCOMPARE(updates->property("step").toString(), QStringLiteral("installing"));

    QVERIFY(ArchDock::IntentionalStop::record(QStringLiteral("quit")));
    const QVariantMap answer = backend.quit();
    QVERIFY(!answer.value("success").toBool());
    QCOMPARE(answer.value("errorCode").toString(), QStringLiteral("update-installing"));
    QCOMPARE(answer.value("message").toString(), QStringLiteral("Arch Dock is installing its update. Quit again when it has finished."));
    QVERIFY(!QFile::exists(ArchDock::IntentionalStop::statePath()));
    QVERIFY(QFile::exists(marker.fileName()));
    // The menu's Quit has no window: a notice says why nothing happened.
    QCOMPARE(notices, QStringList{QStringLiteral("QuitRefused | Arch Dock did not quit | "
                                                 "Arch Dock is installing its update. Quit again when it has finished.")});
}

void PanelWindowCapabilityTest::quitDuringTheRestartSaysSo_data()
{
    QTest::addColumn<QString>("result");
    QTest::addColumn<QString>("state");
    QTest::addColumn<QString>("line");
    QTest::newRow("the restart") << QString() << QStringLiteral("restarting")
                                 << QStringLiteral("Arch Dock is restarting to finish its update. Quit again once it is back.");
    QTest::newRow("after Plasma's line") << QStringLiteral("plasma-not-back") << QStringLiteral("finish")
                                         << QStringLiteral("Arch Dock is still finishing its update. Quit again in half a minute.");
}

// The update's restart is under way (a start that finds the finisher still
// running): quit() refuses with the restart's own line, not "installing";
// once Plasma's line shows, with the line of the finisher's last step.
void PanelWindowCapabilityTest::quitDuringTheRestartSaysSo()
{
    using ArchDock::Updates::ArchDockUpdates;
    QFETCH(QString, result);
    QFETCH(QString, state);
    QFETCH(QString, line);
    QTemporaryDir runtime;
    QVERIFY(runtime.isValid());
    QVERIFY(QFile::setPermissions(runtime.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    const QByteArray loginRuntime = qgetenv("XDG_RUNTIME_DIR");
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtime.path()));
    const auto restoreRuntime = qScopeGuard([loginRuntime]
    {
        if (loginRuntime.isNull())
            qunsetenv("XDG_RUNTIME_DIR");
        else
            qputenv("XDG_RUNTIME_DIR", loginRuntime);
    });
    QFile marker(runtime.filePath(QStringLiteral("arch-dock-update.json")));
    QVERIFY(marker.open(QIODevice::WriteOnly));
    marker.write(QJsonDocument(QJsonObject{{"format", 1}, {"from", "0.1.1-55"}, {"to", "0.1.1-56"}, {"phase", "installed"},
                                           {"session", ArchDock::IntentionalStop::sessionIdentity()}}).toJson());
    marker.close();
    if (!result.isEmpty()) {
        QFile written(runtime.filePath(QStringLiteral("arch-dock-update-result.json")));
        QVERIFY(written.open(QIODevice::WriteOnly));
        written.write(QJsonDocument(QJsonObject{{"format", 1}, {"version", "0.1.1-56"}, {"status", result},
                                                {"at", "2026-11-28T20:00:00Z"}}).toJson());
        written.close();
    }
    struct InstalledArchDock final : ArchDock::Updates::CommandRunner
    {
        Result run(const QString &program, const QStringList &arguments, const QByteArray &) override
        {
            Result result;
            if (program.endsWith(QLatin1String("/pacman")) && arguments == QStringList{"-Q", "arch-dock"})
            {
                result.started = true;
                result.exitCode = 0;
                result.output = "arch-dock 0.1.1-56\n";
            }
            return result;
        }
    } runner;
    QStringList notices;
    ArchDockUpdates::Environment environment;
    environment.runner = &runner;
    environment.runtimeFolder = runtime.path();
    environment.cacheFolder = runtime.filePath(QStringLiteral("cache"));
    environment.stateFolder = runtime.filePath(QStringLiteral("state"));
    environment.toolFolder = runtime.filePath(QStringLiteral("tools"));
    environment.release = QStringLiteral("0.1.1-56");
    environment.offered = true;
    environment.processRuns = [](const QString &name, bool) { return name == QLatin1String("arch-dock-finis"); };
    environment.notice = [&notices](const QString &event, const QString &title, const QString &text, const QString &)
    { notices.append(event + QStringLiteral(" | ") + title + QStringLiteral(" | ") + text); };
    ArchDockUpdates::setSystemForTesting(environment);
    const auto restoreUpdater = qScopeGuard([] { ArchDockUpdates::setSystemForTesting(std::nullopt); });

    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    QObject *updates = engine.rootContext()->contextProperty("archDockUpdates").value<QObject *>();
    QVERIFY(updates);
    QCOMPARE(updates->property("state").toString(), state);
    if (!result.isEmpty()) {
        QCOMPARE(updates->property("lineCode").toString(), QStringLiteral("L27"));
        QVERIFY(!updates->property("canRestart").toBool());
    }
    QVERIFY(ArchDock::IntentionalStop::record(QStringLiteral("quit")));
    const QVariantMap answer = backend.quit();
    QVERIFY(!answer.value("success").toBool());
    QCOMPARE(answer.value("message").toString(), line);
    QVERIFY(!QFile::exists(ArchDock::IntentionalStop::statePath()));
    QCOMPARE(notices, QStringList{QStringLiteral("QuitRefused | Arch Dock did not quit | ") + line});
}

// Opening Panel Studio checks Restart needed, so its sidebar dot is right at
// once: here another account installed a newer Arch Dock after this one
// started.
void PanelWindowCapabilityTest::openingStudioChecksRestartNeeded()
{
    using ArchDock::Updates::ArchDockUpdates;
    QTemporaryDir runtime;
    QVERIFY(runtime.isValid());
    QVERIFY(QFile::setPermissions(runtime.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    const QByteArray loginRuntime = qgetenv("XDG_RUNTIME_DIR");
    qputenv("XDG_RUNTIME_DIR", QFile::encodeName(runtime.path()));
    const auto restoreRuntime = qScopeGuard([loginRuntime]
    {
        if (loginRuntime.isNull())
            qunsetenv("XDG_RUNTIME_DIR");
        else
            qputenv("XDG_RUNTIME_DIR", loginRuntime);
    });
    // pacman answers from the test; vercmp is the real one (it only compares).
    struct Installed final : ArchDock::Updates::CommandRunner
    {
        QString version = QStringLiteral("0.1.1-55");
        ArchDock::Updates::SystemCommandRunner real;
        Result run(const QString &program, const QStringList &arguments, const QByteArray &input) override
        {
            if (program.endsWith(QLatin1String("/pacman")) && arguments == QStringList{"-Q", "arch-dock"})
            {
                Result result;
                result.started = true;
                result.exitCode = 0;
                result.output = "arch-dock " + version.toUtf8() + '\n';
                return result;
            }
            if (program.endsWith(QLatin1String("/vercmp")))
                return real.run(QStringLiteral("/usr/bin/vercmp"), arguments, input);
            return {};
        }
    } runner;
    ArchDockUpdates::Environment environment;
    environment.runner = &runner;
    environment.runtimeFolder = runtime.path();
    environment.cacheFolder = runtime.filePath(QStringLiteral("cache"));
    environment.stateFolder = runtime.filePath(QStringLiteral("state"));
    environment.toolFolder = runtime.filePath(QStringLiteral("tools"));
    environment.release = QStringLiteral("0.1.1-55");
    environment.offered = true;
    environment.processRuns = [](const QString &, bool) { return false; };
    environment.notice = [](const QString &, const QString &, const QString &, const QString &) {};
    ArchDockUpdates::setSystemForTesting(environment);
    const auto restoreUpdater = qScopeGuard([] { ArchDockUpdates::setSystemForTesting(std::nullopt); });

    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    QObject *updates = engine.rootContext()->contextProperty("archDockUpdates").value<QObject *>();
    QVERIFY(updates);
    QCOMPARE(updates->property("state").toString(), QStringLiteral("not-looked"));
    QVERIFY(!updates->property("attention").toBool());
    runner.version = QStringLiteral("0.1.1-56");
    backend.showSettings();
    QTRY_COMPARE(updates->property("state").toString(), QStringLiteral("restart-needed"));
    QVERIFY(updates->property("attention").toBool());
}


// Where along its edge Arch Dock asks Plasma to put a panel Plasma holds (on
// this test's screen, 800 px wide), and the place it saves for it: at the
// start or end of its edge, its own offset past the usual place (8 px in
// from the corner here), but never so far that the panel no longer fits on
// the screen, and never past the corner; in the middle of its edge, the
// usual offset as before (Plasma stands it in the middle whatever the
// offset). A placement asked for over the bus is taken as the panel's
// settings would hold it: a Start spelled otherwise is the start, and an
// offset too large for any number does not wrap round to the corner: the
// panel stands as far along as it still fits, 8 px short of the screen's end.
// (On this screen its end stops
// the panel before the Offset's own range does; that range is checked on a
// wider screen, in plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot.)
void PanelWindowCapabilityTest::plasmaPanelsAreAskedForTheirOwnSpot_data()
{
    QTest::addColumn<QVariantMap>("values");
    QTest::addColumn<QVariantMap>("draft");
    QTest::addColumn<QString>("read");
    QTest::addColumn<int>("offset");

    const QVariantMap atTheStart{{"alignment", "start"}, {"width", 600}, {"offset", 92}};
    QVariantMap atTheEnd = atTheStart;
    atTheEnd.insert("alignment", "end");
    const QVariantMap tooFar{{"alignment", "start"}, {"width", 720}, {"offset", 1500}};
    const QVariantMap edgeLong{{"alignment", "start"}, {"width", 800}};
    const QVariantMap inTheMiddle{{"alignment", "center"}, {"width", 600}};
    const QVariantMap none;
    for (const QString &read : {QStringLiteral("requested"), QStringLiteral("savedIntent")})
    {
        QTest::addRow("at the start, %s", qPrintable(read)) << atTheStart << none << read << 100;
        QTest::addRow("at the end, %s", qPrintable(read)) << atTheEnd << none << read << 100;
        QTest::addRow("too far to fit, %s", qPrintable(read)) << tooFar << none << read << 72;
        QTest::addRow("as long as the edge, %s", qPrintable(read)) << edgeLong << none << read << 0;
        // What the old code asks as well: what the new rule must not change.
        QTest::addRow("in the middle, %s", qPrintable(read)) << inTheMiddle << none << read << 8;
    }
    QTest::newRow("a start spelled Start, requested")
        << inTheMiddle << QVariantMap{{"alignment", "Start"}, {"offset", 100}} << "requested" << 108;
    QTest::newRow("an offset no screen holds, requested")
        << QVariantMap{{"alignment", "start"}, {"width", 600}} << QVariantMap{{"offset", 2147483647}}
        << "requested" << 192;
}

void PanelWindowCapabilityTest::plasmaPanelsAreAskedForTheirOwnSpot()
{
    QFETCH(QVariantMap, values);
    QFETCH(QVariantMap, draft);
    QFETCH(QString, read);
    QFETCH(int, offset);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // A bottom panel's numbers below hang on the screen's width alone.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().width(), 800);
    // The bottom panel, first along the bottom edge, held by a Plasma panel
    // Arch Dock owns and set to a length of its own; Plasma itself is not
    // there to answer.
    QVariantMap record{{"edge", "bottom"}, {"height", 76}, {"dynamic", false}, {"visible", true}};
    record.insert(values);
    QVERIFY(registry->commitVerifiedNativePanelAssociation("bottom", 41, 42, "placement-test"));
    QVERIFY(registry->updatePanelChecked("bottom", record));
    QVERIFY(panelPassesOver(backend));
    const QVariantMap status = backend.applyNativePanelPlacementDraft("bottom", draft);
    QVERIFY2(!status.value("requested").toMap().isEmpty(), qPrintable(status.value("errorCode").toString()));
    QCOMPARE(status.value(read).toMap().value("offset").toInt(), offset);
}

// Arch Dock's usual place for a panel Plasma holds at the start or end of its
// edge: 8 px in from that corner, plus the length and 8 px more of each
// switched-on panel listed before it at that same corner of the edge, on its
// screen. The corner is where the panel stands: a panel Plasma holds at the
// start of a side edge stands at its bottom, a bar of Arch Dock's own at its
// top. Panels at the other end or in the middle count nothing, nor does one
// switched off; one that fits its content counts with the length its
// settings keep until KWin shows its window. Here the top panel (or, after
// a bar, a panel listed after it), held by Plasma and 300 px long, stands
// past the bottom panel listed before it, and Panel Studio's Offset for it
// reaches from its corner to 8 px short of the screen's end (the screen is
// 800 px wide).
void PanelWindowCapabilityTest::plasmaPanelsStandPastEarlierOnesAtTheirEnd_data()
{
    QTest::addColumn<QVariantMap>("first");
    QTest::addColumn<bool>("bar");
    QTest::addColumn<QVariantMap>("second");
    QTest::addColumn<QString>("read");
    QTest::addColumn<QString>("expected");

    const auto with = [](QVariantMap values, const QVariantMap &more)
    {
        values.insert(more);
        return values;
    };
    const QVariantMap first{{"edge", "bottom"}, {"alignment", "start"}, {"width", 300}, {"height", 48},
                            {"dynamic", false}, {"visible", true}};
    const QVariantMap second{{"edge", "bottom"}, {"alignment", "start"}, {"width", 300}, {"height", 76},
                             {"dynamic", false}, {"visible", true}};
    const QVariantMap atTheEnd{{"alignment", "end"}};
    // Along a side edge the length is the height.
    const QVariantMap onTheRight{{"edge", "right"}, {"width", 48}, {"height", 300}};
    QTest::newRow("the first at the start") << first << false << second << "requested" << "316";
    QTest::newRow("the first at the end") << with(first, atTheEnd) << false << second << "requested" << "8";
    QTest::newRow("both at the end") << with(first, atTheEnd) << false << with(second, atTheEnd) << "requested"
                                     << "316";
    QTest::newRow("the first in the middle") << with(first, {{"alignment", "center"}}) << false << second
                                             << "requested" << "8";
    QTest::newRow("the first fitting its content") << with(first, {{"dynamic", true}}) << false << second
                                                   << "requested" << "316";
    QTest::newRow("both at the start of a side edge") << with(first, onTheRight) << false
                                                      << with(second, {{"edge", "right"}, {"width", 76},
                                                                       {"height", 300}})
                                                      << "requested" << "316";
    QTest::newRow("a bar at the top of a side edge") << with(first, onTheRight) << true
                                                     << with(second, {{"edge", "right"}, {"width", 76},
                                                                      {"height", 300}})
                                                     << "requested" << "8";
    QTest::newRow("Panel Studio's Offset") << first << false << second << "Studio's Offset" << "shown -316..176";
    // What the old code does as well: what the new rule must not change.
    QTest::newRow("the first switched off") << with(first, {{"visible", false}}) << false << second
                                            << "requested" << "8";
    // Where KWin shows the first panel's window (its dock tells which it
    // is), the first is as long as shown there: fitting its content, or
    // grown with its icons past the length set for it ("shown", read by
    // the test). The second is short enough to stand past it.
    const QVariantMap shorter{{"width", 250}};
    QTest::newRow("the first fitting its content, shown 500 long")
        << with(first, {{"dynamic", true}, {"shown", 500}}) << false << with(second, shorter) << "requested" << "516";
    QTest::newRow("the first grown to 500")
        << with(first, {{"shown", 500}}) << false << with(second, shorter) << "requested" << "516";
    QTest::newRow("both at the end, the first shown 500 long")
        << with(first, {{"alignment", "end"}, {"dynamic", true}, {"shown", 500}}) << false
        << with(with(second, atTheEnd), shorter) << "requested" << "516";
}

void PanelWindowCapabilityTest::plasmaPanelsStandPastEarlierOnesAtTheirEnd()
{
    QFETCH(QVariantMap, first);
    QFETCH(bool, bar);
    QFETCH(QVariantMap, second);
    QFETCH(QString, read);
    QFETCH(QString, expected);
    const int shown = first.take(QStringLiteral("shown")).toInt();

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // The numbers below hang on the screen's width alone.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().width(), 800);
    // The panel listed first: the bottom panel, or a bar made now (listed
    // after the panels there are).
    const QString earlier =
        bar ? backend.createBar(first.value("edge").toString(), QStringLiteral("launcher")) : QStringLiteral("bottom");
    QVERIFY(!earlier.isEmpty());
    QVERIFY(registry->updatePanelChecked(earlier, first));
    // The panel listed after it, held by a Plasma panel Arch Dock owns
    // (Plasma itself is not there to answer): the top panel, or after a bar
    // a panel made after it.
    const QString later =
        bar ? registry->addPanel(second.value("edge").toString(), QStringLiteral("launcher")) : QStringLiteral("top");
    QVERIFY(!later.isEmpty());
    QVERIFY(registry->panelIds().indexOf(earlier) < registry->panelIds().indexOf(later));
    QVERIFY(registry->commitVerifiedNativePanelAssociation(later, 43, 44, "placement-test"));
    QVERIFY(registry->updatePanelChecked(later, second));
    QVERIFY(panelPassesOver(backend));
    // The first panel's window as KWin shows it, at its corner of the
    // bottom edge, and its dock telling Arch Dock which window is its own.
    if (shown > 0)
    {
        QVERIFY(registry->commitVerifiedNativePanelAssociation(earlier, 41, 42, "placement-test"));
        const QRect screen = QGuiApplication::primaryScreen()->geometry();
        const int depth = first.value("height").toInt();
        const QRectF frame(first.value("alignment").toString() == QLatin1String("end") ? screen.width() - 8 - shown
                                                                                        : 8,
                           screen.height() - depth, shown, depth);
        backend.windowWatcherForTesting().reportNativePanelForTesting(QStringLiteral("first-window"), frame);
        const QVariantMap bounds{
            {"x", frame.x()}, {"y", frame.y()}, {"width", frame.width()}, {"height", frame.height()}};
        QVERIFY(backend.nativePanelHostState(earlier, bounds).value("available").toBool());
    }

    QString seen;
    if (read == QLatin1String("requested"))
    {
        const QVariantMap status = backend.applyNativePanelPlacementDraft(later, {});
        QVERIFY2(!status.value("requested").toMap().isEmpty(), qPrintable(status.value("errorCode").toString()));
        seen = QString::number(status.value("requested").toMap().value("offset").toInt());
    }
    else
    {
        const QVariantMap field = fieldByKey(
            backend.panelSettingsEditorSnapshot(later, "studio").value("panelFields").toList(), "offset");
        seen = field.isEmpty() ? QStringLiteral("not offered")
            : field.value("inactive").toBool() ? QStringLiteral("inactive")
                                               : QStringLiteral("shown %1..%2")
                                                     .arg(field.value("minimumValue").toInt())
                                                     .arg(field.value("maximumValue").toInt());
    }
    QCOMPARE(seen, expected);
}

// The same along a screen wider than Panel Studio's Offset reaches: the
// wide-screen-placement-test runs this program on one offscreen screen
// 6000 px wide (tests/data/offscreen-wide-screen.json); in the program's
// other runs this check is left out. An own offset past the Offset's range
// stands the panel as far as the Offset goes, 4096 px past the usual place
// (8 px in from the corner here), and no further though the screen has room
// for it; and the place saved for the panel is the one Plasma is asked for.
void PanelWindowCapabilityTest::plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot_data()
{
    // Only a screen this wide tells the Offset's own range apart from the
    // room the screen leaves the panel. The wide-screen-placement-test asks
    // for it (ARCHDOCK_WIDE_SCREEN_TEST): there a narrower screen, its
    // settings lost on the way, fails the check rather than leaving it out.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_WIDE_SCREEN_TEST"))
    {
        QSKIP("needs the wide offscreen screen: run as wide-screen-placement-test");
    }
    QTest::addColumn<int>("own");
    QTest::addColumn<int>("offset");

    QTest::newRow("within the Offset's range") << 4000 << 4008;
    QTest::newRow("past the Offset's range") << 5000 << 4104;
    QTest::newRow("an offset no screen holds") << 2147483647 << 4104;
}

void PanelWindowCapabilityTest::plasmaPanelsOnAWideScreenAreAskedForTheirOwnSpot()
{
    QFETCH(int, own);
    QFETCH(int, offset);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // A bottom panel 600 px long can stand up to 5400 px in along this one.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().width(), 6000);
    const QVariantMap record{{"edge", "bottom"}, {"height", 76}, {"dynamic", false}, {"visible", true},
                             {"alignment", "start"}, {"width", 600}};
    QVERIFY(registry->commitVerifiedNativePanelAssociation("bottom", 41, 42, "placement-test"));
    QVERIFY(registry->updatePanelChecked("bottom", record));
    QVERIFY(panelPassesOver(backend));
    // Where Plasma is asked to put the panel for the offset as a placement
    // draft brings it over the bus (Plasma is not there to take it, so
    // nothing is saved)...
    QVariantMap status = backend.applyNativePanelPlacementDraft("bottom", {{"offset", own}});
    QVERIFY2(!status.value("requested").toMap().isEmpty(), qPrintable(status.value("errorCode").toString()));
    QCOMPARE(status.value("requested").toMap().value("offset").toInt(), offset);
    // ...and the place saved once the panel's settings hold that offset as
    // far as their own range keeps it (4096 px either way), as a placement
    // Plasma took would leave them.
    QVERIFY(registry->updatePanelChecked("bottom", {{"offset", own}}));
    QCOMPARE(registry->panelValue("bottom", "offset").toInt(), qBound(-4096, own, 4096));
    QVERIFY(panelPassesOver(backend));
    status = backend.applyNativePanelPlacementDraft("bottom", {});
    QCOMPARE(status.value("savedIntent").toMap().value("offset").toInt(), offset);
}

// Panel Studio's Offset for a panel Plasma holds (on this test's screen,
// 800 px wide, the usual place 8 px in from the corner): shown where it
// moves the panel, at the start or end of its edge with a length of its
// own; there but hidden in the middle or fitting its content, where Plasma
// does not use it, and as long as its edge, where no offset can move it;
// from the corner to as far as the panel still ends 8 px short of the
// screen's far end, never so narrow that the value the panel holds falls
// outside. None is kept once
// an Apply puts the panel in the middle. (A preset kept there is tried in
// plasmaEditsKeepTheSpotAndLength: its trial reads Plasma's own panel.)
void PanelWindowCapabilityTest::studioOffersPlasmaPanelsTheirOwnOffset_data()
{
    QTest::addColumn<QVariantMap>("values");
    QTest::addColumn<QString>("action");
    QTest::addColumn<QVariantMap>("change");
    QTest::addColumn<QString>("expected");

    const QVariantMap start{{"alignment", "start"}, {"width", 600}, {"dynamic", false}};
    const QVariantMap middle{{"alignment", "center"}, {"width", 600}, {"dynamic", false}};
    const auto with = [](QVariantMap values, const QVariantMap &more)
    {
        values.insert(more);
        return values;
    };
    const QVariantMap none;
    QTest::newRow("at the start") << start << "snapshot" << none << "shown -8..184";
    QTest::newRow("at the end") << with(start, {{"alignment", "end"}}) << "snapshot" << none << "shown -8..184";
    QTest::newRow("as long as the edge") << with(start, {{"width", 800}}) << "snapshot" << none << "inactive";
    QTest::newRow("held further than fits") << with(start, {{"offset", 300}}) << "snapshot" << none
                                            << "shown -8..300";
    QTest::newRow("held past the corner") << with(start, {{"offset", -50}}) << "snapshot" << none
                                          << "shown -50..184";
    QTest::newRow("in the middle") << middle << "snapshot" << none << "inactive";
    QTest::newRow("fitting its content") << with(start, {{"dynamic", true}}) << "snapshot" << none << "inactive";
    QTest::newRow("drafted to the start") << middle << "draft" << QVariantMap{{"alignment", "start"}}
                                          << "shown -8..184";
    QTest::newRow("drafted offset") << start << "draft" << QVariantMap{{"offset", 50}} << "resolves";
    QTest::newRow("drafted offset, then the middle") << start << "draft"
                                                     << QVariantMap{{"offset", 50}, {"alignment", "center"}}
                                                     << "resolves";
    QTest::newRow("drafted offset, then fitting") << start << "draft"
                                                  << QVariantMap{{"offset", 50}, {"dynamic", true}} << "resolves";
    QTest::newRow("a draft undone") << start << "draft undone" << QVariantMap{{"offset", 40}} << "cleared";
    QTest::newRow("applied to the middle") << with(start, {{"offset", 92}}) << "apply"
                                           << QVariantMap{{"alignment", "center"}} << "offset none";
    // What the old code does as well: what the new rule must not change.
    QTest::newRow("another setting applied") << start << "apply in Studio" << QVariantMap{{"opacity", 0.8}}
                                             << "no placement";
    QTest::newRow("nearly as long as the edge") << with(start, {{"width", 796}}) << "snapshot" << none
                                                << "shown -8..0";
}

void PanelWindowCapabilityTest::studioOffersPlasmaPanelsTheirOwnOffset()
{
    QFETCH(QVariantMap, values);
    QFETCH(QString, action);
    QFETCH(QVariantMap, change);
    QFETCH(QString, expected);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // A bottom panel's numbers below hang on the screen's width alone.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().width(), 800);
    // The bottom panel, first along the bottom edge. Its Plasma panel is
    // Arch Dock's only where a row asks whether an Apply places it.
    const QString panel = QStringLiteral("bottom");
    QVariantMap record{{"edge", "bottom"}, {"height", 76}, {"visible", true}};
    record.insert(values);
    if (action == QLatin1String("apply in Studio"))
        QVERIFY(registry->commitVerifiedNativePanelAssociation(panel, 41, 42, "placement-test"));
    QVERIFY(registry->updatePanelChecked(panel, record));
    QVERIFY(panelPassesOver(backend));
    const qulonglong revision = registry->panelDefinition(panel)->settingsRevision;
    // Panel Studio sends its whole draft, as it shows it.
    const QVariantMap studio = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelValues").toMap();
    QVariantMap draft = studio;
    draft.insert(change);
    const auto offsetRow = [](const QVariantMap &projection)
    {
        const QVariantMap field = fieldByKey(projection.value("panelFields").toList(), "offset");
        if (field.isEmpty())
            return QStringLiteral("not offered");
        if (field.value("inactive").toBool())
            return QStringLiteral("inactive");
        return QStringLiteral("shown %1..%2").arg(field.value("minimumValue").toInt())
            .arg(field.value("maximumValue").toInt());
    };
    const auto ownOffset = [&]
    {
        const auto offset = registry->panelDefinition(panel)->placement.offset;
        return offset ? QStringLiteral("offset %1").arg(*offset) : QStringLiteral("offset none");
    };

    QString seen;
    if (action == QLatin1String("snapshot"))
    {
        seen = offsetRow(backend.panelSettingsEditorSnapshot(panel, "studio"));
    }
    else if (action == QLatin1String("draft"))
    {
        const QVariantMap resolved = backend.resolvePanelSettingsEditorDraft(panel, revision, draft, {}, "studio");
        seen = !resolved.value("success").toBool() ? resolved.value("errorCode").toString()
            : expected == QLatin1String("resolves") ? QStringLiteral("resolves")
                                                     : offsetRow(resolved);
    }
    else if (action == QLatin1String("draft undone"))
    {
        // The panel first holds every setting Studio shows, all but its
        // place along the edge: a setting the panel does not hold is shown
        // at its default, and a draft sent back holds that default, so the
        // two would differ whatever the place along the edge did.
        QVariantMap whole = studio;
        whole.remove(QStringLiteral("offset"));
        QVERIFY(registry->updatePanelChecked(panel, whole));
        QVERIFY(panelPassesOver(backend));
        const qulonglong held = registry->panelDefinition(panel)->settingsRevision;
        const QVariantMap shownNow =
            backend.panelSettingsEditorSnapshot(panel, "studio").value("panelValues").toMap();
        QVariantMap moved = shownNow;
        moved.insert(change);
        // Drawn on the desktop, then back to what the panel holds.
        const auto cleared = qScopeGuard([&backend] { backend.clearPanelSettingsPreview(); });
        const QVariantMap shown = backend.previewPanelSettingsEditorDraft(panel, held, moved, {}, "studio");
        QVERIFY2(shown.value("previewShown").toBool(), qPrintable(shown.value("errorCode").toString()));
        const QVariantMap undone = backend.previewPanelSettingsEditorDraft(panel, held, shownNow, {}, "studio");
        QVERIFY2(undone.value("success").toBool(), qPrintable(undone.value("errorCode").toString()));
        seen = undone.value("previewShown").toBool() ? QStringLiteral("shown") : QStringLiteral("cleared");
    }
    else if (action == QLatin1String("apply"))
    {
        const QVariantMap applied = backend.applyPanelSettingsTransaction(panel, revision, change);
        seen = applied.value("success").toBool() ? ownOffset() : applied.value("errorCode").toString();
    }
    else if (action == QLatin1String("apply in Studio"))
    {
        // Another setting, applied with Studio's whole draft: the Offset
        // Studio shows (the usual place) is no change of place.
        const QVariantMap applied = backend.applyPanelSettingsTransaction(panel, revision, draft);
        seen = QStringLiteral("no placement");
        for (const QVariant &host : applied.value("hostResults").toList())
            if (host.toMap().value("component").toString() == QLatin1String("native-placement")
                && host.toMap().value("required").toBool())
                seen = QStringLiteral("placement");
    }
    QCOMPARE(seen, expected);
}

// Panel Studio's Size page offers Plasma's three length choices under
// Plasma's own names, Fill, Fit content and Custom, in place of a Fit content
// switch; a panel saved before has the choice its Fit content switch gave
// it. Fill is offered only while no other switched-on panel stands on that
// edge of that screen (a panel filling already keeps it), and an edge
// another switched-on panel fills is not offered. Filling its edge, the
// panel has no Offset or Alignment to show. A length of its own reaches the
// screen's side, never below the length the panel has. The screen is 800 by
// 800 px; the bottom panel stands at the start of the bottom edge, 600 long,
// and the top panel is switched off unless a row says otherwise.
void PanelWindowCapabilityTest::studioOffersPlasmasThreeLengths_data()
{
    QTest::addColumn<QVariantMap>("bottom");
    QTest::addColumn<QVariantMap>("top");
    QTest::addColumn<QString>("read");
    QTest::addColumn<QString>("expected");

    const QVariantMap own;
    const QVariantMap off{{"visible", false}};
    const QVariantMap filling{{"lengthMode", "fill"}};
    const QVariantMap beside{{"edge", "bottom"}, {"alignment", "end"}, {"visible", true}};
    const QString three = QStringLiteral("fill=Fill, fit=Fit content, fixed=Custom");
    QTest::newRow("alone on its edge") << own << off << "length choices" << three;
    QTest::newRow("no Fit content switch") << own << off << "fit content switch" << "not offered";
    QTest::newRow("saved fitting its content") << QVariantMap{{"dynamic", true}} << off << "length" << "fit";
    QTest::newRow("saved with a length of its own") << own << off << "length" << "fixed";
    QTest::newRow("saved filling its edge") << filling << off << "length" << "fill";
    QTest::newRow("another switched-on panel on its edge") << own << beside << "length choices"
                                                           << "fit=Fit content, fixed=Custom";
    QTest::newRow("another panel on its edge, switched off") << own
        << QVariantMap{{"edge", "bottom"}, {"alignment", "end"}, {"visible", false}} << "length choices" << three;
    QTest::newRow("filling, another panel put on its edge in Plasma") << filling << beside << "length choices"
                                                                      << three;
    QTest::newRow("filling: no Offset") << filling << off << "offset" << "inactive";
    QTest::newRow("filling: no Alignment") << filling << off << "alignment" << "inactive";
    // A top panel fits its content unless set otherwise: filling, it does not.
    QTest::newRow("the edge another switched-on panel fills") << own
        << QVariantMap{{"edge", "top"}, {"lengthMode", "fill"}, {"dynamic", false}, {"visible", true}}
        << "edge choices" << "bottom, left, right";
    QTest::newRow("a length of its own, up to the screen's side") << own << off << "length range" << "48..800";
    QTest::newRow("a length of its own longer than the side") << QVariantMap{{"width", 1000}} << off
                                                              << "length range" << "48..1000";
    QTest::newRow("along a side edge, up to the screen's height")
        << QVariantMap{{"edge", "left"}, {"width", 76}, {"height", 400}} << off << "length range" << "48..800";
    // What the old code does as well: what the new rules must not change.
    QTest::newRow("a length of its own: Alignment") << own << off << "alignment" << "shown";
    QTest::newRow("the edge a switched-off panel fills") << own
        << QVariantMap{{"edge", "top"}, {"lengthMode", "fill"}, {"dynamic", false}, {"visible", false}}
        << "edge choices" << "top, bottom, left, right";
}

void PanelWindowCapabilityTest::studioOffersPlasmasThreeLengths()
{
    QFETCH(QVariantMap, bottom);
    QFETCH(QVariantMap, top);
    QFETCH(QString, read);
    QFETCH(QString, expected);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    // The numbers below hang on the screen's size.
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().size(), QSize(800, 800));
    QVariantMap own{{"edge", "bottom"}, {"alignment", "start"}, {"width", 600}, {"height", 76},
                    {"dynamic", false}, {"visible", true}};
    own.insert(bottom);
    QVERIFY(registry->updatePanelChecked("bottom", own));
    QVERIFY(registry->updatePanelChecked("top", top));
    QVERIFY(panelPassesOver(backend));
    const QVariantMap snapshot = backend.panelSettingsEditorSnapshot("bottom", "studio");
    QVERIFY(snapshot.value("success").toBool());
    const QVariantList fields = snapshot.value("panelFields").toList();
    const auto shown = [&fields](const QString &key)
    {
        const QVariantMap field = fieldByKey(fields, key);
        return field.isEmpty() ? QStringLiteral("not offered")
            : field.value("inactive").toBool() ? QStringLiteral("inactive")
                                               : QStringLiteral("shown");
    };
    QString seen;
    if (read == QLatin1String("length choices"))
    {
        QStringList named;
        for (const QVariant &option : fieldByKey(fields, "lengthMode").value("options").toList())
            named.append(option.toMap().value("value").toString() + QLatin1Char('=')
                         + option.toMap().value("label").toString());
        seen = named.isEmpty() ? QStringLiteral("not offered") : named.join(QStringLiteral(", "));
    }
    else if (read == QLatin1String("fit content switch"))
    {
        seen = shown(QStringLiteral("dynamic"));
    }
    else if (read == QLatin1String("length"))
    {
        seen = fieldByKey(fields, "lengthMode").isEmpty()
            ? QStringLiteral("not offered")
            : snapshot.value("panelValues").toMap().value("lengthMode").toString();
    }
    else if (read == QLatin1String("edge choices"))
    {
        seen = fieldByKey(fields, "edge").value("choices").toStringList().join(QStringLiteral(", "));
    }
    else if (read == QLatin1String("length range"))
    {
        const bool side = own.value("edge") == QLatin1String("left") || own.value("edge") == QLatin1String("right");
        const QVariantMap field = fieldByKey(fields, side ? QStringLiteral("height") : QStringLiteral("width"));
        seen = QStringLiteral("%1..%2").arg(field.value("minimumValue").toInt())
                   .arg(field.value("maximumValue").toInt());
    }
    else
    {
        seen = shown(read);
    }
    QCOMPARE(seen, expected);
}

// Plasma stands a panel that fits its content at its corner whatever offset
// it is given, so Panel Studio does not offer Fit content where a switched-on
// panel listed before it stands at that corner of its edge, on its screen;
// a panel saved fitting its content keeps the choice. For a panel that fits
// its content, the Edge and Alignment lists leave out an edge or a corner
// where it would stand over such a panel; its own stay. Here the bottom panel
// is listed first, 300 px long; the top panel, listed after it, is the one
// Panel Studio edits.
void PanelWindowCapabilityTest::studioOffersFitContentOnlyWhereNoPanelStandsBefore_data()
{
    QTest::addColumn<QVariantMap>("first");
    QTest::addColumn<QVariantMap>("second");
    QTest::addColumn<QString>("read");
    QTest::addColumn<QString>("expected");

    const auto with = [](QVariantMap values, const QVariantMap &more)
    {
        values.insert(more);
        return values;
    };
    const QVariantMap first{{"edge", "bottom"}, {"alignment", "start"}, {"width", 300}, {"height", 48},
                            {"dynamic", false}, {"visible", true}};
    const QVariantMap second{{"edge", "bottom"}, {"alignment", "start"}, {"width", 300}, {"height", 76},
                             {"dynamic", false}, {"visible", true}};
    const QVariantMap fitting{{"dynamic", true}};
    QTest::newRow("a panel before it at its corner: no Fit content") << first << second << "length choices"
                                                                    << "fixed=Custom";
    QTest::newRow("saved fitting its content there: kept") << first << with(second, fitting) << "length choices"
                                                           << "fit=Fit content, fixed=Custom";
    QTest::newRow("fitting its content: no edge where a panel before it stands at its corner")
        << first << with(second, {{"edge", "top"}, {"dynamic", true}}) << "edge choices" << "top, left, right";
    QTest::newRow("fitting its content: no corner where a panel before it stands")
        << first << with(second, {{"alignment", "end"}, {"dynamic", true}}) << "alignment choices"
        << "center, end";
    // What the old code does as well: what the new rule must not change.
    QTest::newRow("the panel before it at the other corner") << with(first, {{"alignment", "end"}}) << second
                                                             << "length choices" << "fit=Fit content, fixed=Custom";
    QTest::newRow("the panel before it switched off") << with(first, {{"visible", false}}) << second
                                                      << "length choices"
                                                      << "fill=Fill, fit=Fit content, fixed=Custom";
    QTest::newRow("set to a length: every edge") << first << with(second, {{"edge", "top"}}) << "edge choices"
                                                 << "top, bottom, left, right";
}

void PanelWindowCapabilityTest::studioOffersFitContentOnlyWhereNoPanelStandsBefore()
{
    QFETCH(QVariantMap, first);
    QFETCH(QVariantMap, second);
    QFETCH(QString, read);
    QFETCH(QString, expected);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().size(), QSize(800, 800));
    QVERIFY(registry->panelIds().indexOf("bottom") < registry->panelIds().indexOf("top"));
    QVERIFY(registry->updatePanelChecked("bottom", first));
    QVERIFY(registry->commitVerifiedNativePanelAssociation("top", 43, 44, "placement-test"));
    QVERIFY(registry->updatePanelChecked("top", second));
    QVERIFY(panelPassesOver(backend));
    const QVariantMap snapshot = backend.panelSettingsEditorSnapshot("top", "studio");
    QVERIFY(snapshot.value("success").toBool());
    const QVariantList fields = snapshot.value("panelFields").toList();
    QString seen;
    if (read == QLatin1String("length choices"))
    {
        QStringList named;
        for (const QVariant &option : fieldByKey(fields, "lengthMode").value("options").toList())
            named.append(option.toMap().value("value").toString() + QLatin1Char('=')
                         + option.toMap().value("label").toString());
        seen = named.join(QStringLiteral(", "));
    }
    else
    {
        seen = fieldByKey(fields, read == QLatin1String("edge choices") ? QStringLiteral("edge")
                                                                         : QStringLiteral("alignment"))
                   .value("choices").toStringList().join(QStringLiteral(", "));
    }
    QCOMPARE(seen, expected);
}

// What Arch Dock asks of the Plasma panel holding an edge panel: filling its
// edge, Fill, with the panel's own length as Plasma's two length limits
// (where Plasma's Custom would then show it); a length of its own longer
// than its screen's side, the side, the panel standing at its corner. A
// length of its own that leaves room on its edge is the shorter limit, and
// the room ahead of the panel, to 8 px short of the screen's far end, is
// the longer one, so that Plasma makes the panel as long as its icons need;
// at either end of the edge and in the middle alike. Its own Offset moves
// it along and leaves it less room ahead; an Offset past the room moves it
// back until it ends 8 px short of the screen's end, and one below zero
// still stands it at its corner. Read "mode lower..upper at offset". The
// screen is 800 by 800 px; the bottom panel stands at the start of the
// bottom edge, 600 long, and Plasma itself is not there to answer.
void PanelWindowCapabilityTest::plasmaPanelsAreAskedToFillOrToEndAtTheirSide_data()
{
    QTest::addColumn<QVariantMap>("values");
    QTest::addColumn<QString>("expected");

    QTest::newRow("filling its edge") << QVariantMap{{"lengthMode", "fill"}} << "fill 600..600 at 8";
    QTest::newRow("longer than its screen's side") << QVariantMap{{"width", 1000}} << "fixed 800..800 at 0";
    QTest::newRow("filling, its own length longer than the side")
        << QVariantMap{{"lengthMode", "fill"}, {"width", 1000}} << "fill 800..800 at 0";
    QTest::newRow("longer than a side edge") << QVariantMap{{"edge", "left"}, {"width", 76}, {"height", 1000}}
                                             << "fixed 800..800 at 0";
    QTest::newRow("a length of its own") << QVariantMap{} << "fixed 600..784 at 8";
    QTest::newRow("a length of its own, at the end of its edge") << QVariantMap{{"alignment", "end"}}
                                                                  << "fixed 600..784 at 8";
    QTest::newRow("a length of its own, centred") << QVariantMap{{"alignment", "center"}}
                                                   << "fixed 600..784 at 8";
    QTest::newRow("a length of its own, on a side edge")
        << QVariantMap{{"edge", "left"}, {"width", 76}, {"height", 600}} << "fixed 600..784 at 8";
    QTest::newRow("a length of its own, past its own Offset") << QVariantMap{{"offset", 100}}
                                                               << "fixed 600..684 at 108";
    QTest::newRow("a length of its own, its Offset past the room") << QVariantMap{{"offset", 300}}
                                                                    << "fixed 600..600 at 192";
    QTest::newRow("a length of its own, at its corner by its Offset") << QVariantMap{{"offset", -8}}
                                                                       << "fixed 600..792 at 0";
    // What the old code does as well: what the new rules must not change.
    QTest::newRow("fitting its content") << QVariantMap{{"dynamic", true}} << "fit 48..4096 at 8";
    QTest::newRow("as long as its edge") << QVariantMap{{"width", 800}} << "fixed 800..800 at 0";
}

void PanelWindowCapabilityTest::plasmaPanelsAreAskedToFillOrToEndAtTheirSide()
{
    QFETCH(QVariantMap, values);
    QFETCH(QString, expected);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QCOMPARE(QGuiApplication::primaryScreen()->geometry().size(), QSize(800, 800));
    QVariantMap record{{"edge", "bottom"}, {"alignment", "start"}, {"width", 600}, {"height", 76},
                       {"dynamic", false}, {"visible", true}};
    record.insert(values);
    QVERIFY(registry->commitVerifiedNativePanelAssociation("bottom", 41, 42, "placement-test"));
    QVERIFY(registry->updatePanelChecked("bottom", record));
    QVERIFY(panelPassesOver(backend));
    const QVariantMap status = backend.applyNativePanelPlacementDraft("bottom", {});
    const QVariantMap requested = status.value("requested").toMap();
    QVERIFY2(!requested.isEmpty(), qPrintable(status.value("errorCode").toString()));
    QCOMPARE(QStringLiteral("%1 %2..%3 at %4")
                 .arg(requested.value("lengthMode").toString(), requested.value("minimumLength").toString(),
                      requested.value("maximumLength").toString(), requested.value("offset").toString()),
             expected);
}

// A panel's length choice and its Fit content switch say one thing,
// whichever of them a change sets: the choice (Panel Studio's Length, alone
// or in Studio's whole draft), the switch (as older callers set it), or a
// length set by hand, which ends fitting and filling alike. Read "choice
// switch length", the choice as the switch and the stored choice give it
// together; a stored choice says the same.
void PanelWindowCapabilityTest::lengthChoiceAndFitContentAgree_data()
{
    QTest::addColumn<QVariantMap>("values");
    QTest::addColumn<QVariantMap>("change");
    QTest::addColumn<bool>("wholeDraft");
    QTest::addColumn<QString>("expected");

    const QVariantMap set;
    const QVariantMap fitting{{"dynamic", true}};
    const QVariantMap filling{{"lengthMode", "fill"}};
    QTest::newRow("Fit content chosen") << set << QVariantMap{{"lengthMode", "fit"}} << false << "fit true 600";
    QTest::newRow("Custom chosen, from fitting") << fitting << QVariantMap{{"lengthMode", "fixed"}} << false
                                                 << "fixed false 600";
    QTest::newRow("Fill chosen in Studio's whole draft, from fitting") << fitting
        << QVariantMap{{"lengthMode", "fill"}} << true << "fill false 600";
    QTest::newRow("a length set by hand, filling") << filling << QVariantMap{{"width", 500}} << false
                                                   << "fixed false 500";
    // What the old code does as well: what the new rules must not change.
    QTest::newRow("Fill chosen") << set << QVariantMap{{"lengthMode", "fill"}} << false << "fill false 600";
    QTest::newRow("the switch on") << set << QVariantMap{{"dynamic", true}} << false << "fit true 600";
    QTest::newRow("the switch off, filling") << filling << QVariantMap{{"dynamic", false}} << false
                                             << "fill false 600";
    QTest::newRow("a length set by hand, fitting") << fitting << QVariantMap{{"width", 500}} << false
                                                   << "fixed false 500";
}

void PanelWindowCapabilityTest::lengthChoiceAndFitContentAgree()
{
    QFETCH(QVariantMap, values);
    QFETCH(QVariantMap, change);
    QFETCH(bool, wholeDraft);
    QFETCH(QString, expected);

    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(
        engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QVariantMap record{{"edge", "bottom"}, {"alignment", "start"}, {"width", 600}, {"height", 76},
                       {"dynamic", false}, {"visible", true}};
    record.insert(values);
    QVERIFY(registry->updatePanelChecked("bottom", record));
    QVERIFY(panelPassesOver(backend));
    QVariantMap sent = change;
    if (wholeDraft)
    {
        sent = backend.panelSettingsEditorSnapshot("bottom", "studio").value("panelValues").toMap();
        sent.insert(change);
    }
    const QVariantMap applied = backend.applyPanelSettingsTransaction(
        "bottom", registry->panelDefinition("bottom")->settingsRevision, sent);
    QVERIFY2(applied.value("success").toBool(), qPrintable(applied.value("errorCode").toString()));
    const ArchDock::PanelPlacementDefinition placement = registry->panelDefinition("bottom")->placement;
    const QString choice = placement.dynamic ? QStringLiteral("fit")
        : placement.lengthMode.value_or(QString()) == QLatin1String("fill") ? QStringLiteral("fill")
                                                                             : QStringLiteral("fixed");
    if (placement.lengthMode)
        QCOMPARE(*placement.lengthMode, choice);
    QCOMPARE(QStringLiteral("%1 %2 %3").arg(choice, placement.dynamic ? QStringLiteral("true") : QStringLiteral("false"))
                 .arg(placement.width),
             expected);
}

// A panel moved between a top or bottom edge and a side edge keeps its
// thickness and length, as Plasma's own panel does, on every way a panel is
// moved: a settings change, Panel Studio's whole draft, a saved profile's
// panel, a bar (by its settings and by the placement draft), a preset tried
// with its Edge changed, and the old settings putting the bottom panel back.
void PanelWindowCapabilityTest::edgeMovesKeepThicknessAndLength()
{
    QQmlApplicationEngine engine;
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    auto *session = qobject_cast<ArchDock::PresetPreviewSession *>(
        engine.rootContext()->contextProperty("presetAudition").value<QObject *>());
    QVERIFY(registry && session);
    const auto size = [&](const QString &panel) {
        const auto definition = registry->panelDefinition(panel);
        return definition ? QStringLiteral("%1x%2").arg(definition->placement.width).arg(definition->placement.height)
                          : QString{};
    };
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        const QVariantMap result = backend.applyPanelSettingsTransaction(
            panel, registry->panelDefinition(panel)->settingsRevision, values);
        if (!result.value("success").toBool())
            qWarning() << "refused" << panel << values << result.value("errorCode").toString();
        return result.value("success").toBool();
    };
    const auto studioDraft = [&](const QString &panel, const QString &edge) {
        QVariantMap draft = backend.panelSettingsEditorSnapshot(panel, "studio").value("panelValues").toMap();
        draft.insert("edge", edge);
        return draft;
    };

    // The top panel: 720 long, 76 thick, fitted to its content.
    QCOMPARE(size("top"), QStringLiteral("720x76"));
    QVERIFY(registry->panelDefinition("top")->placement.dynamic);
    const int icons = registry->panelDefinition("top")->iconStyle.size;
    // The Edge alone, to the left and back.
    QVERIFY(apply("top", {{"edge", "left"}}));
    QCOMPARE(registry->panelValue("top", "edge").toString(), QStringLiteral("left"));
    QCOMPARE(size("top"), QStringLiteral("76x720"));
    QVERIFY(registry->panelDefinition("top")->placement.dynamic);
    QCOMPARE(registry->panelDefinition("top")->iconStyle.size, icons);
    QVERIFY(apply("top", {{"edge", "top"}}));
    QCOMPARE(size("top"), QStringLiteral("720x76"));
    // Panel Studio's whole draft.
    QVERIFY(apply("top", studioDraft("top", "right")));
    QCOMPARE(size("top"), QStringLiteral("76x720"));
    QVERIFY(apply("top", studioDraft("top", "top")));
    QCOMPARE(size("top"), QStringLiteral("720x76"));

    // A saved profile's panel turns in the profile; the desktop's stays.
    QString error;
    const auto profile = ArchDock::ProfileStore().create(QStringLiteral("Edges"),
        {*registry->panelDefinition("top")}, &error);
    QVERIFY2(profile, qPrintable(error));
    const QString profileId = profile->id;
    const auto removeProfile = qScopeGuard([&] {
        if (const auto left = ArchDock::ProfileStore().load(profileId))
            QVERIFY(ArchDock::ProfileStore().remove(profileId, left->revision));
    });
    QVariantMap profileDraft = backend.profilePanelEditorSnapshot(profileId, "top", "studio")
        .value("panelValues").toMap();
    profileDraft.insert("edge", "left");
    const QVariantMap saved = backend.applyProfilePanelSettings(profileId, "top", profile->revision, profileDraft);
    QVERIFY2(saved.value("success").toBool(), qPrintable(saved.value("errorCode").toString()));
    QCOMPARE(storedProfilePanel(profileId, "top")->placement.edge, QStringLiteral("left"));
    QCOMPARE(storedProfilePanel(profileId, "top")->placement.width, 76);
    QCOMPARE(storedProfilePanel(profileId, "top")->placement.height, 720);
    QCOMPARE(size("top"), QStringLiteral("720x76"));

    // Moved and sized at once: the thickness set on the new edge takes the
    // icons along; a length set by hand ends fitting to content.
    QVERIFY(apply("top", {{"edge", "left"}, {"width", 60}}));
    QCOMPARE(size("top"), QStringLiteral("60x720"));
    QVERIFY(registry->panelDefinition("top")->placement.dynamic);
    const int thinner = registry->panelDefinition("top")->iconStyle.size;
    QVERIFY(thinner < icons);
    QVERIFY(apply("top", {{"edge", "top"}, {"width", 640}}));
    QCOMPARE(size("top"), QStringLiteral("640x60"));
    QVERIFY(!registry->panelDefinition("top")->placement.dynamic);
    QCOMPARE(registry->panelDefinition("top")->iconStyle.size, thinner);

    // A bar, by its settings and by the placement draft: the bar host's
    // record keeps the thickness and the length.
    const QString bar = backend.createBar("top", "launcher");
    QVERIFY(!bar.isEmpty());
    const auto barRecordOf = [&](const QString &id) {
        for (const QJsonValue &value : QJsonDocument::fromJson(backend.barHostRecordsJson().toUtf8()).array())
            if (value.toObject().value("id").toString() == id)
                return value.toObject();
        return QJsonObject{};
    };
    const auto barRecord = [&] { return barRecordOf(bar); };
    const int thickness = barRecord().value("thickness").toInt();
    const int length = barRecord().value("fixedLength").toInt();
    QVERIFY(thickness > 0 && thickness < length);
    QVERIFY(apply(bar, {{"edge", "left"}}));
    QCOMPARE(barRecord().value("edge").toString(), QStringLiteral("left"));
    QCOMPARE(barRecord().value("thickness").toInt(), thickness);
    QCOMPARE(barRecord().value("fixedLength").toInt(), length);
    const QVariantMap placed = backend.applyNativePanelPlacementDraft(bar, {{"edge", "top"}});
    QVERIFY2(placed.value("success").toBool(), qPrintable(placed.value("errorCode").toString()));
    QCOMPARE(barRecord().value("edge").toString(), QStringLiteral("top"));
    QCOMPARE(barRecord().value("thickness").toInt(), thickness);
    QCOMPARE(barRecord().value("fixedLength").toInt(), length);

    // A preset tried on a new panel (a bar the bar host shows before it is
    // kept), its Edge changed in the trial: the preset's own width and
    // height trade places.
    QVariantMap trial = session->beginPreview({{"kind", "panel"}, {"presetId", "obsidian-glass-dock"},
                                               {"panelId", "bottom"}, {"newPanel", true}});
    QVERIFY2(trial.value("success").toBool(), qPrintable(trial.value("errorCode").toString()));
    // A failed check below still ends the trial, so it is not left for the
    // next test to recover.
    const auto endTrial = qScopeGuard([&] { if (session->active()) session->cancel(); });
    const QString tried = session->status().value("panelId").toString();
    QVERIFY(session->previewDefinition(tried));
    const QString presetEdge = session->previewDefinition(tried)->placement.edge;
    QVERIFY2(presetEdge == QStringLiteral("bottom") || presetEdge == QStringLiteral("top"), qPrintable(presetEdge));
    const int presetLength = session->previewDefinition(tried)->placement.width;
    const int presetThickness = session->previewDefinition(tried)->placement.height;
    QVERIFY(presetThickness > 0 && presetThickness < presetLength);
    trial = session->updateDraft({{"edge", "right"}});
    QVERIFY2(trial.value("success").toBool(), qPrintable(trial.value("errorCode").toString()));
    QCOMPARE(session->previewDefinition(tried)->placement.edge, QStringLiteral("right"));
    QCOMPARE(session->previewDefinition(tried)->placement.width, presetThickness);
    QCOMPARE(session->previewDefinition(tried)->placement.height, presetLength);
    QCOMPARE(barRecordOf(tried).value("edge").toString(), QStringLiteral("right"));
    QCOMPARE(barRecordOf(tried).value("thickness").toInt(), presetThickness);
    QCOMPARE(barRecordOf(tried).value("fixedLength").toInt(), presetLength);
    QVERIFY(session->cancel().value("success").toBool());
    QVERIFY(barRecordOf(tried).isEmpty());

    // The old settings put the bottom panel back on their edge: as thick as
    // it was there.
    const auto bottom = *registry->panelDefinition("bottom");
    QCOMPARE(bottom.placement.edge, QStringLiteral("bottom"));
    QVERIFY(apply("bottom", {{"edge", "left"}}));
    QCOMPARE(size("bottom"), QStringLiteral("%1x%2").arg(bottom.placement.height).arg(bottom.placement.width));
    backend.applyProfile(QStringLiteral("waybar"));
    QCOMPARE(registry->panelValue("bottom", "edge").toString(), QStringLiteral("bottom"));
    QCOMPARE(size("bottom"), QStringLiteral("%1x%2").arg(bottom.placement.width).arg(bottom.placement.height));

    // A panel moved across before sizes turned (a left panel 720 thick and
    // 76 long) is put right by moving it back, and its icons follow the
    // thickness it really had, 76, not the 720 it was saved with.
    QVERIFY(apply("top", {{"edge", "top"}, {"width", 720}, {"height", 76}}));
    const int iconsAt76 = registry->panelDefinition("top")->iconStyle.size;
    QVERIFY(apply("top", {{"height", 80}}));
    const int iconsAt80 = registry->panelDefinition("top")->iconStyle.size;
    QVERIFY(iconsAt80 != iconsAt76);
    QVERIFY(registry->updatePanelChecked("top", {{"edge", "left"}, {"width", 720}, {"height", 76},
                                                 {"iconSize", iconsAt76}}));
    QCOMPARE(size("top"), QStringLiteral("720x76"));
    QVERIFY(apply("top", {{"edge", "top"}, {"height", 80}}));
    QCOMPARE(registry->panelValue("top", "edge").toString(), QStringLiteral("top"));
    QCOMPARE(size("top"), QStringLiteral("720x80"));
    QCOMPARE(registry->panelDefinition("top")->iconStyle.size, iconsAt80);
}

// In Panel Studio a thickness set before the panel is moved across stays its
// thickness: the draft turns its sizes as the Edge is chosen, so the Size
// page shows the sizes Apply saves.
void PanelWindowCapabilityTest::studioEdgeMoveKeepsTheThickness()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> popup;
    const auto open = [&] {
        popup.reset(component.createWithInitialProperties({{"selectedPanelId", "top"}}));
        auto *studio = qobject_cast<QQuickWindow *>(popup.get());
        if (!studio) return false;
        studio->show();
        return QTest::qWaitForWindowExposed(studio);
    };
    QVERIFY(open());
    const auto value = [&](const QString &key) {
        QVariant result;
        QMetaObject::invokeMethod(popup.get(), "panelValue", Q_RETURN_ARG(QVariant, result),
                                  Q_ARG(QVariant, key), Q_ARG(QVariant, QVariant()));
        return result.toInt();
    };
    const auto set = [&](const QString &key, const QVariant &to) {
        return QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", key}, {"scope", "panel"}})), Q_ARG(QVariant, to));
    };
    const auto apply = [&] {
        QVariant applied;
        QMetaObject::invokeMethod(popup.get(), "applyStudioChanges", Q_RETURN_ARG(QVariant, applied));
        return applied.toBool();
    };
    QTRY_COMPARE(value("width"), 720);
    QCOMPARE(value("height"), 76);
    // Made thicker on the top edge, then moved to the left.
    QVERIFY(set("height", 90));
    QVERIFY(set("edge", "left"));
    QCOMPARE(value("width"), 90);
    QCOMPARE(value("height"), 720);
    QVERIFY2(apply(), qPrintable(popup->property("studioError").toString()));
    QCOMPARE(registry->panelValue("top", "edge").toString(), QStringLiteral("left"));
    QCOMPARE(registry->panelValue("top", "width").toInt(), 90);
    QCOMPARE(registry->panelValue("top", "height").toInt(), 720);
    // From side to side nothing turns; back on top it turns again, and back
    // where it was saved there is nothing to apply.
    QVERIFY(set("edge", "right"));
    QCOMPARE(value("width"), 90);
    QVERIFY(set("edge", "top"));
    QCOMPARE(value("width"), 720);
    QCOMPARE(value("height"), 90);
    QVERIFY(set("edge", "left"));
    QVERIFY(!popup->property("hasPendingChanges").toBool());
    // A length set on the new edge equal to a saved size stays as set.
    QVERIFY(set("edge", "top"));
    QVERIFY(set("width", 90));
    QCOMPARE(value("width"), 90);
    QCOMPARE(value("height"), 90);
    QVERIFY2(apply(), qPrintable(popup->property("studioError").toString()));
    QCOMPARE(registry->panelValue("top", "edge").toString(), QStringLiteral("top"));
    QCOMPARE(registry->panelValue("top", "width").toInt(), 90);
    QCOMPARE(registry->panelValue("top", "height").toInt(), 90);

    // A panel saved before sizes turned (a left panel 720 thick and 76
    // long) is put right in Panel Studio by moving it back.
    popup.reset();
    QVERIFY(registry->updatePanelChecked("top", {{"edge", "left"}, {"width", 720}, {"height", 76}}));
    QVERIFY(open());
    QTRY_COMPARE(value("width"), 720);
    QCOMPARE(value("height"), 76);
    QVERIFY(set("edge", "top"));
    QCOMPARE(value("width"), 720);
    QCOMPARE(value("height"), 76);
    QVERIFY2(apply(), qPrintable(popup->property("studioError").toString()));
    QCOMPARE(registry->panelValue("top", "edge").toString(), QStringLiteral("top"));
    QCOMPARE(registry->panelValue("top", "width").toInt(), 720);
    QCOMPARE(registry->panelValue("top", "height").toInt(), 76);
}

// On a Plasma-held edge panel that hides at times, Panel Studio says in one
// orange line what Plasma cuts (icons over their stands, holographic icons
// in their light), on Panels > Behavior, Pedestals and Icons > Hologram, and
// offers the panel menu's own "Make it an Arch Dock bar" under it. Never on
// a panel always shown, switched off, a bar or a free panel.
void PanelWindowCapabilityTest::studioSaysWhatPlasmaCutsOnAHidingPanel()
{
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + "/qml-imports");
    PanelWindow backend(engine);
    auto *registry = qobject_cast<PanelRegistry *>(engine.rootContext()
        ->contextProperty("panelRegistry").value<QObject *>());
    QVERIFY(registry);
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../qml/runtime/SettingsPopup.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const auto apply = [&](const QString &panel, const QVariantMap &values) {
        const QVariantMap result = backend.applyPanelSettingsTransaction(
            panel, registry->panelDefinition(panel)->settingsRevision, values);
        if (!result.value("success").toBool())
            qWarning() << "refused" << panel << values << result.value("errorCode").toString();
        return result.value("success").toBool();
    };
    const auto toList = [](const QVariant &value) {
        return value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toList() : value.toList();
    };
    const auto rowsOf = [&](QObject *popup) {
        QVariant rows;
        QMetaObject::invokeMethod(popup, "rowsForCurrentPage", Q_RETURN_ARG(QVariant, rows));
        return toList(rows);
    };
    const auto pageRows = [&](const QString &panel, int section, int tab) {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", panel}, {"mainTabIndex", section}, {"subTabIndex", tab}}));
        return popup ? rowsOf(popup.get()) : QVariantList{};
    };
    struct Line { int index = -1; QString text; bool offered = false; };
    const auto lineIn = [](const QVariantList &rows) {
        Line found;
        int count = 0;
        for (int index = 0; index < rows.size(); ++index)
        {
            const QVariantMap row = rows.at(index).toMap();
            if (row.value("kind").toString() == QLatin1String("notice") && row.value("warning").toBool()
                && row.value("text").toString().contains(QLatin1String("Plasma cuts off")))
            {
                ++count;
                found.index = index;
                found.text = row.value("text").toString();
                const QVariantMap next = rows.value(index + 1).toMap();
                found.offered = next.value("kind").toString() == QLatin1String("action")
                    && next.value("action").toString() == QLatin1String("move-into-bar")
                    && next.value("buttonText").toString() == QLatin1String("Make it an Arch Dock bar");
            }
        }
        if (count > 1) found.index = -2;
        return found;
    };
    const auto keyIndex = [](const QVariantList &rows, const QString &key) {
        for (int index = 0; index < rows.size(); ++index)
            if (rows.at(index).toMap().value("key").toString() == key)
                return index;
        return -1;
    };
    // Panels > Behavior, Pedestals, Icons > Hologram.
    const int behaviorSection = 1, behaviorTab = 3, standsSection = 4, standsTab = 0, hologramSection = 2,
              hologramTab = 6;

    // With ARCHDOCK_SCENE_EVIDENCE_DIR set, the bottom panel's pages are saved
    // as Panel Studio shows them, hiding with stands and with holograms, for
    // the report's pictures.
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (!evidence.isEmpty())
    {
        const auto save = [&](const QString &name, int section, int tab) {
            std::unique_ptr<QObject> popup(component.createWithInitialProperties({
                {"selectedPanelId", "bottom"}, {"mainTabIndex", section}, {"subTabIndex", tab}}));
            auto *window = qobject_cast<QQuickWindow *>(popup.get());
            if (!window) return;
            window->show();
            if (!QTest::qWaitForWindowExposed(window)) return;
            QTest::qWait(600);
            window->grabWindow().save(QDir(evidence).filePath(name + QStringLiteral(".png")));
        };
        QVERIFY(apply("bottom", {{"visible", true}, {"visibilityMode", "dodge"}, {"pedestalShape", "disc"},
                                 {"hologramIcons", false}}));
        save(QStringLiteral("studio-behavior-stands"), behaviorSection, behaviorTab);
        save(QStringLiteral("studio-pedestals-stands"), standsSection, standsTab);
        QVERIFY(apply("bottom", {{"hologramIcons", true}}));
        save(QStringLiteral("studio-hologram-icons"), hologramSection, hologramTab);
        QVERIFY(apply("bottom", {{"hologramIcons", false}}));
    }

    // Each edge, hiding, with stands: the same line on Behavior and
    // Pedestals, right after the setting it is about, with the offer.
    QString firstText;
    const QString left = registry->addPanel(QStringLiteral("left"), QStringLiteral("launcher"));
    QVERIFY(!left.isEmpty());
    for (const QString &panel : {QStringLiteral("bottom"), QStringLiteral("top"), left})
    {
        QVERIFY(apply(panel, {{"visible", true}, {"visibilityMode", "dodge"}, {"pedestalShape", "disc"},
                              {"hologramIcons", false}}));
        const QVariantList behavior = pageRows(panel, behaviorSection, behaviorTab);
        const Line onBehavior = lineIn(behavior);
        QVERIFY2(onBehavior.index >= 0, qPrintable(panel + QStringLiteral(": no single line on Behavior")));
        QCOMPARE(onBehavior.index, keyIndex(behavior, "visibilityMode") + 1);
        QVERIFY(onBehavior.text.contains(QLatin1String("icons over their stands")));
        QVERIFY(onBehavior.text.contains(QLatin1String("As an Arch Dock bar")));
        QVERIFY(onBehavior.offered);
        if (firstText.isEmpty()) firstText = onBehavior.text;
        QCOMPARE(onBehavior.text, firstText);
        const QVariantList stands = pageRows(panel, standsSection, standsTab);
        const Line onStands = lineIn(stands);
        QVERIFY2(onStands.index >= 0, qPrintable(panel + QStringLiteral(": no single line on Pedestals")));
        QCOMPARE(onStands.index, keyIndex(stands, "pedestalShape") + 1);
        QVERIFY(onStands.offered);
        QCOMPARE(lineIn(pageRows(panel, hologramSection, hologramTab)).index, -1);
    }

    // Holographic icons in their light: on all three pages; without stands,
    // not on Pedestals; without their light and stands, nowhere.
    QVERIFY(apply("bottom", {{"hologramIcons", true}}));
    for (const auto &[section, tab] : {std::pair{behaviorSection, behaviorTab}, std::pair{standsSection, standsTab},
                                       std::pair{hologramSection, hologramTab}})
    {
        const Line line = lineIn(pageRows("bottom", section, tab));
        QVERIFY2(line.index >= 0 && line.text.contains(QLatin1String("holographic icons")),
                 qPrintable(QStringLiteral("page %1,%2: %3").arg(section).arg(tab).arg(line.text)));
    }
    const QVariantList hologramPage = pageRows("bottom", hologramSection, hologramTab);
    QCOMPARE(lineIn(hologramPage).index, keyIndex(hologramPage, "hologramIcons") + 1);
    QVERIFY(apply("bottom", {{"pedestalShape", "none"}}));
    QCOMPARE(lineIn(pageRows("bottom", standsSection, standsTab)).index, -1);
    QVERIFY(lineIn(pageRows("bottom", behaviorSection, behaviorTab)).index >= 0);
    QVERIFY(apply("bottom", {{"hologramBeam", false}}));
    QCOMPARE(lineIn(pageRows("bottom", behaviorSection, behaviorTab)).index, -1);
    QCOMPARE(lineIn(pageRows("bottom", hologramSection, hologramTab)).index, -1);
    QVERIFY(apply("bottom", {{"hologramBeam", true}, {"hologramIcons", false}, {"pedestalShape", "disc"}}));

    // Every mode that hides; none while always shown or switched off.
    for (const QString &mode : {QStringLiteral("auto-hide"), QStringLiteral("cover")})
    {
        QVERIFY(apply("bottom", {{"visibilityMode", mode}}));
        QVERIFY2(lineIn(pageRows("bottom", behaviorSection, behaviorTab)).index >= 0, qPrintable(mode));
    }
    QVERIFY(apply("bottom", {{"visibilityMode", "always"}}));
    QCOMPARE(lineIn(pageRows("bottom", behaviorSection, behaviorTab)).index, -1);
    QVERIFY(apply("bottom", {{"visibilityMode", "dodge"}, {"visible", false}}));
    QCOMPARE(lineIn(pageRows("bottom", behaviorSection, behaviorTab)).index, -1);
    QVERIFY(apply("bottom", {{"visible", true}}));

    // A bar and a free panel: no line; the action does nothing there.
    const QString bar = backend.createBar("top", "launcher");
    QVERIFY(!bar.isEmpty());
    const QString free = registry->addFreePanel();
    for (const QString &panel : {bar, free})
    {
        QVERIFY(apply(panel, {{"visibilityMode", "dodge"}, {"pedestalShape", "disc"}}) || panel == free);
        QCOMPARE(lineIn(pageRows(panel, behaviorSection, behaviorTab)).index, -1);
        QCOMPARE(lineIn(pageRows(panel, standsSection, standsTab)).index, -1);
    }
    {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", free}}));
        QVERIFY(popup);
        const auto revision = registry->panelDefinition(free)->settingsRevision;
        QMetaObject::invokeMethod(popup.get(), "performStudioAction", Q_ARG(QVariant, "move-into-bar"),
                                  Q_ARG(QVariant, QVariantMap{}));
        QVERIFY(popup->property("studioError").toString().isEmpty());
        QCOMPARE(registry->panelDefinition(free)->settingsRevision, revision);
    }

    // Bars that cannot hide: the line says only what is cut, with no offer,
    // and the action does nothing.
    backend.setBarsCanHideForTesting(false);
    {
        const Line line = lineIn(pageRows("bottom", behaviorSection, behaviorTab));
        QVERIFY(line.index >= 0);
        QVERIFY(!line.text.contains(QLatin1String("As an Arch Dock bar")));
        QVERIFY(!line.offered);
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"}}));
        QVERIFY(popup);
        const auto revision = registry->panelDefinition("bottom")->settingsRevision;
        QMetaObject::invokeMethod(popup.get(), "performStudioAction", Q_ARG(QVariant, "move-into-bar"),
                                  Q_ARG(QVariant, QVariantMap{}));
        QVERIFY(popup->property("studioError").toString().isEmpty());
        QCOMPARE(registry->panelDefinition("bottom")->settingsRevision, revision);
        QCOMPARE(registry->panelValue("bottom", "edgeHost").toString(), QStringLiteral("plasma"));
    }
    backend.setBarsCanHideForTesting(true);

    // A hiding mode chosen in Panel Studio shows the line at once, without
    // the offer while the change waits for Apply; the action does nothing
    // then. Set back, the line goes.
    QVERIFY(apply("bottom", {{"visibilityMode", "always"}}));
    {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", "bottom"}, {"mainTabIndex", behaviorSection}, {"subTabIndex", behaviorTab}}));
        QVERIFY(popup);
        QCOMPARE(lineIn(rowsOf(popup.get())).index, -1);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "visibilityMode"}, {"scope", "panel"}})), Q_ARG(QVariant, "auto-hide")));
        QVERIFY(popup->property("hasPendingChanges").toBool());
        const Line drafted = lineIn(rowsOf(popup.get()));
        QVERIFY(drafted.index >= 0);
        QVERIFY(!drafted.offered);
        const auto revision = registry->panelDefinition("bottom")->settingsRevision;
        QMetaObject::invokeMethod(popup.get(), "performStudioAction", Q_ARG(QVariant, "move-into-bar"),
                                  Q_ARG(QVariant, QVariantMap{}));
        QVERIFY(popup->property("studioError").toString().isEmpty());
        QCOMPARE(registry->panelDefinition("bottom")->settingsRevision, revision);
        QVERIFY(QMetaObject::invokeMethod(popup.get(), "setFieldValue",
            Q_ARG(QVariant, (QVariantMap{{"key", "visibilityMode"}, {"scope", "panel"}})), Q_ARG(QVariant, "always")));
        QCOMPARE(lineIn(rowsOf(popup.get())).index, -1);
    }
    QVERIFY(apply("bottom", {{"visibilityMode", "dodge"}}));

    // The offer calls the panel menu's own move (never the new-bar path):
    // here, with no Plasma panel to move, it says it could not.
    {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({{"selectedPanelId", "bottom"}}));
        QVERIFY(popup);
        const auto revision = registry->panelDefinition("bottom")->settingsRevision;
        QMetaObject::invokeMethod(popup.get(), "performStudioAction", Q_ARG(QVariant, "move-into-bar"),
                                  Q_ARG(QVariant, QVariantMap{}));
        QCOMPARE(popup->property("studioError").toString(), QStringLiteral("%1 could not be made an Arch Dock bar.")
                     .arg(registry->panelName("bottom")));
        QCOMPARE(registry->panelValue("bottom", "edgeHost").toString(), QStringLiteral("plasma"));
        QCOMPARE(registry->panelDefinition("bottom")->settingsRevision, revision);
    }
    const QString popupSource = sourceText(QStringLiteral("qml/runtime/SettingsPopup.qml")).simplified();
    QVERIFY(popupSource.contains(QStringLiteral("panelController.moveEdgePanelIntoBar(selectedPanelId)")));
    QCOMPARE(popupSource.count(QStringLiteral("showEdgePanelAsBar(")), 1);

    // Moved into a bar, the line and the offer go.
    {
        std::unique_ptr<QObject> popup(component.createWithInitialProperties({
            {"selectedPanelId", left}, {"mainTabIndex", behaviorSection}, {"subTabIndex", behaviorTab}}));
        QVERIFY(popup);
        QVERIFY(lineIn(rowsOf(popup.get())).index >= 0);
        QVERIFY(registry->updatePanelChecked(left, {{"edgeHost", "bar"}}));
        QTRY_COMPARE(lineIn(rowsOf(popup.get())).index, -1);
    }
}

#include "PanelWindowCapabilityTest.moc"
