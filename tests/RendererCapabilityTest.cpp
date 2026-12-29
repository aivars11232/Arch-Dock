#include "RendererBuildConfig.h"
#include "themes/LookPalette.h"
#include "themes/ThemePackage.h"

#include <QLineF>
#include <QSignalSpy>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSValue>
#include <QtMath>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QPointingDevice>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQmlListReference>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QVector3D>
#include <QWheelEvent>
#include <QWindow>
#include <QMatrix4x4>
#include <QPolygonF>
#include <QQuaternion>
#include <QVector2D>
#include <QtTest>
#include <QElapsedTimer>

#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

namespace
{
QString importRoot()
{
    return qEnvironmentVariable("ARCHDOCK_RENDERING_IMPORT_ROOT",
                                QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
}

QVariantMap capability(QObject *scene)
{
    const QVariant value = scene->property("true3DCapability");
    return value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
}

QVariant plainValue(const QVariant &value)
{
    return value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant() : value;
}

QObject *objectValue(const QVariant &value)
{
    return value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toQObject() : value.value<QObject *>();
}

// A plain generated look that may be drawn in 3D, as the 3D scene tests use.
QVariantMap proceduralLookTheme()
{
    return {
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
        {QStringLiteral("id"), QStringLiteral("procedural-look")},
        {QStringLiteral("name"), QStringLiteral("Procedural look")},
        {QStringLiteral("capabilities"), QVariantMap{
            {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
            {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
            {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}},
        {QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}}},
        {QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}}}};
}

// A shipped icon animation by its id.
QVariantMap builtinAnimationProfile(const QString &id)
{
    QFile catalog(QFINDTESTDATA("../data/animation-profiles/builtin-animation-profiles.json"));
    if (!catalog.open(QIODevice::ReadOnly))
        return {};
    const auto profiles = QJsonDocument::fromJson(catalog.readAll()).object()
        .toVariantMap().value(QStringLiteral("animationProfiles")).toList();
    for (const QVariant &profile : profiles)
        if (profile.toMap().value(QStringLiteral("id")).toString() == id)
            return profile.toMap();
    return {};
}

// Keep the native pixel/geometry oracle independent of the QML helper. The
// public Camera overload reads the renderer's projection; View3D's overload
// writes that shared projection while the threaded renderer can be using it.
// A scene position in the panel's own coordinates, as the renderer maps it
// for input (PanelScene3D.projectScenePoint): through the camera's own frame.
// Qt's camera viewport mapping keeps a projection from before the view last
// changed shape, and the view is drawn past the panel's box by margins that
// change as the scene does; the pixel checks below compare this mapping
// with what is drawn.
bool projectScenePoint(QObject *view, const QVector3D &position, QVector3D &point)
{
    auto *item = qobject_cast<QQuickItem *>(view);
    QObject *renderer = item ? item->parentItem() : nullptr;
    QVariant mapped;
    if (!renderer || !QMetaObject::invokeMethod(renderer, "projectScenePoint",
        Q_RETURN_ARG(QVariant, mapped), Q_ARG(QVariant, QVariant::fromValue(position)))) return false;
    point = mapped.value<QVector3D>();
    return std::isfinite(point.x()) && std::isfinite(point.y());
}

// The 3D view's picture, cropped to the panel's box: the view is drawn past
// the box by its margins (PanelScene3D.drawnBounds), and the tests measure in
// the panel's own coordinates.
QImage panelPixels(QQuickItem *view)
{
    const auto grab = view ? view->grabToImage() : nullptr;
    if (!grab)
        return {};
    QSignalSpy ready(grab.get(), &QQuickItemGrabResult::ready);
    if (!ready.wait(5000))
        return {};
    const QImage image = grab->image();
    auto *panel = view->parentItem();
    if (!panel)
        return image;
    const double scale = image.width() / std::max(1.0, view->width());
    return image.copy(qRound(-view->x() * scale), qRound(-view->y() * scale),
                      qRound(panel->width() * scale), qRound(panel->height() * scale));
}

// Each missing-module case runs in a separate process: another engine cannot
// leave a registered optional plugin behind and accidentally satisfy it.
class MissingModule final : public QQmlAbstractUrlInterceptor
{
public:
    int blockedUrls = 0;
    QUrl intercept(const QUrl &url, DataType) override
    {
        // Arch Dock's own 3D module as well: it is linked to Qt Quick 3D and
        // cannot be loaded where that is missing.
        if (url.path().contains(QStringLiteral("/QtQuick3D/")) ||
            url.path().contains(QStringLiteral("/QtQuick3D.")) ||
            url.path().contains(QStringLiteral("/ArchDock/Decorations3D")))
        {
            ++blockedUrls;
            return QUrl(QStringLiteral("file:///__archdock_missing_module__/qmldir"));
        }
        return url;
    }
};

// A free ring of icons in 3D on a dark desktop, its look to be changed as it
// is seen; still unless told otherwise.
struct HologramScene
{
    QQmlEngine engine;
    QQuickWindow window;
    std::unique_ptr<QObject> object;
    QQuickItem *renderer = nullptr;
    void look(const QVariantMap &values)
    {
        QVariantMap look = start;
        look.insert(values);
        object->setProperty("look", look);
    }
    QVariantMap start;
};

// The motions running in `item` and all that is in it, for a message.
QStringList movingParts(QQuickItem *item)
{
    QStringList parts;
    for (const QObject *child : item->findChildren<QObject *>())
        if (child->property("running").toBool())
            parts << QStringLiteral("%1 of %2").arg(QString::fromLatin1(child->metaObject()->className()),
                child->parent() ? QString::fromLatin1(child->parent()->metaObject()->className()) + QLatin1Char(' ')
                                      + child->parent()->objectName() : QString());
    for (QQuickItem *part : item->childItems())
        parts << movingParts(part);
    parts.removeDuplicates();
    return parts;
}

// How many pictures a window draws by itself in `time` milliseconds.
int framesDrawn(QQuickWindow &window, int time)
{
    QSignalSpy drawn(&window, &QQuickWindow::frameSwapped);
    QTest::qWait(time);
    return int(drawn.size());
}

std::unique_ptr<HologramScene> hologramScene(const QVariantMap &look, const QString &icon, int count)
{
    auto scene = std::make_unique<HologramScene>();
    scene->start = look;
    scene->engine.addImportPath(importRoot());
    QQmlComponent component(&scene->engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            property var look: ({})
            property bool still: true
            property string icon: ""
            property int count: 0
            property bool bare: false
            panelDefinition: Object.assign({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                iconTilesEnabled: false, scene3DQuality: "medium", iconSize: 48, spacing: 8, layoutPadding: 14,
                scene3DTransitions: false, scene3DIconDepth: 0, scene3DCameraPitch: 25}, look)
            animationProfiles: ({reducedMotion: still})
            entryDelegateContext: ({hostKind: look.screenEdge ? "native" : "free"})
            panelThickness: look.screenEdge ? 76 : 0
            orderedEntries: Array.from({length: bare ? 3 : count}, function(unused, index) {
                return bare ? {id: "bare-place-" + index, placeholder: true}
                    : {id: "entry-" + index, displayName: "Entry " + index, iconName: icon}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/HologramSceneConsumer.qml")));
    scene->window.setColor(QColor(24, 32, 48));
    scene->object.reset(component.createWithInitialProperties({{QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("look"), look}, {QStringLiteral("icon"), icon}, {QStringLiteral("count"), count}}));
    auto *item = qobject_cast<QQuickItem *>(scene->object.get());
    if (!item)
    {
        qWarning().noquote() << component.errorString();
        return nullptr;
    }
    item->setParentItem(scene->window.contentItem());
    scene->window.resize(qCeil(item->width()), qCeil(item->height()));
    scene->window.show();
    if (!QTest::qWaitForWindowExposed(&scene->window)
        || !QTest::qWaitFor([&]() { return item->property("effectiveRendererTier").toString()
                                        == look.value(QStringLiteral("rendererTier"), QStringLiteral("true3d")).toString(); }))
    {
        qWarning().noquote() << "the window" << (scene->window.isExposed() ? "shows" : "does not show") << scene->window.size()
                             << "drawn as" << item->property("effectiveRendererTier").toString()
                             << item->property("fallbackReason").toString();
        return nullptr;
    }
    scene->renderer = qobject_cast<QQuickItem *>(objectValue(item->property("activeSurfaceRenderer")));
    return scene;
}
}

class RendererCapabilityTest final : public QObject
{
    Q_OBJECT

private slots:
    void windowInputShapeLetsGoAsAsked()
    {
        // A pointer area clears its window's mask when it lets go of the
        // window, unless it is told to leave its last area in place, as the
        // dock does for a Plasma panel's window (Plasma places the panel's
        // popups by that mask and sets its own again later).
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        for (const bool clears : {true, false})
        {
            QQmlComponent component(&engine);
            component.setData(R"(
                import QtQuick
                import ArchDock.Input 1.0
                WindowInputShape { rects: [Qt.rect(0, 0, 120, 40)] }
            )", QUrl());
            QVERIFY2(component.isReady(), qPrintable(component.errorString()));
            QWindow window;
            window.resize(200, 60);
            std::unique_ptr<QObject> shape(component.create());
            QVERIFY(shape);
            const QRegion area(0, 0, 120, 40);
            const QRegion released = clears ? QRegion() : area;
            QVERIFY(shape->setProperty("clearsWhenReleased", clears));
            QVERIFY(shape->setProperty("window", QVariant::fromValue(&window)));
            QCOMPARE(window.mask(), area);
            QVERIFY(shape->setProperty("window", QVariant::fromValue<QWindow *>(nullptr)));
            QCOMPARE(window.mask(), released);
            QVERIFY(shape->setProperty("window", QVariant::fromValue(&window)));
            QCOMPARE(window.mask(), area);
            shape.reset();
            QCOMPARE(window.mask(), released);
        }
    }

    void wheelSourcesPreserveNotchesAndSmoothPixels()
    {
        // A real notch remains a notch even when Wayland also supplies
        // pixels. A synthesized smooth event keeps its pixel travel, including
        // continuous devices that do not provide scroll phases.
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import "inputs" as Inputs
            Item {
                width: 240; height: 160
                property alias contentY: view.contentY
                Flickable {
                    id: view
                    anchors.fill: parent
                    contentWidth: width; contentHeight: 800
                }
                Inputs.ScrollInput {
                    flickables: [view]
                    verticalNotch: 60
                    verticalPixelScale: 0.4
                }
            }
        )", QUrl::fromLocalFile(importRoot() + "/ArchDock/Rendering/WheelConsumer.qml"));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.create());
        auto *item = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(item);
        item->setParentItem(window.contentItem());
        window.resize(240, 160);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto send = [&](Qt::MouseEventSource source, Qt::ScrollPhase phase, int angle,
                              const QPointingDevice *device = nullptr) {
            item->setProperty("contentY", 0);
            const QPointF point(50, 50);
            QWheelEvent event(point, window.mapToGlobal(point.toPoint()), QPoint(0, -15),
                QPoint(0, angle), Qt::NoButton, Qt::NoModifier, phase, false, source,
                device ? device : QPointingDevice::primaryPointingDevice());
            QCoreApplication::sendEvent(&window, &event);
        };
        send(Qt::MouseEventNotSynthesized, Qt::NoScrollPhase, -120);
        QTRY_COMPARE(item->property("contentY").toDouble(), 60.0);
        send(Qt::MouseEventSynthesizedBySystem, Qt::NoScrollPhase, -180);
        QTRY_COMPARE(item->property("contentY").toDouble(), 6.0);
        send(Qt::MouseEventSynthesizedBySystem, Qt::ScrollUpdate, -180);
        QTRY_COMPARE(item->property("contentY").toDouble(), 6.0);
        QPointingDevice seat(QStringLiteral("opaque Wayland seat"), 1,
            QInputDevice::DeviceType::TouchPad, QPointingDevice::PointerType::Finger,
            QInputDevice::Capability::Position | QInputDevice::Capability::Scroll
                | QInputDevice::Capability::PixelScroll, 1, 0);
        send(Qt::MouseEventNotSynthesized, Qt::NoScrollPhase, -120, &seat);
        QTRY_COMPARE(item->property("contentY").toDouble(), 60.0);
        send(Qt::MouseEventSynthesizedBySystem, Qt::NoScrollPhase, -180, &seat);
        QTRY_COMPARE(item->property("contentY").toDouble(), 6.0);
    }

    // The 3D icons are made from the panel's own rows, the flat delegates'
    // rows: an entry added before the others adds one node, and every other
    // node keeps its item and moves with it; two entries with one id stay
    // two, each with its own item.
    void entryNodesFollowTheirRows()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // The private RHI invocation is the real scene gate.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(themeRoot
            + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyph = QUrl::fromLocalFile(QFINDTESTDATA("data/truth-glyph-logo.svg")).toString();
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, layoutPadding: 10,
                                   scene3DIconDepth: 0})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}})
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/RowsConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const auto entries = [&glyph](const QStringList &ids) {
            QVariantList result;
            for (const QString &id : ids)
                result.append(QVariantMap{{"id", id}, {"displayName", id}, {"iconName", glyph}});
            return result;
        };
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("orderedEntries"), entries({"one", "two"})}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        const auto evaluate = [renderer](const QString &text) {
            QQmlExpression expression(qmlContext(renderer), renderer, text);
            return expression.evaluate();
        };
        const auto itemAt = [scene](int index) {
            QVariant item;
            QMetaObject::invokeMethod(scene, "entryItemAt", Q_RETURN_ARG(QVariant, item), Q_ARG(QVariant, index));
            return objectValue(item);
        };
        const auto node = [&evaluate](int index) {
            return objectValue(evaluate(QStringLiteral("worldEntries.objectAt(%1)").arg(index)));
        };
        const auto nodesMatch = [&](int count) {
            if (evaluate(QStringLiteral("worldEntries.count")).toInt() != count) return false;
            for (int index = 0; index < count; ++index)
                if (!node(index) || !itemAt(index) || objectValue(node(index)->property("entry")) != itemAt(index))
                    return false;
            return true;
        };
        QCOMPARE(objectValue(evaluate(QStringLiteral("worldEntries.model"))),
                 objectValue(scene->property("entryRowModel")));
        QTRY_VERIFY(nodesMatch(2));
        QPointer<QObject> one = node(0), two = node(1);

        scene->setProperty("orderedEntries", entries({"zero", "one", "two"}));
        QTRY_VERIFY(nodesMatch(3));
        QCOMPARE(node(1), one.data());
        QCOMPARE(node(2), two.data());
        QPointer<QObject> zero = node(0);

        // Moved, not side by side: each node goes with its entry, and its
        // place is its own entry's.
        scene->setProperty("orderedEntries", entries({"two", "zero", "one"}));
        QTRY_VERIFY(nodesMatch(3));
        QCOMPARE(node(0), two.data());
        QCOMPARE(node(1), zero.data());
        QCOMPARE(node(2), one.data());
        for (int index = 0; index < 3; ++index)
            QVERIFY(evaluate(QStringLiteral("worldEntries.objectAt(%1).rect.entryKey === worldEntries.objectAt(%1).entryKey")
                                 .arg(index)).toBool());

        // Two entries with one id stay two, each with its own item.
        scene->setProperty("orderedEntries", entries({"one", "one"}));
        QTRY_VERIFY(nodesMatch(2));
        QCOMPARE(objectValue(node(0)->property("entry"))->property("entryKey").toString(), QStringLiteral("one"));
        QCOMPARE(objectValue(node(1)->property("entry"))->property("entryKey").toString(),
                 QStringLiteral("one") + QChar(1) + QStringLiteral("2"));
    }

    void realScenePixelsQualityAndFallback_data()
    {
        QTest::addColumn<QString>("themeId");
        QTest::newRow("cyan") << QStringLiteral("mesh-platform-cyan");
        QTest::newRow("orange") << QStringLiteral("arc-platform-orange");
    }

    void realScenePixelsQualityAndFallback()
    {
        QFETCH(QString, themeId);
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // The private RHI invocation below is the real scene gate.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(themeRoot
            + QStringLiteral("/") + themeId + QStringLiteral("/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        QVariantMap theme = package.package->runtimeProjection();
        // A private XDG session need not have a desktop icon theme configured.
        // Use a drawn icon of the test data (a logo: a triangle with a ring
        // round it, an icon's own kind of outline, not a plate) so this gate
        // measures mesh motion, not icon lookup, and its pictures show an
        // icon with a shape to read.
        const QString glyphFixture = QFINDTESTDATA("data/truth-glyph-logo.svg");
        QVERIFY(!glyphFixture.isEmpty());
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                if (!warning.description().contains(QStringLiteral("/nonexistent/archdock-scene-texture.svg")))
                    unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, layoutPadding: 10,
                                   panelMotionTarget: "panel", scene3DIconDepth: 0})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}, {id: "collapse-radial", available: true}]})
                orderedEntries: [{id: "one", displayName: "One", iconName: glyphFixture},
                                 {id: "two", displayName: "Two", iconName: glyphFixture}]
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/SceneConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        QVERIFY(capability(scene).value(QStringLiteral("rendererAvailable")).toBool());
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        const int meshTriangles = theme.value("scene3DResources").toMap()
            .value("mesh").toMap().value("indexes").toList().size() / 3;
        // The platform and its two declared panel parts, and per entry: a
        // glyph and a tile quad (2 + 2), the theme's icon base and its
        // declared entry part (one platform mesh each). A new panel has no
        // stands.
        const int expectedTriangles = meshTriangles * 7 + 2 * (2 + 2);
        QCOMPARE(renderer->property("triangleCount").toInt(), expectedTriangles);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 2);
        const QVariant geometry = plainValue(scene->property("entryRects"));
        const auto projectionMatches = [&]() {
            const auto rects = plainValue(scene->property("entryRects")).toList();
            const auto projected = plainValue(renderer->property("projectedEntryGeometry")).toList();
            auto *view = objectValue(renderer->property("viewport"));
            if (!view || rects.size() != projected.size() || rects.isEmpty()) return false;
            for (int i = 0; i < rects.size(); ++i) {
                const auto bounds = rects[i].toMap();
                const auto output = projected[i].toMap();
                auto *glyph = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-%1").arg(i));
                QVector3D center;
                if (!glyph || !projectScenePoint(view, glyph->property("scenePosition").value<QVector3D>(), center)) return false;
                for (const auto &key : {"x", "y", "width", "height"})
                    if (qAbs(bounds.value(key).toDouble() - output.value(key).toDouble()) > 1) return false;
                if (qAbs(center.x() - output.value("centerX").toDouble()) > 1
                    || qAbs(center.y() - output.value("centerY").toDouble()) > 1) return false;
            }
            return true;
        };
        const auto pixels = [scene]() -> QImage
        {
            auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
            if (!renderer)
                return {};
            auto *viewport = qobject_cast<QQuickItem *>(objectValue(renderer->property("viewport")));
            return viewport ? panelPixels(viewport) : QImage();
        };
        QTest::qWait(200); // Allow the asynchronous icon source to reach the mesh texture.
        const QImage first = pixels();
        QVERIFY(!first.isNull());
        const QString evidenceRoot = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        const QString evidence = themeId == QStringLiteral("arc-platform-orange") && !evidenceRoot.isEmpty()
            ? QDir(evidenceRoot).filePath(QStringLiteral("orange")) : evidenceRoot;
        if (!evidence.isEmpty()) QVERIFY(QDir().mkpath(evidence));
        if (!evidence.isEmpty())
            QVERIFY(first.save(QDir(evidence).filePath(QStringLiteral("mesh-scene.png"))));
        int checkedIcons = 0;
        QObject *viewport = objectValue(renderer->property("viewport"));
        QVector3D hole;
        QVERIFY(projectScenePoint(viewport, QVector3D(0, 0, renderer->property("platformTop").toDouble()), hole));
        QVariant holeHit;
        QVERIFY(QMetaObject::invokeMethod(renderer, "containsInputPoint", Q_RETURN_ARG(QVariant, holeHit),
            Q_ARG(QVariant, QVariant(QPointF(hole.x(), hole.y())))));
        QVERIFY2(!holeHit.toBool(), "The empty ring centre must pass through native input");
        for (QObject *model : renderer->findChildren<QObject *>())
        {
            if (!model->objectName().startsWith(QStringLiteral("mesh-entry-"))
                || model->objectName().startsWith(QStringLiteral("mesh-entry-part-")))
                continue;
            const int index = model->objectName().mid(QStringLiteral("mesh-entry-").size()).toInt();
            const QVariantMap expected = plainValue(renderer->property("projectedEntryGeometry")).toList()[index].toMap();
            model = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-%1").arg(index));
            QVERIFY(model);
            const QVector3D position = model->property("scenePosition").value<QVector3D>();
            QVector3D projected;
            QVERIFY(projectScenePoint(viewport, position, projected));
            QVERIFY2(qAbs(projected.x() - expected.value(QStringLiteral("centerX")).toDouble()) < 1,
                qPrintable(QStringLiteral("Mesh x=%1, logical x=%2").arg(projected.x())
                    .arg(expected.value(QStringLiteral("centerX")).toDouble())));
            QVERIFY2(qAbs(projected.y() - expected.value(QStringLiteral("centerY")).toDouble()) < 1,
                qPrintable(QStringLiteral("Mesh y=%1, logical y=%2").arg(projected.y())
                    .arg(expected.value(QStringLiteral("centerY")).toDouble())));
            int glyphPixels = 0;
            const int radius = expected.value(QStringLiteral("width")).toInt() / 2;
            for (int y = qMax(0, qRound(projected.y()) - radius);
                 y < qMin(first.height(), qRound(projected.y()) + radius); ++y)
                for (int x = qMax(0, qRound(projected.x()) - radius);
                     x < qMin(first.width(), qRound(projected.x()) + radius); ++x) {
                    const QColor color = first.pixelColor(x, y);
                    // The logo's blues (#2458b0, #3a86e0) are distinct from
                    // the light cyan platform and from the orange one.
                    glyphPixels += color.alpha() > 32 && color.blueF() > 0.55
                        && color.redF() < 0.35 && color.greenF() < 0.6
                        && color.blueF() > color.greenF() + 0.1;
                }
            // Fewer for a picture drawn smaller in its bubble.
            const double share = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index))
                ->property("iconShare").toDouble();
            QVERIFY2(glyphPixels > 100 * share * share, qPrintable(QStringLiteral(
                "Entry %1 glyph was covered by the platform: %2 visible pixels")
                .arg(model->objectName()).arg(glyphPixels)));
            ++checkedIcons;
        }
        QCOMPARE(checkedIcons, 2);
        int visiblePixels = 0;
        for (int y = 0; y < first.height(); ++y)
            for (int x = 0; x < first.width(); ++x)
                if (first.pixelColor(x, y).alpha() > 32)
                    ++visiblePixels;
        QVERIFY2(visiblePixels > 1000, qPrintable(QStringLiteral("Only %1 mesh pixels").arg(visiblePixels)));
        auto tiltedDefinition = plainValue(scene->property("panelDefinition")).toMap();
        // The light round a tile: in its own colour, else in the one chosen
        // for the tile's border; the border's own grey leaves it light blue.
        for (const auto &[light, border, red, blue] : {std::tuple{"", "#94a3b8", 0.5, 1.0}, {"", "#ff0000", 1.0, 0.0}, {"#00ff00", "#ff0000", 0.0, 0.0}}) {
            tiltedDefinition.insert(QStringLiteral("iconTileGlowColor"), light);
            tiltedDefinition.insert(QStringLiteral("iconTileBorderColor"), border);
            scene->setProperty("panelDefinition", tiltedDefinition);
            const auto part = [&](int index) { return plainValue(renderer->property("tileGlowRgb")).toList().value(index).toDouble(); };
            QTRY_COMPARE(part(0), red);
            QCOMPARE(part(2), blue);
        }
        for (const double pitch : {10.0, -35.0}) {
            tiltedDefinition.insert(QStringLiteral("scene3DCameraPitch"), pitch);
            scene->setProperty("panelDefinition", tiltedDefinition);
            QTRY_COMPARE(plainValue(renderer->property("sceneDefinition")).toMap()
                .value(QStringLiteral("cameraPitch")).toDouble(), pitch);
            QTest::qWait(100);
            const auto tilted = pixels();
            QVERIFY(!tilted.isNull());
            QVERIFY(tilted != first);
            QTRY_VERIFY(projectionMatches());
            QVERIFY(plainValue(scene->property("entryRects")) != geometry);
            if (!evidence.isEmpty())
                QVERIFY(tilted.save(QDir(evidence).filePath(QStringLiteral("mesh-tilt-%1.png").arg(pitch))));
        }
        // Wheel rotation moves real world-space icons between near and far
        // positions; projected size and input bounds must follow their depth.
        scene->setProperty("wheelRotationAngle", 90.0);
        QTest::qWait(150);
        QVERIFY(!pixels().isNull());
        QTRY_VERIFY(projectionMatches());
        const auto depthRects = plainValue(renderer->property("projectedEntryGeometry")).toList();
        QVERIFY(qAbs(depthRects[0].toMap().value("depth").toDouble()
            - depthRects[1].toMap().value("depth").toDouble()) > 1);
        QVERIFY(qAbs(depthRects[0].toMap().value("width").toDouble()
            - depthRects[1].toMap().value("width").toDouble()) > 1);
        if (!evidence.isEmpty()) QVERIFY(pixels().save(QDir(evidence).filePath("mesh-depth-rotation.png")));
        scene->setProperty("wheelRotationAngle", 0.0);
        QTest::qWait(100);
        const auto surfacePoint = [&](double angle) {
            const double radius = renderer->property("platformScale").toDouble() * 0.84;
            QVector3D point;
            projectScenePoint(viewport, QVector3D(radius * qCos(angle), radius * qSin(angle),
                    renderer->property("platformTop").toDouble()), point);
            return QPointF(point.x(), point.y());
        };
        const QPointF dragStart = surfacePoint(M_PI / 4);
        const QPointF dragFinish = surfacePoint(M_PI / 3);
        QTest::mouseMove(&window, dragStart.toPoint());
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, dragStart.toPoint());
        QTRY_VERIFY(scene->property("rotationDragActive").toBool());
        QTest::mouseMove(&window, dragFinish.toPoint(), 30);
        QTRY_VERIFY(qAbs(scene->property("wheelRotationAngle").toDouble()) > 5);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, dragFinish.toPoint());
        QTRY_VERIFY(!scene->property("rotationDragActive").toBool());
        const double dragged = scene->property("wheelRotationAngle").toDouble();
        QWheelEvent wheel(dragFinish, window.mapToGlobal(dragFinish.toPoint()), QPoint(), QPoint(0, 120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&window, &wheel);
        QTRY_VERIFY(scene->property("wheelRotationAngle").toDouble() != dragged);
        QTRY_VERIFY(projectionMatches());
        // A wheel step eases in over 120 ms; let it rest
        // before putting the panel back.
        QTRY_VERIFY(!scene->property("turnStepping").toBool());
        scene->setProperty("wheelRotationAngle", 0.0);
        scene->setProperty("wheelRotationTarget", 0.0);
        // With its entries travelling instead, the panel keeps
        // still and the 3D entries, their projection and their input move
        // along its track.
        {
            auto travelling = plainValue(scene->property("panelDefinition")).toMap();
            travelling.insert(QStringLiteral("panelMotionTarget"), QStringLiteral("items"));
            scene->setProperty("panelDefinition", travelling);
            QTRY_VERIFY(projectionMatches());
            const auto rested = plainValue(scene->property("entryRects"));
            QObject *entry = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-0"));
            QVERIFY(entry);
            const QVector3D stood = entry->property("position").value<QVector3D>();
            QWheelEvent travel(dragFinish, window.mapToGlobal(dragFinish.toPoint()), QPoint(), QPoint(0, 120),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&window, &travel);
            QTRY_COMPARE(scene->property("entryTravel").toDouble(), 1.0);
            QCOMPARE(scene->property("effectiveLayoutAngle").toDouble(), 0.0);
            QTRY_VERIFY(projectionMatches());
            QVERIFY(plainValue(scene->property("entryRects")) != rested);
            QVERIFY((entry->property("position").value<QVector3D>() - stood).length() > 1);
            scene->setProperty("wheelTravel", 0.0);
            scene->setProperty("wheelTravelTarget", 0.0);
            travelling.insert(QStringLiteral("panelMotionTarget"), QStringLiteral("panel"));
            scene->setProperty("panelDefinition", travelling);
            QTRY_VERIFY(projectionMatches());
        }
        // Native material editing and a folded platform must
        // change the GPU output, preserve the track and keep input projection.
        {
            const auto own = plainValue(scene->property("panelDefinition")).toMap();
            auto edited = own;
            edited.insert("scene3DTransitions", false);
            edited.insert("scene3DFloat", false);
            edited.insert("scene3DFold", 0.0);
            scene->setProperty("panelDefinition", edited);
            scene->setProperty("animationProfiles", QVariantMap{{"reducedMotion", true}});
            // Material and track captures hold hover still; the separate
            // hover gate below proves that input anchors do not breathe.
            QTest::mouseMove(&window, QPoint(0, 0));
            QTest::qWait(150);
            const auto ownPixels = pixels();
            QVERIFY(!ownPixels.isNull());
            QImage preceding = ownPixels;
            for (const QString &look : {QStringLiteral("glass"), QStringLiteral("crystal"),
                QStringLiteral("neon"), QStringLiteral("minimal"), QStringLiteral("plasma"),
                QStringLiteral("lime"), QStringLiteral("floating-glass"), QStringLiteral("metallic"),
                QStringLiteral("futuristic"), QStringLiteral("organic"), QStringLiteral("platform"),
                QStringLiteral("plate"), QStringLiteral("pedestal"), QStringLiteral("river"),
                QStringLiteral("magma")}) {
                edited.insert("scene3DMaterial", look);
                edited.insert("scene3DTexture", "theme");
                scene->setProperty("panelDefinition", edited);
                QTRY_VERIFY_WITH_TIMEOUT(renderer->property("materialTextureReady").toBool(), 5000);
                QTest::qWait(100);
                const auto material = pixels();
                QVERIFY2(!material.isNull() && material != preceding, qPrintable(look));
                if (!evidence.isEmpty()) QVERIFY(material.save(QDir(evidence).filePath("material-" + look + ".png")));
                preceding = material;
                QTRY_VERIFY(projectionMatches());
            }
            // The river and the magma: their surface flows along the band in
            // its own material, and water and lava draw differently.
            QImage flows[2];
            int flowIndex = 0;
            for (const QString &look : {QStringLiteral("river"), QStringLiteral("magma")}) {
                edited.insert("scene3DMaterial", look);
                edited.insert("scene3DTexture", "theme");
                scene->setProperty("panelDefinition", edited);
                QTRY_COMPARE(renderer->property("textureMaterial").toString(), look);
                QTRY_VERIFY(renderer->property("flowingSurface").toBool());
                QCOMPARE(renderer->property("moltenFlow").toBool(), look == QStringLiteral("magma"));
                QObject *platformNode = renderer->findChild<QObject *>(QStringLiteral("mesh-platform"));
                QVERIFY(platformNode && objectValue(platformNode->property("reliefMaterial")));
                QTRY_VERIFY_WITH_TIMEOUT(renderer->property("materialTextureReady").toBool(), 5000);
                QTest::qWait(150);
                flows[flowIndex] = pixels();
                QVERIFY2(!flows[flowIndex].isNull(), qPrintable(look));
                if (!evidence.isEmpty()) QVERIFY(flows[flowIndex].save(QDir(evidence).filePath("flow-" + look + ".png")));
                ++flowIndex;
                // The end of the flow's loop looks as its start does, though
                // half-way round it looks different: nothing jumps as the
                // loop starts over. Told by the magma, whose second layer shows
                // its own lava; the river's second layer runs the same way.
                if (look == QStringLiteral("magma"))
                {
                    QObject *flowing = objectValue(platformNode->property("reliefMaterial"));
                    const QVariant resting = flowing->property("flowOffset");
                    QVERIFY(resting.isValid());
                    const auto drawnAt = [&](double offset, const QImage &before) {
                        flowing->setProperty("flowOffset", offset);
                        QImage picture;
                        (void)QTest::qWaitFor([&]() {
                            picture = pixels();
                            return !picture.isNull() && picture != before;
                        }, 5000);
                        // Till the picture stands still.
                        (void)QTest::qWaitFor([&]() {
                            QTest::qWait(200);
                            const QImage last = picture;
                            picture = pixels();
                            return picture == last;
                        });
                        return picture;
                    };
                    const auto difference = [](const QImage &a, const QImage &b) {
                        double sum = 0;
                        for (int y = 0; y < a.height(); ++y)
                            for (int x = 0; x < a.width(); ++x)
                            {
                                const QRgb one = a.pixel(x, y), other = b.pixel(x, y);
                                sum += std::abs(qRed(one) - qRed(other)) + std::abs(qGreen(one) - qGreen(other))
                                    + std::abs(qBlue(one) - qBlue(other));
                            }
                        return sum;
                    };
                    const QImage start = drawnAt(0.0, QImage());
                    const QImage half = drawnAt(0.5, start);
                    const QImage end = drawnAt(1.0, half);
                    QVERIFY(!start.isNull() && start.size() == half.size() && start.size() == end.size());
                    const double across = difference(start, half), closing = difference(start, end);
                    QVERIFY2(across > 0 && closing < across / 10,
                             qPrintable(QStringLiteral("the loop's end differs from its start by %1, its middle by %2")
                                            .arg(closing).arg(across)));
                    flowing->setProperty("flowOffset", resting);
                }
                if (look == QStringLiteral("river")) {
                    // The water mirrors the icons: the mirror sheet holds one
                    // picture per icon, and the water changes when the mirror
                    // is taken away.
                    QTRY_VERIFY(renderer->property("waterReflections").toBool());
                    QObject *mirrorView = renderer->findChild<QObject *>(QStringLiteral("river-mirror-sheet"));
                    QVERIFY(mirrorView && mirrorView->property("width").toReal() > 0);
                    // The sheet's sprites are its visual children (a repeater's
                    // delegates are not found by object name).
                    auto *sheetItem = qobject_cast<QQuickItem *>(mirrorView);
                    QVERIFY(sheetItem);
                    const auto spriteShown = [sheetItem]() {
                        for (QQuickItem *child : sheetItem->childItems())
                            if (child->objectName() == QStringLiteral("mirror-glyph-0")) return true;
                        return false;
                    };
                    QTRY_VERIFY(spriteShown());
                    // Seen from low over the water the mirror images reach out
                    // from under the icons; from straight above the icons would
                    // cover them.
                    auto low = edited;
                    low.insert("scene3DCameraPitch", 60.0);
                    scene->setProperty("panelDefinition", low);
                    QTRY_COMPARE(renderer->property("shownPitch").toDouble(), 60.0);
                    // First without them, once the picture stands still: a
                    // slow machine draws a change later.
                    renderer->setProperty("reflectionsAllowed", false);
                    QTRY_VERIFY(!renderer->property("waterReflections").toBool());
                    QImage plain = pixels();
                    (void)QTest::qWaitFor([&]() {
                        QTest::qWait(200);
                        const QImage before = plain;
                        plain = pixels();
                        return plain == before;
                    });
                    renderer->setProperty("reflectionsAllowed", true);
                    QTRY_VERIFY(renderer->property("waterReflections").toBool());
                    QImage mirrored;
                    const bool mirrorShows = QTest::qWaitFor([&]() {
                        mirrored = pixels();
                        return !mirrored.isNull() && mirrored != plain;
                    }, 15000);
                    if (!evidence.isEmpty()) {
                        QVERIFY(plain.save(QDir(evidence).filePath("mirror-off.png")));
                        QVERIFY(mirrored.save(QDir(evidence).filePath("mirror-river.png")));
                        // What the mirror sheet holds.
                        auto *mirrorItem = qobject_cast<QQuickItem *>(mirrorView);
                        QVERIFY(mirrorItem);
                        auto grab = mirrorItem->grabToImage();
                        QVERIFY(grab);
                        QTRY_VERIFY(!grab->image().isNull());
                        QVERIFY(grab->image().save(QDir(evidence).filePath("mirror-view.png")));
                    }
                    QVERIFY2(!plain.isNull() && mirrorShows, "the icons' mirror images show in the water");
                    scene->setProperty("panelDefinition", edited);
                    QTRY_COMPARE(renderer->property("shownPitch").toDouble(), edited.value("scene3DCameraPitch").toDouble());
                }
            }
            QVERIFY2(flows[0] != flows[1], "water and lava draw differently");
            // Real 3D icons: with Icon depth each icon's picture stands as a
            // solid of its own outline, and the scene draws differently from
            // the flat pictures.
            {
                auto flat = edited;
                flat.insert("scene3DMaterial", "theme");
                flat.insert("scene3DIconDepth", 0.0);
                scene->setProperty("panelDefinition", flat);
                QTRY_COMPARE(renderer->property("iconDepth").toDouble(), 0.0);
                QTest::qWait(200);
                const QImage flatIcons = pixels();
                auto deep = flat;
                // A 3D panel's icons stay flat pictures until the 3D icons
                // switch is on.
                deep.insert("scene3DIconSolid", true);
                deep.insert("scene3DIconDepth", 0.5);
                deep.insert("scene3DIconTurn", 25.0);
                // Ask for the rounded relief by name first, whatever the
                // icon's own kind.
                deep.insert("scene3DIconRelief", "rounded");
                scene->setProperty("panelDefinition", deep);
                QTRY_COMPARE(renderer->property("iconDepth").toDouble(), 0.5);
                QObject *solid = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-0"));
                QVERIFY(solid);
                QTRY_VERIFY_WITH_TIMEOUT(solid->property("shown").toBool(), 8000);
                QTest::qWait(300);
                const QImage solidIcons = pixels();
                QVERIFY2(!flatIcons.isNull() && solidIcons != flatIcons, "the icons' solids draw differently from the flat pictures");
                // Icon lighting at its full lets the light alone shape the
                // volume, which draws differently from the half-lit default.
                auto sculpted = deep;
                sculpted.insert("scene3DIconLighting", 1.0);
                scene->setProperty("panelDefinition", sculpted);
                QTRY_COMPARE(renderer->property("iconLighting").toDouble(), 1.0);
                QTest::qWait(300);
                const QImage sculptedIcons = pixels();
                QVERIFY2(!sculptedIcons.isNull() && sculptedIcons != solidIcons, "the light shapes the volume differently");
                if (!evidence.isEmpty()) QVERIFY(sculptedIcons.save(QDir(evidence).filePath("icons-sculpted.png")));
                scene->setProperty("panelDefinition", deep);
                QTRY_COMPARE(renderer->property("iconLighting").toDouble(), 0.5);
                // The other shape, a block with walls, draws differently from
                // the rounded relief once its mesh is cut.
                auto blocky = deep;
                blocky.insert("scene3DIconRelief", "block");
                scene->setProperty("panelDefinition", blocky);
                QTRY_COMPARE(renderer->property("iconRelief").toString(), QStringLiteral("block"));
                QTRY_VERIFY_WITH_TIMEOUT(pixels() != solidIcons, 8000);
                QTest::qWait(300);
                const QImage blockIcons = pixels();
                // Asked for nothing, the icon is made at once from its
                // picture (Auto: its own kind of relief); no object is asked
                // of the AI helper.
                auto automatic = deep;
                automatic.remove("scene3DIconRelief");
                // Each step waits for its own new mesh, not the last step's.
                QSignalSpy autoTaken(solid, SIGNAL(meshChanged()));
                QVERIFY(autoTaken.isValid());
                scene->setProperty("panelDefinition", automatic);
                QTRY_COMPARE(renderer->property("iconRelief").toString(), QStringLiteral("auto"));
                const auto shownKind = [solid]() {
                    const QVariant mesh = solid->property("mesh");
                    if (QObject *object = objectValue(mesh)) return object->property("kind").toString();
                    return plainValue(mesh).toMap().value(QStringLiteral("kind")).toString();
                };
                QTRY_VERIFY_WITH_TIMEOUT(autoTaken.count() > 0, 8000);
                const QString autoKind = shownKind();
                QVERIFY2(autoKind == QStringLiteral("rounded") || autoKind == QStringLiteral("block"), qPrintable(autoKind));
                QVERIFY(!solid->property("twoSided").toBool());
                // Modelled, only when chosen: where objects cannot be made
                // (no models here), the icon keeps its picture's own kind of
                // relief meanwhile.
                auto modelled = deep;
                modelled.insert("scene3DIconRelief", "modelled");
                QSignalSpy modelledTaken(solid, SIGNAL(meshChanged()));
                QVERIFY(modelledTaken.isValid());
                scene->setProperty("panelDefinition", modelled);
                QTRY_COMPARE(renderer->property("iconRelief").toString(), QStringLiteral("modelled"));
                QTRY_VERIFY_WITH_TIMEOUT(modelledTaken.count() > 0, 8000);
                QCOMPARE(shownKind(), autoKind);
                QVERIFY(!solid->property("twoSided").toBool());
                if (!evidence.isEmpty()) {
                    QVERIFY(flatIcons.save(QDir(evidence).filePath("icons-flat.png")));
                    QVERIFY(solidIcons.save(QDir(evidence).filePath("icons-rounded.png")));
                    QVERIFY(blockIcons.save(QDir(evidence).filePath("icons-block.png")));
                }
                scene->setProperty("panelDefinition", edited);
            }
            // A picture on a theme's own mesh is real relief as well: the
            // mesh is cut finely and rises, and Relief depth changes it.
            {
                auto pictured = edited;
                pictured.insert("panelPicture",
                    QUrl::fromLocalFile(QFINDTESTDATA("fixtures/pictures/red-blue.png")).toString());
                pictured.insert("scene3DTexture", "picture");
                pictured.insert("panelPictureDepth", 0.0);
                scene->setProperty("panelDefinition", pictured);
                QTRY_COMPARE(renderer->property("textureMaterial").toString(), QStringLiteral("picture"));
                QObject *platformNode = renderer->findChild<QObject *>(QStringLiteral("mesh-platform"));
                QVERIFY(platformNode && objectValue(platformNode->property("reliefMaterial")));
                QTRY_VERIFY(platformNode->property("risesReady").toBool());
                QVERIFY(renderer->property("triangleCount").toInt() > expectedTriangles);
                QTest::qWait(150);
                const QImage flatPicture = pixels();
                pictured.insert("panelPictureDepth", 1.0);
                scene->setProperty("panelDefinition", pictured);
                QTest::qWait(150);
                QVERIFY2(!flatPicture.isNull() && pixels() != flatPicture, "Relief depth changes a theme's mesh");
                QTRY_VERIFY(projectionMatches());
            }
            edited.insert("scene3DColor", "#dd3399");
            edited.insert("scene3DTexture", "none");
            scene->setProperty("panelDefinition", edited);
            QTest::qWait(120);
            const auto coloured = pixels();
            QVERIFY(coloured != preceding);
            edited.insert("scene3DTexture", "organic");
            scene->setProperty("panelDefinition", edited);
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("materialTextureReady").toBool(), 5000);
            QTest::qWait(120);
            QVERIFY(pixels() != coloured);
            edited.remove("scene3DColor"); edited.remove("scene3DTexture"); edited.remove("scene3DMaterial");
            scene->setProperty("panelDefinition", edited);
            QTRY_COMPARE(pixels(), ownPixels);
            const auto flatGeometry = plainValue(renderer->property("projectedEntryGeometry"));
            for (double fold : {0.75, -0.75}) {
                edited.insert("scene3DFold", fold);
                scene->setProperty("panelDefinition", edited);
                QTRY_COMPARE(renderer->property("platformFold").toDouble(), fold);
                QTRY_VERIFY(projectionMatches());
                QTest::qWait(120);
                const auto folded = pixels();
                QVERIFY(folded != ownPixels);
                QCOMPARE(renderer->property("triangleCount").toInt(), expectedTriangles);
                QVERIFY(plainValue(renderer->property("projectedEntryGeometry")) != flatGeometry);
                if (!evidence.isEmpty()) QVERIFY(folded.save(QDir(evidence).filePath(QStringLiteral("fold-%1.png").arg(fold))));
            }
            edited.insert("scene3DFold", 0.0);
            edited.insert("scene3DIconElevation", 0.0);
            edited.insert("scene3DThickness", 4.0);
            edited.insert("panelMotionTarget", "items");
            // With no box round the panel an entry that travels out of the
            // panel's box is still drawn and still answers there; each
            // entry answers exactly when nothing of the platform is in front
            // of it. (Before, entries out of the box were cut off and read
            // as covered.)
            bool exposed = false, exposedOutside = false;
            const double period = plainValue(scene->property("trackWindow")).toMap().value("loop").toDouble();
            QVERIFY(period > 0);
            for (double pitch : {-60.0, -35.0, 35.0, 60.0}) {
                edited.insert("scene3DCameraPitch", pitch);
                // Steeply tilted it is drawn larger, out of its box.
                edited.insert("scene3DScale", std::abs(pitch) == 60.0 ? 1.6 : 1.0);
                scene->setProperty("panelDefinition", edited);
                QTest::qWait(150);
                for (int step = 0; step < 8; ++step) {
                    scene->setProperty("wheelTravel", period * step / 8);
                    scene->setProperty("wheelTravelTarget", period * step / 8);
                    QTest::qWait(60);
                    // A View3D's GPU output follows the window render pass.
                    // Observe an actual submitted frame after the track edit
                    // before starting an independent offscreen item grab.
                    QSignalSpy completedFrame(&window, &QQuickWindow::frameSwapped);
                    window.update();
                    QVERIFY(completedFrame.wait(5000));
                    const auto projectionDiagnostic = [&]() {
                        QVariantMap values;
                        for (QObject *item : QList<QObject *>{scene, renderer, viewport}) {
                            QVariantMap fields;
                            for (const auto *key : {"width", "height", "platformScale", "cameraDistance", "platformTop",
                                "shownPitch", "shownYaw", "shownScale", "entryTravel", "layoutTrackRadius"})
                                if (item->property(key).isValid()) fields.insert(QLatin1String(key), plainValue(item->property(key)));
                            values.insert(item == scene ? "scene" : item == renderer ? "renderer" : "viewport", fields);
                        }
                        for (int i = 0; i < 2; ++i) {
                            auto *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(i));
                            auto *glyph = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-%1").arg(i));
                            for (QObject *item : {node, glyph}) {
                                const auto pos = item->property("scenePosition").value<QVector3D>();
                                values.insert(item->objectName(), QVariantList{pos.x(), pos.y(), pos.z()});
                            }
                        }
                        return QString::fromUtf8(QJsonDocument::fromVariant(values).toJson(QJsonDocument::Compact));
                    };
                    QTRY_VERIFY2(projectionMatches(), qPrintable(QStringLiteral("travel pitch=%1 step=%2 period=%3 rects=%4 projected=%5 state=%6")
                        .arg(pitch).arg(step).arg(period)
                        .arg(QString::fromUtf8(QJsonDocument::fromVariant(plainValue(scene->property("entryRects"))).toJson(QJsonDocument::Compact)),
                             QString::fromUtf8(QJsonDocument::fromVariant(plainValue(renderer->property("projectedEntryGeometry"))).toJson(QJsonDocument::Compact)))
                        .arg(projectionDiagnostic())));
                    QVERIFY(renderer->property("rendererReady").toBool());
                    QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
                    if (qEnvironmentVariableIsSet("ARCHDOCK_SCENE_CAPTURE_TRACE")) {
                        const auto before = window.grabWindow();
                        int coloured = 0;
                        for (int y = 0; y < before.height(); y += 2)
                            for (int x = 0; x < before.width(); x += 2)
                                coloured += before.pixelColor(x, y) != window.color();
                        qInfo() << "TRAVEL_WINDOW_BEFORE" << pitch << step << coloured
                                << "window" << window.size() << window.isExposed()
                                << "scene" << scene->position() << scene->scale() << scene->rotation();
                        if (!evidence.isEmpty()) QVERIFY(before.save(QDir(evidence).filePath(
                            QStringLiteral("travel-window-before-%1-%2.png").arg(pitch).arg(step))));
                    }
                    const auto travelled = pixels();
                    QVERIFY(!travelled.isNull());
                    int drawn = 0;
                    for (int y = 0; y < travelled.height(); y += 2)
                        for (int x = 0; x < travelled.width(); x += 2)
                            drawn += travelled.pixelColor(x, y).alpha() > 32;
                    if (drawn <= 250) {
                        if (!evidence.isEmpty()) QVERIFY(travelled.save(QDir(evidence).filePath("travel-empty.png")));
                        const auto windowFrame = window.grabWindow();
                        if (!evidence.isEmpty()) QVERIFY(windowFrame.save(QDir(evidence).filePath("travel-empty-window.png")));
                        QVariantMap diagnostic{{"pitch", pitch}, {"step", step}, {"period", period}, {"drawn", drawn}};
                        for (QObject *item : QList<QObject *>{scene, renderer, viewport}) {
                            QVariantMap fields;
                            for (const auto *key : {"visible", "opacity", "width", "height", "sceneConcealed",
                                "platformScale", "platformTop", "platformFold", "shownPitch", "rendererReady", "errorReason",
                                "entryTravel", "panelOpacity", "targetWidth", "targetHeight", "motionOpacity", "motionTracks"})
                                if (item->property(key).isValid()) fields.insert(QLatin1String(key), plainValue(item->property(key)));
                            diagnostic.insert(item == scene ? "scene" : item == renderer ? "renderer" : "viewport", fields);
                        }
                        qInfo().noquote() << "TRAVEL_EMPTY" << QJsonDocument::fromVariant(diagnostic).toJson(QJsonDocument::Compact);
                    }
                    QVERIFY2(drawn > 250, "the native platform must remain drawn throughout its track");
                    const auto rects = plainValue(renderer->property("projectedEntryGeometry")).toList();
                    for (int index = 0; index < rects.size(); ++index) {
                        const auto rect = rects[index].toMap();
                        QVariant visible;
                        QVERIFY(QMetaObject::invokeMethod(renderer, "entryPointVisible", Q_RETURN_ARG(QVariant, visible),
                            Q_ARG(QVariant, index), Q_ARG(QVariant, QVariant(QPointF(rect.value("centerX").toDouble(),
                                                                                rect.value("centerY").toDouble())))));
                        QVariant behind;
                        QVERIFY(QMetaObject::invokeMethod(renderer, "entryPointBehindPlatform",
                            Q_RETURN_ARG(QVariant, behind), Q_ARG(QVariant, index),
                            Q_ARG(QVariant, QVariant(QPointF(rect.value("centerX").toDouble(),
                                                             rect.value("centerY").toDouble())))));
                        QVERIFY2(visible.toBool() == !behind.toBool(), qPrintable(QStringLiteral(
                            "entry %1 at pitch %2 step %3 answers %4 behind %5").arg(index).arg(pitch).arg(step)
                            .arg(visible.toBool()).arg(behind.toBool())));
                        exposed |= visible.toBool();
                        const double x = rect.value("centerX").toDouble(), y = rect.value("centerY").toDouble();
                        exposedOutside |= visible.toBool()
                            && (x < 0 || y < 0 || x > scene->width() || y > scene->height());
                    }
                    if (!evidence.isEmpty() && pitch == -60)
                        QVERIFY(travelled.save(QDir(evidence).filePath(QStringLiteral("travel-occlusion-%1.png").arg(step))));
                    QCOMPARE(scene->property("effectiveLayoutAngle").toDouble(), 0.0);
                }
            }
            QVERIFY2(exposed && exposedOutside,
                     "native platform travel must keep its entries drawn and answering, out of its box too");
            edited.remove("scene3DScale");
            edited.insert("panelRotationMode", "clockwise");
            edited.insert("panelRotationTrigger", "idle");
            edited.insert("panelTravelSpeed", 2.0);
            scene->setProperty("animationProfiles", QVariantMap{{"reducedMotion", false}});
            scene->setProperty("panelDefinition", edited);
            QTRY_VERIFY(scene->property("travelMotionActive").toBool());
            QTest::qWait(1200);
            QObject *stats = objectValue(viewport->property("renderStats"));
            QVERIFY(stats);
            qInfo().noquote() << "NATIVE_FRAME_TIME" << themeId
                << "intervalMs=" << stats->property("frameTime").toDouble()
                << "renderMs=" << stats->property("renderTime").toDouble()
                << "syncMs=" << stats->property("syncTime").toDouble()
                << "fps=" << stats->property("fps").toInt();
            edited.insert("panelRotationMode", "none");
            scene->setProperty("panelDefinition", edited);
            QTRY_VERIFY(!scene->property("travelMotionActive").toBool());
            QTRY_VERIFY(!scene->property("travelStepping").toBool());
            QVERIFY(QMetaObject::invokeMethod(scene, "resetTravel"));
            scene->setProperty("wheelTravel", 0.0); scene->setProperty("wheelTravelTarget", 0.0);
            scene->setProperty("panelDefinition", own);
            scene->setProperty("animationProfiles", QVariantMap{});
            QTest::qWait(150);
        }
        if (themeId == QStringLiteral("arc-platform-orange")) return;
        tiltedDefinition.remove(QStringLiteral("scene3DCameraPitch"));
        scene->setProperty("panelDefinition", tiltedDefinition);
        QVariantMap tiles = plainValue(scene->property("panelDefinition")).toMap();
        tiles.insert(QStringLiteral("iconTileMode"), QStringLiteral("custom"));
        tiles.insert(QStringLiteral("iconTileColor"), QStringLiteral("#ff22cc"));
        tiles.insert(QStringLiteral("iconTileOpacity"), 1.0);
        tiles.insert(QStringLiteral("iconTileBorderWidth"), 0.0);
        scene->setProperty("panelDefinition", tiles);
        QTest::qWait(100);
        // Seen in the bubble's glass, the magenta tile colour is a light
        // pink: red and blue well above green.
        const auto pinkPixels = [](const QImage &image) {
            int count = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) {
                    const auto color = image.pixelColor(x, y);
                    count += color.alpha() > 32 && color.red() - color.green() > 30
                        && color.blue() - color.green() > 15;
                }
            return count;
        };
        const auto customTiles = pixels();
        if (!evidence.isEmpty()) QVERIFY(customTiles.save(QDir(evidence).filePath("mesh-custom-tiles.png")));
        QVERIFY(pinkPixels(customTiles) > 20);
        QTRY_VERIFY(projectionMatches());
        tiles.insert(QStringLiteral("iconShape"), QStringLiteral("circle"));
        scene->setProperty("panelDefinition", tiles);
        QTest::qWait(100);
        const auto circleTiles = pixels();
        QVERIFY(pinkPixels(circleTiles) > 20);
        QVERIFY(circleTiles != customTiles);
        QTRY_VERIFY(projectionMatches());
        tiles.insert(QStringLiteral("iconTilesEnabled"), false);
        scene->setProperty("panelDefinition", tiles);
        QTest::qWait(100);
        QCOMPARE(pinkPixels(pixels()), 0);
        // Restore the default appearance before the existing motion matrix.
        tiles.remove(QStringLiteral("iconTileMode"));
        tiles.remove(QStringLiteral("iconTileColor"));
        tiles.remove(QStringLiteral("iconTileOpacity"));
        tiles.remove(QStringLiteral("iconTileBorderWidth"));
        tiles.remove(QStringLiteral("iconTilesEnabled"));
        tiles.remove(QStringLiteral("iconShape"));
        scene->setProperty("panelDefinition", tiles);
        QVariantMap sceneSettings = theme.value(QStringLiteral("scene3D")).toMap();
        sceneSettings.insert(QStringLiteral("cameraYaw"), 60);
        theme.insert(QStringLiteral("scene3D"), sceneSettings);
        scene->setProperty("themeDefinition", theme);
        QTest::qWait(100);
        const QImage rotated = pixels();
        QVERIFY(!rotated.isNull());
        QVERIFY(first != rotated);
        QVariantMap definition = plainValue(scene->property("panelDefinition")).toMap();
        QVariantMap low;
        for (const QString &quality : {QStringLiteral("low"), QStringLiteral("high"), QStringLiteral("low")})
        {
            definition.insert(QStringLiteral("scene3DQuality"), quality);
            scene->setProperty("panelDefinition", definition);
            QTRY_COMPARE(renderer->property("effectiveQuality").toString(), quality);
            const QVariantMap state = plainValue(renderer->property("qualityState")).toMap();
            QVERIFY(state.value(QStringLiteral("targetWidth")).toInt() <= renderer->property("textureLimit").toInt());
            QVERIFY(state.value(QStringLiteral("targetHeight")).toInt() <= renderer->property("textureLimit").toInt());
            if (quality == QStringLiteral("low"))
            {
                if (low.isEmpty()) low = state;
                else QCOMPARE(state, low);
            }
            else
                QVERIFY(state.value(QStringLiteral("targetWidth")).toInt()
                        > low.value(QStringLiteral("targetWidth")).toInt());
            QVERIFY(!pixels().isNull());
            QTRY_VERIFY(projectionMatches());
        }

        // Use the shipped logical profile with the same controller used by 2D.
        QFile catalog(QFINDTESTDATA("../data/animation-profiles/builtin-animation-profiles.json"));
        QVERIFY(catalog.open(QIODevice::ReadOnly));
        const auto profiles = QJsonDocument::fromJson(catalog.readAll()).object()
            .toVariantMap().value(QStringLiteral("animationProfiles")).toList();
        QVariantMap turn;
        QVariantMap glow;
        for (const QVariant &profile : profiles)
        {
            const auto value = profile.toMap();
            if (value.value(QStringLiteral("id")) == QStringLiteral("slow-y-turn")) turn = value;
            if (value.value(QStringLiteral("id")) == QStringLiteral("glow")) glow = value;
        }
        QVERIFY(!turn.isEmpty() && !glow.isEmpty());
        // The turn is seen on an icon without a tile: one in a bubble faces
        // the viewer (tileBubblesPlacementAndOrbitRenderUnderRhi).
        QVariantMap untiled = plainValue(scene->property("panelDefinition")).toMap();
        const QVariantMap tiled = untiled;
        untiled.insert(QStringLiteral("iconTilesEnabled"), false);
        scene->setProperty("panelDefinition", untiled);
        QVariantMap motion{{QStringLiteral("animationProfile"), turn},
                           {QStringLiteral("animationTrigger"), QStringLiteral("idle")}};
        scene->setProperty("animationProfiles", motion);
        QVariant entryValue;
        QVERIFY(QMetaObject::invokeMethod(scene, "entryItemAt",
            Q_RETURN_ARG(QVariant, entryValue), Q_ARG(QVariant, QVariant(0))));
        QObject *entry = objectValue(entryValue);
        QVERIFY(entry);
        QTRY_VERIFY(objectValue(entry->property("motionController")));
        QObject *controller = objectValue(entry->property("motionController"));
        QObject *glyph = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-0"));
        QVERIFY(glyph);
        QTRY_VERIFY(qAbs(glyph->property("eulerRotation").value<QVector3D>().y()) > 5);
        const auto channels = plainValue(controller->property("channels")).toMap();
        QVERIFY(qAbs(glyph->property("eulerRotation").value<QVector3D>().y()
            - channels.value(QStringLiteral("glyph/rotate-y")).toDouble()) < 0.01);
        QVERIFY(!controller->property("hasConflict").toBool());
        QTRY_VERIFY(projectionMatches());
        QObject *visual = objectValue(entry->property("meshVisualItem"));
        QVERIFY(visual);
        QCOMPARE(plainValue(visual->property("resolvedGlyphMotion")).toMap()
            .value(QStringLiteral("rotateY")).toDouble(), 0.0);
        auto *glyphSource = qobject_cast<QQuickItem *>(objectValue(visual->property("glyphItem")));
        QVERIFY(glyphSource);
        const QMetaProperty status = glyphSource->metaObject()->property(
            glyphSource->metaObject()->indexOfProperty("status"));
        const int readyStatus = status.enumerator().keyToValue("Ready");
        QVERIFY(readyStatus >= 0);
        QTRY_COMPARE(glyphSource->property("status").toInt(), readyStatus);
        const auto glyphGrab = glyphSource->grabToImage();
        QVERIFY(glyphGrab);
        QSignalSpy glyphReady(glyphGrab.get(), &QQuickItemGrabResult::ready);
        QVERIFY(glyphReady.wait(5000));
        const QImage glyphImage = glyphGrab->image();
        QVERIFY(!glyphImage.isNull());
        int glyphPixels = 0;
        for (int y = 0; y < glyphImage.height(); ++y)
            for (int x = 0; x < glyphImage.width(); ++x)
                glyphPixels += glyphImage.pixelColor(x, y).alpha() > 32;
        QVERIFY2(glyphPixels > 100, qPrintable(QStringLiteral(
            "Expected visible glyph texture, got %1 pixels").arg(glyphPixels)));
        const QImage turning = pixels();
        QVERIFY(!turning.isNull());
        const auto firstAngle = glyph->property("eulerRotation").value<QVector3D>().y();
        QTest::qWait(180);
        const QImage advanced = pixels();
        QVERIFY(!advanced.isNull());
        if (!evidence.isEmpty())
        {
            QVERIFY(turning.save(QDir(evidence).filePath(QStringLiteral("mesh-motion-before.png"))));
            QVERIFY(advanced.save(QDir(evidence).filePath(QStringLiteral("mesh-motion-after.png"))));
        }
        if (turning == advanced && !evidence.isEmpty())
        {
            const QImage wholeBefore = window.grabWindow();
            QVERIFY(wholeBefore.save(QDir(evidence).filePath(QStringLiteral("whole-before.png"))));
            QTest::qWait(180);
            const QImage wholeAfter = window.grabWindow();
            QVERIFY(wholeAfter.save(QDir(evidence).filePath(QStringLiteral("whole-after.png"))));
            qInfo() << "Whole window motion changes pixels:" << (wholeBefore != wholeAfter);
        }
        QVERIFY2(turning != advanced, qPrintable(QStringLiteral(
            "Mesh glyph angle %1 -> %2 produced unchanged pixels; glyph source=%3 valid=%4 size=%5x%6")
            .arg(firstAngle).arg(glyph->property("eulerRotation").value<QVector3D>().y())
            .arg(glyphSource->property("source").toString())
            .arg(glyphSource->property("valid").toBool())
            .arg(glyphSource->property("width").toDouble()).arg(glyphSource->property("height").toDouble())));

        scene->setProperty("sceneConcealed", true);
        QTRY_COMPARE(plainValue(controller->property("activeTracks")).toList().size(), 0);
        QCOMPARE(glyph->property("eulerRotation").value<QVector3D>().y(), 0.0f);
        scene->setProperty("sceneConcealed", false);
        QTRY_VERIFY(!plainValue(controller->property("activeTracks")).toList().isEmpty());
        window.hide();
        QTRY_COMPARE(plainValue(controller->property("activeTracks")).toList().size(), 0);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(!plainValue(controller->property("activeTracks")).toList().isEmpty());
        motion.insert(QStringLiteral("reducedMotion"), true);
        scene->setProperty("animationProfiles", motion);
        QTRY_COMPARE(plainValue(controller->property("activeTracks")).toList().size(), 0);
        QCOMPARE(glyph->property("eulerRotation").value<QVector3D>().y(), 0.0f);

        scene->setProperty("panelDefinition", tiled);
        motion.insert(QStringLiteral("reducedMotion"), false);
        motion.insert(QStringLiteral("animationProfile"), glow);
        motion.insert(QStringLiteral("animationTrigger"), QStringLiteral("hover"));
        scene->setProperty("animationProfiles", motion);
        scene->setProperty("runtimeState", QVariantMap{{QStringLiteral("hovered"), true},
            {QStringLiteral("hoveredEntry"), 0}});
        QTRY_VERIFY(plainValue(controller->property("channels")).toMap()
            .value(QStringLiteral("icon/glow")).toDouble() > 0);
        QVERIFY(renderer->property("emissionScale").toDouble() > 1);
        QObject *meshEntry = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-0"));
        QVERIFY(meshEntry);
        QVERIFY(meshEntry->property("glow").toDouble() > 0);
        const double baseEmission = theme.value(QStringLiteral("scene3DResources")).toMap()
            .value(QStringLiteral("material")).toMap().value(QStringLiteral("emissiveStrength")).toDouble()
            * renderer->property("emissionScale").toDouble();
        bool emitted = false;
        for (QObject *child : meshEntry->findChildren<QObject *>())
            if (child->property("strength").isValid())
                emitted |= child->property("strength").toDouble() > baseEmission;
        QVERIFY(emitted);

        definition.insert(QStringLiteral("panelRotationMode"), QStringLiteral("clockwise"));
        definition.insert(QStringLiteral("panelRotationSpeed"), 30);
        definition.insert(QStringLiteral("collapseMechanism"), QStringLiteral("collapse-radial"));
        scene->setProperty("panelDefinition", definition);
        QTRY_VERIFY(scene->property("sceneRotationAngle").toDouble() > 2);
        QObject *platform = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-motion"));
        QVERIFY(platform);
        QVERIFY(qAbs(platform->property("eulerRotation").value<QVector3D>().z()
            + scene->property("effectiveLayoutAngle").toDouble()) < 0.01);
        QVERIFY(plainValue(scene->property("entryRects")) != geometry);
        motion.insert(QStringLiteral("reducedMotion"), true);
        scene->setProperty("animationProfiles", motion);
        QTRY_VERIFY(!scene->property("sceneRotationActive").toBool());
        QCOMPARE(scene->property("sceneRotationAngle").toDouble(), 0.0);
        QObject *part = renderer->findChild<QObject *>(QStringLiteral("mesh-panel-part-0"));
        QVERIFY(part);
        QObject *content = renderer->findChild<QObject *>(QStringLiteral("mesh-scene-content"));
        QVERIFY(content);
        const QVector3D openPosition = part->property("position").value<QVector3D>();
        const QVector3D openScale = content->property("scale").value<QVector3D>();
        scene->setProperty("runtimeState", QVariantMap{
            {QStringLiteral("presentationState"), QStringLiteral("collapsed")},
            {QStringLiteral("presentationProgress"), 1.0}});
        QTRY_COMPARE(part->property("openAmount").toDouble(), 0.0);
        QVERIFY(part->property("position").value<QVector3D>() != openPosition);
        // A radial collapse closes the whole platform toward its
        // centre, down to a small ring, instead of leaving it full size.
        QTRY_VERIFY(qAbs(content->property("scale").value<QVector3D>().x() - openScale.x() * 0.2f)
            < 1e-4f * qMax(1.0f, openScale.x()));
        scene->setProperty("runtimeState", QVariantMap{
            {QStringLiteral("presentationState"), QStringLiteral("open")},
            {QStringLiteral("presentationProgress"), 0.0}});
        QTRY_COMPARE(part->property("position").value<QVector3D>(), openPosition);
        QTRY_COMPARE(content->property("scale").value<QVector3D>(), openScale);

        motion.insert(QStringLiteral("reducedMotion"), false);
        motion.insert(QStringLiteral("animationProfile"), turn);
        motion.insert(QStringLiteral("animationTrigger"), QStringLiteral("idle"));
        scene->setProperty("animationProfiles", motion);
        QTRY_VERIFY(!plainValue(controller->property("activeTracks")).toList().isEmpty());
        QPointer<QObject> oldRenderer(renderer);
        QVariantMap missing = theme;
        missing.remove(QStringLiteral("scene3DResources"));
        scene->setProperty("themeDefinition", missing);
        QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        QVERIFY(scene->property("fallbackApplied").toBool());
        QTRY_VERIFY(oldRenderer.isNull());
        QVERIFY(!scene->findChild<QObject *>(QStringLiteral("mesh-glyph-0")));
        QVERIFY(!controller->property("hasConflict").toBool());
        QVERIFY(!visual->property("meshVisualActive").toBool());
        missing = theme;
        QVariantMap paths = missing.value(QStringLiteral("assetPaths")).toMap();
        paths.insert(QStringLiteral("surface"), QStringLiteral("/nonexistent/archdock-scene-texture.svg"));
        missing.insert(QStringLiteral("assetPaths"), paths);
        scene->setProperty("themeDefinition", missing);
        QTRY_COMPARE(scene->property("fallbackReason").toString(), QStringLiteral("scene3d-texture-unavailable"));
        QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        scene->setProperty("themeDefinition", theme);
        QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
        renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(!pixels().isNull());
        const int resourcesAfterRecovery = renderer->findChildren<QObject *>().size();
        for (int cycle = 0; cycle < 3; ++cycle)
        {
            QPointer<QObject> previous(renderer);
            scene->setProperty("themeDefinition", QVariantMap{});
            QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
            QTRY_VERIFY(previous.isNull());
            scene->setProperty("themeDefinition", theme);
            QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
            renderer = objectValue(scene->property("activeSurfaceRenderer"));
            QVERIFY(!pixels().isNull());
            QCOMPARE(renderer->findChildren<QObject *>().size(), resourcesAfterRecovery);
            QCOMPARE(renderer->property("triangleCount").toInt(), expectedTriangles);
        }
        const auto bakedPackage = ArchDock::ThemePackage::load(themeRoot
            + QStringLiteral("/ring-platform-blue/archdock-theme.json"));
        QVERIFY2(bakedPackage.isValid(), qPrintable(bakedPackage.primaryCode()));
        QVariantMap fallbackTheme = bakedPackage.package->runtimeProjection();
        auto fallbackCapabilities = fallbackTheme.value(QStringLiteral("capabilities")).toMap();
        fallbackCapabilities.insert(QStringLiteral("rendererTiers"),
            QStringList{QStringLiteral("true3d"), QStringLiteral("baked2.5d"), QStringLiteral("procedural2d")});
        fallbackCapabilities.insert(QStringLiteral("fallbackRendererTiers"),
            QStringList{QStringLiteral("baked2.5d"), QStringLiteral("procedural2d")});
        fallbackTheme.insert(QStringLiteral("capabilities"), fallbackCapabilities);
        // Keep valid baked artwork while making the requested mesh unavailable.
        fallbackTheme.insert(QStringLiteral("scene3D"), theme.value(QStringLiteral("scene3D")));
        QPointer<QObject> meshBeforeFallback(renderer);
        scene->setProperty("themeDefinition", fallbackTheme);
        QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("baked2.5d"));
        QCOMPARE(scene->property("fallbackReason").toString(), QStringLiteral("scene3d-resources-unavailable"));
        QTRY_VERIFY(meshBeforeFallback.isNull());
        QCOMPARE(plainValue(scene->property("entryRects")).toList().size(), 2);
        QVERIFY(!window.grabWindow().isNull());
        fallbackTheme.insert(QStringLiteral("assetPaths"), QVariantMap{});
        scene->setProperty("themeDefinition", fallbackTheme);
        QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        QCOMPARE(plainValue(scene->property("panelDefinition")).toMap()
            .value(QStringLiteral("rendererTier")).toString(), QStringLiteral("true3d"));
        QCOMPARE(plainValue(scene->property("entryRects")).toList().size(), 2);
        scene->setProperty("themeDefinition", theme);
        QTRY_COMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
        renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(!pixels().isNull());
        QVariantList excessiveEntries;
        for (int index = 0; index < 1000; ++index)
            excessiveEntries.append(QVariantMap{{QStringLiteral("width"), 40}});
        // Detach the live geometry binding so rotation cannot undo this fault.
        QVERIFY(QQmlProperty::write(renderer, QStringLiteral("entryGeometry"), excessiveEntries));
        QTRY_COMPARE(scene->property("fallbackReason").toString(), QStringLiteral("scene3d-resource-limit"));
        // Repeater3D releases removed delegates through Qt's deferred deletion.
        QTRY_VERIFY(!renderer->findChild<QObject *>(QStringLiteral("mesh-entry-0")));
        QCOMPARE(plainValue(renderer->property("entryGeometry")).toList().size(), 1000);
        QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
        qInfo() << "Real staged mesh scene:" << visiblePixels
                << "visible pixels; shared motion, parts, concealment, reduced motion, camera, quality,"
                   " active fallback and bounded recovery resources passed";
    }

    void platformTrackSpacingAndWheelSurface_data()
    {
        QTest::addColumn<QString>("themeId");
        QTest::addColumn<QStringList>("layouts");
        // Every layout each theme's catalogue entry allows for a closed track.
        QTest::newRow("cyan") << QStringLiteral("mesh-platform-cyan")
            << QStringList{QStringLiteral("ring:6"), QStringLiteral("circular:6"),
                           QStringLiteral("octagon:8"), QStringLiteral("polygon:4"),
                           QStringLiteral("polygon:3")};
        QTest::newRow("orange") << QStringLiteral("arc-platform-orange")
            << QStringList{QStringLiteral("circular:6"), QStringLiteral("ring:6")};
    }

    // Icons stand on the platform's own track in every allowed layout, the
    // canonical spacing regulates their separation there, and the wheel acts
    // on the bare platform between two icons and nowhere off the platform.
    void platformTrackSpacingAndWheelSurface()
    {
        QFETCH(QString, themeId);
        QFETCH(QStringList, layouts);
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gate above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(themeRoot
            + QStringLiteral("/") + themeId + QStringLiteral("/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QVariantMap theme = package.package->runtimeProjection();
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property string trackLayout: "ring"
                property int trackSides: 6
                property real trackSpacing: 8
                panelDefinition: ({rendererTier: "true3d", layout: trackLayout, pathSides: trackSides,
                                   layoutRadius: 120, scene3DQuality: "low", iconSize: 40,
                                   spacing: trackSpacing, layoutPadding: 10,
                                   panelMotionTarget: "panel"})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5, 6, 7].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/TrackConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QObject *viewport = objectValue(renderer->property("viewport"));
        QVERIFY(viewport);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 8);

        // The platform's flat top spans 0.72 to 0.94 of its scale; the icon
        // track is the ring at 0.84 of it.
        const double track = renderer->property("platformScale").toDouble() * 0.84;
        const double top = renderer->property("platformTop").toDouble();
        const auto entryPosition = [&](int index) {
            auto *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index));
            return node ? node->property("scenePosition").value<QVector3D>() : QVector3D();
        };
        const auto offTrack = [&]() -> QString {
            for (int index = 0; index < 8; ++index) {
                const QVector3D position = entryPosition(index);
                const double reach = std::hypot(position.x(), position.y());
                if (qAbs(reach - track) > 0.5 || position.z() <= top)
                    return QStringLiteral("entry %1 at radius %2 (track %3), height %4 (platform top %5)")
                        .arg(index).arg(reach).arg(track).arg(position.z()).arg(top);
            }
            return {};
        };
        const auto projectionMatches = [&]() {
            const auto rects = plainValue(scene->property("entryRects")).toList();
            const auto projected = plainValue(renderer->property("projectedEntryGeometry")).toList();
            if (rects.size() != 8 || projected.size() != 8) return false;
            for (int i = 0; i < 8; ++i)
                for (const auto &key : {"x", "y", "width", "height"})
                    if (qAbs(rects[i].toMap().value(key).toDouble()
                             - projected[i].toMap().value(key).toDouble()) > 1) return false;
            return true;
        };

        for (const QString &layout : std::as_const(layouts)) {
            const QStringList parts = layout.split(QLatin1Char(':'));
            scene->setProperty("trackSides", parts.value(1).toInt());
            scene->setProperty("trackLayout", parts.value(0));
            QTest::qWait(150);
            QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
            QTRY_VERIFY2(offTrack().isEmpty(), qPrintable(layout + QStringLiteral(": ") + offTrack()));
            QTRY_VERIFY2(projectionMatches(), qPrintable(layout));
        }

        // Spacing: the default keeps the even ring; smaller values close the
        // icons up along the platform's own circle, down to touching.
        scene->setProperty("trackLayout", QStringLiteral("ring"));
        const auto neighbours = [&]() { return double((entryPosition(3) - entryPosition(4)).length()); };
        const double even = 2 * track * qSin(M_PI / 8);
        const double touching = 2 * track * qSin(40.0 / (2 * track));
        QTRY_VERIFY2(qAbs(neighbours() - even) < 0.5, qPrintable(QString::number(neighbours())));
        scene->setProperty("trackSpacing", 0.0);
        QTRY_VERIFY2(qAbs(neighbours() - touching) < 0.5,
            qPrintable(QStringLiteral("zero spacing: %1, expected %2").arg(neighbours()).arg(touching)));
        QVERIFY2(offTrack().isEmpty(), qPrintable(offTrack()));
        QTRY_VERIFY(projectionMatches());
        scene->setProperty("trackSpacing", 4.0);
        QTRY_VERIFY2(neighbours() > touching + 5 && neighbours() < even - 5,
            qPrintable(QString::number(neighbours())));
        QVERIFY2(offTrack().isEmpty(), qPrintable(offTrack()));
        scene->setProperty("trackSpacing", 30.0);
        QTRY_VERIFY2(qAbs(neighbours() - even) < 0.5, qPrintable(QString::number(neighbours())));
        QTRY_VERIFY(projectionMatches());

        // Wheel: the bare platform between two icons turns the scene both
        // ways; the hole and the transparent corner do not.
        const auto mapped = [&](const QVector3D &position) {
            QVector3D point;
            projectScenePoint(viewport, position, point);
            return QPointF(point.x(), point.y());
        };
        const auto wheel = [&](const QPointF &point, int delta) {
            QWheelEvent event(point, window.mapToGlobal(point.toPoint()), QPoint(), QPoint(0, delta),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&window, &event);
        };
        // Eight icons stand 45 degrees apart; halfway between two is bare.
        const QPointF surface = mapped(QVector3D(track * qCos(M_PI / 8), track * qSin(M_PI / 8), top));
        for (const QVariant &rect : plainValue(scene->property("entryRects")).toList())
            QVERIFY2(!rect.toRectF().isValid() || !rect.toRectF().contains(surface)
                     || !QRectF(rect.toMap().value("x").toDouble(), rect.toMap().value("y").toDouble(),
                                rect.toMap().value("width").toDouble(), rect.toMap().value("height").toDouble())
                            .contains(surface),
                     "the probe point is over an icon");
        QVariant accepted;
        QVERIFY(QMetaObject::invokeMethod(scene, "containsInputPoint", Q_RETURN_ARG(QVariant, accepted),
            Q_ARG(QVariant, QVariant(surface))));
        QVERIFY2(accepted.toBool(), "the bare platform must take input");
        QCOMPARE(scene->property("wheelRotationAngle").toDouble(), 0.0);
        wheel(surface, 120);
        QTRY_COMPARE(scene->property("wheelRotationAngle").toDouble(), 15.0);
        wheel(surface, -120);
        QTRY_COMPARE(scene->property("wheelRotationAngle").toDouble(), 0.0);
        wheel(surface, -120);
        QTRY_COMPARE(scene->property("wheelRotationAngle").toDouble(), 345.0);
        wheel(surface, 120);
        QTRY_COMPARE(scene->property("wheelRotationAngle").toDouble(), 0.0);
        const QPointF hole = mapped(QVector3D(0, 0, top));
        for (const QPointF &outside : {hole, QPointF(2, 2)}) {
            QVERIFY(QMetaObject::invokeMethod(scene, "containsInputPoint", Q_RETURN_ARG(QVariant, accepted),
                Q_ARG(QVariant, QVariant(outside))));
            QVERIFY2(!accepted.toBool(), "transparent desktop must pass through");
            wheel(outside, 120);
            QTest::qWait(60);
            QCOMPARE(scene->property("wheelRotationAngle").toDouble(), 0.0);
        }
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // The 3D page's transform scales, moves and rolls the
    // platform and its icons together, their input follows them, the view and
    // light settings reach the scene, and motion settings respect reduced
    // motion.
    void sceneTransformMovesPlatformIconsAndInputTogether()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real sceneScale: 1
                property real scenePositionX: 0
                property real sceneRoll: 0
                property bool sceneTransitions: false
                property bool sceneFloat: false
                property real sceneFieldOfView: 40
                property real sceneKeyLight: 1
                property bool reduced: false
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120, iconTilesEnabled: false,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DScale: sceneScale, scene3DPositionX: scenePositionX,
                                   scene3DRoll: sceneRoll, scene3DTransitions: sceneTransitions,
                                   scene3DFloat: sceneFloat, scene3DFieldOfView: sceneFieldOfView,
                                   scene3DKeyLight: sceneKeyLight})
                animationProfiles: ({reducedMotion: reduced})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5, 6, 7].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/TransformConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QObject *viewport = objectValue(renderer->property("viewport"));
        QObject *content = renderer->findChild<QObject *>(QStringLiteral("mesh-scene-content"));
        QVERIFY(viewport && content);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 8);

        const auto centres = [&]() {
            QList<QPointF> result;
            for (const QVariant &rect : plainValue(renderer->property("projectedEntryGeometry")).toList())
                result.append(QPointF(rect.toMap().value("centerX").toDouble(),
                                      rect.toMap().value("centerY").toDouble()));
            return result;
        };
        const auto centroid = [](const QList<QPointF> &points) {
            QPointF sum;
            for (const QPointF &point : points) sum += point;
            return points.isEmpty() ? sum : sum / points.size();
        };
        // Where each icon stands on the platform, as the camera sees it. The
        // icons stand upright on pedestals above it, so their centres move
        // with the platform's height when it is scaled; their feet show
        // where the transform keeps the platform.
        const auto feet = [&]() {
            QList<QPointF> result;
            for (int index = 0; index < 8; ++index) {
                QObject *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index));
                QVector3D view;
                if (node)
                    projectScenePoint(viewport, node->property("scenePosition").value<QVector3D>(), view);
                result.append(QPointF(view.x(), view.y()));
            }
            return result;
        };
        const auto spread = [&](const QList<QPointF> &points) {
            const QPointF middle = centroid(points);
            double reach = 0;
            for (const QPointF &point : points) reach = std::max(reach, QLineF(middle, point).length());
            return reach;
        };
        const auto projectionMatches = [&]() {
            const auto rects = plainValue(scene->property("entryRects")).toList();
            const auto projected = plainValue(renderer->property("projectedEntryGeometry")).toList();
            if (rects.size() != 8 || projected.size() != 8) return false;
            for (int i = 0; i < 8; ++i)
                for (const auto &key : {"x", "y", "width", "height"})
                    if (qAbs(rects[i].toMap().value(key).toDouble()
                             - projected[i].toMap().value(key).toDouble()) > 1) return false;
            return true;
        };
        // A point on the bare platform between two icons, wherever the
        // transform has put the platform.
        const double track = renderer->property("platformScale").toDouble() * 0.84;
        const double top = renderer->property("platformTop").toDouble();
        const auto surfacePoint = [&]() {
            QVector3D world;
            QMetaObject::invokeMethod(content, "mapPositionToScene", Q_RETURN_ARG(QVector3D, world),
                Q_ARG(QVector3D, QVector3D(track * qCos(M_PI / 8), track * qSin(M_PI / 8), top)));
            QVector3D view;
            projectScenePoint(viewport, world, view);
            return QPointF(view.x(), view.y());
        };
        const auto accepts = [&](const QPointF &point) {
            QVariant accepted;
            QMetaObject::invokeMethod(scene, "containsInputPoint", Q_RETURN_ARG(QVariant, accepted),
                Q_ARG(QVariant, QVariant(point)));
            return accepted.toBool();
        };

        const QList<QPointF> resting = centres();
        const QPointF restingMiddle = centroid(resting);
        const QPointF restingFeet = centroid(feet());
        const double restingSpread = spread(resting);
        const QPointF restingSurface = surfacePoint();
        QVERIFY(accepts(restingSurface));

        // Scale shrinks the platform and its icons about their centre.
        scene->setProperty("sceneScale", 0.6);
        QTRY_VERIFY2(qAbs(spread(centres()) - restingSpread * 0.6) < restingSpread * 0.05,
                     qPrintable(QStringLiteral("spread %1 of %2").arg(spread(centres())).arg(restingSpread)));
        QVERIFY2(QLineF(centroid(feet()), restingFeet).length() < 3,
                 qPrintable(QStringLiteral("feet centred at %1,%2, were %3,%4")
                     .arg(centroid(feet()).x()).arg(centroid(feet()).y())
                     .arg(restingFeet.x()).arg(restingFeet.y())));
        QTRY_VERIFY(projectionMatches());
        QVERIFY(accepts(surfacePoint()));
        QVERIFY2(!accepts(restingSurface), "the platform's old edge passes through once it shrinks");

        // Position moves them right, within the panel; input moves with them.
        scene->setProperty("scenePositionX", 1.0);
        QTRY_VERIFY(centroid(centres()).x() > restingMiddle.x() + 10);
        QTRY_VERIFY(projectionMatches());
        for (const QPointF &point : centres())
            QVERIFY2(point.x() > 0 && point.x() < scene->width(), "an icon left its panel");
        QVERIFY(accepts(surfacePoint()));

        // Roll turns the picture about the centre.
        scene->setProperty("scenePositionX", 0.0);
        scene->setProperty("sceneScale", 1.0);
        QTRY_VERIFY(qAbs(spread(centres()) - restingSpread) < restingSpread * 0.05);
        scene->setProperty("sceneRoll", 90.0);
        QTRY_VERIFY(QLineF(centroid(centres()), restingMiddle).length() < 3);
        const auto angleOf = [&](const QPointF &point, const QPointF &middle) {
            return qRadiansToDegrees(std::atan2(point.y() - middle.y(), point.x() - middle.x()));
        };
        QTRY_VERIFY2(qAbs(std::remainder(angleOf(centres().value(0), restingMiddle)
                                          - angleOf(resting.value(0), restingMiddle), 360.0)) > 75,
                     "entry 0 turned with the roll");
        QTRY_VERIFY(projectionMatches());
        scene->setProperty("sceneRoll", 0.0);

        // View and light settings reach the camera and the key light.
        scene->setProperty("sceneFieldOfView", 60.0);
        scene->setProperty("sceneKeyLight", 2.0);
        QObject *camera = objectValue(viewport->property("camera"));
        QVERIFY(camera);
        QTRY_COMPARE(renderer->property("panelFieldOfView").toDouble(), 60.0);
        // The camera shows the panel's box through that field, widened by as
        // much as the view reaches past the box.
        const auto viewField = [&]() {
            return qRadiansToDegrees(2 * std::atan(std::tan(qDegreesToRadians(30.0))
                * viewport->property("height").toDouble() / scene->height()));
        };
        QTRY_VERIFY2(qAbs(camera->property("fieldOfView").toDouble() - viewField()) < 1e-3,
                     qPrintable(QStringLiteral("%1 for %2").arg(camera->property("fieldOfView").toDouble())
                                    .arg(viewField())));
        QTRY_COMPARE(renderer->findChild<QObject *>(QStringLiteral("mesh-key-light"))
                         ->property("brightness").toDouble(), 2.0);
        QTRY_VERIFY(projectionMatches());

        // Transitions animate a change only without reduced motion.
        scene->setProperty("sceneTransitions", true);
        scene->setProperty("sceneScale", 0.6);
        QTest::qWait(40);
        const double midway = renderer->property("shownScale").toDouble();
        QVERIFY2(midway > 0.6 + 1e-3 && midway < 1.0, qPrintable(QString::number(midway)));
        QTRY_COMPARE(renderer->property("shownScale").toDouble(), 0.6);
        scene->setProperty("reduced", true);
        scene->setProperty("sceneScale", 1.0);
        QCoreApplication::processEvents();
        QCOMPARE(renderer->property("shownScale").toDouble(), 1.0);

        // Float is off unless chosen and stops, at rest, under reduced motion.
        scene->setProperty("reduced", false);
        QTest::qWait(300);
        QCOMPARE(renderer->property("floatOffset").toDouble(), 0.0);
        scene->setProperty("sceneFloat", true);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(renderer->property("floatOffset").toDouble()) > 0.01, 3000);
        scene->setProperty("reduced", true);
        QTRY_COMPARE(renderer->property("floatOffset").toDouble(), 0.0);
        QTest::qWait(200);
        QCOMPARE(renderer->property("floatOffset").toDouble(), 0.0);
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // How much of its track a 3D panel's icons get as drawn: seen straight
    // on, most of it; tilted, the track's ends are seen shortened, so less,
    // and less again the further it tilts. A panel holds that many fewer
    // icons.
    void seenTrackFactorFollowsTheTilt()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        // A generated platform with a procedural look, as in
        // generatedPlatformsFollowTheLayoutAndLook.
        QVariantMap theme{
            {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
            {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
            {QStringLiteral("id"), QStringLiteral("procedural-look")},
            {QStringLiteral("name"), QStringLiteral("Procedural look")},
            {QStringLiteral("capabilities"), QVariantMap{
                {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
                {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
                {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}}};
        theme.insert(QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 0},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("low")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}});
        theme.insert(QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}});
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real pitch: 30
                property string path: "circular"
                panelDefinition: ({rendererTier: "true3d", layout: path, layoutRadius: 150,
                                   scene3DQuality: "low", iconSize: 48, spacing: 8, layoutPadding: 10,
                                   scene3DCameraPitch: pitch, scene3DCameraYaw: 0,
                                   scene3DTransitions: false, scene3DFloat: false})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}})
                orderedEntries: [0, 1, 2, 3, 4, 5, 6, 7].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/SeenTrackConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 8);
        const auto seen = [&](bool asSeen) {
            QVariant result;
            QMetaObject::invokeMethod(scene, "seenTrackFactor", Q_RETURN_ARG(QVariant, result),
                                      Q_ARG(QVariant, 16), Q_ARG(QVariant, asSeen));
            return result.toDouble();
        };
        // Tilted, once the icons are drawn there: the panel's size as drawn
        // and what the camera shows of it; -1 if they never are drawn.
        const auto tilted = [&](double pitch) {
            const QVariant before = plainValue(renderer->property("projectedEntryGeometry"));
            scene->setProperty("pitch", pitch);
            const bool drawn = QTest::qWaitFor([&]() {
                return plainValue(renderer->property("projectedEntryGeometry")) != before;
            }, 5000);
            QTest::qWait(100);
            return drawn ? QPointF(seen(false), seen(true)) : QPointF(-1, -1);
        };
        const QPointF facing = tilted(0);
        const QPointF steep = tilted(60);
        const QPointF steeper = tilted(75);
        const QString values = QStringLiteral("%1 %2 %3 %4 %5 %6").arg(facing.x()).arg(facing.y())
            .arg(steep.x()).arg(steep.y()).arg(steeper.x()).arg(steeper.y());
        // The platform is drawn a little inside the panel's own layout, its
        // icons at their own size; seen straight on, the camera shows that.
        QVERIFY2(facing.x() > 0.4 && facing.x() <= 1.5, qPrintable(values));
        QVERIFY2(qAbs(facing.y() - facing.x()) < 0.15 * facing.x(), qPrintable(values));
        // Its size does not change with the tilt; what the camera shows does.
        QVERIFY2(qAbs(steep.x() - facing.x()) < 0.1 * facing.x(), qPrintable(values));
        QVERIFY2(qAbs(steeper.x() - facing.x()) < 0.1 * facing.x(), qPrintable(values));
        QVERIFY2(steep.y() < 0.75 * facing.y() && steep.y() > 0.25 * facing.y(), qPrintable(values));
        QVERIFY2(steeper.y() < steep.y(), qPrintable(values));

        // An ellipse as wide gets the same share of its own outline, and it
        // stays the same with its icons a quarter of the way round, the first
        // one at its side instead of its top.
        scene->setProperty("pitch", 0.0);
        scene->setProperty("path", QStringLiteral("ellipse"));
        QTRY_VERIFY(objectValue(scene->property("activeSurfaceRenderer")) != nullptr);
        renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QTRY_COMPARE(plainValue(renderer->property("generatedShape")).toMap().value(QStringLiteral("aspect")).toDouble(), 0.62);
        QTest::qWait(300);
        const double atTop = seen(false);
        const QVariant resting = plainValue(renderer->property("projectedEntryGeometry"));
        scene->setProperty("wheelTravelTarget", 2.0);
        scene->setProperty("wheelTravel", 2.0);
        QTRY_VERIFY(plainValue(renderer->property("projectedEntryGeometry")) != resting);
        QTest::qWait(100);
        const double atSide = seen(false);
        const QString round = QStringLiteral("ellipse %1 %2, ring %3").arg(atTop).arg(atSide).arg(facing.x());
        QVERIFY2(qAbs(atTop - facing.x()) < 0.1 * facing.x(), qPrintable(round));
        QVERIFY2(qAbs(atSide - atTop) < 0.01 * atTop, qPrintable(round));

        // So does that of a polygon and of a star, whose icons stand nearer
        // the middle between its corners: a slot on, the first one has left
        // its corner.
        for (const QString &outline : {QStringLiteral("triangle"), QStringLiteral("star")})
        {
            scene->setProperty("wheelTravelTarget", 0.0);
            scene->setProperty("wheelTravel", 0.0);
            scene->setProperty("path", outline);
            QTRY_VERIFY(objectValue(scene->property("activeSurfaceRenderer")) != nullptr);
            renderer = objectValue(scene->property("activeSurfaceRenderer"));
            QTRY_COMPARE(plainValue(renderer->property("generatedShape")).toMap().value(QStringLiteral("kind")).toString(),
                         outline == QStringLiteral("star") ? outline : QStringLiteral("polygon"));
            QTest::qWait(300);
            const double onCorner = seen(false);
            const QVariant before = plainValue(renderer->property("projectedEntryGeometry"));
            scene->setProperty("wheelTravelTarget", 1.0);
            scene->setProperty("wheelTravel", 1.0);
            QTRY_VERIFY(plainValue(renderer->property("projectedEntryGeometry")) != before);
            QTest::qWait(100);
            const double offCorner = seen(false);
            QVERIFY2(onCorner > 0.3 && qAbs(offCorner - onCorner) < 0.01 * onCorner,
                     qPrintable(QStringLiteral("%1 %2 %3").arg(outline).arg(onCorner).arg(offCorner)));
        }
    }

    // On a panel scaled up and tilted the near icons pass the camera. The
    // others are still drawn, and their places for the pointer and for
    // folders are where they are drawn; an icon behind the camera has no
    // place, keeps nothing clear of itself, and is not what the panel is
    // measured by.
    void iconsBehindTheCameraLeaveTheOthersTheirPlaces()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real zoom: 1
                panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 150,
                                   scene3DQuality: "low", iconSize: 48, spacing: 8, layoutPadding: 10,
                                   scene3DCameraPitch: 60, scene3DCameraYaw: 0, scene3DScale: zoom,
                                   scene3DTransitions: false, scene3DFloat: false})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}})
                orderedEntries: [0, 1, 2, 3, 4, 5, 6, 7].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/BehindCameraConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), proceduralLookTheme()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QObject *view = objectValue(renderer->property("viewport"));
        QVERIFY(view);
        const auto places = [&]() {
            return plainValue(renderer->property("projectedEntryGeometry")).toList();
        };
        const auto width = [](const QVariant &place) {
            return place.toMap().value(QStringLiteral("width")).toDouble();
        };
        const auto unseen = [&]() {
            const QVariantList all = places();
            return int(std::count_if(all.cbegin(), all.cend(), [&](const QVariant &place) { return !(width(place) > 0); }));
        };
        QTRY_COMPARE(places().size(), 8);
        QCOMPARE(unseen(), 0);
        QList<double> factors;
        bool firstUnseen = false;
        // The first icon at one end of the ring, then at the other: once
        // before the camera and once behind it.
        for (const double travel : {0.0, 4.0})
        {
            const QVariantList before = places();
            scene->setProperty("zoom", 8.0);
            scene->setProperty("wheelTravelTarget", travel);
            scene->setProperty("wheelTravel", travel);
            QTRY_VERIFY(places() != before);
            QTest::qWait(200);
            QTRY_VERIFY(!renderer->property("projectionStale").toBool());
            const QVariantList now = places();
            QCOMPARE(now.size(), 8);
            const int behind = unseen();
            QVERIFY2(behind > 0 && behind < 8, qPrintable(QStringLiteral("%1 icons behind the camera").arg(behind)));
            firstUnseen = firstUnseen || !(width(now.first()) > 0);
            const QVariantList anchors = plainValue(scene->property("popupAnchors")).toMap()
                .value(QStringLiteral("entries")).toList();
            QCOMPARE(anchors.size(), 8);
            for (int index = 0; index < 8; ++index)
            {
                if (!(width(now.at(index)) > 0))
                {
                    // Its popup opens on the panel all the same.
                    const QVariantMap anchor = anchors.at(index).toMap();
                    const QPointF at(anchor.value(QStringLiteral("x")).toDouble(), anchor.value(QStringLiteral("y")).toDouble());
                    QVERIFY(QRectF(0, 0, scene->width(), scene->height()).adjusted(-48, -48, 48, 48).contains(at));
                    continue;
                }
                auto *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index));
                QObject *anchor = node ? objectValue(node->property("inputAnchor")) : nullptr;
                QVERIFY(anchor);
                QVector3D drawn;
                QVERIFY(projectScenePoint(view, anchor->property("scenePosition").value<QVector3D>(), drawn));
                QVariant geometry;
                QVERIFY(QMetaObject::invokeMethod(scene, "entryGeometryAt", Q_RETURN_ARG(QVariant, geometry),
                                                  Q_ARG(QVariant, index)));
                const QVariantMap position = plainValue(geometry).toMap().value(QStringLiteral("position")).toMap();
                const double half = plainValue(scene->property("layoutGeometry")).toMap()
                    .value(QStringLiteral("iconSize")).toDouble() / 2;
                const QString where = QStringLiteral("icon %1 is drawn at %2 %3, its place is %4 %5").arg(index)
                    .arg(drawn.x()).arg(drawn.y()).arg(position.value(QStringLiteral("x")).toDouble() + half)
                    .arg(position.value(QStringLiteral("y")).toDouble() + half);
                QVERIFY2(qAbs(position.value(QStringLiteral("x")).toDouble() + half - drawn.x()) < 1, qPrintable(where));
                QVERIFY2(qAbs(position.value(QStringLiteral("y")).toDouble() + half - drawn.y()) < 1, qPrintable(where));
            }
            QVariant keep;
            QVERIFY(QMetaObject::invokeMethod(scene, "folderKeepOut", Q_RETURN_ARG(QVariant, keep)));
            const QVariantList rects = plainValue(keep).toMap().value(QStringLiteral("rects")).toList();
            QCOMPARE(rects.size(), 8 - behind);
            for (const QVariant &rect : rects)
                QVERIFY(width(rect) > 0);
            QVariant factor;
            QVERIFY(QMetaObject::invokeMethod(scene, "seenTrackFactor", Q_RETURN_ARG(QVariant, factor),
                                              Q_ARG(QVariant, 16), Q_ARG(QVariant, false)));
            factors.append(factor.toDouble());
        }
        QVERIFY(firstUnseen);
        QVERIFY2(qAbs(factors.at(0) - factors.at(1)) < 0.01 * factors.at(0),
                 qPrintable(QStringLiteral("%1 %2").arg(factors.at(0)).arg(factors.at(1))));
    }

    // Picking the Top or Side panel
    // while a 3D free panel was previewed killed Arch Dock (SIGSEGV in
    // QSGRhiLayer::grab, called from QQuick3DTexture's afterSynchronizing
    // update of an icon texture whose source had already left the window).
    // One event turn swaps the preview's panel, look, entries and mode, as
    // the Studio's panel switch does; the process lives through the frames
    // after it, both ways, several times. A 3D panel losing every entry and
    // a whole preview being unloaded take the same way out. The freed layer
    // is only read, so a run shows the crash reliably with freed memory
    // overwritten (MALLOC_PERTURB_, see run-rendering-import-smoke.sh).
    void previewSwitchFromTrue3DToAnEdgePanel()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // The private RHI invocation is the real scene gate.
        if (!qEnvironmentVariableIsSet("MALLOC_PERTURB_"))
            QSKIP("Runs in its own invocation, with freed memory overwritten.");
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(themeRoot
            + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QVariantMap theme = package.package->runtimeProjection();
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        const QString glyph = QUrl::fromLocalFile(glyphFixture).toString();
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            Item {
                property alias previewActive: loader.active
                readonly property Item preview: loader.item
                width: 760
                height: 190
                Loader {
                    id: loader
                    anchors.fill: parent
                    sourceComponent: LivePanelPreview {
                        contentMargin: 6
                        animationProfiles: ({reducedMotion: true})
                    }
                }
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/PreviewConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const QVariantList entries{
            QVariantMap{{"id", "one"}, {"displayName", "One"}, {"iconName", glyph}},
            QVariantMap{{"id", "two"}, {"displayName", "Two"}, {"iconName", glyph}},
            QVariantMap{{"id", "three"}, {"displayName", "Three"}, {"iconName", glyph}}};
        const QVariantMap free{{"edge", "free"}, {"type", "launcher"}, {"layout", "ring"},
            {"layoutRadius", 120}, {"iconSize", 40}, {"layoutPadding", 10},
            {"rendererTier", "true3d"}, {"scene3DQuality", "low"},
            {"panelThemeId", theme.value(QStringLiteral("id"))}};
        const auto edge = [](const QString &side) {
            return QVariantMap{{"edge", side}, {"type", "hybrid"}, {"layout", "adaptive"},
                {"dynamic", true}, {"width", 720}, {"height", 76}, {"iconSize", 52},
                {"rendererTier", "procedural2d"}, {"visible", false}};
        };
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *host = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(host);
        host->setParentItem(window.contentItem());
        QObject *preview = nullptr;
        const auto showFreePanel = [&]() {
            preview = objectValue(host->property("preview"));
            if (!preview) return false;
            preview->setProperty("useProvidedEntries", true);
            preview->setProperty("panelDefinition", free);
            preview->setProperty("themeDefinition", theme);
            preview->setProperty("orderedEntries", entries);
            preview->setProperty("previewMode", QStringLiteral("free"));
            return true;
        };
        QVERIFY(showFreePanel());
        window.resize(760, 190);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // Every order the Studio's bindings may hand the changes over in.
        const QList<QByteArrayList> orders{
            {"panelDefinition", "themeDefinition", "orderedEntries", "previewMode"},
            {"orderedEntries", "panelDefinition", "themeDefinition", "previewMode"},
            {"themeDefinition", "orderedEntries", "panelDefinition", "previewMode"},
            {"previewMode", "orderedEntries", "themeDefinition", "panelDefinition"},
            {"orderedEntries", "themeDefinition", "previewMode", "panelDefinition"},
            {"themeDefinition", "panelDefinition", "previewMode", "orderedEntries"}};
        for (int round = 0; round < orders.size(); ++round)
        {
            QTRY_COMPARE_WITH_TIMEOUT(preview->property("activeRendererTier").toString(),
                                     QStringLiteral("true3d"), 5000);
            QTest::qWait(250);
            const bool side = round % 2 == 1;
            const QVariantMap changes{
                {"panelDefinition", edge(side ? QStringLiteral("right") : QStringLiteral("top"))},
                {"themeDefinition", QVariantMap{}}, {"orderedEntries", QVariantList{}},
                {"previewMode", side ? QStringLiteral("vertical") : QStringLiteral("horizontal")}};
            for (const QByteArray &name : orders.at(round))
                preview->setProperty(name.constData(), changes.value(QString::fromLatin1(name)));
            QTest::qWait(300);
            QCOMPARE(preview->property("activeRendererTier").toString(), QStringLiteral("procedural2d"));
            QVERIFY(showFreePanel());
        }
        // The 3D panel keeps its scene and loses every entry, then gets them back.
        for (int round = 0; round < 2; ++round)
        {
            QTRY_COMPARE_WITH_TIMEOUT(preview->property("activeRendererTier").toString(),
                                     QStringLiteral("true3d"), 5000);
            QTest::qWait(250);
            preview->setProperty("orderedEntries", QVariantList{});
            QTest::qWait(300);
            preview->setProperty("orderedEntries", entries);
        }
        // The whole preview goes, as the Studio's preset preview does, and comes back.
        for (int round = 0; round < 2; ++round)
        {
            QTRY_COMPARE_WITH_TIMEOUT(preview->property("activeRendererTier").toString(),
                                     QStringLiteral("true3d"), 5000);
            QTest::qWait(250);
            host->setProperty("previewActive", false);
            QTest::qWait(300);
            host->setProperty("previewActive", true);
            QVERIFY(showFreePanel());
        }
        QTRY_COMPARE_WITH_TIMEOUT(preview->property("activeRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
    }

    // On the desktop the panel's own handles edit its 3D
    // transform with the mouse. Each finished drag is reported once; a
    // cancelled drag leaves the scene and reports nothing; outside edit mode
    // there are no handles and a press changes nothing.
    // A look without a 3D mesh of its
    // own stands on a platform generated along its own layout, in its own
    // colours, with upright icons on pedestals. Every supported shape, the
    // the baked blue ring and the steel octagon, drawn by the real RHI.
    void tileBubblesPlacementAndOrbitRenderUnderRhi();

    // A panel decoration on a 3D panel stands as a solid of its own, drawn by
    // the real RHI: a soft one rounded (a nebula, in its own colours), walled
    // ones (gold filigree, a starship's hull with its lights), one round
    // all the way round (an oak branch's tubes) and one of plasma, its stands
    // too, its threads seen in its gas. Its shaders build - one that
    // does not leaves the panel bare with no other sign - and it is drawn
    // across the band between every two icons.
    void decorationsStandAsSolids_data();
    void decorationsStandAsSolids();
    void hologramsDrawAsLight_data();
    void hologramsDrawAsLight();
    void flatHologramsKeepTheirSize();
    // A 3D icon as a hologram on a flat panel is its solid made of light in
    // the icon's own small 3D view, not its flat picture made light.
    void threeDHologramsOnFlatPanels();
    void turningPanelKeepsItsLayout();
    // A free 3D panel's icon keeps the pointer while its animation turns it
    // edge-on or moves it, as on a flat panel: the pointer finds the icon at
    // its resting square. Its moves go across and up the screen, and the Glow
    // animation lights the icon's own glow, the view's glow pass kept ready.
    void freePanelIconsKeepThePointerAsTheyMove();
    void edgePanelIconsKeepThePointerAsTheyMove_data();
    void edgePanelIconsKeepThePointerAsTheyMove();
    // Light glow tames the hologram light where it is brightest, where it
    // leaves the panel: with none, far fewer pixels burn near white; Light
    // glow reach widens the view's glow while the light glows.
    void hologramLightGlowFollowsItsSetting();
    // A 3D panel's stands wear their look in the look's colour, a look that
    // is light keeps its light under a glow, a look that takes no light
    // round it has no glow, and Same as the panel wears what the panel is
    // seen wearing: its look's picture laid once, or its decoration's body
    // with the decoration's lights for the glow.
    void standsWearTheirLook();
    void standsWearThePanelsDecoration();
    // An edge panel's hologram icons on its tilted plate float in the light a
    // free panel's do, from their places away from the screen's edge: a top
    // panel's hang below their lenses, a side panel's float beside them, and
    // the light reaches into their near part. The panel leans either way.
    void edgeHologramsFloatAwayFromTheEdge_data();
    void edgeHologramsFloatAwayFromTheEdge();
    // A decoration on an edge panel in 3D keeps the size it was designed at:
    // it asks for a panel thick enough, and in one it is seen whole.
    void edgeDecorationsKeepTheirSize_data();
    void edgeDecorationsKeepTheirSize();
    void roundBladeTakesNoTilt_data();
    void roundBladeTakesNoTilt();
    void edgeStandsStandUnderTheirIcons_data();
    void edgeStandsStandUnderTheirIcons();
    // Round a free ring, tilted either way, plain or wearing a decoration,
    // every icon is seen straight on, never from its side, every stand lies
    // as level as the next, and nothing of either is inside the panel.
    void freeIconsStandUprightOnEveryTilt();
    void edgeGlowFadesWhereNoWindowReaches_data();
    void edgeGlowFadesWhereNoWindowReaches();
    void edgePanelGlowAgreesWithTheView();
    // A glow switched off and on again draws each of its passes with the
    // right shader: Qt keeps pipelines by the address of a shader that is
    // gone, and a panel with nothing bright on it glowed white.
    void aGlowSwitchedOnAgainIsItself();
    void clearPicturePartsDoNotGlow();
    void edgeIconsAreSeenStraightOn_data();
    void edgeIconsAreSeenStraightOn();
    void edgeIconMaterialsMatchTheBuiltInLook();
    // The render quality a 3D edge panel is offered sets the size its view
    // is drawn at and how its edges are smoothed, as a free panel's.
    void edgePanelDrawsAtItsRenderQuality_data();
    void edgePanelDrawsAtItsRenderQuality();
    void edgePlateWearsItsPanelpaper_data();
    void edgePlateWearsItsPanelpaper();
    void reflectionsAreOnOrOff_data();
    void reflectionsAreOnOrOff();
    void projectorLightOnlyAddsLight();
    void hologramGlowRisesWithItsSetting_data();
    void hologramGlowRisesWithItsSetting();
    // A flat 3D icon's view loads, and every node in it stands directly in
    // its scene: the hologram's glow beside the solid, not inside it.
    void flatIconSolidViewKeepsEveryNodeInItsScene();
    // Every Qt Quick 3D texture drawn from a live item asks that the item be
    // in the scene's own window: without it, a texture refreshes a layer in
    // another window, or a freed one, after every frame.
    void liveTexturesAskForTheirWindow();
    // A 3D panel and a flat panel's 3D icons moved into another window (as
    // Plasma does when a screen comes back, and an edge panel's dock into
    // its window over the panel): no 3D view goes along; each is made anew
    // in the new window.
    void threeDViewsNeverEnterANewWindow();
    // 3D switched off in place lets its live pictures go first, shows the
    // flat look, and drops the scene a few frames later; switched on again
    // at once it keeps its scene.
    void threeDPanelLetsGoInTwoSteps();
    // Plasma's crash when a screen came back: Qt Quick 3D numbers a scene's
    // nodes for each window and keeps a node's number when it already
    // carries the window's current count, so a scene carried from a busy
    // window into a new one, at the right count, read past the end of the
    // new window's list. Tried at every count up to a limit.
    void newWindowNeverReadsAnotherWindowsNodes();

    void generatedPlatformsFollowTheLayoutAndLook_data()
    {
        QTest::addColumn<QString>("layout");
        QTest::addColumn<QString>("themeId");
        QTest::addColumn<QString>("shape");
        for (const char *layout : {"circular", "ring", "ellipse"})
            QTest::newRow(layout) << QString::fromLatin1(layout) << QString() << QStringLiteral("ring");
        QTest::newRow("radial") << QStringLiteral("radial") << QString() << QStringLiteral("arc");
        for (const char *layout : {"triangle", "square", "pentagon", "hexagon", "octagon", "polygon"})
            QTest::newRow(layout) << QString::fromLatin1(layout) << QString() << QStringLiteral("polygon");
        QTest::newRow("baked blue ring") << QStringLiteral("ring")
            << QStringLiteral("ring-platform-blue") << QStringLiteral("ring");
        QTest::newRow("baked steel octagon") << QStringLiteral("octagon")
            << QStringLiteral("octagon-platform-steel") << QStringLiteral("polygon");
    }

    void generatedPlatformsFollowTheLayoutAndLook()
    {
        QFETCH(QString, layout);
        QFETCH(QString, themeId);
        QFETCH(QString, shape);
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // A generated platform is drawn only by the real RHI scene.
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());

        // The look as PanelRegistry::genericScene3D projects it: a procedural
        // neon style, or a baked package with the palette of its artwork.
        QVariantMap theme{
            {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
            {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
            {QStringLiteral("id"), QStringLiteral("procedural-look")},
            {QStringLiteral("name"), QStringLiteral("Procedural look")},
            {QStringLiteral("capabilities"), QVariantMap{
                {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
                {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
                {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}}};
        QVariantMap generated;
        QVariantMap palette;
        if (!themeId.isEmpty())
        {
            const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
                QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
            const auto package = ArchDock::ThemePackage::load(themeRoot + QStringLiteral("/")
                + themeId + QStringLiteral("/archdock-theme.json"));
            QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
            theme = package.package->runtimeProjection();
            QVariantMap capabilities = theme.value(QStringLiteral("capabilities")).toMap();
            QVariantList tiers = capabilities.value(QStringLiteral("rendererTiers")).toList();
            tiers.prepend(QStringLiteral("true3d"));
            capabilities.insert(QStringLiteral("rendererTiers"), tiers);
            theme.insert(QStringLiteral("capabilities"), capabilities);
            const auto sampled = ArchDock::LookPalette::fromArtwork(theme);
            QVERIFY(sampled.has_value());
            palette = *sampled;
            generated.insert(QStringLiteral("palette"), palette);
        }
        theme.insert(QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), generated},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 0},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}});
        theme.insert(QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}});

        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                required property string layoutName
                property real pitch: 0
                property real fold: 0
                property real thickness: 1
                property bool moving: false
                property string picture: ""
                property string look: ""
                property real depth: 0.8
                property string rise: "light"
                property string direction: "inward"
                property real contrast: 0.35
                property string standPicture: ""
                property int count: 6
                property real deep: 0
                panelDefinition: Object.assign({rendererTier: "true3d", layout: layoutName, layoutRadius: 120, iconTilesEnabled: false,
                                   scene3DQuality: "high", iconSize: 40, layoutPadding: 10, scene3DPositionZ: deep,
                                   pathSides: 7, appearance: "neon", scene3DCameraPitch: pitch,
                                   scene3DTransitions: false, scene3DFold: fold, scene3DThickness: thickness,
                                   panelMotionTarget: "items", panelRotationMode: moving ? "clockwise" : "none",
                                   panelTravelSpeed: 2, panelRotationTrigger: "idle", scene3DIconDepth: 0},
                                   picture.length ? {panelPicture: picture, scene3DTexture: "picture",
                                                     panelPictureDepth: depth, panelPictureRise: rise,
                                                     panelPictureDirection: direction,
                                                     panelPictureContrast: contrast} : {},
                                   look.length ? {scene3DMaterial: look} : {},
                                   standPicture.length ? {pedestalShape: "disc", pedestalPicture: standPicture,
                                                          pedestalMaterial: "picture", pedestalPictureDepth: depth} : {})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}})
                orderedEntries: Array.from({length: count}, function(own, index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/GeneratedConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("layoutName"), layout},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QObject *viewport = objectValue(renderer->property("viewport"));
        QObject *content = renderer->findChild<QObject *>(QStringLiteral("mesh-scene-content"));
        QVERIFY(viewport && content);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
        if (layout == QStringLiteral("circular")) {
            // A static production scene must settle after projection, even
            // when frame completion updates its input geometry.
            QSignalSpy idleFrames(&window, &QQuickWindow::frameSwapped);
            QTest::qWait(250);
            idleFrames.clear();
            QTest::qWait(1000);
            qInfo() << "NATIVE_STATIC_FRAMES" << idleFrames.count() << "over 1000 ms";
            QVERIFY2(idleFrames.count() <= 4,
                     "A settled static 3D scene must not continuously request frames");
        }

        // The platform is the generated one, of the layout's own shape.
        const QVariantMap platform = plainValue(renderer->property("generatedPlatform")).toMap();
        QCOMPARE(platform.value(QStringLiteral("shape")).toString(), shape);
        const double scale = renderer->property("platformScale").toDouble();
        const double top = renderer->property("platformTop").toDouble();
        const double track = platform.value(QStringLiteral("track")).toDouble();
        const double band = platform.value(QStringLiteral("band")).toDouble();

        // Every icon stands on the platform's flat top.
        const QVariantList positions = platform.value(QStringLiteral("positions")).toList();
        const QVariantList normals = platform.value(QStringLiteral("normals")).toList();
        const QVariantList indexes = platform.value(QStringLiteral("indexes")).toList();
        const int rimOffset = platform.value(QStringLiteral("rimOffset")).toInt();
        const auto vertex = [&](int index) {
            const QVariantList p = positions.value(indexes.value(index).toInt()).toList();
            return QPointF(p.value(0).toDouble(), p.value(1).toDouble());
        };
        const auto onTop = [&](const QPointF &point) {
            for (int i = 0; i + 2 < rimOffset; i += 3) {
                if (normals.value(indexes.value(i).toInt()).toList().value(2).toDouble() < 0.999)
                    continue;
                const QPointF a = vertex(i), b = vertex(i + 1), c = vertex(i + 2);
                const auto side = [](QPointF p, QPointF q, QPointF r) {
                    return (p.x() - r.x()) * (q.y() - r.y()) - (q.x() - r.x()) * (p.y() - r.y());
                };
                const double d1 = side(point, a, b), d2 = side(point, b, c), d3 = side(point, c, a);
                if (!((d1 < -1e-9 || d2 < -1e-9 || d3 < -1e-9) && (d1 > 1e-9 || d2 > 1e-9 || d3 > 1e-9)))
                    return true;
            }
            return false;
        };
        for (int index = 0; index < 6; ++index) {
            QObject *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index));
            QVERIFY(node);
            QVector3D local;
            QVERIFY(QMetaObject::invokeMethod(content, "mapPositionFromScene", Q_RETURN_ARG(QVector3D, local),
                Q_ARG(QVector3D, node->property("scenePosition").value<QVector3D>())));
            // The pedestal's whole footprint, not only its middle.
            const double footprint = 0.18 * 40 / scale;
            for (int step = 0; step <= 8; ++step) {
                const double x = local.x() / scale + (step < 8 ? footprint * std::cos(step * M_PI / 4) : 0);
                const double y = local.y() / scale + (step < 8 ? footprint * std::sin(step * M_PI / 4) : 0);
                QVERIFY2(onTop(QPointF(x, y)), qPrintable(QStringLiteral(
                    "%1 entry %2's pedestal reaches %3,%4, off the platform").arg(layout).arg(index)
                    .arg(x).arg(y)));
            }
            QVERIFY(local.z() > top);
        }

        const auto pixels = [&]() -> QImage {
            return panelPixels(qobject_cast<QQuickItem *>(viewport));
        };
        // A point of the platform's own frame (units of its scale) as drawn.
        const auto drawn = [&](double x, double y) {
            QVector3D world, view;
            QMetaObject::invokeMethod(content, "mapPositionToScene", Q_RETURN_ARG(QVector3D, world),
                Q_ARG(QVector3D, QVector3D(x * scale, y * scale, top)));
            projectScenePoint(viewport, world, view);
            return QPoint(qRound(view.x()), qRound(view.y()));
        };
        QTest::qWait(200);
        const QImage seen = pixels();
        QVERIFY(!seen.isNull());
        const auto at = [&](double x, double y) { return seen.pixelColor(drawn(x, y)); };
        const auto opaque = [&](double x, double y) { return at(x, y).alpha() > 200; };
        const auto clear = [&](double x, double y) { return at(x, y).alpha() < 32; };
        QVERIFY2(clear(0, 0), "the platform's middle is open");

        // The silhouette is the layout's shape, which a ring would not be.
        if (layout == QStringLiteral("ellipse")) {
            QVERIFY2(opaque(0, track * 0.62), "the ellipse's top edge");
            QVERIFY2(clear(0, track), "no circle above the ellipse");
            QVERIFY2(opaque(track, 0), "the ellipse's side");
        } else if (layout == QStringLiteral("radial")) {
            // The 300-degree arc opens on the left, where the layout's path does.
            QVERIFY2(clear(-track, 0), "the radial arc's gap is open");
            QVERIFY2(opaque(track, 0), "the radial arc's far side");
        } else if (shape == QStringLiteral("polygon")) {
            const int sides = platform.value(QStringLiteral("shape")).toString() == QStringLiteral("polygon")
                ? (layout == QStringLiteral("triangle") ? 3 : layout == QStringLiteral("square") ? 4
                   : layout == QStringLiteral("pentagon") ? 5 : layout == QStringLiteral("hexagon") ? 6
                   : layout == QStringLiteral("octagon") ? 8 : 7) : 0;
            const double mitre = 1 / std::cos(M_PI / sides);
            const double corner = track + (band + 0.05) * mitre;
            const double edge = track * std::cos(M_PI / sides) + band + 0.05;
            const double probe = (corner + edge) / 2;
            // Every corner, the first straight up, reaches past the probe and
            // no edge's middle does: exactly this many sides, this way up.
            for (int k = 0; k < sides; ++k) {
                const double vertexAngle = M_PI / 2 - k * 2 * M_PI / sides;
                const double edgeAngle = vertexAngle - M_PI / sides;
                QVERIFY2(opaque(probe * std::cos(vertexAngle), probe * std::sin(vertexAngle)),
                         qPrintable(QStringLiteral("%1 corner %2 at %3").arg(layout).arg(k).arg(probe)));
                QVERIFY2(clear(probe * std::cos(edgeAngle), probe * std::sin(edgeAngle)),
                         qPrintable(QStringLiteral("%1 edge %2 middle at %3").arg(layout).arg(k).arg(probe)));
            }
        } else {
            for (int step = 0; step < 8; ++step)
                QVERIFY(opaque(track * std::cos(step * M_PI / 4 + 0.2), track * std::sin(step * M_PI / 4 + 0.2)));
        }

        // The look's own colours: between the icons, on the platform's top.
        if (!themeId.isEmpty() || layout == QStringLiteral("ring")) {
            double r = 0, g = 0, b = 0;
            int count = 0;
            const QVariantList rects = plainValue(renderer->property("projectedEntryGeometry")).toList();
            for (int step = 0; step < 24; ++step) {
                const double angle = step * M_PI / 12 + 0.13;
                double x = track * std::cos(angle), y = track * std::sin(angle);
                if (shape == QStringLiteral("polygon")) {
                    // Along the polygon's own centre line, half way along each side.
                    const int sides = layout == QStringLiteral("octagon") ? 8 : 7;
                    const double side = std::floor(step / 3.0);
                    const double a0 = M_PI / 2 - side * 2 * M_PI / sides;
                    const double a1 = a0 - 2 * M_PI / sides;
                    const double t = (step % 3 + 1) / 4.0;
                    x = track * ((1 - t) * std::cos(a0) + t * std::cos(a1));
                    y = track * ((1 - t) * std::sin(a0) + t * std::sin(a1));
                }
                const QPoint point = drawn(x, y);
                bool covered = false;
                for (const QVariant &value : rects) {
                    const QVariantMap rect = value.toMap();
                    covered |= QRectF(rect.value("x").toDouble() - 4, rect.value("y").toDouble() - 4,
                                      rect.value("width").toDouble() + 8,
                                      rect.value("height").toDouble() + 8).contains(point);
                }
                const QColor colour = seen.pixelColor(point);
                if (covered || colour.alpha() < 200) continue;
                r += colour.redF(); g += colour.greenF(); b += colour.blueF();
                ++count;
            }
            QVERIFY2(count >= 6, qPrintable(QStringLiteral("%1 platform samples").arg(count)));
            const QColor body = QColor::fromRgbF(r / count, g / count, b / count);
            if (themeId == QStringLiteral("ring-platform-blue")) {
                // Dark teal like its artwork, not the cyan mesh's light steel blue.
                QVERIFY2(std::abs(body.hslHueF() - QColor(QStringLiteral("#123c52")).hslHueF()) < 0.06
                         && body.lightnessF() < 0.4, qPrintable(body.name()));
                QVERIFY2(QColor(QStringLiteral("#7098ae")).lightnessF() - body.lightnessF() > 0.2,
                         qPrintable(body.name()));
            } else if (themeId == QStringLiteral("octagon-platform-steel")) {
                QVERIFY2(body.hslSaturationF() < 0.3, qPrintable(body.name()));
            } else {
                // The neon look's own cyan stroke colour.
                QVERIFY2(std::abs(body.hslHueF() - QColor(QStringLiteral("#50e6ff")).hslHueF()) < 0.05,
                         qPrintable(body.name()));
            }
        }
        const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        const QString tag = QString::fromLatin1(QTest::currentDataTag()).replace(QLatin1Char(' '), QLatin1Char('-'));
        if (!evidence.isEmpty()) {
            QVERIFY(QDir().mkpath(evidence + QStringLiteral("/generated")));
            QVERIFY(seen.save(evidence + QStringLiteral("/generated/") + tag + QStringLiteral("-top.png")));
        }

        // A picture is worn as it is: the ring shows the picture's own red
        // and blue, solid and still, with none of the neon look's cyan, metal
        // or flow laid over it.
        if (layout == QStringLiteral("ring")) {
            const QString picture = QFINDTESTDATA("fixtures/pictures/red-blue.png");
            QVERIFY(!picture.isEmpty());
            scene->setProperty("picture", QUrl::fromLocalFile(picture).toString());
            QTRY_COMPARE(renderer->property("textureMaterial").toString(), QStringLiteral("picture"));
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("materialTextureReady").toBool(), 5000);
            QVERIFY(!renderer->property("materialAnimationActive").toBool());
            const QVariantMap worn = plainValue(renderer->property("platformMaterial")).toMap();
            QCOMPARE(worn.value(QStringLiteral("vertexColours")).toBool(), false);
            QCOMPARE(worn.value(QStringLiteral("metalness")).toDouble(), 0.0);
            QCOMPARE(worn.value(QStringLiteral("opacity")).toDouble(), 1.0);
            QCOMPARE(worn.value(QStringLiteral("emissiveStrength")).toDouble(), 0.0);
            QTest::qWait(200);
            const QImage pictured = pixels();
            QVERIFY(!pictured.isNull());
            const QVariantList entries = plainValue(renderer->property("projectedEntryGeometry")).toList();
            int red = 0, blue = 0, cyan = 0;
            for (int step = 0; step < 48; ++step) {
                const double angle = step * M_PI / 24 + 0.05;
                const QPoint point = drawn(track * std::cos(angle), track * std::sin(angle));
                bool covered = false;
                for (const QVariant &value : entries) {
                    const QVariantMap rect = value.toMap();
                    covered |= QRectF(rect.value("x").toDouble() - 4, rect.value("y").toDouble() - 4,
                                      rect.value("width").toDouble() + 8,
                                      rect.value("height").toDouble() + 8).contains(point);
                }
                const QColor colour = pictured.pixelColor(point);
                if (covered || colour.alpha() < 200) continue;
                red += colour.red() > colour.green() + 60 && colour.red() > colour.blue() + 60;
                blue += colour.blue() > colour.green() + 60 && colour.blue() > colour.red() + 60;
                cyan += colour.green() > colour.red() + 60 && colour.blue() > colour.red() + 60;
            }
            QVERIFY2(red >= 3 && blue >= 3 && cyan == 0, qPrintable(QStringLiteral(
                "%1 red, %2 blue, %3 cyan samples").arg(red).arg(blue).arg(cyan)));
            if (!evidence.isEmpty())
                QVERIFY(pictured.save(evidence + QStringLiteral("/generated/") + tag + QStringLiteral("-picture.png")));
            // It is worn as a real surface, its brightness its height: the
            // platform's mesh is cut finely and rises as deep as Relief depth.
            QObject *platformNode = renderer->findChild<QObject *>(QStringLiteral("mesh-platform"));
            QVERIFY(platformNode);
            QTRY_VERIFY(platformNode->property("risesReady").toBool());
            QVERIFY(objectValue(platformNode->property("reliefMaterial")));
            scene->setProperty("depth", 0.0);
            QTest::qWait(200);
            const QImage flat = pixels();
            scene->setProperty("depth", 1.0);
            QTest::qWait(200);
            const QImage deep = pixels();
            QVERIFY2(!flat.isNull() && flat != deep, "Relief depth changes the drawn surface");
            // Raising the dark parts instead of the light ones changes it too.
            scene->setProperty("rise", QStringLiteral("dark"));
            QTRY_VERIFY(renderer->property("pictureRaisesDark").toBool());
            QTest::qWait(200);
            QVERIFY2(pixels() != deep, "Raised parts changes the drawn surface");
            scene->setProperty("rise", QStringLiteral("light"));
            // Rising out of the band instead of sinking into it changes it too.
            scene->setProperty("direction", QStringLiteral("outward"));
            QTRY_VERIFY(renderer->property("pictureRisesOut").toBool());
            QTest::qWait(200);
            QVERIFY2(pixels() != deep, "Relief direction changes the drawn surface");
            scene->setProperty("direction", QStringLiteral("inward"));
            // A steeper climb through the midtone changes it too.
            scene->setProperty("contrast", 1.0);
            QTRY_COMPARE(renderer->property("pictureContrast").toDouble(), 1.0);
            QTest::qWait(200);
            QVERIFY2(pixels() != deep, "Relief contrast changes the drawn surface");
            scene->setProperty("contrast", 0.35);
            if (!evidence.isEmpty()) {
                QVERIFY(flat.save(evidence + QStringLiteral("/generated/") + tag + QStringLiteral("-picture-flat.png")));
                QVERIFY(deep.save(evidence + QStringLiteral("/generated/") + tag + QStringLiteral("-picture-deep.png")));
            }
            scene->setProperty("depth", 0.8);
            // A stand wearing a picture of its own rises the same way.
            scene->setProperty("standPicture", QUrl::fromLocalFile(QFINDTESTDATA("fixtures/pictures/red-blue.png")).toString());
            QTRY_VERIFY(renderer->property("pedestalPictureRelief").toBool());
            QObject *standNode = renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-0"));
            QVERIFY(standNode);
            QTRY_VERIFY(standNode->property("risesReady").toBool());
            QVERIFY(objectValue(standNode->property("reliefMaterial")));
            // However many icons, the stands share what the triangle limit
            // leaves, and the panel stays in 3D.
            QVERIFY(renderer->property("pedestalTriangles").toInt() > 4000);
            for (const int count : {12, 24, 6})
            {
                scene->setProperty("count", count);
                QTRY_COMPARE(plainValue(renderer->property("entryGeometry")).toList().size(), count);
                QVERIFY2(renderer->property("geometryWithinBudget").toBool(), qPrintable(QString::number(count)));
                QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
            }
            QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
            scene->setProperty("standPicture", QString());
            QTRY_VERIFY(!renderer->property("pedestalPictureRelief").toBool());
            // Picture as the platform's Look wears it the same way; without a
            // picture that Look is the theme's own, and the scene stays drawn.
            scene->setProperty("look", QStringLiteral("picture"));
            QTRY_COMPARE(renderer->property("materialLook").toString(), QStringLiteral("picture"));
            QCOMPARE(plainValue(renderer->property("platformMaterial")).toMap()
                .value(QStringLiteral("vertexColours")).toBool(), false);
            scene->setProperty("picture", QString());
            QTRY_VERIFY(renderer->property("textureMaterial").toString() != QStringLiteral("picture"));
            QCOMPARE(renderer->property("materialLook").toString(), QStringLiteral("theme"));
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("materialTextureReady").toBool(), 5000);
            QVERIFY(renderer->property("rendererReady").toBool());
            scene->setProperty("look", QString());
        }

        // The plane a river's mirror images are laid by goes with the panel.
        const auto waterDepth = [&] { return renderer->property("mirrorPoint").value<QVector3D>().z(); };
        const float stoodAt = waterDepth();
        scene->setProperty("deep", 0.5);
        QTRY_VERIFY(std::abs(waterDepth() - stoodAt) > 1);
        scene->setProperty("deep", 0.0);
        QTRY_VERIFY(std::abs(waterDepth() - stoodAt) < 0.01);

        // Tilted: icons face the viewer and stand on pedestals above the top.
        const QVariant flatRects = plainValue(renderer->property("projectedEntryGeometry"));
        scene->setProperty("pitch", 45.0);
        QTRY_COMPARE(renderer->property("shownPitch").toDouble(), 45.0);
        // The input rectangles follow the tilt once a frame has drawn it.
        QTRY_VERIFY(plainValue(renderer->property("projectedEntryGeometry")) != flatRects);
        QTest::qWait(200);
        const QImage tilted = pixels();
        QVERIFY(!tilted.isNull());
        if (!evidence.isEmpty())
            QVERIFY(tilted.save(evidence + QStringLiteral("/generated/") + tag + QStringLiteral("-tilted.png")));
        const QVariantList rects = plainValue(renderer->property("projectedEntryGeometry")).toList();
        QCOMPARE(rects.size(), 6);
        for (int index = 0; index < 6; ++index) {
            const QVariantMap rect = rects.value(index).toMap();
            const double width = rect.value("width").toDouble(), height = rect.value("height").toDouble();
            QVERIFY2(width / height > 0.8 && width / height < 1.25, qPrintable(QStringLiteral(
                "entry %1 is drawn %2 x %3, not facing the viewer").arg(index).arg(width).arg(height)));
            QVERIFY2(height > 40 * 0.6, qPrintable(QStringLiteral("entry %1 is %2 high").arg(index).arg(height)));
            QObject *node = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-%1").arg(index));
            QObject *anchor = renderer->findChild<QObject *>(QStringLiteral("mesh-input-anchor-%1").arg(index));
            QVERIFY(node && anchor);
            QVector3D local, world, foot, base;
            QMetaObject::invokeMethod(content, "mapPositionFromScene", Q_RETURN_ARG(QVector3D, local),
                Q_ARG(QVector3D, node->property("scenePosition").value<QVector3D>()));
            QMetaObject::invokeMethod(content, "mapPositionToScene", Q_RETURN_ARG(QVector3D, world),
                Q_ARG(QVector3D, QVector3D(local.x(), local.y(), top)));
            projectScenePoint(viewport, world, foot);
            // The icon's bottom edge, where it stands.
            QMetaObject::invokeMethod(anchor, "mapPositionToScene", Q_RETURN_ARG(QVector3D, world),
                Q_ARG(QVector3D, QVector3D(0, -20, 0)));
            projectScenePoint(viewport, world, base);
            const double bottom = base.y();
            // Above the platform where it stands, not sunk into it ...
            QVERIFY2(bottom < foot.y(), qPrintable(QStringLiteral(
                "entry %1 reaches %2, its platform point is at %3").arg(index).arg(bottom).arg(foot.y())));
            // ... and held up by a pedestal right under it.
            const QPoint under(qRound((base.x() + foot.x()) / 2), qRound((bottom + foot.y()) / 2));
            QVERIFY2(tilted.pixelColor(under).alpha() > 200, qPrintable(QStringLiteral(
                "entry %1 has nothing under it at %2,%3").arg(index).arg(under.x()).arg(under.y())));
        }
        // All generated outlines fold their actual GPU mesh;
        // the entry feet and input projection move with it, then reset.
        const int triangles = renderer->property("triangleCount").toInt();
        const auto unfolded = plainValue(renderer->property("projectedEntryGeometry"));
        for (double fold : {0.75, -0.75}) {
            scene->setProperty("fold", fold);
            QTRY_COMPARE(renderer->property("platformFold").toDouble(), fold);
            QTRY_VERIFY(plainValue(renderer->property("projectedEntryGeometry")) != unfolded);
            QTest::qWait(150);
            const auto folded = pixels();
            QVERIFY(!folded.isNull() && folded != tilted);
            QCOMPARE(renderer->property("triangleCount").toInt(), triangles);
            if (!evidence.isEmpty()) QVERIFY(folded.save(evidence + "/generated/" + tag
                + QStringLiteral("-fold-%1.png").arg(fold)));
        }
        scene->setProperty("fold", 0.0);
        QTRY_COMPARE(renderer->property("platformFold").toDouble(), 0.0);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")), unfolded);
        QSignalSpy resetFrame(&window, &QQuickWindow::frameSwapped);
        window.update(); QVERIFY(resetFrame.wait(5000));
        QTest::mouseMove(&window, QPoint(0, 0));
        const auto wheelRects = plainValue(renderer->property("projectedEntryGeometry")).toList();
        const auto wheelRect = wheelRects[2].toMap();
        const QPointF wheelPoint(wheelRect.value("centerX").toDouble(), wheelRect.value("centerY").toDouble());
        QWheelEvent wheel(wheelPoint, window.mapToGlobal(wheelPoint.toPoint()), QPoint(), QPoint(0, 120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&window, &wheel);
        QTRY_COMPARE(scene->property("entryTravel").toDouble(), 1.0);
        QCOMPARE(scene->property("effectiveLayoutAngle").toDouble(), 0.0);
        scene->setProperty("moving", true);
        QTRY_VERIFY(scene->property("travelMotionActive").toBool());
        const double started = scene->property("entryTravel").toDouble();
        QTRY_VERIFY(scene->property("entryTravel").toDouble() > started + 0.2);
        QCOMPARE(scene->property("effectiveLayoutAngle").toDouble(), 0.0);
        if (layout == QStringLiteral("circular")) {
            QTest::qWait(1200);
            QObject *stats = objectValue(viewport->property("renderStats"));
            QVERIFY(stats);
            qInfo().noquote() << "NATIVE_FRAME_TIME generated-circle"
                << "intervalMs=" << stats->property("frameTime").toDouble()
                << "renderMs=" << stats->property("renderTime").toDouble()
                << "syncMs=" << stats->property("syncTime").toDouble()
                << "fps=" << stats->property("fps").toInt();
        }
        scene->setProperty("moving", false);
        QTRY_VERIFY(!scene->property("travelStepping").toBool());
        scene->setProperty("wheelTravel", 0.0); scene->setProperty("wheelTravelTarget", 0.0);
        if (layout == QStringLiteral("circular") || !themeId.isEmpty()) {
            bool behind = false, visible = false;
            const double period = plainValue(scene->property("trackWindow")).toMap().value("loop").toDouble();
            scene->setProperty("thickness", 4.0);
            for (double pitch : {45.0, -60.0}) {
                scene->setProperty("pitch", pitch);
                for (int step = 0; step <= 8; ++step) {
                    scene->setProperty("wheelTravel", period * step / 8);
                    scene->setProperty("wheelTravelTarget", period * step / 8);
                    QSignalSpy swapped(&window, &QQuickWindow::frameSwapped);
                    window.update(); QVERIFY(swapped.wait(5000));
                    const auto picture = pixels();
                    QVERIFY(!picture.isNull());
                    QVERIFY(renderer->property("rendererReady").toBool());
                    if (!evidence.isEmpty()) QVERIFY(picture.save(evidence + "/generated/" + tag
                        + QStringLiteral("-travel-%1-%2.png").arg(pitch).arg(step)));
                    const auto projected = plainValue(renderer->property("projectedEntryGeometry")).toList();
                    for (int i = 0; i < projected.size(); ++i) {
                        const auto rect = projected[i].toMap();
                        const QPointF point(rect.value("centerX").toDouble(), rect.value("centerY").toDouble());
                        if (point.x() < 0 || point.y() < 0 || point.x() >= picture.width() || point.y() >= picture.height()) continue;
                        QVariant accepted, covered;
                        QVERIFY(QMetaObject::invokeMethod(renderer, "entryPointVisible", Q_RETURN_ARG(QVariant, accepted),
                            Q_ARG(QVariant, i), Q_ARG(QVariant, QVariant(point))));
                        QVERIFY(QMetaObject::invokeMethod(renderer, "entryPointBehindPlatform", Q_RETURN_ARG(QVariant, covered),
                            Q_ARG(QVariant, i), Q_ARG(QVariant, QVariant(point))));
                        behind |= covered.toBool(); visible |= accepted.toBool();
                    }
                }
            }
            // Icons rise clear of the platform at every camera angle, a thick
            // one included: none is ever hidden in it.
            QVERIFY2(!behind && visible, qPrintable(tag + " must show every glyph clear of the platform"));
        }
    }

    void gizmoEditsTheTransformWithTheMouse()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property bool editing: false
                property real pitch: 25
                property real yaw: 10
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DScale: 0.9, scene3DTransitions: false,
                                   scene3DCameraPitch: pitch, scene3DCameraYaw: yaw})
                sceneEditActive: editing
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/GizmoConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QObject *viewport = renderer ? objectValue(renderer->property("viewport")) : nullptr;
        QVERIFY(renderer && viewport);
        QSignalSpy edits(scene, SIGNAL(sceneTransformEdited(QVariant)));
        QVERIFY(edits.isValid());
        const auto editedValues = [&](int index) {
            const QVariant value = edits.at(index).at(0);
            return value.metaType() == QMetaType::fromType<QJSValue>()
                ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
        };
        const auto screenPoint = [&](const QString &name) -> QPoint {
            QObject *handle = renderer->findChild<QObject *>(name);
            if (!handle) return {};
            QVector3D view;
            projectScenePoint(viewport, handle->property("scenePosition").value<QVector3D>(), view);
            return scene->mapToScene(QPointF(view.x(), view.y())).toPoint();
        };
        const auto drag = [&](const QPoint &from, const QPoint &to, Qt::KeyboardModifiers modifiers = {}) {
            QTest::mousePress(&window, Qt::LeftButton, modifiers, from);
            for (int step = 1; step <= 5; ++step)
                QTest::mouseMove(&window, from + (to - from) * step / 5);
            QTest::mouseRelease(&window, Qt::LeftButton, modifiers, to);
        };
        QObject *gizmo = renderer->findChild<QObject *>(QStringLiteral("mesh-gizmo"));
        QVERIFY(gizmo);

        // Outside edit mode: no handles, and a press changes nothing.
        QVERIFY(!gizmo->property("visible").toBool());
        const QPoint centre = screenPoint(QStringLiteral("mesh-gizmo"));
        drag(centre, centre + QPoint(40, 0));
        QTest::qWait(100);
        QCOMPARE(edits.count(), 0);

        scene->setProperty("editing", true);
        QTRY_VERIFY(renderer->property("editMode").toBool());
        QTRY_VERIFY(gizmo->property("visible").toBool());
        QTest::qWait(150);

        // Move: the red arrow carries the platform along X.
        const QPoint tip = screenPoint(QStringLiteral("gizmo-move-x-tip"));
        const QPoint middle = screenPoint(QStringLiteral("mesh-gizmo"));
        QVERIFY(!tip.isNull());
        const QPointF along = QPointF(tip - middle) / std::max(1.0, QLineF(middle, tip).length());
        drag(tip, tip + (along * 40).toPoint());
        QTRY_COMPARE(edits.count(), 1);
        const double movedX = editedValues(0).value("scene3DPositionX").toDouble();
        QVERIFY2(movedX > 0.01, qPrintable(QString::number(movedX)));
        QCOMPARE(editedValues(0).keys(), QStringList{QStringLiteral("scene3DPositionX")});
        // Picking answers from the last rendered frame: let the moved handle
        // be drawn before pressing it again.
        QTest::qWait(150);

        // Ctrl snaps the move to steps of 0.05. Back toward the centre, so the
        // handle stays inside the panel whatever room it has.
        drag(screenPoint(QStringLiteral("gizmo-move-x-tip")),
             screenPoint(QStringLiteral("gizmo-move-x-tip")) - (along * 23).toPoint(), Qt::ControlModifier);
        QTRY_COMPARE(edits.count(), 2);
        const double snappedX = editedValues(1).value("scene3DPositionX").toDouble();
        QVERIFY2(qAbs(snappedX / 0.05 - qRound(snappedX / 0.05)) < 1e-6, qPrintable(QString::number(snappedX)));
        QTest::qWait(150);

        // Rotate: the white ring turns the view.
        renderer->setProperty("gizmoMode", QStringLiteral("rotate"));
        QTest::qWait(150);
        if (const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR"); !evidence.isEmpty())
            QVERIFY(QDir().mkpath(evidence) && window.grabWindow().save(evidence + QStringLiteral("/rings.png")));
        // The red ring stands across X, the green one across Y and the white
        // one faces the viewer.
        const auto ringTurn = [&](const char *axis) {
            // Its first piece as it stands, without that piece's own quarter turn.
            const QObject *piece = renderer->findChild<QObject *>(QStringLiteral("gizmo-rotate-%1-0").arg(QLatin1String(axis)));
            return piece ? piece->property("sceneRotation").value<QQuaternion>() * QQuaternion::fromEulerAngles(0, 0, -90)
                         : QQuaternion(0, 0, 0, 0);
        };
        const auto sameTurn = [](const QQuaternion &a, const QQuaternion &b) {
            return std::abs(QQuaternion::dotProduct(a.normalized(), b.normalized())) > 1 - 1e-5;
        };
        QVERIFY(sameTurn(ringTurn("x"), QQuaternion::fromEulerAngles(0, 90, 0)));
        QVERIFY(sameTurn(ringTurn("y"), QQuaternion::fromEulerAngles(90, 0, 0)));
        const QObject *viewer = viewport->property("camera").value<QObject *>();
        QVERIFY(viewer);
        QVERIFY(sameTurn(ringTurn("view"), viewer->property("sceneRotation").value<QQuaternion>()));
        const QPoint ringCentre = screenPoint(QStringLiteral("mesh-gizmo"));
        const QPoint onRing = screenPoint(QStringLiteral("gizmo-rotate-view-0"));
        QVERIFY(!onRing.isNull());
        const QPointF radius = QPointF(onRing - ringCentre);
        const double turn = qDegreesToRadians(30.0);
        const QPointF turned(radius.x() * qCos(turn) - radius.y() * qSin(turn),
                             radius.x() * qSin(turn) + radius.y() * qCos(turn));
        drag(onRing, ringCentre + turned.toPoint());
        QTRY_COMPARE(edits.count(), 3);
        const double roll = editedValues(2).value("scene3DRoll").toDouble();
        QVERIFY2(qAbs(qAbs(roll) - 30) < 6, qPrintable(QString::number(roll)));
        QTest::qWait(150);

        // Scale: dragging the red arm's cube outward stretches the platform
        // sideways only.
        renderer->setProperty("gizmoMode", QStringLiteral("scale"));
        QTest::qWait(150);
        const QPoint cube = screenPoint(QStringLiteral("gizmo-scale-x-tip"));
        const QPoint scaleCentre = screenPoint(QStringLiteral("mesh-gizmo"));
        const QPointF outward = QPointF(cube - scaleCentre) / std::max(1.0, QLineF(scaleCentre, cube).length());
        drag(cube, cube + (outward * 20).toPoint());
        QTRY_COMPARE(edits.count(), 4);
        QVERIFY2(editedValues(3).value("scene3DScaleX").toDouble() > 1.0, qPrintable(QString::number(
            editedValues(3).value("scene3DScaleX").toDouble())));
        QVERIFY(!editedValues(3).contains("scene3DScale"));
        QTest::qWait(150);

        // A right button cancels the drag in progress: nothing is reported
        // and the scene shows the saved values again.
        const QPoint again = screenPoint(QStringLiteral("gizmo-scale-x-tip"));
        QTest::mousePress(&window, Qt::LeftButton, {}, again);
        QTest::mouseMove(&window, again + (outward * 15).toPoint());
        QVERIFY(renderer->property("gizmoDragging").toBool());
        QTest::mousePress(&window, Qt::RightButton, {}, again + (outward * 15).toPoint());
        QTest::mouseRelease(&window, Qt::RightButton, {}, again + (outward * 15).toPoint());
        QTest::mouseRelease(&window, Qt::LeftButton, {}, again + (outward * 15).toPoint());
        QTest::qWait(100);
        QCOMPARE(edits.count(), 4);
        QVERIFY(!renderer->property("gizmoDragging").toBool());
        QVERIFY(renderer->property("dragOverride").isNull()
                || !renderer->property("dragOverride").isValid()
                || plainValue(renderer->property("dragOverride")).isNull());

        renderer->setProperty("gizmoMode", QStringLiteral("move"));
        QTest::qWait(150);

        // An arrow is dragged from where it was pressed: with the pointer at
        // one place the platform stands at one place, however it came there.
        const QPoint held = screenPoint(QStringLiteral("gizmo-move-z-tip"));
        const QPointF deeper = QPointF(held - screenPoint(QStringLiteral("mesh-gizmo")));
        const auto depthNow = [&] {
            return plainValue(renderer->property("dragOverride")).toMap().value("positionZ").toDouble();
        };
        QTest::mousePress(&window, Qt::LeftButton, {}, held);
        QTest::mouseMove(&window, held + deeper.toPoint() / 2);
        const double first = depthNow();
        QTest::mouseMove(&window, held + deeper.toPoint());
        QTest::mouseMove(&window, held + deeper.toPoint() / 2);
        const double back = depthNow();
        QTest::mousePress(&window, Qt::RightButton, {}, held);
        QTest::mouseRelease(&window, Qt::RightButton, {}, held);
        QTest::mouseRelease(&window, Qt::LeftButton, {}, held);
        QTest::qWait(100);
        QCOMPARE(edits.count(), 4);
        QVERIFY2(first > 0.01 && std::abs(back - first) < 1e-6,
                 qPrintable(QStringLiteral("%1, then %2").arg(first).arg(back)));

        // Dragging the platform's body, away from every handle
        // and icon, turns it across and tilts it up and down.
        QObject *content = renderer->findChild<QObject *>(QStringLiteral("mesh-scene-content"));
        QVERIFY(content);
        const auto bodyPoint = [&]() {
            // On the track between the icons at -30 and +30 degrees.
            const double track = renderer->property("platformScale").toDouble() * 0.84;
            QVector3D world, view;
            QMetaObject::invokeMethod(content, "mapPositionToScene", Q_RETURN_ARG(QVector3D, world),
                Q_ARG(QVector3D, QVector3D(track, 0, renderer->property("platformTop").toDouble())));
            projectScenePoint(viewport, world, view);
            return scene->mapToScene(QPointF(view.x(), view.y())).toPoint();
        };
        const double yawBefore = renderer->property("targetYaw").toDouble();
        const double pitchBefore = renderer->property("targetPitch").toDouble();
        drag(bodyPoint(), bodyPoint() + QPoint(40, 0));
        QTRY_COMPARE(edits.count(), 5);
        QVERIFY2(qAbs(editedValues(4).value("scene3DCameraYaw").toDouble() - (yawBefore + 10)) < 1.5,
                 qPrintable(QString::number(editedValues(4).value("scene3DCameraYaw").toDouble())));
        QVERIFY(!editedValues(4).contains("scene3DPositionX"));
        QTest::qWait(150);
        // Ctrl snaps the tilt to 15 degrees; Shift drags a tenth as far.
        drag(bodyPoint(), bodyPoint() + QPoint(0, -30), Qt::ControlModifier);
        QTRY_COMPARE(edits.count(), 6);
        const double tilted = editedValues(5).value("scene3DCameraPitch").toDouble();
        QVERIFY2(qAbs(tilted / 15 - qRound(tilted / 15)) < 1e-6 && tilted != pitchBefore,
                 qPrintable(QString::number(tilted)));
        QTest::qWait(150);
        const double yawNow = renderer->property("targetYaw").toDouble();
        drag(bodyPoint(), bodyPoint() + QPoint(40, 0), Qt::ShiftModifier);
        QTRY_COMPARE(edits.count(), 7);
        QVERIFY2(qAbs(editedValues(6).value("scene3DCameraYaw").toDouble() - (yawNow + 1)) < 0.5,
                 qPrintable(QString::number(editedValues(6).value("scene3DCameraYaw").toDouble())));
        QTest::qWait(150);

        // Seen from straight above, the Z arrow points at the
        // viewer. It says so, and dragging it up still moves the platform.
        scene->setProperty("pitch", 0.0);
        scene->setProperty("yaw", 0.0);
        // The drags above stand in for the saved values until those come back
        // or a few seconds pass; this host never saves them.
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("shownPitch").toDouble(), 0.0, 6000);
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("shownYaw").toDouble(), 0.0, 6000);
        QTRY_VERIFY(plainValue(renderer->property("endOnAxes")).toStringList().contains(QStringLiteral("z")));
        QObject *hint = renderer->findChild<QObject *>(QStringLiteral("mesh-gizmo-hint"));
        QVERIFY(hint);
        // The desktop's own letters: a soft shadow under them, no hard
        // outline round each one (Text.Normal is 0).
        QCOMPARE(hint->property("style").toInt(), 0);
        QVERIFY(hint->property("renderShadow").toBool());
        QTRY_VERIFY2(hint->property("text").toString().contains(QStringLiteral("Z arrow")),
                     qPrintable(hint->property("text").toString()));
        QTest::qWait(150);
        const QPoint zTip = screenPoint(QStringLiteral("gizmo-move-z-tip"));
        QVERIFY(!zTip.isNull());
        drag(zTip, zTip + QPoint(0, -60));
        QTRY_COMPARE(edits.count(), 8);
        QVERIFY2(editedValues(7).value("scene3DPositionZ").toDouble() > 0.01,
                 qPrintable(QString::number(editedValues(7).value("scene3DPositionZ").toDouble())));

        // The red ring, at its top, only tilts; the green one, at its right,
        // only turns.
        renderer->setProperty("gizmoMode", QStringLiteral("rotate"));
        scene->setProperty("pitch", 25.0);
        scene->setProperty("yaw", 10.0);
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("shownPitch").toDouble(), 25.0, 6000);
        QTest::qWait(150);
        const QPoint red = screenPoint(QStringLiteral("gizmo-rotate-x-8"));
        drag(red, red + QPoint(0, 20));
        QTRY_COMPARE(edits.count(), 9);
        QCOMPARE(editedValues(8).keys(), QStringList{QStringLiteral("scene3DCameraPitch")});
        QTest::qWait(150);
        const QPoint green = screenPoint(QStringLiteral("gizmo-rotate-y-0"));
        drag(green, green + QPoint(-20, 0));
        QTRY_COMPARE(edits.count(), 10);
        QCOMPARE(editedValues(9).keys(), QStringList{QStringLiteral("scene3DCameraYaw")});

        // Leaving edit mode removes the handles.
        scene->setProperty("editing", false);
        QTRY_VERIFY(!gizmo->property("visible").toBool());
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // A scaled, tilted or moved 3D panel was cut off at
    // an invisible box, its widget's size - "there shouldn't be any edge ...
    // the only edge is edge of the screen". The view reaches past the box as
    // far as the scene does, nothing on the screen moves when it grows, and
    // what is drawn out there is drawn and answers the pointer. The handles of
    // a small platform moved to the right of its box reach past the box.
    void sceneDrawsPastItsBoxWithoutMovingAnything()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property bool editing: false
                property real glow: 0
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DScale: 0.5, scene3DPositionX: 1, scene3DTransitions: false,
                                   scene3DCameraPitch: 25, scene3DCameraYaw: 0,
                                   pedestalShape: "disc", pedestalGlow: glow})
                sceneEditActive: editing
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/NoBoxConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.setColor(Qt::black);
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        // Room round the panel's box, as a desktop has.
        scene->setPosition(QPointF(scene->width(), scene->height() / 2));
        window.resize(qCeil(scene->width() * 3), qCeil(scene->height() * 2));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QObject *viewport = renderer ? objectValue(renderer->property("viewport")) : nullptr;
        QVERIFY(renderer && viewport);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
        QTest::qWait(250);
        const auto centres = [&]() {
            QList<QPointF> result;
            for (const QVariant &rect : plainValue(renderer->property("projectedEntryGeometry")).toList())
                result.append(QPointF(rect.toMap().value("centerX").toDouble(),
                                      rect.toMap().value("centerY").toDouble()));
            return result;
        };
        const auto drag = [&](const QPoint &from, const QPoint &to) {
            QTest::mousePress(&window, Qt::LeftButton, {}, from);
            for (int step = 1; step <= 5; ++step)
                QTest::mouseMove(&window, from + (to - from) * step / 5);
            QTest::mouseRelease(&window, Qt::LeftButton, {}, to);
        };
        const QList<QPointF> resting = centres();
        const double restingMargin = renderer->property("overflowX").toDouble();
        QSignalSpy edits(scene, SIGNAL(sceneTransformEdited(QVariant)));
        QVERIFY(edits.isValid());

        // A glow round the stands needs room past the box: the view grows
        // round it, on both sides alike, the panel reports where it is
        // drawn, and nothing moves on the screen.
        scene->setProperty("glow", 0.6);
        QTRY_VERIFY2(renderer->property("overflowX").toDouble() > restingMargin,
                     qPrintable(QStringLiteral("margin %1, was %2")
                                    .arg(renderer->property("overflowX").toDouble()).arg(restingMargin)));
        const double glowMargin = renderer->property("overflowX").toDouble();
        QCOMPARE(viewport->property("x").toDouble(), -glowMargin);
        QCOMPARE(viewport->property("width").toDouble(), scene->width() + 2 * glowMargin);
        const QRectF drawn = scene->property("drawnBounds").toRectF();
        QVERIFY2(drawn.left() <= -glowMargin + 0.5 && drawn.right() >= scene->width() + glowMargin - 0.5,
                 qPrintable(QStringLiteral("drawn %1..%2").arg(drawn.left()).arg(drawn.right())));
        QTest::qWait(250);
        const QList<QPointF> glowing = centres();
        QCOMPARE(glowing.size(), resting.size());
        for (int index = 0; index < resting.size(); ++index)
            QVERIFY2(QLineF(resting[index], glowing[index]).length() < 0.75,
                     qPrintable(QStringLiteral("entry %1 moved from %2,%3 to %4,%5").arg(index)
                                    .arg(resting[index].x()).arg(resting[index].y())
                                    .arg(glowing[index].x()).arg(glowing[index].y())));
        scene->setProperty("glow", 0.0);

        // The handles reach past the box, and the view takes them in.
        scene->setProperty("editing", true);
        QTRY_VERIFY(renderer->property("editMode").toBool());
        QTest::qWait(300);
        const double margin = renderer->property("overflowX").toDouble();
        QVERIFY(margin > 0);

        // The view ring stands past the box's right edge, and is drawn there.
        renderer->setProperty("gizmoMode", QStringLiteral("rotate"));
        QTest::qWait(300);
        QObject *ring = renderer->findChild<QObject *>(QStringLiteral("gizmo-rotate-view-0"));
        QObject *gizmo = renderer->findChild<QObject *>(QStringLiteral("mesh-gizmo"));
        QVERIFY(ring && gizmo);
        QVector3D onRing, middle;
        QVERIFY(projectScenePoint(viewport, ring->property("scenePosition").value<QVector3D>(), onRing));
        QVERIFY(projectScenePoint(viewport, gizmo->property("scenePosition").value<QVector3D>(), middle));
        QVERIFY2(onRing.x() > scene->width() + 2 && onRing.x() < scene->width() + margin,
                 qPrintable(QStringLiteral("ring at %1 of %2, margin %3").arg(onRing.x())
                                .arg(scene->width()).arg(margin)));
        const QImage frame = window.grabWindow();
        const qreal ratio = frame.devicePixelRatio();
        const int left = qCeil((scene->x() + scene->width() + 1) * ratio);
        const int right = qMin(frame.width(), qFloor((scene->x() + scene->width() + margin) * ratio));
        int lit = 0;
        for (int y = 0; y < frame.height(); ++y)
            for (int x = left; x < right; ++x)
                if (qGray(frame.pixel(x, y)) > 60)
                    ++lit;
        QVERIFY2(lit > 20, qPrintable(QStringLiteral("%1 lit pixels past the box").arg(lit)));

        // A drag on it out there turns the view.
        const QPointF centre = scene->mapToScene(QPointF(middle.x(), middle.y()));
        const QPoint from = scene->mapToScene(QPointF(onRing.x(), onRing.y())).toPoint();
        const QPointF radius = QPointF(from) - centre;
        const double turn = qDegreesToRadians(25.0);
        const QPointF turned(radius.x() * qCos(turn) - radius.y() * qSin(turn),
                             radius.x() * qSin(turn) + radius.y() * qCos(turn));
        drag(from, (centre + turned).toPoint());
        QTRY_COMPARE(edits.count(), 1);
        const QVariant value = edits.at(0).at(0);
        const QVariantMap values = value.metaType() == QMetaType::fromType<QJSValue>()
            ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
        QVERIFY2(qAbs(values.value(QStringLiteral("scene3DRoll")).toDouble()) > 10,
                 qPrintable(QStringLiteral("roll %1").arg(values.value(QStringLiteral("scene3DRoll")).toDouble())));
        scene->setProperty("editing", false);
        QTRY_VERIFY(!renderer->property("editMode").toBool());
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // A stand's glow "isn't really glow, it's just
    // intense color". A glowing stand sheds light round it, over whatever is
    // behind the panel, as far as its Glow reach; without glow the view runs
    // no glow at all.
    void standGlowShinesRoundTheStand()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                required property string standColour
                property real glow: 0
                property real reach: 0.75
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "medium", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, pedestalShape: "disc",
                                   pedestalColor: standColour, pedestalGlow: glow, pedestalGlowReach: reach})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/GlowConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.setColor(Qt::black);
        // The chosen green (a colour written in the QML above stops moc).
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("standColour"), QStringLiteral("#07fd28")},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width() / 2, scene->height() / 2));
        window.resize(qCeil(scene->width() * 2), qCeil(scene->height() * 2));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QObject *viewport = renderer ? objectValue(renderer->property("viewport")) : nullptr;
        QVERIFY(renderer && viewport);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
        // Green light on the black behind the panel: the stands, and the
        // light round them. The cyan platform is not counted.
        const auto greenLight = [&]() {
            const QImage frame = window.grabWindow();
            int count = 0;
            for (int y = 0; y < frame.height(); ++y)
                for (int x = 0; x < frame.width(); ++x) {
                    const QRgb pixel = frame.pixel(x, y);
                    if (qGreen(pixel) > 12 && qGreen(pixel) > qRed(pixel) + 8 && qGreen(pixel) > qBlue(pixel) + 8)
                        ++count;
                }
            return count;
        };
        // Read until there is more of it than that, at most 5 s: a slow
        // machine draws the changed light later.
        const auto greenLightPast = [&](double least) {
            QElapsedTimer waited;
            waited.start();
            int count = greenLight();
            while (count <= least && waited.elapsed() < 5000) {
                QTest::qWait(200);
                count = greenLight();
            }
            return count;
        };
        QTest::qWait(400);
        QVERIFY(!renderer->property("bloomWanted").toBool());
        QVERIFY(!objectValue(viewport->property("environment"))->property("glowEnabled").toBool());
        const int unlit = greenLight();
        QVERIFY2(unlit > 50, qPrintable(QStringLiteral("%1 stand pixels").arg(unlit)));

        scene->setProperty("glow", 0.8);
        QTRY_VERIFY(renderer->property("bloomWanted").toBool());
        QTRY_VERIFY(objectValue(viewport->property("environment"))->property("glowEnabled").toBool());
        QCOMPARE(renderer->property("bloomLevels").toInt(), 6);
        // Only the halvings its reach asks for are drawn: two passes each,
        // one that adds it to the next finer, and the last.
        const auto glowPasses = [&] {
            const QQmlListReference effects(objectValue(viewport->property("environment")), "effects");
            return effects.count() == 1 ? QQmlListReference(effects.at(0), "passes").count() : 0;
        };
        QCOMPARE(glowPasses(), 6 * 3);
        QTest::qWait(500);
        const int lit = greenLightPast(unlit * 1.3 + 300);
        QVERIFY2(lit > unlit * 1.3 + 300,
                 qPrintable(QStringLiteral("%1 lit pixels with glow, %2 without").arg(lit).arg(unlit)));

        // Its reach: from three halvings of the blur to seven, the light
        // reaching further out of the stands, and the view leaving room.
        scene->setProperty("reach", 0.0);
        QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 3);
        QCOMPARE(glowPasses(), 3 * 3);
        QTest::qWait(500);
        const int near = greenLight();
        scene->setProperty("reach", 1.0);
        QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 7);
        QCOMPARE(glowPasses(), 7 * 3);
        QTest::qWait(500);
        const int far = greenLightPast(near * 1.2);
        QVERIFY2(far > near * 1.2,
                 qPrintable(QStringLiteral("%1 lit pixels at full reach, %2 at none").arg(far).arg(near)));
        QVERIFY(renderer->property("glowReach").toDouble() >= 12 * 32);

        scene->setProperty("glow", 0.0);
        QTRY_VERIFY(!objectValue(viewport->property("environment"))->property("glowEnabled").toBool());
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // Lightning, a look of its own that looks like
    // lightning, "together with animations", on a background from clear to
    // dark storm. In 3D it strikes at random - a flash past white, the bolts
    // jumping along the band - between faint flickers, and keeps still under
    // reduced motion.
    void lightningLookStrikesAndKeepsStill()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property bool reduced: false
                property real background: 0.5
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, scene3DMaterial: "lightning",
                                   panelLookBackground: background, lookMotionSpeed: 3})
                animationProfiles: ({reducedMotion: reduced})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/LightningConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QCOMPARE(renderer->property("textureMaterial").toString(), QStringLiteral("lightning"));
        QTRY_VERIFY(renderer->property("materialTextureReady").toBool());
        QTRY_VERIFY(renderer->property("lightningActive").toBool());
        QCOMPARE(renderer->property("panelLookBackground").toDouble(), 0.5);

        // It strikes: a flash, and the bolts somewhere else.
        const double firstShift = renderer->property("lightningShift").toDouble();
        bool flashed = false, moved = false;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 8000 && !(flashed && moved)) {
            QTest::qWait(15);
            flashed = flashed || renderer->property("lightningFlash").toDouble() > 0.5;
            moved = moved || renderer->property("lightningShift").toDouble() != firstShift;
        }
        QVERIFY2(flashed && moved, qPrintable(QStringLiteral("flashed %1, moved %2").arg(flashed).arg(moved)));

        // A clear background is clear: the surface blends.
        scene->setProperty("background", 0.0);
        QTRY_COMPARE(renderer->property("panelLookBackground").toDouble(), 0.0);

        // Reduced motion keeps it still and dark.
        scene->setProperty("reduced", true);
        QTRY_VERIFY(!renderer->property("lightningActive").toBool());
        QTRY_COMPARE(renderer->property("lightningFlash").toDouble(), 0.0);
        const double stillShift = renderer->property("lightningShift").toDouble();
        QTest::qWait(700);
        QCOMPARE(renderer->property("lightningShift").toDouble(), stillShift);
        QCOMPARE(renderer->property("lightningFlash").toDouble(), 0.0);
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // Phase 2: "freely in 360 every direction", "for
    // scaling there shouldn't be a limit", "scale it also sideways or top or
    // down". The panel tilts all the way over and stays drawn and placed;
    // sideways and up and down stretch the platform and where its icons
    // stand, never the icons; a large scale draws past the box.
    void panelTurnsAllTheWayAndStretchesEachWay()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVariantMap theme{
            {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
            {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
            {QStringLiteral("id"), QStringLiteral("procedural-look")},
            {QStringLiteral("name"), QStringLiteral("Procedural look")},
            {QStringLiteral("capabilities"), QVariantMap{
                {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
                {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
                {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}}};
        theme.insert(QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 10}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}});
        theme.insert(QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}});
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real pitch: 25
                property real roll: 0
                property real scaleAll: 1
                property real scaleX: 1
                property real scaleY: 1
                property real angle: 0
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120, layoutAngle: angle,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, scene3DMaterial: "neon", scene3DTexture: "neon",
                                   scene3DCameraPitch: pitch, scene3DRoll: roll, scene3DScale: scaleAll,
                                   scene3DScaleX: scaleX, scene3DScaleY: scaleY})
                animationProfiles: ({reducedMotion: true})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/FreeTransformConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.setColor(QColor(30, 34, 40));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width() * 1.5, scene->height() * 1.5));
        window.resize(qCeil(scene->width() * 4), qCeil(scene->height() * 4));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
        const QString frames = qEnvironmentVariable("ARCHDOCK_TEST_FRAME_DIR");
        const auto settle = [&](const QString &name) {
            QTest::qWait(500);
            const QImage frame = window.grabWindow();
            if (!frames.isEmpty())
                frame.save(frames + QLatin1Char('/') + name + QStringLiteral(".png"));
            return frame;
        };
        const auto entries = [&]() {
            QList<QRectF> result;
            for (const QVariant &rect : plainValue(renderer->property("projectedEntryGeometry")).toList()) {
                const QVariantMap map = rect.toMap();
                result.append(QRectF(map.value("x").toDouble(), map.value("y").toDouble(),
                                     map.value("width").toDouble(), map.value("height").toDouble()));
            }
            return result;
        };
        const auto spread = [](const QList<QRectF> &rects) {
            double left = 1e9, right = -1e9, top = 1e9, bottom = -1e9;
            for (const QRectF &rect : rects) {
                left = qMin(left, rect.center().x()); right = qMax(right, rect.center().x());
                top = qMin(top, rect.center().y()); bottom = qMax(bottom, rect.center().y());
            }
            return QSizeF(right - left, bottom - top);
        };
        const auto drawnPixels = [&](const QImage &frame) {
            int count = 0;
            for (int y = 0; y < frame.height(); y += 2)
                for (int x = 0; x < frame.width(); x += 2) {
                    const QRgb pixel = frame.pixel(x, y);
                    if (qAbs(qRed(pixel) - 30) + qAbs(qGreen(pixel) - 34) + qAbs(qBlue(pixel) - 40) > 24)
                        ++count;
                }
            return count;
        };
        settle(QStringLiteral("turn-25"));
        const QList<QRectF> resting = entries();
        const QSizeF restingSpread = spread(resting);

        // All the way over: tilted on edge, past it and upside down, the
        // panel is still drawn and its icons still placed on the screen.
        for (const double pitch : {90.0, 150.0, 180.0, -120.0}) {
            scene->setProperty("pitch", pitch);
            QTRY_COMPARE(renderer->property("targetPitch").toDouble(), pitch);
            const QImage frame = settle(QStringLiteral("turn-%1").arg(pitch));
            QVERIFY2(drawnPixels(frame) > 300, qPrintable(QStringLiteral("pitch %1: %2 drawn pixels")
                                                            .arg(pitch).arg(drawnPixels(frame))));
            for (const QRectF &rect : entries())
                QVERIFY2(std::isfinite(rect.center().x()) && std::isfinite(rect.center().y()),
                         qPrintable(QStringLiteral("pitch %1: an entry has no place").arg(pitch)));
            // Tilted fully horizontal it lies level, whatever its turn (the
            // owner: "I still should be able to tilt 3D panel fully
            // horizontal"): the icons stand on one level line.
            // The two ends of the dock stand at one height (nearer icons
            // stand higher in perspective, the ends are equally near).
            if (pitch == 90.0) {
                const QList<QRectF> edge = entries();
                QPointF leftmost(1e9, 0), rightmost(-1e9, 0);
                for (const QRectF &rect : edge) {
                    if (rect.center().x() < leftmost.x()) leftmost = rect.center();
                    if (rect.center().x() > rightmost.x()) rightmost = rect.center();
                }
                const double across = rightmost.x() - leftmost.x();
                qInfo("tilted 90: ends %.0f apart, %.1f apart up and down", across, rightmost.y() - leftmost.y());
                QVERIFY2(qAbs(rightmost.y() - leftmost.y()) < across * 0.02,
                         qPrintable(QStringLiteral("tilted 90 the ends differ by %1 over %2 across")
                                        .arg(rightmost.y() - leftmost.y()).arg(across)));
            }
        }
        scene->setProperty("pitch", 25.0);
        QTRY_COMPARE(renderer->property("targetPitch").toDouble(), 25.0);
        settle(QStringLiteral("turn-back"));

        // Sideways: twice as wide, as tall as before, every icon its own size.
        scene->setProperty("scaleX", 2.0);
        QTRY_COMPARE(renderer->property("shownScaleX").toDouble(), 2.0);
        settle(QStringLiteral("stretch-sideways-2"));
        const QList<QRectF> wide = entries();
        const QSizeF wideSpread = spread(wide);
        qInfo("spread %.0fx%.0f, sideways x2 %.0fx%.0f", restingSpread.width(), restingSpread.height(),
              wideSpread.width(), wideSpread.height());
        QVERIFY2(wideSpread.width() > restingSpread.width() * 1.7,
                 qPrintable(QStringLiteral("%1 wide, %2 before").arg(wideSpread.width()).arg(restingSpread.width())));
        QVERIFY2(qAbs(wideSpread.height() - restingSpread.height()) < restingSpread.height() * 0.2,
                 qPrintable(QStringLiteral("%1 tall, %2 before").arg(wideSpread.height()).arg(restingSpread.height())));
        for (int index = 0; index < resting.size(); ++index)
            QVERIFY2(qAbs(wide[index].width() - resting[index].width()) < resting[index].width() * 0.25,
                     qPrintable(QStringLiteral("icon %1 %2 wide, %3 before").arg(index)
                                    .arg(wide[index].width()).arg(resting[index].width())));
        // Up and down: half as tall.
        scene->setProperty("scaleX", 1.0);
        scene->setProperty("scaleY", 0.5);
        QTRY_COMPARE(renderer->property("shownScaleY").toDouble(), 0.5);
        settle(QStringLiteral("stretch-up-down-0.5"));
        const QSizeF flat = spread(entries());
        qInfo("up and down x0.5 %.0fx%.0f", flat.width(), flat.height());
        QVERIFY2(flat.height() < restingSpread.height() * 0.65,
                 qPrintable(QStringLiteral("%1 tall, %2 before").arg(flat.height()).arg(restingSpread.height())));
        scene->setProperty("scaleY", 1.0);

        // A folder opens from the platform's edge beside its icon, however the
        // platform is stretched: seen from straight above, each edge place is
        // where stretching and turning the unstretched one puts it. (The
        // platform is a mesh of so many corners: near enough.)
        const auto edges = [&] {
            QList<QPointF> starts;
            QPointF middle;
            for (int index = 0; index < 6; ++index) {
                QVariant ray;
                QMetaObject::invokeMethod(renderer, "folderOutwardRay", Q_RETURN_ARG(QVariant, ray),
                                          Q_ARG(QVariant, index), Q_ARG(QVariant, 0));
                const QVariantMap start = plainValue(ray).toMap().value("start").toMap();
                starts << QPointF(start.value("x").toDouble(), start.value("y").toDouble());
                middle += starts.last() / 6;
            }
            for (QPointF &start : starts) start -= middle;
            return starts;
        };
        const auto far = [](const QPointF &point) { return std::hypot(point.x(), point.y()); };
        scene->setProperty("pitch", 0.0);
        QTRY_COMPARE(renderer->property("targetPitch").toDouble(), 0.0);
        settle(QStringLiteral("edge"));
        const QList<QPointF> round = edges();
        const double reach = far(round.first());
        QVERIFY(reach > 50);
        for (const QPointF &place : round)
            QVERIFY2(qAbs(far(place) - reach) < reach * 0.06, qPrintable(QStringLiteral("%1, not %2").arg(far(place)).arg(reach)));
        for (const auto &[across, up, angle] : {std::tuple{0.5, 1.0, 0.0}, {1.0, 0.5, 0.0}, {0.5, 1.0, 90.0}, {0.5, 1.5, 40.0}}) {
            scene->setProperty("scaleX", across);
            scene->setProperty("scaleY", up);
            scene->setProperty("angle", angle);
            QTRY_COMPARE(renderer->property("shownScaleX").toDouble(), across);
            QTRY_COMPARE(renderer->property("shownScaleY").toDouble(), up);
            settle(QStringLiteral("edge-%1-%2-%3").arg(across).arg(up).arg(angle));
            const QList<QPointF> now = edges();
            for (int index = 0; index < 6; ++index) {
                const QPointF wanted = QTransform().rotate(angle).map(QPointF(round[index].x() * across, round[index].y() * up));
                QVERIFY2(far(now[index] - wanted) < reach * 0.08,
                         qPrintable(QStringLiteral("scaled %1 x %2, turned %3: icon %4's edge at %5,%6, not %7,%8")
                                        .arg(across).arg(up).arg(angle).arg(index).arg(now[index].x()).arg(now[index].y())
                                        .arg(wanted.x()).arg(wanted.y())));
            }
        }
        scene->setProperty("scaleX", 1.0);
        scene->setProperty("scaleY", 1.0);
        scene->setProperty("angle", 0.0);
        scene->setProperty("pitch", 25.0);

        // All ways, three times: past the box, the view grown round it.
        scene->setProperty("scaleAll", 3.0);
        QTRY_COMPARE(renderer->property("shownScale").toDouble(), 3.0);
        settle(QStringLiteral("scale-3"));
        const QSizeF large = spread(entries());
        qInfo("all ways x3 %.0fx%.0f, margin %.0f", large.width(), large.height(),
              renderer->property("overflowX").toDouble());
        QVERIFY2(large.width() > restingSpread.width() * 2.2,
                 qPrintable(QStringLiteral("%1 wide, %2 before").arg(large.width()).arg(restingSpread.width())));
        QVERIFY(renderer->property("overflowX").toDouble() > 0);
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    // The wheel over an icon turns a panel whose view reaches past its box
    // (the room kept round a glow), as it does one drawn inside it, even
    // straight after the view grew: icons are hit through the camera's own
    // frame, not Qt's picking, whose projection lags a view that changed
    // shape until it renders again.
    void wheelTurnsAPanelDrawnPastItsBox()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
            QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
        const auto package = ArchDock::ThemePackage::load(
            themeRoot + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
        QVERIFY2(package.isValid(), qPrintable(package.primaryCode()));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real glow: 0
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, panelMotionTarget: "panel",
                                   panelRotationMode: "none", panelGlow: glow, panelGlowReach: 0.7})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3, 4].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/WheelConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), package.package->runtimeProjection()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width(), scene->height()));
        window.resize(qCeil(scene->width() * 3), qCeil(scene->height() * 3));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 5);
        QTRY_VERIFY(scene->property("wheelRotationAvailable").toBool());
        const auto turnOnce = [&](const QString &when) {
            QSignalSpy frame(&window, &QQuickWindow::frameSwapped);
            window.update();
            QVERIFY(frame.wait(5000));
            QTest::qWait(150);
            const auto rect = plainValue(renderer->property("projectedEntryGeometry")).toList().value(1).toMap();
            const QPointF point = scene->mapToScene(QPointF(rect.value("centerX").toDouble(),
                                                            rect.value("centerY").toDouble()));
            const double before = scene->property("wheelRotationTarget").toDouble();
            const double angle = scene->property("sceneRotationAngle").toDouble();
            QTest::mouseMove(&window, point.toPoint());
            QWheelEvent wheel(point, window.mapToGlobal(point.toPoint()), QPoint(), QPoint(0, 120),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&window, &wheel);
            QTRY_VERIFY2(qAbs(scene->property("wheelRotationTarget").toDouble() - before - 15) < 0.01,
                         qPrintable(QStringLiteral("%1: margin %2, rotation target %3 from %4")
                                        .arg(when).arg(renderer->property("overflowX").toDouble())
                                        .arg(scene->property("wheelRotationTarget").toDouble()).arg(before)));
            // The panel itself turns there, as a desktop sees it.
            QTRY_VERIFY2(qAbs(std::fmod(scene->property("sceneRotationAngle").toDouble() - angle - 15 + 720, 360)) < 0.01,
                         qPrintable(QStringLiteral("%1: margin %2, angle %3 from %4")
                                        .arg(when).arg(renderer->property("overflowX").toDouble())
                                        .arg(scene->property("sceneRotationAngle").toDouble()).arg(angle)));
        };
        qInfo("resting margin %.0f", renderer->property("overflowX").toDouble());
        turnOnce(QStringLiteral("at rest"));
        if (QTest::currentTestFailed())
            return;
        scene->setProperty("glow", 0.6);
        QTRY_VERIFY(renderer->property("overflowX").toDouble() >= renderer->property("glowReach").toDouble());
        turnOnce(QStringLiteral("glowing"));
        if (QTest::currentTestFailed())
            return;
        // Straight after the view grows again, before it renders.
        const double glowRoom = renderer->property("glowReach").toDouble();
        scene->setProperty("glow", 0.0);
        QTRY_VERIFY(renderer->property("overflowX").toDouble() < glowRoom);
        QTest::qWait(300);
        const auto rect = plainValue(renderer->property("projectedEntryGeometry")).toList().value(2).toMap();
        const QPointF point = scene->mapToScene(QPointF(rect.value("centerX").toDouble(),
                                                        rect.value("centerY").toDouble()));
        QTest::mouseMove(&window, point.toPoint());
        scene->setProperty("glow", 0.6);
        QTRY_VERIFY(renderer->property("overflowX").toDouble() >= glowRoom);
        const double before = scene->property("wheelRotationTarget").toDouble();
        QWheelEvent wheel(point, window.mapToGlobal(point.toPoint()), QPoint(), QPoint(0, 120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&window, &wheel);
        QTRY_VERIFY2(qAbs(scene->property("wheelRotationTarget").toDouble() - before - 15) < 0.01,
                     qPrintable(QStringLiteral("straight after the view grew: target %1 from %2")
                                    .arg(scene->property("wheelRotationTarget").toDouble()).arg(before)));
    }

    // A 3D holographic panel, its decoration drawn as light and holographic
    // stands glow as their own settings say (Panels and Pedestals >
    // Hologram): the light lies on the desktop round them, further with
    // more reach, in the glow's colour, and is gone at no intensity.
    void holographicGlowShinesRoundPanelsAndStands_data()
    {
        QTest::addColumn<QVariantMap>("look");
        QTest::addColumn<QString>("part");
        QTest::newRow("panel") << QVariantMap{{QStringLiteral("hologramPanel"), true}} << QStringLiteral("Panel");
        QTest::newRow("decorated panel") << QVariantMap{{QStringLiteral("hologramPanel"), true},
            {QStringLiteral("panelDecoration"), QStringLiteral("starship-red-core")}} << QStringLiteral("Panel");
        QTest::newRow("stands") << QVariantMap{{QStringLiteral("hologramPedestals"), true},
            {QStringLiteral("pedestalShape"), QStringLiteral("disc")}} << QStringLiteral("Pedestal");
        QTest::newRow("stands on a holographic panel") << QVariantMap{{QStringLiteral("hologramPanel"), true},
            {QStringLiteral("hologramPanelGlow"), 0.0}, {QStringLiteral("hologramPedestals"), true},
            {QStringLiteral("pedestalShape"), QStringLiteral("disc")}} << QStringLiteral("Pedestal");
    }

    void holographicGlowShinesRoundPanelsAndStands()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QFETCH(QVariantMap, look);
        QFETCH(QString, part);
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property var look: ({})
                panelDefinition: Object.assign({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                    iconTilesEnabled: false, scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                    scene3DTransitions: false, scene3DIconDepth: 0, scene3DCameraPitch: 25}, look)
                animationProfiles: ({reducedMotion: true})
                entryDelegateContext: ({hostKind: "free"})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/HologramGlowConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.setColor(QColor(48, 48, 48));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), proceduralLookTheme()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width(), scene->height()));
        window.resize(qCeil(scene->width() * 3), qCeil(scene->height() * 3));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        const QString frames = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        const auto frameOf = [&](double glow, double reach, const QString &colour) {
            QVariantMap definition = look;
            definition.insert(QStringLiteral("hologram%1Glow").arg(part), glow);
            definition.insert(QStringLiteral("hologram%1GlowReach").arg(part), reach);
            definition.insert(QStringLiteral("hologram%1GlowColor").arg(part), colour);
            scene->setProperty("look", definition);
            if (look.contains(QStringLiteral("panelDecoration")))
                (void)QTest::qWaitFor([&]() { return renderer->property("decorationShown").toBool(); }, 20000);
            (void)QTest::qWaitFor([&]() {
                return renderer->property("overflowX").toDouble() >= renderer->property("glowReach").toDouble();
            });
            QTest::qWait(900);
            const QImage frame = window.grabWindow().convertToFormat(QImage::Format_RGB32);
            if (!frames.isEmpty())
                frame.save(QStringLiteral("%1/holo-glow-%2-%3-%4%5.png").arg(frames,
                    QString::fromLatin1(QTest::currentDataTag()).replace(QLatin1Char(' '), QLatin1Char('-')))
                    .arg(glow).arg(reach).arg(colour.isEmpty() ? QString() : QStringLiteral("-coloured")));
            return frame;
        };
        const QImage unlit = frameOf(0.0, 1.0, QString());
        // The light added to the bare desktop, red, green and blue.
        const auto lightOnDesktop = [&](const QImage &frame) {
            std::array<double, 3> light{};
            for (int y = 0; y < unlit.height(); ++y)
                for (int x = 0; x < unlit.width(); ++x) {
                    const QRgb before = unlit.pixel(x, y), after = frame.pixel(x, y);
                    if (qAbs(qRed(before) - 48) > 1 || qAbs(qGreen(before) - 48) > 1 || qAbs(qBlue(before) - 48) > 1)
                        continue;
                    light[0] += (qRed(after) - qRed(before)) / 255.0;
                    light[1] += (qGreen(after) - qGreen(before)) / 255.0;
                    light[2] += (qBlue(after) - qBlue(before)) / 255.0;
                }
            return light;
        };
        const auto total = [](const std::array<double, 3> &light) { return light[0] + light[1] + light[2]; };
        const QImage close = frameOf(1.0, 0.0, QString());
        const double near = total(lightOnDesktop(close));
        const double far = total(lightOnDesktop(frameOf(1.0, 1.0, QString())));
        const auto red = lightOnDesktop(frameOf(1.0, 1.0, QStringLiteral("#ff2010")));
        const QString measured = QStringLiteral("light on the desktop: %1 at no reach, %2 at full reach, "
                                                "in red %3 %4 %5").arg(near).arg(far).arg(red[0]).arg(red[1]).arg(red[2]);
        qInfo().noquote() << measured;
        QVERIFY2(near > 60, qPrintable(measured));
        QVERIFY2(far > near * 1.5, qPrintable(measured));
        // The hologram's own light shines along, so not in red alone.
        QVERIFY2(red[0] > 1.5 * red[2] && red[0] > 60, qPrintable(measured));
        // Round a stand, never through it: its face is not burnt white.
        if (part == QLatin1String("Pedestal")) {
            int white = 0;
            for (int y = 0; y < close.height(); ++y)
                for (int x = 0; x < close.width(); ++x) {
                    const QRgb pixel = close.pixel(x, y);
                    white += qMin(qRed(pixel), qMin(qGreen(pixel), qBlue(pixel))) >= 253 ? 1 : 0;
                }
            QVERIFY2(white < 1500, qPrintable(QStringLiteral("%1 white pixels on four stands").arg(white)));
        }
    }

    // A holographic panel keeps its look: in its original colours (the
    // default) every part of it is as light or dark, and as coloured, as on
    // the solid panel, by which its pattern and its relief are told; and
    // what moves on the solid panel moves on it.
    void hologramsKeepTheirLook_data()
    {
        QTest::addColumn<QVariantMap>("look");
        QTest::addColumn<bool>("stands");
        QTest::addColumn<bool>("moves");
        const auto look = [](const char *name) {
            return QVariantMap{{QStringLiteral("scene3DMaterial"), QString::fromLatin1(name)},
                               {QStringLiteral("scene3DTexture"), QString::fromLatin1(name)}};
        };
        const auto decoration = [](const char *name) {
            return QVariantMap{{QStringLiteral("panelDecoration"), QString::fromLatin1(name)}};
        };
        QTest::newRow("theme") << QVariantMap() << false << false;
        QTest::newRow("magma") << look("magma") << false << true;
        QTest::newRow("river") << look("river") << false << false;
        QTest::newRow("organic") << look("organic") << false << false;
        QTest::newRow("decorated") << decoration("collective-hull") << false << false;
        QTest::newRow("plasma decoration") << decoration("plasma-conduit") << false << true;
        QVariantMap stands = decoration("collective-hull");
        stands.insert(QStringLiteral("pedestalShape"), QStringLiteral("disc"));
        QTest::newRow("stands") << stands << true << false;
    }

    void hologramsKeepTheirLook()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
            QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
        QFETCH(QVariantMap, look);
        QFETCH(bool, stands);
        QFETCH(bool, moves);
        QTest::failOnWarning(QRegularExpression(
            QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                property var look: ({})
                property bool holographic: false
                property bool still: true
                panelDefinition: Object.assign({rendererTier: "true3d", layout: "ring", layoutRadius: 150,
                    iconTilesEnabled: false, scene3DQuality: "medium", iconSize: 56, spacing: 8, layoutPadding: 14,
                    scene3DTransitions: false, scene3DIconDepth: 0, scene3DCameraPitch: 25,
                    hologramPanel: holographic, hologramPanelGlow: 0, hologramPanelFlicker: 0, hologramPanelSpeed: 0.1,
                    hologramPedestals: holographic, hologramPedestalGlow: 0, hologramPedestalFlicker: 0,
                    hologramPedestalSpeed: 0.1}, look)
                animationProfiles: ({reducedMotion: still})
                entryDelegateContext: ({hostKind: "free"})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: ""}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/HologramLookConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const QColor ground(24, 32, 48);
        QQuickWindow window;
        window.setColor(ground);
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), proceduralLookTheme()}, {QStringLiteral("look"), look}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(qCeil(scene->width()), qCeil(scene->height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        if (look.contains(QStringLiteral("panelDecoration")))
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 60000);
        if (stands)
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("standDecorationShown").toBool(), 60000);
        const QString frames = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        // Its colours over squares of 8 pixels, which even the scan lines out.
        using Square = std::array<double, 3>;
        const auto squaresOf = [&](const char *name) {
            const QImage frame = window.grabWindow().convertToFormat(QImage::Format_RGB32);
            if (!frames.isEmpty())
                frame.save(QStringLiteral("%1/holo-look-%2-%3.png").arg(frames,
                    QString::fromLatin1(QTest::currentDataTag()).replace(QLatin1Char(' '), QLatin1Char('-')),
                    QString::fromLatin1(name)));
            std::vector<Square> squares;
            for (int y = 0; y + 8 <= frame.height(); y += 8)
                for (int x = 0; x + 8 <= frame.width(); x += 8) {
                    Square sum{};
                    for (int dy = 0; dy < 8; ++dy)
                        for (int dx = 0; dx < 8; ++dx) {
                            const QRgb pixel = frame.pixel(x + dx, y + dy);
                            sum[0] += qRed(pixel) / 64.0;
                            sum[1] += qGreen(pixel) / 64.0;
                            sum[2] += qBlue(pixel) / 64.0;
                        }
                    squares.push_back(sum);
                }
            return squares;
        };
        // How many squares change over a second and a half, by more than the
        // hologram's scan lines, all but still here, make them.
        const auto moving = [&](const char *first, const char *second) {
            object->setProperty("still", false);
            QTest::qWait(700);
            const std::vector<Square> before = squaresOf(first);
            QTest::qWait(1500);
            const std::vector<Square> after = squaresOf(second);
            object->setProperty("still", true);
            int count = 0;
            for (std::size_t k = 0; k < std::min(before.size(), after.size()); ++k)
                count += std::max({std::abs(after[k][0] - before[k][0]), std::abs(after[k][1] - before[k][1]),
                                   std::abs(after[k][2] - before[k][2])}) > 3 ? 1 : 0;
            return count;
        };
        const int solidMoves = moves ? moving("solid-moving-1", "solid-moving-2") : 0;
        QTest::qWait(900);
        const std::vector<Square> solid = squaresOf("solid");
        object->setProperty("holographic", true);
        QTRY_VERIFY(renderer->property("panelHologramShown").toBool());
        QTest::qWait(900);
        const std::vector<Square> light = squaresOf("hologram");
        QCOMPARE(light.size(), solid.size());
        // Where the solid panel is seen: how alike the two run, light and
        // dark (1 alike, 0 unlike), and how far their mean hues lie apart.
        const Square empty = solid.front();
        std::vector<std::array<double, 2>> pairs;
        Square meanSolid{}, meanLight{};
        for (std::size_t k = 0; k < solid.size(); ++k) {
            double away = 0;
            for (int c = 0; c < 3; ++c)
                away = std::max(away, std::abs(solid[k][c] - empty[c]));
            if (away <= 14)
                continue;
            const auto brightness = [](const Square &s) { return 0.2126 * s[0] + 0.7152 * s[1] + 0.0722 * s[2]; };
            pairs.push_back({brightness(solid[k]), brightness(light[k])});
            for (int c = 0; c < 3; ++c) {
                meanSolid[c] += solid[k][c];
                meanLight[c] += light[k][c];
            }
        }
        QVERIFY(pairs.size() > 200);
        std::array<double, 2> mean{};
        for (const auto &pair : pairs)
            for (int c = 0; c < 2; ++c)
                mean[c] += pair[c] / double(pairs.size());
        double both = 0, first = 0, second = 0;
        for (const auto &pair : pairs) {
            both += (pair[0] - mean[0]) * (pair[1] - mean[1]);
            first += (pair[0] - mean[0]) * (pair[0] - mean[0]);
            second += (pair[1] - mean[1]) * (pair[1] - mean[1]);
        }
        const double alike = both / std::sqrt(std::max(1e-9, first * second));
        const double spread = std::sqrt(second / std::max(1e-9, first));
        double apart = 0;
        for (int c = 0; c < 3; ++c)
            apart = std::max(apart, std::abs(meanSolid[c] / (meanSolid[0] + meanSolid[1] + meanSolid[2])
                                             - meanLight[c] / (meanLight[0] + meanLight[1] + meanLight[2])));
        const int lightMoves = moves ? moving("moving-1", "moving-2") : 0;
        const QString measured = QStringLiteral("alike %1, spread %2 of the solid's, hues %3 apart; of %4 squares %5 move, the solid's %6")
            .arg(alike, 0, 'f', 2).arg(spread, 0, 'f', 2).arg(apart, 0, 'f', 3).arg(pairs.size()).arg(lightMoves).arg(solidMoves);
        qInfo().noquote() << measured;
        QVERIFY2(alike > 0.6 && spread > 0.6, qPrintable(measured));
        QVERIFY2(apart < 0.05, qPrintable(measured));
        QVERIFY2(!moves || (solidMoves > 20 && lightMoves > solidMoves / 2), qPrintable(measured));
    }

    // The icons of a holographic panel are seen as whole as the solid one's:
    // its light, which hides most of what is behind it, lay over the feet of
    // those on its far side.
    void aHolographicPanelIsBehindItsIcons_data()
    {
        QTest::addColumn<QString>("decoration");
        QTest::newRow("plain") << QString();
        QTest::newRow("decorated") << QStringLiteral("collective-hull");
    }

    void aHolographicPanelIsBehindItsIcons()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QFETCH(QString, decoration);
        QTemporaryDir folder;
        QImage square(64, 64, QImage::Format_RGB32);
        square.fill(QColor(255, 0, 255));
        const QString icon = folder.filePath(QStringLiteral("square.png"));
        QVERIFY(square.save(icon));
        std::unique_ptr<HologramScene> scene = hologramScene({
            {QStringLiteral("layoutRadius"), 150}, {QStringLiteral("iconSize"), 52},
            {QStringLiteral("panelDecoration"), decoration.isEmpty() ? QStringLiteral("none") : decoration}},
            QUrl::fromLocalFile(icon).toString(), 8);
        QVERIFY2(scene != nullptr, "the scene did not load");
        if (!decoration.isEmpty())
            QTRY_VERIFY_WITH_TIMEOUT(scene->renderer->property("decorationShown").toBool(), 20000);
        const auto seen = [&](const char *name) {
            QTest::qWait(900);
            const QImage frame = scene->window.grabWindow().convertToFormat(QImage::Format_RGB32);
            const QString frames = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
            if (!frames.isEmpty())
                frame.save(QStringLiteral("%1/holo-behind-%2-%3.png").arg(frames,
                    QString::fromLatin1(QTest::currentDataTag()), QString::fromLatin1(name)));
            int count = 0;
            for (int y = 0; y < frame.height(); ++y)
                for (int x = 0; x < frame.width(); ++x) {
                    const QRgb pixel = frame.pixel(x, y);
                    count += qRed(pixel) > 190 && qBlue(pixel) > 190 && qGreen(pixel) < 70 ? 1 : 0;
                }
            return count;
        };
        const int solid = seen("solid");
        scene->look(QVariantMap{{QStringLiteral("hologramPanel"), true}, {QStringLiteral("hologramPanelGlow"), 0.0},
                                {QStringLiteral("hologramPanelFlicker"), 0.0}});
        QTRY_VERIFY(scene->renderer->property("panelHologramShown").toBool());
        const int light = seen("hologram");
        const QString measured = QStringLiteral("%1 pixels of the icons seen, on the solid panel %2").arg(light).arg(solid);
        qInfo().noquote() << measured;
        QVERIFY2(solid > 8 * 52 * 20 && light > 0.97 * solid, qPrintable(measured));
        // On a Möbius strip icons ride behind the band as well.
        scene->look(QVariantMap{{QStringLiteral("hologramPanel"), true}, {QStringLiteral("layout"), QStringLiteral("mobius")},
                                {QStringLiteral("panelDecoration"), QStringLiteral("none")}});
        QTRY_COMPARE(scene->renderer->property("underStandsBias").toDouble(), 0.0);
    }

    // Holographic stands in a decorated panel's body are in the colour the
    // solid ones are in, theirs where one is set, and beat with their Glow
    // motion; and a panel with no icons, and so no stands, holds still.
    void holographicStandsWearTheirOwnLook()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QVariantMap stands{{QStringLiteral("panelDecoration"), QStringLiteral("collective-hull")},
            {QStringLiteral("pedestalShape"), QStringLiteral("disc")}, {QStringLiteral("pedestalTexture"), QStringLiteral("none")},
            {QStringLiteral("hologramPedestals"), true}, {QStringLiteral("hologramPedestalFlicker"), 0.0}};
        std::unique_ptr<HologramScene> scene = hologramScene(stands, QString(), 3);
        QVERIFY2(scene != nullptr, "the scene did not load");
        QQuickItem *renderer = scene->renderer;
        QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 20000);
        QTRY_VERIFY(renderer->property("standHologramShown").toBool());
        QObject *light = renderer->findChild<QObject *>(QStringLiteral("stand-hologram-light"));
        QObject *stand = renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-0"));
        QVERIFY(light && stand);
        const auto sameColour = [&]() {
            const QObject *drawn = qvariant_cast<QObject *>(stand->property("shellMaterial"));
            if (!drawn) return false;
            const QVariant solid = plainValue(renderer->property("pedestalMaterialData")).toMap().value(QStringLiteral("baseColor"));
            const QVariant shown = plainValue(drawn->property("values")).toMap().value(QStringLiteral("baseColor"));
            return solid.isValid() && solid.toString() == shown.toString();
        };
        QTRY_VERIFY(sameColour());
        QVariantMap red = stands;
        red.insert(QStringLiteral("pedestalColor"), QStringLiteral("#e02020"));
        red.insert(QStringLiteral("pedestalAnimation"), QStringLiteral("glow"));
        scene->look(red);
        QTRY_COMPARE(light->property("ownColour").value<QColor>(), QColor(QStringLiteral("#e02020")));
        QTRY_VERIFY(sameColour());
        // How far a value runs over a second and a half.
        const auto runs = [](const QObject *object, const char *property) {
            double least = 1e9, most = -1e9;
            for (int step = 0; step < 30; ++step) {
                const double value = object->property(property).toDouble();
                least = std::min(least, value);
                most = std::max(most, value);
                QTest::qWait(50);
            }
            return most - least;
        };
        scene->object->setProperty("still", false);
        QVERIFY(runs(light, "brightness") > 0.04);
        QVariantMap glowing{{QStringLiteral("panelDecoration"), QStringLiteral("collective-hull")},
            {QStringLiteral("scene3DMaterial"), QStringLiteral("aurora")}, {QStringLiteral("pedestalShape"), QStringLiteral("disc")},
            {QStringLiteral("pedestalMaterial"), QStringLiteral("neon")}, {QStringLiteral("pedestalTexture"), QStringLiteral("none")}};
        scene->look(glowing);
        QTRY_VERIFY(runs(renderer, "materialPulse") > 0.05);
        // With all animations off it rests as after a start, not at the
        // moment it was stopped at.
        scene->object->setProperty("still", true);
        QTRY_COMPARE(renderer->property("materialPulse").toDouble(), 0.0);
        scene->object->setProperty("still", false);
        QTRY_VERIFY(runs(renderer, "materialPulse") > 0.05);
        scene->object->setProperty("count", 0);
        QTRY_VERIFY(!renderer->property("entriesSeen").toBool());
        QCOMPARE(runs(renderer, "materialPulse"), 0.0);
        // Under the bare places of Panel Studio's picture of an empty panel
        // the stands show what they are set to.
        scene->look(red);
        scene->object->setProperty("bare", true);
        QTRY_VERIFY(renderer->property("standHologramShown").toBool() && !renderer->property("entriesSeen").toBool());
        QVERIFY(runs(light, "brightness") > 0.04);
    }

    // A new icon theme gives an icon by the same name another picture, and a
    // 3D icon made of it another shape: both show, on a 3D panel and on a
    // flat one.
    void aNewIconThemeReachesSolidIcons_data()
    {
        QTest::addColumn<QString>("tier");
        QTest::newRow("3D panel") << QStringLiteral("true3d");
        QTest::newRow("flat panel") << QStringLiteral("procedural2d");
    }

    void aNewIconThemeReachesSolidIcons()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QFETCH(QString, tier);
        QTemporaryDir folder;
        // An upright bar of one colour, then a lying one of another.
        const auto theme = [&](const QString &name, const QColor &colour, const QRect &shape) {
            const QString place = folder.filePath(name + QStringLiteral("/256"));
            QDir().mkpath(place);
            QFile index(folder.filePath(name + QStringLiteral("/index.theme")));
            QVERIFY(index.open(QIODevice::WriteOnly));
            index.write("[Icon Theme]\nName=" + name.toUtf8() + "\nDirectories=256\n[256]\nSize=256\nType=Fixed\n");
            QImage picture(256, 256, QImage::Format_ARGB32_Premultiplied);
            picture.fill(Qt::transparent);
            QPainter(&picture).fillRect(shape, colour);
            QVERIFY(picture.save(place + QStringLiteral("/archdock-themed.png")));
        };
        theme(QStringLiteral("upright"), QColor(255, 0, 0), QRect(88, 8, 80, 240));
        theme(QStringLiteral("lying"), QColor(0, 0, 255), QRect(8, 88, 240, 80));
        const QStringList paths = QIcon::themeSearchPaths();
        const QString before = QIcon::themeName();
        const auto back = qScopeGuard([&] {
            QIcon::setThemeSearchPaths(paths);
            QIcon::setThemeName(before);
        });
        QIcon::setThemeSearchPaths({folder.path()});
        QIcon::setThemeName(QStringLiteral("upright"));
        std::unique_ptr<HologramScene> scene = hologramScene({{QStringLiteral("rendererTier"), tier},
            {QStringLiteral("scene3DIconDepth"), 0.3}, {QStringLiteral("iconSolid"), true}, {QStringLiteral("iconDepth"), 0.3},
            {QStringLiteral("iconSize"), 96}, {QStringLiteral("scene3DCameraPitch"), 10}}, QStringLiteral("archdock-themed"), 1);
        QVERIFY2(scene != nullptr, "the scene did not load");
        // How far a colour reaches, across and down.
        const auto seen = [&](bool red) {
            const QImage frame = scene->window.grabWindow().convertToFormat(QImage::Format_RGB32);
            QRect reach;
            for (int y = 0; y < frame.height(); ++y)
                for (int x = 0; x < frame.width(); ++x) {
                    const QRgb pixel = frame.pixel(x, y);
                    const int most = red ? qRed(pixel) : qBlue(pixel), other = red ? qBlue(pixel) : qRed(pixel);
                    if (most > 110 && other < most / 3 && qGreen(pixel) < most / 3) reach |= QRect(x, y, 1, 1);
                }
            return reach.size();
        };
        QTRY_VERIFY_WITH_TIMEOUT(seen(true).height() > 2 * seen(true).width() && seen(true).height() > 40, 10000);
        QTest::qWait(500);
        QIcon::setThemeName(QStringLiteral("lying"));
        // As KDE tells every program of it.
        QCOMPARE(QProcess::execute(QStringLiteral("gdbus"), {QStringLiteral("emit"), QStringLiteral("--session"),
            QStringLiteral("--object-path"), QStringLiteral("/KIconLoader"), QStringLiteral("--signal"),
            QStringLiteral("org.kde.KIconLoader.iconChanged"), QStringLiteral("int32 0")}), 0);
        QTRY_VERIFY2_WITH_TIMEOUT(seen(false).width() > 2 * seen(false).height() && seen(true).isEmpty(),
            qPrintable(QStringLiteral("blue %1 x %2, red %3 x %4").arg(seen(false).width()).arg(seen(false).height())
                           .arg(seen(true).width()).arg(seen(true).height())), 10000);
    }

    // A 3D panel resting as its blade's hilt has nothing to move, whatever
    // its icons and stands do on the open one.
    void aPanelInItsHiltHoldsStill()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        std::unique_ptr<HologramScene> scene = hologramScene({{QStringLiteral("panelDecoration"), QStringLiteral("plasma-blade-blue")},
            {QStringLiteral("layout"), QStringLiteral("horizontal")}, {QStringLiteral("edge"), QStringLiteral("bottom")},
            {QStringLiteral("screenEdge"), QStringLiteral("bottom")}, {QStringLiteral("pedestalShape"), QStringLiteral("disc")},
            {QStringLiteral("presentationMode"), QStringLiteral("collapsed")}, {QStringLiteral("collapseMechanism"), QStringLiteral("fade")},
            {QStringLiteral("pedestalAnimation"), QStringLiteral("spin")}, {QStringLiteral("hologramIcons"), true},
            {QStringLiteral("hologramPedestals"), true}}, QString(), 3);
        QVERIFY2(scene != nullptr, "the scene did not load");
        QQuickItem *renderer = scene->renderer;
        scene->object->setProperty("still", false);
        QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 20000);
        const auto moves = [&]() {
            return renderer->property("hologramMoving").toBool() || renderer->property("pedestalMotionActive").toBool();
        };
        QTRY_VERIFY(renderer->property("hologramMoving").toBool() && renderer->property("pedestalMotionActive").toBool());
        scene->object->setProperty("runtimeState", QVariantMap{{QStringLiteral("presentationState"), QStringLiteral("collapsed")}});
        QTRY_COMPARE(scene->object->property("bladesOut").toDouble(), 0.0);
        QTRY_VERIFY(!moves());
        // A slow machine still draws the last pictures of the closing here.
        int drawn = framesDrawn(scene->window, 1000);
        for (int more = 0; drawn > 3 && more < 10; ++more)
            drawn = framesDrawn(scene->window, 1000);
        QVERIFY2(drawn <= 3, qPrintable(QStringLiteral("%1 pictures drawn in a second at rest; still moving: %2")
            .arg(drawn).arg(movingParts(scene->window.contentItem()).join(QStringLiteral(", ")))));
        scene->object->setProperty("runtimeState", QVariantMap{{QStringLiteral("presentationState"), QStringLiteral("open")}});
        QTRY_VERIFY(renderer->property("hologramMoving").toBool() && renderer->property("pedestalMotionActive").toBool());
    }

    // A panel changing from one look to another keeps every texture that is
    // still worn: Qt freed the platform's under it when a hologram's material
    // no panel wore let go of it, and the next picture crashed.
    // (run-rendering-import-smoke.sh has freed memory filled, so that this
    // crashes at once and not now and then.)
    void changedLooksKeepTheirTextures()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QVariantMap edge{{QStringLiteral("layout"), QStringLiteral("horizontal")}, {QStringLiteral("edge"), QStringLiteral("bottom")},
            {QStringLiteral("screenEdge"), QStringLiteral("bottom")}, {QStringLiteral("presentationMode"), QStringLiteral("collapsed")},
            {QStringLiteral("collapseMechanism"), QStringLiteral("collapse-horizontal")}};
        const auto look = [&edge](const QVariantMap &own) {
            QVariantMap whole = edge;
            whole.insert(own);
            return whole;
        };
        const QVariantMap hull = look({{QStringLiteral("panelDecoration"), QStringLiteral("collective-hull")},
                                       {QStringLiteral("pedestalShape"), QStringLiteral("disc")}});
        const QVariantMap oak = look({{QStringLiteral("scene3DMaterial"), QStringLiteral("oak")}});
        const QVariantMap light = look({{QStringLiteral("scene3DMaterial"), QStringLiteral("oak")}, {QStringLiteral("hologramPanel"), true},
                                        {QStringLiteral("pedestalShape"), QStringLiteral("disc")}, {QStringLiteral("hologramPedestals"), true}});
        std::unique_ptr<HologramScene> scene = hologramScene(hull, QString(), 3);
        QVERIFY2(scene != nullptr, "the scene did not load");
        const auto show = [&scene](const char *state) {
            scene->object->setProperty("runtimeState", QVariantMap{{QStringLiteral("presentationState"), QString::fromLatin1(state)}});
        };
        for (int round = 0; round < 3; ++round)
            for (const QVariantMap &next : {oak, hull, light, look({}), hull})
            {
                show("collapsed");
                QTest::qWait(300);
                scene->object->setProperty("look", next);
                show("open");
                QTest::qWait(250);
                QVERIFY(!scene->window.grabWindow().isNull());
            }
    }

    // Stands made while they are drawn as light have never worn their own
    // body. It takes and lets go of the panel's texture like a worn one, or
    // that would be freed while the platform still wears it.
    void standsMadeOfLightKeepThePanelsTexture()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QVariantMap storm{{QStringLiteral("scene3DMaterial"), QStringLiteral("aurora")},
            {QStringLiteral("pedestalShape"), QStringLiteral("disc")}, {QStringLiteral("hologramPedestals"), true}};
        QVariantMap bare = storm;
        bare.insert(QStringLiteral("pedestalTexture"), QStringLiteral("none"));
        std::unique_ptr<HologramScene> scene = hologramScene(storm, QString(), 2);
        QVERIFY2(scene != nullptr, "the scene did not load");
        QQuickItem *renderer = scene->renderer;
        QTRY_VERIFY(renderer->property("standHologramShown").toBool());
        QTRY_VERIFY(!renderer->property("pedestalTexture").isNull() && objectValue(renderer->property("pedestalTexture")));
        for (int round = 0; round < 4; ++round)
        {
            scene->object->setProperty("count", 9);
            QTRY_VERIFY(renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-8")));
            // In the scene, though it was never worn.
            const QObject *body = objectValue(renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-8"))->property("bodyMaterial"));
            QVERIFY(body && objectValue(body->property("baseColorMap")));
            QVERIFY2(objectValue(body->property("parent")), "the stand's own material reads the panel's texture from outside the scene");
            for (const QVariantMap &next : {bare, storm, bare, storm})
            {
                scene->object->setProperty("look", next);
                QTRY_COMPARE(objectValue(renderer->property("pedestalTexture")) == nullptr, next == bare);
                QTest::qWait(150);
                QVERIFY(!scene->window.grabWindow().isNull());
            }
            scene->object->setProperty("count", 2);
            QTRY_VERIFY(!renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-8")));
        }
    }

    // An item that goes in the moment after its picture was asked for: the
    // answer comes, and no frame looks at a freed one.
    void aPictureOfAnItemThatGoes()
    {
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Decorations 1.0
            Item {
                id: root
                property int answers: 0
                property int pictures: 0
                function ask(goes) {
                    const item = piece.createObject(root)
                    const asked = taker.take(item, Qt.size(64, 64), function(result) {
                        ++root.answers
                        if (Math.abs(taker.lightness(result.image, Qt.rect(0.125, 0.125, 0.75, 0.75)) - 0.2126) < 0.01) ++root.pictures
                        if (!goes) item.destroy()
                    })
                    if (goes) item.destroy()
                    return asked
                }
                ItemPicture { id: taker }
                Component { id: piece; Rectangle { width: 64; height: 64; color: "red" } }
            }
        )", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        auto *item = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(item != nullptr);
        QQuickWindow window;
        window.resize(120, 90);
        item->setParentItem(window.contentItem());
        const auto ask = [&item](bool goes) {
            QVariant asked;
            QMetaObject::invokeMethod(item, "ask", Q_RETURN_ARG(QVariant, asked), Q_ARG(QVariant, goes));
            return asked.toBool();
        };
        QVERIFY2(!ask(false), "no picture is taken in a window not shown");
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ask(false));
        QTRY_COMPARE(item->property("answers").toInt(), 1);
        QCOMPARE(item->property("pictures").toInt(), 1);
        for (int asked = 0; asked < 120; ++asked)
        {
            QVERIFY(ask(true));
            QTest::qWait(asked % 4 * 8);
        }
        QTRY_COMPARE(item->property("answers").toInt(), 121);
        // The asker itself goes too: nobody is told.
        QVERIFY(ask(true));
        object.reset();
        QTest::qWait(2300);
    }

    // How light the parts of a picture are together, for the glass a bar's
    // widgets stand on: on the whole, at their darkest and brightest, and
    // their colour, by how much of each point shows.
    void theTonesOfAPicture()
    {
        QImage picture(100, 40, QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        painter.fillRect(QRect(0, 0, 50, 40), Qt::black);
        painter.fillRect(QRect(50, 0, 30, 40), QColor(255, 255, 255));
        painter.end();
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData("import ArchDock.Decorations 1.0\nItemPicture { }", QUrl());
        const std::unique_ptr<QObject> taker(component.create());
        QVERIFY2(taker != nullptr, qPrintable(component.errorString()));
        // The areas in parts of the picture: whatever screen it was taken on,
        // the same part of it is meant.
        const auto part = [](const QRectF &area) {
            return QRectF(area.x() / 100, area.y() / 40, area.width() / 100, area.height() / 40);
        };
        const auto tones = [&](QVariantList areas) {
            for (QVariant &area : areas) area = part(area.toRectF());
            QVariantMap told;
            QMetaObject::invokeMethod(taker.get(), "tones", Q_RETURN_ARG(QVariantMap, told), Q_ARG(QImage, picture), Q_ARG(QVariantList, areas));
            return told;
        };
        const auto lightness = [&](const QRectF &area) {
            qreal told = 0;
            QMetaObject::invokeMethod(taker.get(), "lightness", Q_RETURN_ARG(qreal, told), Q_ARG(QImage, picture), Q_ARG(QRectF, part(area)));
            return told;
        };
        const auto near = [](const QVariant &value, double wanted) { return std::abs(value.toDouble() - wanted) < 0.03; };
        // As taken at 100 %, and at 200 %, where it has twice as many pixels.
        for (const bool larger : {false, true})
        {
            if (larger) picture = picture.scaled(200, 80);
            const QVariantMap dark = tones({QRectF(4, 4, 40, 30)});
            QVERIFY(near(dark.value("mean"), 0) && near(dark.value("high"), 0));
            const QVariantMap both = tones({QRectF(4, 4, 40, 30), QRectF(52, 4, 26, 30)});
            QVERIFY2(near(both.value("mean"), 0.5) && near(both.value("low"), 0) && near(both.value("high"), 1),
                     qPrintable(both.value("mean").toString()));
            QVERIFY(near(both.value("colour").value<QColor>().redF(), 0.5));
            // What shows next to nothing says nothing, nor does a part outside.
            QVERIFY(tones({QRectF(84, 4, 14, 30)}).isEmpty());
            QVERIFY(tones({QRectF(200, 4, 14, 30)}).isEmpty());
            QVERIFY(tones({}).isEmpty());
            QCOMPARE(lightness(QRectF(84, 4, 14, 30)), -1.0);
            QVERIFY(near(lightness(QRectF(52, 4, 26, 30)), 1));
        }
    }

    // On a light desktop a holographic panel, decorated or plain, and
    // holographic stands show their colour as on a dark one. Their light,
    // added to a desktop that is nearly white itself, burnt to white.
    void hologramsKeepTheirColourOnALightDesktop_data()
    {
        QTest::addColumn<QVariantMap>("look");
        const QVariantMap panel{{QStringLiteral("hologramPanel"), true}, {QStringLiteral("hologramPanelGlow"), 0.0},
                                {QStringLiteral("hologramPanelColours"), QStringLiteral("cyan")}};
        QTest::newRow("panel") << panel;
        QVariantMap decorated = panel;
        decorated.insert(QStringLiteral("panelDecoration"), QStringLiteral("collective-hull"));
        QTest::newRow("decorated panel") << decorated;
        QTest::newRow("stands") << QVariantMap{{QStringLiteral("hologramPedestals"), true},
            {QStringLiteral("hologramPedestalGlow"), 0.0}, {QStringLiteral("hologramPedestalColours"), QStringLiteral("cyan")},
            {QStringLiteral("pedestalShape"), QStringLiteral("disc")}};
    }

    void hologramsKeepTheirColourOnALightDesktop()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QFETCH(QVariantMap, look);
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                property var look: ({})
                panelDefinition: Object.assign({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                    iconTilesEnabled: false, scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                    scene3DTransitions: false, scene3DIconDepth: 0, scene3DCameraPitch: 25}, look)
                animationProfiles: ({reducedMotion: true})
                entryDelegateContext: ({hostKind: "free"})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: ""}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/HologramGroundConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const QColor ground(214, 220, 230);
        QQuickWindow window;
        window.setColor(ground);
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), proceduralLookTheme()}, {QStringLiteral("look"), look}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width() / 2, scene->height() / 2));
        window.resize(qCeil(scene->width() * 2), qCeil(scene->height() * 2));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        if (look.contains(QStringLiteral("panelDecoration")))
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 20000);
        QTest::qWait(900);
        const QImage frame = window.grabWindow().convertToFormat(QImage::Format_RGB32);
        const QString frames = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        if (!frames.isEmpty())
            frame.save(QStringLiteral("%1/holo-ground-%2.png").arg(frames,
                QString::fromLatin1(QTest::currentDataTag()).replace(QLatin1Char(' '), QLatin1Char('-'))));
        // Cyan: red below blue by more than the desktop's own difference.
        int cyan = 0;
        int white = 0;
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x) {
                const QRgb pixel = frame.pixel(x, y);
                cyan += qBlue(pixel) - qRed(pixel) >= 35 ? 1 : 0;
                white += qMin(qRed(pixel), qMin(qGreen(pixel), qBlue(pixel))) >= 240 ? 1 : 0;
            }
        const QString measured = QStringLiteral("%1 pixels cyan, %2 white").arg(cyan).arg(white);
        qInfo().noquote() << measured;
        // (The set's outline, a thin line, is white itself.)
        QVERIFY2(cyan > 2500 && white * 50 < cyan, qPrintable(measured));
    }

    // A decoration picked after another one of the same shape and size looks
    // as it does when it is picked first. Its texture's smaller copies, which
    // the steep sides show, stayed the last one's: a red blade shone green.
    void aNewDecorationKeepsNothingOfTheLast_data()
    {
        QTest::addColumn<QVariantMap>("look");
        QTest::newRow("panel") << QVariantMap{};
        QTest::newRow("stands") << QVariantMap{{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
                                               {QStringLiteral("pedestalMaterial"), QStringLiteral("panel")}};
        QTest::newRow("holographic panel") << QVariantMap{{QStringLiteral("hologramPanel"), true}};
    }

    void aNewDecorationKeepsNothingOfTheLast()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QFETCH(QVariantMap, look);
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property var look: ({})
                panelDefinition: Object.assign({rendererTier: "true3d", layout: "ring", layoutRadius: 120,
                    iconTilesEnabled: false, scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                    scene3DTransitions: false, scene3DIconDepth: 0, scene3DCameraPitch: 50,
                    panelDecorationAnimation: false}, look)
                animationProfiles: ({reducedMotion: true})
                entryDelegateContext: ({hostKind: "free"})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/NextDecorationConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const QString frames = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
        // The panel after each decoration in turn has been worn.
        const auto photograph = [&](const QStringList &decorations) {
            QImage frame;
            QQuickWindow window;
            window.setColor(QColor(48, 48, 48));
            QVariantMap definition = look;
            definition.insert(QStringLiteral("panelDecoration"), decorations.constFirst());
            std::unique_ptr<QObject> object(component.createWithInitialProperties({
                {QStringLiteral("themeDefinition"), proceduralLookTheme()}, {QStringLiteral("look"), definition},
                {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
            auto *scene = qobject_cast<QQuickItem *>(object.get());
            if (!scene) return frame;
            scene->setParentItem(window.contentItem());
            window.resize(qCeil(scene->width()), qCeil(scene->height()));
            window.show();
            if (!QTest::qWaitForWindowExposed(&window)
                || !QTest::qWaitFor([&]() { return objectValue(scene->property("activeSurfaceRenderer")) != nullptr; }))
                return frame;
            for (const QString &decoration : decorations) {
                definition.insert(QStringLiteral("panelDecoration"), decoration);
                scene->setProperty("look", definition);
                const auto worn = [&]() {
                    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
                    auto *solid = renderer ? renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration-node"))
                                           : nullptr;
                    return solid && solid->property("madeDecoration").toString() == decoration
                        && renderer->property("decorationShown").toBool();
                };
                if (!QTest::qWaitFor(worn, 20000)) return frame;
                QTest::qWait(900);
            }
            frame = window.grabWindow().convertToFormat(QImage::Format_RGB32);
            if (!frames.isEmpty())
                frame.save(QStringLiteral("%1/next-decoration-%2-%3.png").arg(frames,
                    QString::fromLatin1(QTest::currentDataTag()).replace(QLatin1Char(' '), QLatin1Char('-')),
                    decorations.join(QLatin1Char('-'))));
            return frame;
        };
        const QString green = QStringLiteral("plasma-blade-green"), red = QStringLiteral("plasma-blade-red");
        const QImage alone = photograph({red});
        const QImage after = photograph({green, red});
        const QImage other = photograph({green});
        QVERIFY(!alone.isNull() && !after.isNull() && !other.isNull());
        QCOMPARE(after.size(), alone.size());
        QCOMPARE(other.size(), alone.size());
        // How far two pictures are apart, summed over their pixels.
        const auto apart = [](const QImage &one, const QImage &two) {
            double sum = 0;
            for (int y = 0; y < one.height(); ++y)
                for (int x = 0; x < one.width(); ++x) {
                    const QRgb a = one.pixel(x, y), b = two.pixel(x, y);
                    const int most = qMax(qAbs(qRed(a) - qRed(b)), qMax(qAbs(qGreen(a) - qGreen(b)), qAbs(qBlue(a) - qBlue(b))));
                    if (most > 4) sum += most / 255.0;
                }
            return sum;
        };
        const double left = apart(after, alone), whole = apart(other, alone);
        const QString measured = QStringLiteral("a red blade after a green one is %1 from a red one, a green one %2")
                                     .arg(left).arg(whole);
        qInfo().noquote() << measured;
        QVERIFY2(whole > 100, qPrintable(measured));
        QVERIFY2(left < whole * 0.02, qPrintable(measured));
    }

    // A ring that fits its box, lightning
    // look, Panel glow on. Its light was cut along the box in a straight
    // line (the view only grew for a shape reaching out of the box), and the
    // glow's shell showed through the see-through band, so the ring was
    // white. The light fades out before the view ends, and the band keeps
    // its look.
    void panelGlowShinesRoundThePanelNotThroughIt()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        // The generated platform of a free panel without a 3D theme, as
        // PanelRegistry::genericScene3D projects it, at its own camera.
        QVariantMap theme{
            {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
            {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
            {QStringLiteral("id"), QStringLiteral("procedural-look")},
            {QStringLiteral("name"), QStringLiteral("Procedural look")},
            {QStringLiteral("capabilities"), QVariantMap{
                {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
                {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
                {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}}};
        theme.insert(QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 10}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}});
        theme.insert(QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}});
        QQmlEngine engine;
        QStringList unexpectedWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings)
                unexpectedWarnings.append(warning.toString());
        });
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property real glow: 0
                property string look: "lightning"
                panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 120, iconTilesEnabled: false,
                                   scene3DQuality: "low", iconSize: 40, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, scene3DMaterial: look, scene3DTexture: look,
                                   panelLookBackground: 0.5, panelGlow: glow, panelGlowReach: 0.7,
                                   scene3DIconDepth: 0})
                animationProfiles: ({reducedMotion: true})
                entryDelegateContext: ({hostKind: "free"})
                hostCapabilities: ({rotation: {available: true}, presentationMechanisms: [
                    {id: "open", available: true}]})
                orderedEntries: [0, 1, 2, 3].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/PanelGlowConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        // A grey desktop: light over it and anything darker both show.
        window.setColor(QColor(48, 48, 48));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), theme},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        scene->setPosition(QPointF(scene->width() * 1.5, scene->height() * 1.5));
        window.resize(qCeil(scene->width() * 4), qCeil(scene->height() * 4));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(),
                                 QStringLiteral("true3d"), 5000);
        auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
        QVERIFY(renderer);
        QTRY_VERIFY(renderer->property("materialTextureReady").toBool());
        QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 4);
        QTest::qWait(400);
        // The ring fits its box: without its light the view keeps less room
        // round it than the glow below needs.
        const double restingMargin = renderer->property("overflowX").toDouble();
        QVERIFY2(restingMargin < 12 * 16, qPrintable(QStringLiteral("resting margin %1").arg(restingMargin)));
        const QString frames = qEnvironmentVariable("ARCHDOCK_TEST_FRAME_DIR");
        const auto grab = [&](const QString &name) {
            const QImage frame = window.grabWindow();
            if (!frames.isEmpty())
                frame.save(frames + QLatin1Char('/') + name + QStringLiteral(".png"));
            return frame;
        };
        // The band: the ring between its inner and outer edge, in the box.
        const QRectF box = scene->mapRectToScene(QRectF(0, 0, scene->width(), scene->height()));
        const auto bandWhite = [&](const QImage &frame) {
            const qreal ratio = frame.devicePixelRatio();
            int white = 0, band = 0;
            for (int y = qCeil(box.top() * ratio); y < qFloor(box.bottom() * ratio); ++y)
                for (int x = qCeil(box.left() * ratio); x < qFloor(box.right() * ratio); ++x) {
                    const QRgb pixel = frame.pixel(x, y);
                    if (qAbs(qRed(pixel) - 48) + qAbs(qGreen(pixel) - 48) + qAbs(qBlue(pixel) - 48) < 12)
                        continue; // the desktop
                    ++band;
                    if (qMin(qRed(pixel), qMin(qGreen(pixel), qBlue(pixel))) > 225)
                        ++white;
                }
            return std::pair<int, int>(white, band);
        };
        const auto [unlitWhite, unlitBand] = bandWhite(grab(QStringLiteral("panel-glow-off")));
        QVERIFY2(unlitBand > 2000, qPrintable(QStringLiteral("%1 band pixels").arg(unlitBand)));
        auto *view = qobject_cast<QQuickItem *>(renderer);
        QVERIFY(view);

        // One glow intensity: its frame, how white the band is, the light
        // just past the box, and the largest step across the 3D view's
        // border (how much brighter it is inside).
        struct Lit { int white; double pastBox; double step; double margin; };
        const auto glowAt = [&](double amount, const QString &name) {
            scene->setProperty("glow", amount);
            // The view has room for the light once it was measured with it,
            // which takes a slow machine longer than the time given here.
            (void)QTest::qWaitFor([&]() {
                return renderer->property("overflowX").toDouble() >= renderer->property("glowReach").toDouble();
            });
            QTest::qWait(900);
            const QImage lit = grab(name);
            const qreal ratio = lit.devicePixelRatio();
            const auto brightness = [&](qreal x, qreal y) {
                const QRgb pixel = lit.pixel(qBound(0, qRound(x * ratio), lit.width() - 1),
                                             qBound(0, qRound(y * ratio), lit.height() - 1));
                return (qRed(pixel) + qGreen(pixel) + qBlue(pixel)) / 3.0;
            };
            const QRectF drawn = view->mapRectToScene(renderer->property("drawnBounds").toRectF());
            double step = 0;
            for (int along = 0; along <= 20; ++along) {
                const qreal x = drawn.left() + drawn.width() * along / 20.0;
                const qreal y = drawn.top() + drawn.height() * along / 20.0;
                step = qMax(step, qAbs(brightness(drawn.left() + 2, y) - brightness(drawn.left() - 2, y)));
                step = qMax(step, qAbs(brightness(drawn.right() - 2, y) - brightness(drawn.right() + 2, y)));
                step = qMax(step, qAbs(brightness(x, drawn.top() + 2) - brightness(x, drawn.top() - 2)));
                step = qMax(step, qAbs(brightness(x, drawn.bottom() - 2) - brightness(x, drawn.bottom() + 2)));
            }
            const Lit result{bandWhite(lit).first, brightness(box.left() - 6, box.center().y()), step,
                             renderer->property("overflowX").toDouble()};
            qInfo("glow %.2f: margin %.0f for a reach of %.0f; band %d px, white %d (%d without glow); "
                  "%.1f just left of the box; drawn %.0f,%.0f %.0fx%.0f, step across its border %.1f",
                  amount, result.margin, renderer->property("glowReach").toDouble(), unlitBand, result.white,
                  unlitWhite, result.pastBox, drawn.x(), drawn.y(), drawn.width(), drawn.height(), step);
            return result;
        };
        const auto noEdge = [&](const Lit &lit, double amount) {
            // Room for the light round the ring, light past the box over the
            // desktop, and no edge in it: across the 3D view's border the
            // desktop brightens by no more than a trace.
            QVERIFY2(lit.margin >= renderer->property("glowReach").toDouble(),
                     qPrintable(QStringLiteral("glow %1: margin %2").arg(amount).arg(lit.margin)));
            QVERIFY2(lit.pastBox > 48 + 1,
                     qPrintable(QStringLiteral("glow %1: %2 just left of the box").arg(amount).arg(lit.pastBox)));
            QVERIFY2(lit.step <= 3,
                     qPrintable(QStringLiteral("glow %1: a step of %2 across the border").arg(amount).arg(lit.step)));
        };

        // At the middle of its range the look stays under its glow, the
        // band does not turn white; further up the light spreads over it.
        for (const double amount : {0.5, 0.8}) {
            const Lit lit = glowAt(amount, amount < 0.6 ? QStringLiteral("panel-glow-mid")
                                                        : QStringLiteral("panel-glow-on"));
            QVERIFY(renderer->property("bloomWanted").toBool());
            if (amount < 0.6)
                QVERIFY2(lit.white < unlitWhite + unlitBand / 4,
                         qPrintable(QStringLiteral("glow %1: %2 white band pixels, %3 without glow, of %4")
                                        .arg(amount).arg(lit.white).arg(unlitWhite).arg(unlitBand)));
            noEdge(lit, amount);
            if (QTest::currentTestFailed())
                return;
        }
        // At full intensity the light covers the shape itself, white-hot
        // ("if it's on max brightness or glow then it's okay").
        const Lit full = glowAt(1.0, QStringLiteral("panel-glow-max"));
        QVERIFY2(full.white > unlitBand / 2,
                 qPrintable(QStringLiteral("full glow: %1 white band pixels of %2").arg(full.white).arg(unlitBand)));
        noEdge(full, 1.0);
        if (QTest::currentTestFailed())
            return;
        QVERIFY2(unexpectedWarnings.isEmpty(), qPrintable(unexpectedWarnings.join(QLatin1Char('\n'))));
    }

    void packagedBuildFacts()
    {
        const QString module = importRoot() + QStringLiteral("/ArchDock/Rendering/");
        QVERIFY(QFileInfo::exists(module + QStringLiteral("RendererBuildConfig.qml")));
        QVERIFY(QFileInfo::exists(module + QStringLiteral("RendererCapabilityProbe.qml")));
        QCOMPARE(QFileInfo::exists(module + QStringLiteral("optional3d/RendererImportProbe.qml")),
                 ARCHDOCK_QUICK3D_BUILT != 0);
        for (const QString &file : {QStringLiteral("PanelScene3D.qml"), QStringLiteral("IconStyle3D.qml"),
                                    QStringLiteral("PictureRelief.qml"), QStringLiteral("picture-relief.vert"),
                                    QStringLiteral("picture-relief.frag"), QStringLiteral("FlowingSurface.qml"),
                                    QStringLiteral("flowing-surface.vert"), QStringLiteral("flowing-surface.frag"),
                                    QStringLiteral("LookMaterial.qml"), QStringLiteral("LookLight.qml"),
                                    QStringLiteral("HologramLookSurface.qml"), QStringLiteral("hologram-look.vert"),
                                    QStringLiteral("hologram-look.frag")})
            QCOMPARE(QFileInfo::exists(module + QStringLiteral("optional3d/") + file),
                     ARCHDOCK_SCENE3D_BUILT != 0);
        // Every shader that can draw its surface as light has the text that
        // does it written into it (CMakeLists.txt).
        if (ARCHDOCK_SCENE3D_BUILT)
            for (const QString &name : {QStringLiteral("flowing-surface"), QStringLiteral("picture-relief"),
                                        QStringLiteral("decoration-surface"), QStringLiteral("decoration-tube"),
                                        QStringLiteral("plasma-column"), QStringLiteral("plasma-stand"),
                                        QStringLiteral("hologram-look")}) {
                QFile shader(module + QStringLiteral("optional3d/%1.frag").arg(name));
                QVERIFY2(shader.open(QIODevice::ReadOnly), qPrintable(name));
                const QByteArray text = shader.readAll();
                QVERIFY2(text.contains("vec4 asLight(vec3 colour") && !text.contains("@ARCHDOCK"), qPrintable(name));
            }
    }

    void missingSceneInputsFailClosed()
    {
        if (!ARCHDOCK_SCENE3D_BUILT || qEnvironmentVariableIsSet("ARCHDOCK_TEST_MISSING_3D"))
            return;
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine, QUrl::fromLocalFile(importRoot()
            + QStringLiteral("/ArchDock/Rendering/optional3d/PanelScene3D.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> scene(component.createWithInitialProperties({
            {QStringLiteral("sceneResources"), QVariantMap{}},
            {QStringLiteral("sceneDefinition"), QVariantMap{}}}));
        QVERIFY2(scene != nullptr, qPrintable(component.errorString()));
        QVERIFY(!scene->property("rendererReady").toBool());
        QCOMPARE(scene->property("errorReason").toString(), QStringLiteral("scene3d-mesh-unavailable"));
    }

    // A model whose mesh parts in two (a platform with its glowing rim)
    // takes another mesh without its bindings going round in a circle.
    void anotherMeshLeavesNoBindingLoop()
    {
        if (!ARCHDOCK_SCENE3D_BUILT || qEnvironmentVariableIsSet("ARCHDOCK_TEST_MISSING_3D"))
            return;
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop")));
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine, QUrl::fromLocalFile(importRoot()
            + QStringLiteral("/ArchDock/Rendering/optional3d/IconStyle3D.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        const auto mesh = [](double size) {
            const auto point = [](double x, double y, double z) { return QVariant(QVariantList{x, y, z}); };
            QVariantList normals, places;
            for (int k = 0; k < 4; ++k)
            {
                normals.append(point(0, 0, 1));
                places.append(QVariant(QVariantList{0.0, 0.0}));
            }
            return QVariantMap{{QStringLiteral("format"), QStringLiteral("org.archdock.mesh")},
                {QStringLiteral("positions"), QVariantList{point(0, 0, 0), point(size, 0, 0), point(size, size, 0), point(0, size, 0)}},
                {QStringLiteral("normals"), normals}, {QStringLiteral("uv0s"), places},
                {QStringLiteral("indexes"), QVariantList{0, 1, 2, 0, 2, 3}},
                {QStringLiteral("rimOffset"), 3}, {QStringLiteral("rimCount"), 3}};
        };
        const QVariantMap material{{QStringLiteral("format"), QStringLiteral("org.archdock.material")},
            {QStringLiteral("baseColor"), QStringLiteral("#406080")}, {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
            {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3}, {QStringLiteral("roughness"), 0.45}};
        std::unique_ptr<QObject> model(component.createWithInitialProperties({
            {QStringLiteral("meshData"), mesh(1)}, {QStringLiteral("materialData"), material}}));
        QVERIFY2(model != nullptr, qPrintable(component.errorString()));
        QVERIFY(model->property("meshReady").toBool());
        QCOMPARE(model->property("rimCount").toInt(), 3);
        model->setProperty("meshData", QVariant());
        QVERIFY(!model->property("meshReady").toBool());
        model->setProperty("meshData", mesh(2));
        QCOMPARE(model->property("rimCount").toInt(), 3);
    }

    // A Möbius strip carries its icons on the band itself. Changing it to
    // another shape takes the band away while the icons are still there; none
    // of them may look for it then.
    void aMobiusStripChangesItsShapeQuietly()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
            return; // Needs the private RHI session, like the scene gates above.
        QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError")));
        const QString glyphFixture = QFINDTESTDATA("fixtures/icon-style-v1/assets/base.svg");
        QVERIFY(!glyphFixture.isEmpty());
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                required property string glyphFixture
                property string shape: "mobius"
                panelDefinition: ({rendererTier: "true3d", layout: shape, layoutRadius: 150,
                                   scene3DQuality: "low", iconSize: 48, spacing: 8, layoutPadding: 10,
                                   scene3DTransitions: false, scene3DFloat: false})
                entryDelegateContext: ({hostKind: "free"})
                orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                    return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphFixture}
                })
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/ShapeChangeConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("themeDefinition"), proceduralLookTheme()},
            {QStringLiteral("glyphFixture"), QUrl::fromLocalFile(glyphFixture).toString()}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(700, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // An open shape has no body of its own and is drawn flat; a closed one
        // has, and the strip comes back under its icons too.
        const auto tier = [&]() { return scene->property("effectiveRendererTier").toString(); };
        QTRY_COMPARE_WITH_TIMEOUT(tier(), QStringLiteral("true3d"), 5000);
        const std::pair<const char *, const char *> steps[]{{"grid", "procedural2d"}, {"mobius", "true3d"},
            {"ring", "true3d"}, {"mobius", "true3d"}, {"spiral", "procedural2d"}};
        for (const auto &[shape, drawn] : steps)
        {
            QTest::qWait(100);
            scene->setProperty("shape", QString::fromLatin1(shape));
            QTRY_COMPARE_WITH_TIMEOUT(tier(), QString::fromLatin1(drawn), 5000);
        }
    }

    void consumerFactsAndSafeFallback()
    {
        const bool missing = qEnvironmentVariableIsSet("ARCHDOCK_TEST_MISSING_3D");
        const bool rhi = qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI");
        MissingModule interceptor;
        QQmlEngine engine;
        engine.addImportPath(importRoot());
        if (missing)
            engine.addUrlInterceptor(&interceptor);
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            PanelScene {
                panelDefinition: ({rendererTier: "true3d", layout: "horizontal",
                                   iconSize: 40, layoutPadding: 10})
                orderedEntries: [{id: "one", displayName: "One"}]
            }
        )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/CapabilityConsumer.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *scene = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(scene);
        scene->setParentItem(window.contentItem());
        window.resize(320, 160);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY_WITH_TIMEOUT(
            capability(scene).value(QStringLiteral("reasonCode")).toString()
                != QStringLiteral("renderer-import-loading"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(
            capability(scene).value(QStringLiteral("reasonCode")).toString()
                != QStringLiteral("renderer-backend-uninitialized"), 5000);
        const QVariantMap facts = capability(scene);
        QCOMPARE(facts.value(QStringLiteral("buildAvailable")).toBool(),
                 ARCHDOCK_QUICK3D_BUILT != 0);
        QCOMPARE(facts.value(QStringLiteral("sceneBuilt")).toBool(),
                 ARCHDOCK_SCENE3D_BUILT != 0);
        const bool imports = ARCHDOCK_QUICK3D_BUILT && !missing;
        QCOMPARE(facts.value(QStringLiteral("importAvailable")).toBool(), imports);
        if (missing && ARCHDOCK_QUICK3D_BUILT)
        {
            QVERIFY(interceptor.blockedUrls > 0);
            QVERIFY(!facts.value(QStringLiteral("importDiagnostic")).toString().isEmpty());
        }
        if (rhi)
            QVERIFY(facts.value(QStringLiteral("backendSupported")).toBool());
        else
            QVERIFY(!facts.value(QStringLiteral("backendSupported")).toBool());
        QCOMPARE(facts.value(QStringLiteral("moduleAvailable")).toBool(), imports && rhi);
        QCOMPARE(facts.value(QStringLiteral("rendererAvailable")).toBool(),
                 imports && rhi && ARCHDOCK_SCENE3D_BUILT);
        const QString reason = !ARCHDOCK_QUICK3D_BUILT ? QStringLiteral("renderer-not-installed")
            : missing ? QStringLiteral("renderer-import-unavailable")
            : !rhi ? QStringLiteral("renderer-backend-unsupported")
            : !ARCHDOCK_SCENE3D_BUILT ? QStringLiteral("renderer-scene-unavailable")
            : QStringLiteral("available");
        QCOMPARE(facts.value(QStringLiteral("reasonCode")).toString(), reason);
        // Saved intent plus an absent scene package must still draw safe 2D.
        QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        QVERIFY(scene->property("fallbackApplied").toBool());
        scene->setProperty("panelDefinition", QVariantMap{
            {QStringLiteral("rendererTier"), QStringLiteral("procedural2d")}});
        QCOMPARE(capability(scene), facts);
        QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
        qInfo().noquote() << "Consumer renderer facts:" << facts;
        if (missing)
            engine.removeUrlInterceptor(&interceptor);
    }
};

void RendererCapabilityTest::tileBubblesPlacementAndOrbitRenderUnderRhi()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Executed by the private KWin installed-module harness.
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errors) {
        for (const auto &error : errors) warnings.append(error.toString());
    });
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            property var tileValues: ({})
            panelDefinition: Object.assign({edge: "free", type: "launcher", rendererTier: "true3d",
                layout: "circular", layoutRadius: 100, iconSize: 52, appearance: "minimal",
                scene3DCameraPitch: 25, scene3DTransitions: false, scene3DQuality: "high",
                iconShape: "circle", iconTilesEnabled: true, iconTileMode: "custom",
                iconTileColor: "#7895b0", iconTileOpacity: 1, iconTileBorderWidth: 1,
                pathOrientation: "upright", panelMotionTarget: "items"}, tileValues)
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0,1,2,3].map(function(i) {
                return {id:"app-"+i, iconName:"file:///usr/share/icons/hicolor/scalable/apps/firefox.svg"}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + "/TileDepthConsumer.qml"));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QVariantMap theme{{"format", "org.archdock.theme"}, {"version", 2}, {"valid", true},
        {"id", "tile-test-platform"}, {"name", "Tile test platform"},
        {"capabilities", QVariantMap{{"rendererTiers", QVariantList{"true3d", "procedural2d"}},
            {"preferredRendererTier", "procedural2d"}, {"fallbackRendererTiers", QVariantList{"procedural2d"}}}},
        {"scene3D", QVariantMap{{"generic", true}, {"generated", QVariantMap{}}, {"parts", QVariantList{}},
            {"transitions", false}, {"fieldOfView", 40}, {"keyLightBrightness", 1.2}, {"fillLightBrightness", 0.45}}},
        {"scene3DResources", QVariantMap{{"material", QVariantMap{{"format", "org.archdock.material"},
            {"version", 1}, {"baseColor", "#406080"}, {"roughness", 0.45}, {"metalness", 0.3}}},
            {"parts", QVariantList{}}, {"indexBudget", 262144}}}};
    std::unique_ptr<QObject> object(component.createWithInitialProperties({{"themeDefinition", theme}}));
    QVERIFY2(object, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get()); QVERIFY(scene);
    QQuickWindow window;
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer")); QVERIFY(renderer);
    auto *view = qobject_cast<QQuickItem *>(objectValue(renderer->property("viewport"))); QVERIFY(view);
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    if (!evidence.isEmpty()) QVERIFY(QDir().mkpath(evidence + "/tiles"));
    const auto capture = [&](const QString &name) {
        QTest::qWait(100);
        const QImage image = panelPixels(view);
        if (image.isNull()) return QImage{};
        if (!evidence.isEmpty() && !image.save(evidence + "/tiles/" + name + ".png")) return QImage{};
        return image;
    };
    const auto changed = [](const QImage &a, const QImage &b) {
        if (a.size() != b.size() || a.isNull() || b.isNull()) return -1;
        int count = 0;
        for (int y = 0; y < a.height(); ++y) for (int x = 0; x < a.width(); ++x) {
            const QColor p = a.pixelColor(x,y), q = b.pixelColor(x,y);
            if (qAbs(p.red()-q.red())+qAbs(p.green()-q.green())+qAbs(p.blue()-q.blue())
                    +qAbs(p.alpha()-q.alpha()) > 12) ++count;
        }
        return count;
    };
    QTest::qWait(200);
    // Every tile is a bubble round its icon: a closed glass shell in the
    // tile's shape with its outline round it, and no flat plate, whatever
    // a tile's thickness, bevel or old flat form ask for.
    auto *bubble = renderer->findChild<QObject *>("mesh-tile-bubble-0"); QVERIFY(bubble);
    auto *plate = renderer->findChild<QObject *>("mesh-tile-solid-0");
    QTRY_VERIFY(bubble->property("visible").toBool());
    QVERIFY(!plate || !plate->property("visible").toBool());
    QVERIFY(renderer->findChild<QObject *>("mesh-tile-bubble-outline-0"));
    QVariantMap values{{"iconTileThickness", 8.0}, {"iconTileBevel", 3.0}, {"iconTileForm", "flat"}};
    scene->setProperty("tileValues", values);
    QTest::qWait(100);
    QVERIFY(bubble->property("visible").toBool());
    QVERIFY(!plate || !plate->property("visible").toBool());
    QVERIFY(renderer->property("geometryWithinBudget").toBool());
    // A circle bubble grows past the tile's own width to hold the icon's
    // whole picture, and the bubble sits on the icon's middle, before the
    // tile's face.
    const auto widest = [](const QVariantMap &mesh) {
        double widest = 0;
        for (const QVariant &point : mesh.value("positions").toList())
            widest = qMax(widest, qAbs(point.toList().value(0).toDouble()));
        return widest;
    };
    QTRY_VERIFY(widest(plainValue(bubble->property("meshData")).toMap()) > 1.0);
    QVERIFY(bubble->property("position").value<QVector3D>().z() > 0);
    // Each bubble is as deep as it is wide, round every way: a ball round a
    // circle, a rhombus with depth round a diamond, never a flat lens.
    const auto deepest = [](const QVariantMap &mesh) {
        double deepest = 0;
        for (const QVariant &point : mesh.value("positions").toList())
            deepest = qMax(deepest, qAbs(point.toList().value(2).toDouble()));
        return deepest;
    };
    for (const QString &shape : {QStringLiteral("rounded"), QStringLiteral("square"), QStringLiteral("squircle"),
            QStringLiteral("circle"), QStringLiteral("hexagon"), QStringLiteral("diamond")}) {
        values.insert("iconShape", shape); scene->setProperty("tileValues", values);
        QVERIFY(!capture("bubble-" + shape).isNull());
        QVERIFY2(bubble->property("visible").toBool(), qPrintable(shape));
        const QVariantMap mesh = plainValue(bubble->property("meshData")).toMap();
        QVERIFY(mesh.value("indexes").toList().size() > 12);
        QVERIFY2(qAbs(deepest(mesh) - widest(mesh)) < 0.01, qPrintable(shape));
    }
    // The icon at 150 % widens its bubble, which deepens with it.
    values.insert("iconShape", "circle"); values.insert("iconTileIconScale", 150.0);
    scene->setProperty("tileValues", values);
    QTRY_VERIFY(widest(plainValue(bubble->property("meshData")).toMap()) > 1.6);
    QVERIFY(qAbs(deepest(plainValue(bubble->property("meshData")).toMap())
        - widest(plainValue(bubble->property("meshData")).toMap())) < 0.01);
    // Its picture, 72 % of its place, is now 108 % of it: whole, on a square
    // as much larger.
    auto *pictureSquare = renderer->findChild<QObject *>("mesh-glyph-0"); QVERIFY(pictureSquare);
    QTRY_VERIFY2(pictureSquare->property("scale").value<QVector3D>().x() * 100 > 1.07 * 52,
                 qPrintable(QString::number(pictureSquare->property("scale").value<QVector3D>().x() * 100)));
    // Bubbles wider than their icons' places, past the panel's own box, are
    // whole in the view: nothing of them lies on its edge.
    QVariantMap wide = values;
    wide.insert("iconShape", "diamond"); wide.insert("iconSize", 96.0); wide.insert("layoutRadius", 150.0);
    scene->setProperty("tileValues", wide);
    QTRY_VERIFY2(renderer->property("overflowX").toDouble() > 0,
                 qPrintable(QString::number(renderer->property("overflowX").toDouble())));
    const auto onEdge = [](const QImage &image) {
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (const int x : {0, image.width() - 1})
                if (image.pixelColor(x, y).alpha() > 12) ++count;
        return count;
    };
    const auto wholeView = [&view]() {
        const auto grab = view->grabToImage();
        QSignalSpy ready(grab.get(), &QQuickItemGrabResult::ready);
        return ready.wait(5000) ? grab->image() : QImage{};
    };
    QTRY_VERIFY(onEdge(capture("bubbles-past-the-panel")) > 0);
    const QImage whole = wholeView();
    QVERIFY(whole.width() > scene->width() + 2);
    QCOMPARE(onEdge(whole), 0);
    values.remove("iconTileIconScale");
    // So does one drawn larger in its place (Icons > Appearance).
    const auto bubbleWidth = [&]() { return widest(plainValue(bubble->property("meshData")).toMap()); };
    values.insert("iconLogoSize", 100.0); scene->setProperty("tileValues", values);
    QTRY_VERIFY(bubbleWidth() < 1.6);
    const double usual = bubbleWidth();
    values.insert("iconLogoSize", 120.0); scene->setProperty("tileValues", values);
    QTRY_VERIFY(bubbleWidth() > 1.15 * usual);
    values.remove("iconLogoSize");
    // The tile's glow wraps the bubble; no flat glowing card stands in it.
    values.insert("iconTileGlow", 0.2); scene->setProperty("tileValues", values);
    auto *bubbleGlow = renderer->findChild<QObject *>("mesh-tile-bubble-glow-0"); QVERIFY(bubbleGlow);
    QTRY_VERIFY(bubbleGlow->property("visible").toBool());
    auto *flatGlow = renderer->findChild<QObject *>("mesh-tile-glow-flat-0");
    QVERIFY(!flatGlow || !flatGlow->property("visible").toBool());
    // With the tiles switched off the setting keeps its value, but the view
    // takes no blur and no room for a light that is not there; both are back
    // with the tiles.
    QVERIFY(renderer->property("bloomWanted").toBool());
    const double tileGlowRoom = renderer->property("glowRoom").toDouble();
    QVERIFY(tileGlowRoom > 0);
    QTRY_VERIFY(renderer->property("overflowX").toDouble() > tileGlowRoom / 2);
    const double litMargin = renderer->property("overflowX").toDouble();
    values.insert("iconTilesEnabled", false); scene->setProperty("tileValues", values);
    QTRY_VERIFY(!renderer->property("bloomWanted").toBool());
    QCOMPARE(renderer->property("glowRoom").toDouble(), 0.0);
    QTRY_VERIFY(renderer->property("overflowX").toDouble() < litMargin);
    values.remove("iconTilesEnabled"); scene->setProperty("tileValues", values);
    QTRY_VERIFY(renderer->property("bloomWanted").toBool());
    QCOMPARE(renderer->property("glowRoom").toDouble(), tileGlowRoom);
    QTRY_VERIFY(bubbleGlow->property("visible").toBool());
    values.remove("iconTileGlow");
    // An icon is a flat icon, a 3D icon or a hologram of either, never a 3D
    // icon with a flat copy of its picture: a 3D icon's glows are shells of
    // its solid, a flat icon's Icons > Glow the flat one; a hologram's light
    // shines round its own solid or thin card.
    const auto shown = [&renderer](const char *name) {
        auto *model = renderer->findChild<QObject *>(QString::fromLatin1(name));
        return model && model->property("visible").toBool();
    };
    for (const bool hologram : {false, true}) {
        QVariantMap parts = values;
        parts.insert("scene3DIconSolid", true); parts.insert("scene3DIconDepth", 0.3);
        parts.insert("hologramIcons", hologram); parts.insert("hologramIconGlow", 1.0);
        parts.insert("iconGlow", 0.5);
        scene->setProperty("tileValues", parts);
        QTRY_VERIFY(shown("mesh-icon-solid-0"));
        QTRY_VERIFY(shown("mesh-icon-solid-glow-0"));
        QVERIFY(!shown("mesh-glyph-glow-0"));
        QVERIFY(!shown("mesh-hologram-glow-0"));
        QCOMPARE(shown("mesh-hologram-solid-glow-0"), hologram);
        QCOMPARE(renderer->findChild<QObject *>("mesh-glyph-0")->property("opacity").toDouble(), 0.0);
        parts.insert("scene3DIconSolid", false);
        scene->setProperty("tileValues", parts);
        QTRY_VERIFY(shown("mesh-glyph-glow-0"));
        QVERIFY(!shown("mesh-icon-solid-glow-0"));
        // A flat hologram's own card glows as a 3D one's solid does.
        QTRY_COMPARE(shown("mesh-hologram-solid-glow-0"), hologram);
        QVERIFY(!shown("mesh-hologram-glow-0"));
    }
    // An icon in a bubble faces the viewer, a turning hologram too, and so
    // does its bubble; without tiles the hologram turns.
    QVariantMap turning = values;
    turning.insert("hologramIcons", true); turning.insert("hologramIconTurning", "turn");
    scene->setProperty("tileValues", turning);
    auto *body = renderer->findChild<QObject *>("mesh-icon-body-0"); QVERIFY(body);
    QTest::qWait(600);
    QCOMPARE(body->property("eulerRotation").value<QVector3D>().y(), 0.0f);
    QCOMPARE(bubble->property("eulerRotation").value<QVector3D>().y(), 0.0f);
    turning.insert("iconTilesEnabled", false);
    scene->setProperty("tileValues", turning);
    QTRY_VERIFY(qAbs(body->property("eulerRotation").value<QVector3D>().y()) > 0.5);
    // Its bubble is lit as it is seen straight on, undoing this icon's slide
    // (freeIconsStandUprightOnEveryTilt measures the slide itself).
    auto *entryNode = renderer->findChild<QObject *>("mesh-entry-0"); QVERIFY(entryNode);
    auto *bubbleGlass = bubble->property("reliefMaterial").value<QObject *>(); QVERIFY(bubbleGlass);
    QCOMPARE(bubbleGlass->property("straightOnSlide").value<QVector3D>(),
             entryNode->property("straightOnSlide").value<QVector3D>());
    // The icon stands in its bubble's middle, a hologram too, a little
    // smaller in a bubble with straight sides than in a ball; the pointer
    // keeps its whole picture square.
    QVariantMap centred = values;
    centred.insert("iconShape", "rounded");
    centred.insert("scene3DIconSolid", true); centred.insert("scene3DIconDepth", 1.0);
    auto *solid = renderer->findChild<QObject *>("mesh-icon-solid-0"); QVERIFY(solid);
    auto *picture = renderer->findChild<QObject *>("mesh-glyph-0"); QVERIFY(picture);
    for (const bool hologram : {true, false}) {
        centred.insert("hologramIcons", hologram);
        scene->setProperty("tileValues", centred);
        QTRY_VERIFY(solid->property("visible").toBool() && bubble->property("visible").toBool());
        QTRY_VERIFY2(qAbs(bubble->property("position").value<QVector3D>().z()
            - solid->property("position").value<QVector3D>().z()) < 0.05, hologram ? "hologram" : "solid");
        // So is its 3D icon.
        if (!hologram)
        {
            QQmlListReference materials(solid, "materials");
            QTRY_VERIFY(materials.count() > 0);
            QTRY_COMPARE(materials.at(0), solid->property("litMaterial").value<QObject *>());
            QCOMPARE(materials.at(0)->property("straightOnSlide").value<QVector3D>(),
                     entryNode->property("straightOnSlide").value<QVector3D>());
        }
    }
    const double straight = picture->property("scale").value<QVector3D>().x();
    // The pointer still finds the icon near its whole picture square's
    // edge, past the smaller picture drawn in the bubble.
    const auto edgeHits = [&]() {
        const QVariantMap rest = plainValue(renderer->property("projectedEntryGeometry")).toList().value(0).toMap();
        QVariant hit;
        QMetaObject::invokeMethod(renderer, "containsInputPoint", Q_RETURN_ARG(QVariant, hit),
            Q_ARG(QVariant, QVariant(QPointF(rest.value("centerX").toDouble() + 0.46 * rest.value("width").toDouble(),
                rest.value("centerY").toDouble()))));
        return hit.toBool();
    };
    QTRY_VERIFY(edgeHits());
    centred.insert("iconShape", "circle");
    scene->setProperty("tileValues", centred);
    QTRY_VERIFY(qAbs(straight / picture->property("scale").value<QVector3D>().x() - 0.85) < 0.01);
    values.insert("iconShape", "circle"); scene->setProperty("tileValues", values);
    const QImage baseline = capture("baseline"); QVERIFY(!baseline.isNull());
    // The glass takes a light tint of the tile's fill colour and is as clear
    // as the tile's opacity says.
    const auto glass = [&bubble]() { return plainValue(bubble->property("materialData")).toMap(); };
    QVERIFY(glass().value("baseColor").value<QColor>().redF() < glass().value("baseColor").value<QColor>().greenF());
    values.insert("iconTileColor", "#c02060"); scene->setProperty("tileValues", values);
    QTRY_VERIFY(glass().value("baseColor").value<QColor>().redF() > glass().value("baseColor").value<QColor>().greenF());
    QVERIFY(changed(baseline, capture("bubble-tinted")) >= 20);
    const double clearest = glass().value("opacity").toDouble();
    values.insert("iconTileOpacity", 0.5); scene->setProperty("tileValues", values);
    QTRY_VERIFY(qAbs(glass().value("opacity").toDouble() - clearest / 2) < 0.001);
    values.insert("iconTileColor", "#7895b0"); values.insert("iconTileOpacity", 1.0);
    scene->setProperty("tileValues", values);
    auto *entry = renderer->findChild<QObject *>("mesh-entry-0"); QVERIFY(entry);
    const QVector3D before = entry->property("position").value<QVector3D>();
    values.insert("iconTileElevation", 12.0); scene->setProperty("tileValues", values);
    QVERIFY(changed(baseline,capture("elevated")) >= 20);
    QVERIFY(qAbs(entry->property("position").value<QVector3D>().z() - before.z() - 12) < 0.001);
    scene->setProperty("wheelTravel", 1.0);
    const QImage travelled = capture("upright-orbit"); QVERIFY(!travelled.isNull());
    QVERIFY((entry->property("position").value<QVector3D>() - before).length() > 50);
    auto *glyph = renderer->findChild<QObject *>("mesh-glyph-0"); QVERIFY(glyph);
    // Wherever it rides, the icon is seen upright: its picture's sides
    // straight up the screen, its foot level.
    const auto standsUpright = [&]() {
        const auto seenAt = [&](const QVector3D &local) {
            QVector3D scenePoint;
            QMetaObject::invokeMethod(glyph, "mapPositionToScene", Q_RETURN_ARG(QVector3D, scenePoint), Q_ARG(QVector3D, local));
            QVariant value;
            QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
                Q_ARG(QVariant, QVariant::fromValue(scenePoint)));
            return plainValue(value).value<QVector3D>();
        };
        const QVector3D foot = seenAt({50, -50, 0}) - seenAt({-50, -50, 0});
        const QVector3D side = seenAt({-50, 50, 0}) - seenAt({-50, -50, 0});
        return foot.x() > 10 && qAbs(foot.y()) < 0.02 * foot.x() && side.y() < -10 && qAbs(side.x()) < 0.02 * -side.y();
    };
    QVERIFY(standsUpright());
    scene->setProperty("wheelTravel", 2.0); QVERIFY(!capture("upright-orbit-2").isNull());
    QVERIFY(standsUpright());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
}

void RendererCapabilityTest::decorationsStandAsSolids_data()
{
    QTest::addColumn<QString>("decoration");
    for (const char *id : {"carina-nebula", "yellow-gold-filigree", "starship-red-core", "oak-branch",
                           "plasma-blade-blue", "twin-plasma-blade"})
        QTest::newRow(id) << QString::fromLatin1(id);
}

void RendererCapabilityTest::decorationsStandAsSolids()
{
    QFETCH(QString, decoration);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A decoration stands as a solid only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
    // Icon-shaped pictures (a terminal, a folder, a logo), each in its own
    // colours, as a panel's icons are.
    QStringList glyphs;
    for (const char *name : {"data/truth-glyph-terminal.svg", "data/truth-glyph-files.svg", "data/truth-glyph-logo.svg"})
    {
        const QString file = QFINDTESTDATA(name);
        QVERIFY2(!file.isEmpty(), name);
        glyphs << QUrl::fromLocalFile(file).toString();
    }
    QVariantMap theme{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
        {QStringLiteral("id"), QStringLiteral("procedural-look")},
        {QStringLiteral("name"), QStringLiteral("Procedural look")},
        {QStringLiteral("capabilities"), QVariantMap{
            {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
            {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
            {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}},
        {QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}}},
        {QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}}}};

    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property var glyphs
            required property string decorationId
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 150,
                               scene3DQuality: "high", iconSize: 40, layoutPadding: 10, appearance: "neon",
                               scene3DCameraPitch: 25, scene3DTransitions: false, scene3DIconDepth: 0,
                               pedestalShape: decorationId.startsWith("plasma") ? "disc" : "none", pedestalMaterial: "panel",
                               panelDecoration: decorationId, panelDecorationAnimation: false})
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphs[index % glyphs.length]}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/DecorationConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    const QColor background(QStringLiteral("#1b2333"));
    window.setColor(background);
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), theme},
        {QStringLiteral("decorationId"), decoration},
        {QStringLiteral("glyphs"), glyphs}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 60000);
    QObject *node = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration-node"));
    QVERIFY(node);
    QVERIFY(node->property("triangleCount").toInt() > 0);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
    // A few frames for the solid and its maps to reach the graphics card.
    for (int k = 0; k < 4; ++k)
    {
        QSignalSpy swapped(&window, &QQuickWindow::frameSwapped);
        window.update();
        QVERIFY(swapped.wait(5000));
    }
    QTest::qWait(300);
    const QImage frame = window.grabWindow();
    QVERIFY(!frame.isNull());
    const double scale = frame.width() / std::max(1.0, double(window.width()));

    // Across the band between every two icons (out from the ring's middle
    // through the middle of the two), something is drawn, not the window.
    // The icons stand upright on the band, so in front it lies further out
    // than they do.
    QList<QPointF> icons;
    QPointF middle;
    for (const QVariant &value : plainValue(renderer->property("projectedEntryGeometry")).toList())
    {
        const QVariantMap rect = value.toMap();
        icons << scene->mapToScene(QPointF(rect.value("centerX").toDouble(), rect.value("centerY").toDouble()));
        middle += icons.last();
    }
    middle /= icons.size();
    QStringList bare;
    for (int k = 0; k < icons.size(); ++k)
    {
        const QPointF between = (icons[k] + icons[(k + 1) % icons.size()]) / 2;
        QPointF out = between - middle;
        out /= std::max(1.0, std::hypot(out.x(), out.y()));
        int drawn = 0;
        for (int step = -30; step <= 80; ++step)
        {
            const QPoint at = ((between + out * step) * scale).toPoint();
            if (!frame.rect().contains(at)) continue;
            const QColor c = frame.pixelColor(at);
            drawn += std::abs(c.red() - background.red()) + std::abs(c.green() - background.green())
                     + std::abs(c.blue() - background.blue()) > 30;
        }
        if (drawn < 6) bare << QStringLiteral("between icons %1 and %2 (%3 drawn)").arg(k).arg((k + 1) % icons.size()).arg(drawn);
    }
    const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
    if (!evidence.isEmpty()) frame.save(QDir(evidence).filePath(QStringLiteral("decoration-3d-%1.png").arg(decoration)));
    QVERIFY2(bare.isEmpty(), qPrintable(decoration + QStringLiteral(" is not drawn ") + bare.join(QStringLiteral(", "))));
    if (decoration == QLatin1String("starship-red-core"))
    {
        // Scaled up with no icon to measure, the view reaches as far as the
        // decoration does, and no further than its glow and spare steps need.
        QVariantMap larger = plainValue(scene->property("panelDefinition")).toMap();
        larger.insert(QStringLiteral("scene3DScale"), 2.0);
        scene->setProperty("orderedEntries", QVariantList{});
        scene->setProperty("panelDefinition", larger);
        QTRY_COMPARE(renderer->property("shownScale").toDouble(), 2.0);
        const auto decorationSeen = [&]() {
            QRectF box;
            QVariant frameValue;
            if (!QMetaObject::invokeMethod(node, "solidFrame", Q_RETURN_ARG(QVariant, frameValue))) return box;
            const QVariantMap axes = plainValue(frameValue).toMap();
            const QVector3D origin = axes.value("origin").value<QVector3D>();
            const QVariantList flat = plainValue(node->property("outlineVertices")).toList();
            // Bend turns its far half about the middle, as its shader does.
            const double turn = renderer->property("platformFold").toDouble() * M_PI / 2;
            for (qsizetype at = 0; at + 2 < flat.size(); at += 3)
            {
                double y = flat.at(at + 1).toDouble(), z = flat.at(at + 2).toDouble();
                if (y > 0)
                {
                    const double level = y;
                    y = level * std::cos(turn) - z * std::sin(turn);
                    z = level * std::sin(turn) + z * std::cos(turn);
                }
                const QVector3D place = origin
                    + (axes.value("x").value<QVector3D>() - origin) * flat.at(at).toFloat()
                    + (axes.value("y").value<QVector3D>() - origin) * float(y)
                    + (axes.value("z").value<QVector3D>() - origin) * float(z);
                QVector3D point;
                if (!projectScenePoint(objectValue(renderer->property("viewport")), place, point)) return QRectF();
                const QRectF spot(point.x() - 0.5, point.y() - 0.5, 1, 1);
                box = box.isNull() ? spot : box.united(spot);
            }
            return box;
        };
        const auto drawnBounds = [&]() { return renderer->property("drawnBounds").toRectF(); };
        QTRY_VERIFY_WITH_TIMEOUT(decorationSeen().width() > scene->width() && drawnBounds().contains(decorationSeen()), 60000);
        // Settled, it neither grows nor shrinks again.
        QSignalSpy resized(renderer, SIGNAL(overflowXChanged()));
        QVERIFY(resized.isValid());
        bool settled = false;
        for (int second = 0; second < 10 && !settled; ++second)
        {
            resized.clear();
            QTest::qWait(1000);
            settled = resized.isEmpty();
        }
        QVERIFY2(settled, "the view's room never comes to rest");
        const QRectF seen = decorationSeen(), drawn = drawnBounds();
        QVERIFY2(drawn.contains(seen), "the view cuts the decoration");
        const double spare = renderer->property("overflowPadding").toDouble() + 3 * renderer->property("overflowStep").toDouble() + 5;
        const double reach = std::max(-seen.left(), seen.right() - scene->width());
        QVERIFY2(-drawn.left() <= reach + spare, qPrintable(QStringLiteral("%1 px of margin for a reach of %2")
            .arg(-drawn.left()).arg(reach)));

        // Its far half bent up, the decoration is measured as it stands, not
        // as if it still lay flat, and the view holds it with its glow.
        larger.insert(QStringLiteral("scene3DCameraPitch"), 45.0);
        larger.insert(QStringLiteral("scene3DFold"), 1.0);
        scene->setProperty("panelDefinition", larger);
        QTRY_COMPARE(renderer->property("platformFold").toDouble(), 1.0);
        QTest::qWait(1500);
        QVariant measured;
        QVERIFY(QMetaObject::invokeMethod(renderer, "decorationPointsSeen", Q_RETURN_ARG(QVariant, measured)));
        double top = std::numeric_limits<double>::max(), bottom = -top;
        for (const QVariant &value : plainValue(measured).toList())
        {
            top = std::min(top, value.toMap().value(QStringLiteral("y")).toDouble());
            bottom = std::max(bottom, value.toMap().value(QStringLiteral("y")).toDouble());
        }
        const QRectF bent = decorationSeen();
        const double padding = renderer->property("overflowPadding").toDouble();
        QVERIFY2(qAbs(top - bent.top()) < 2 && qAbs(bottom - bent.bottom()) < 2,
                 qPrintable(QStringLiteral("measured from %1 to %2, it stands from %3 to %4")
                     .arg(top).arg(bottom).arg(bent.top()).arg(bent.bottom())));
        QVERIFY2(drawnBounds().contains(bent.adjusted(-padding, -padding, padding, padding)),
                 qPrintable(QStringLiteral("it stands from %1 to %2, the view goes from %3 to %4")
                     .arg(bent.top()).arg(bent.bottom()).arg(drawnBounds().top()).arg(drawnBounds().bottom())));
        return;
    }
    if (decoration == QLatin1String("twin-plasma-blade"))
    {
        // Its hilt, where the ring's band starts, is dark metal: the red gas
        // does not shine over it. It stands where the icons part for it.
        const QImage &hilt = frame;
        QVariant axesValue;
        QVERIFY(QMetaObject::invokeMethod(node, "solidFrame", Q_RETURN_ARG(QVariant, axesValue)));
        const QVariantMap axes = plainValue(axesValue).toMap();
        const QVector3D origin = axes.value("origin").value<QVector3D>();
        const QVariantMap start = plainValue(node->property("path")).toMap().value("points").toList().value(0).toMap();
        const double half = node->property("halfWidth").toDouble();
        QVERIFY(half > 0 && !start.isEmpty());
        const QVariantList places = plainValue(node->property("iconPoints")).toList();
        const double unit = node->property("unit").toDouble();
        QCOMPARE(places.size(), 6);
        for (const QVariant &place : places)
        {
            const QVariantList at = place.toList();
            const double away = std::hypot(at.at(0).toDouble() * unit - start.value("x").toDouble(),
                                           at.at(1).toDouble() * unit + start.value("y").toDouble());
            QVERIFY2(away > 1.9 * half, qPrintable(QStringLiteral("an icon stands %1 of its band's halves off the hilt").arg(away / half)));
        }
        const auto seen = [&](double x, double y) {
            // The solid's own frame, y up, at the top of the hilt.
            const QVector3D place = origin + (axes.value("x").value<QVector3D>() - origin) * float(start.value("x").toDouble() + x)
                + (axes.value("y").value<QVector3D>() - origin) * float(-start.value("y").toDouble() + y)
                + (axes.value("z").value<QVector3D>() - origin) * float(0.45 * half);
            QVector3D point;
            projectScenePoint(objectValue(renderer->property("viewport")), place, point);
            return (scene->mapToScene(QPointF(point.x(), point.y())) * scale).toPoint();
        };
        int red = 0, all = 0;
        for (int across = -6; across <= 6; ++across)
            for (int along = -6; along <= 6; ++along)
            {
                const QPoint at = seen(0.3 * half * across / 6, 0.3 * half * along / 6);
                QVERIFY(hilt.rect().contains(at));
                const QColor c = hilt.pixelColor(at);
                ++all;
                red += c.red() > c.green() + 60 && c.red() > c.blue() + 60;
            }
        QVERIFY2(red * 5 < all, qPrintable(QStringLiteral("%1 of %2 points of the hilt are red").arg(red).arg(all)));
        return;
    }
    if (!decoration.startsWith(QLatin1String("plasma"))) return;
    QVERIFY(renderer->property("standDecorationShown").toBool());
    // Each stand's disc has threads of its own, wherever it stands.
    QSet<int> seeds;
    for (int k = 0; k < 6; ++k)
    {
        QObject *stand = renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-%1").arg(k));
        QObject *disc = stand ? objectValue(stand->property("reliefMaterial")) : nullptr;
        QVERIFY2(disc, qPrintable(QStringLiteral("stand %1 wears a disc of plasma").arg(k)));
        QCOMPARE(disc->property("plasmaColour").value<QColor>(), QColor(QStringLiteral("#2e8dff")));
        QVERIFY(disc->property("threadSeed").isValid());
        seeds.insert(qRound(disc->property("threadSeed").toDouble() * 10));
    }
    QCOMPARE(seeds.size(), 6);
    // Plasma is bright threads in darker gas of its own colour, not one white
    // light: over the whole ring (its icons and stands with it).
    int white = 0, gas = 0;
    for (int y = 0; y < frame.height(); ++y)
        for (int x = 0; x < frame.width(); ++x)
        {
            const QColor c = frame.pixelColor(x, y);
            white += c.red() > 225 && c.green() > 235 && c.blue() > 235;
            gas += c.blue() > 90 && c.blue() > c.red() + 50 && c.red() < 150;
        }
    qInfo().noquote() << QStringLiteral("Plasma: %1 white pixels, %2 of its gas").arg(white).arg(gas);
    QVERIFY2(gas > 2000 && white * 5 < gas, qPrintable(QStringLiteral("%1 white pixels, %2 of its gas").arg(white).arg(gas)));
}

void RendererCapabilityTest::hologramsDrawAsLight_data()
{
    QTest::addColumn<QVariantMap>("settings");
    QTest::newRow("icons-on-plates") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("pedestalShape"), QStringLiteral("plate")}};
    QTest::newRow("icons-on-the-panel-cyan") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("hologramIconColours"), QStringLiteral("cyan")}};
    QTest::newRow("everything-on-projectors") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("pedestalShape"), QStringLiteral("projector")},
        {QStringLiteral("hologramPedestals"), true}, {QStringLiteral("hologramPanel"), true},
        {QStringLiteral("hologramIconTurning"), QStringLiteral("sway")}};
    // A decoration standing in the platform's place is drawn as light too.
    QTest::newRow("decorated-panel") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("panelDecoration"), QStringLiteral("carina-nebula")},
        {QStringLiteral("hologramPanel"), true}};
    // Plasma made light keeps its Light finish.
    QTest::newRow("rainbow-plasma") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("panelDecoration"), QStringLiteral("plasma-blade-blue")},
        {QStringLiteral("panelDecorationLightFinish"), QStringLiteral("rainbow")},
        {QStringLiteral("hologramPanel"), true}};
    // 3D icons as holograms: each icon's solid made of light.
    QTest::newRow("3d-icons") << QVariantMap{{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("scene3DIconSolid"), true}, {QStringLiteral("scene3DIconDepth"), 0.6}};
}

void RendererCapabilityTest::hologramsDrawAsLight()
{
    QFETCH(QVariantMap, settings);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Holograms are drawn as light only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
    // Icon-shaped pictures (a terminal, a folder, a logo), each in its own
    // colours, as a panel's icons are.
    QStringList glyphs;
    for (const char *name : {"data/truth-glyph-terminal.svg", "data/truth-glyph-files.svg", "data/truth-glyph-logo.svg"})
    {
        const QString file = QFINDTESTDATA(name);
        QVERIFY2(!file.isEmpty(), name);
        glyphs << QUrl::fromLocalFile(file).toString();
    }
    QVariantMap theme{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
        {QStringLiteral("id"), QStringLiteral("procedural-look")},
        {QStringLiteral("name"), QStringLiteral("Procedural look")},
        {QStringLiteral("capabilities"), QVariantMap{
            {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
            {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
            {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}},
        {QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("keyLightBrightness"), 1.2},
            {QStringLiteral("fillLightBrightness"), 0.45},
            {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}}},
        {QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}}}};

    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property var glyphs
            required property var hologramSettings
            panelDefinition: Object.assign({rendererTier: "true3d", layout: "circular", layoutRadius: 150,
                               scene3DQuality: "high", iconSize: 40, layoutPadding: 10, appearance: "glass",
                               scene3DCameraPitch: 25, scene3DTransitions: false}, hologramSettings)
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphs[index % glyphs.length]}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/HologramConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    const QColor background(QStringLiteral("#1b2333"));
    window.setColor(background);
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), theme},
        {QStringLiteral("hologramSettings"), settings},
        {QStringLiteral("glyphs"), glyphs}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
    QVERIFY(renderer->property("hologramShown").toBool());
    const bool decorated = settings.contains(QStringLiteral("panelDecoration"));
    if (decorated)
    {
        QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 60000);
        auto *solid = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration"));
        QVERIFY(solid);
        QQmlListReference materials(solid, "materials");
        QVERIFY(materials.isValid() && materials.count() == 1);
        QCOMPARE(materials.at(0)->property("hologram").toDouble(), 1.0);
    }
    const bool rainbow = settings.value(QStringLiteral("panelDecorationLightFinish")).toString() == QLatin1String("rainbow");
    if (rainbow)
    {
        auto *column = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration-plasma"));
        QVERIFY(column && column->property("visible").toBool());
        QQmlListReference materials(column, "materials");
        QVERIFY(materials.isValid() && materials.count() == 1);
        QCOMPARE(materials.at(0)->property("hologram").toDouble(), 1.0);
        QCOMPARE(materials.at(0)->property("rainbow").toDouble(), 1.0);
    }
    // Each icon stands in its bubble, and bare on a decoration, where no tile
    // was picked for it.
    QCOMPARE(scene->property("wearsDecoration").toBool(), decorated);
    auto *bubble = renderer->findChild<QObject *>(QStringLiteral("mesh-tile-bubble-0"));
    QVERIFY(bubble);
    QTRY_COMPARE(bubble->property("visible").toBool(), !decorated);
    // Every icon has its light and its lens, and its solid wears the hologram.
    for (int index = 0; index < 6; ++index)
    {
        auto *light = renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-light-%1").arg(index));
        QVERIFY2(light && light->property("visible").toBool(), qPrintable(QStringLiteral("light %1").arg(index)));
        const bool stand = settings.contains(QStringLiteral("pedestalShape"));
        const QString lens = stand ? QStringLiteral("mesh-hologram-opening-panel-%1").arg(index)
                                   : QStringLiteral("mesh-hologram-opening-on-panel-%1").arg(index);
        const QString lensFacing = QStringLiteral("mesh-hologram-opening-facing-%1").arg(index);
        auto *opening = renderer->findChild<QObject *>(lens);
        auto *openingFacing = renderer->findChild<QObject *>(lensFacing);
        QVERIFY2((opening && opening->property("visible").toBool())
                     || (openingFacing && openingFacing->property("visible").toBool()),
                 qPrintable(QStringLiteral("lens %1").arg(index)));
    }
    // A 3D icon's hologram is its solid made of light, seen from both sides;
    // a flat hologram's thin card wears its picture's light.
    const bool solidIcons = settings.value(QStringLiteral("scene3DIconSolid")).toBool();
    for (int index = 0; index < 6; ++index)
    {
        auto *solid = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-%1").arg(index));
        QVERIFY(solid);
        QTRY_VERIFY2_WITH_TIMEOUT(solid->property("visible").toBool(), qPrintable(QStringLiteral("solid %1").arg(index)),
                                  10000);
        QQmlListReference materials(solid, "materials");
        QVERIFY(materials.isValid() && materials.count() == 1);
        QCOMPARE(materials.at(0)->objectName() == QStringLiteral("mesh-icon-solid-hologram-%1").arg(index), solidIcons);
        if (solidIcons)
            QCOMPARE(materials.at(0)->property("cullMode").toInt(), 3); // Material.NoCulling
    }
    for (int k = 0; k < 6; ++k)
    {
        QSignalSpy swapped(&window, &QQuickWindow::frameSwapped);
        window.update();
        QVERIFY(swapped.wait(5000));
    }
    QTest::qWait(400);
    const QImage frame = window.grabWindow();
    QVERIFY(!frame.isNull());
    const double scale = frame.width() / std::max(1.0, double(window.width()));
    // Light is added at every icon: brighter than the window round it.
    QStringList dark;
    int index = 0;
    for (const QVariant &value : plainValue(renderer->property("projectedEntryGeometry")).toList())
    {
        const QVariantMap rect = value.toMap();
        const QPointF centre = scene->mapToScene(QPointF(rect.value("centerX").toDouble(), rect.value("centerY").toDouble()));
        const double half = rect.value("width").toDouble() * 0.7;
        int bright = 0;
        for (int dy = -6; dy <= 6; ++dy)
            for (int dx = -6; dx <= 6; ++dx)
            {
                const QPoint at = ((centre + QPointF(dx * half / 6, dy * half / 6)) * scale).toPoint();
                if (!frame.rect().contains(at)) continue;
                const QColor c = frame.pixelColor(at);
                bright += c.red() + c.green() + c.blue() > background.red() + background.green() + background.blue() + 120;
            }
        if (bright < 4) dark << QStringLiteral("icon %1 (%2 lit)").arg(index).arg(bright);
        ++index;
    }
    // A decorated panel's band is drawn between every two icons, as light:
    // out from the ring's middle between them (the icons float above the
    // band, so the band lies anywhere along the way out).
    if (decorated)
    {
        QList<QPointF> icons;
        QPointF middle;
        for (const QVariant &value : plainValue(renderer->property("projectedEntryGeometry")).toList())
        {
            const QVariantMap rect = value.toMap();
            icons << scene->mapToScene(QPointF(rect.value("centerX").toDouble(), rect.value("centerY").toDouble()));
            middle += icons.last();
        }
        middle /= icons.size();
        QSet<int> hues; // sixths of the colour wheel
        for (int k = 0; k < icons.size(); ++k)
        {
            const QPointF between = (icons[k] + icons[(k + 1) % icons.size()]) / 2;
            const QPointF out = between - middle;
            int drawn = 0;
            for (int step = 50; step <= 170; ++step)
            {
                const QPoint at = ((middle + out * (step / 100.0)) * scale).toPoint();
                if (!frame.rect().contains(at)) continue;
                const QColor c = frame.pixelColor(at);
                drawn += std::abs(c.red() - background.red()) + std::abs(c.green() - background.green())
                         + std::abs(c.blue() - background.blue()) > 30;
                if (c.value() > 110 && c.saturation() > 90) hues.insert(c.hue() / 60);
            }
            if (drawn < 6) dark << QStringLiteral("the band between icons %1 and %2 (%3 drawn)").arg(k)
                                       .arg((k + 1) % icons.size()).arg(drawn);
        }
        if (rainbow && hues.size() < 4) dark << QStringLiteral("the rainbow (%1 of 6 colours)").arg(hues.size());
    }
    const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
    if (!evidence.isEmpty())
        frame.save(QDir(evidence).filePath(QStringLiteral("hologram-3d-%1.png").arg(QString::fromLatin1(QTest::currentDataTag()))));
    QVERIFY2(dark.isEmpty(), qPrintable(QStringLiteral("no hologram light at ") + dark.join(QStringLiteral(", "))));
}

// A flat panel's hologram is drawn as large as the panel: the glow's blur
// widens the layer's picture past the panel to make room for itself, and the
// light must still read the panel's own part of it, not squeeze all of it in.
void RendererCapabilityTest::flatHologramsKeepTheirSize()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI"))
        return; // The glow's blur and the light are drawn only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
    QStringList glyphs;
    for (const char *name : {"data/truth-glyph-terminal.svg", "data/truth-glyph-files.svg", "data/truth-glyph-logo.svg"})
    {
        const QString file = QFINDTESTDATA(name);
        QVERIFY2(!file.isEmpty(), name);
        glyphs << QUrl::fromLocalFile(file).toString();
    }
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property var glyphs
            property var settings: ({})
            panelDefinition: Object.assign({rendererTier: "procedural2d", iconSize: 44, layoutPadding: 10,
                                            appearance: "glass"}, settings)
            entryDelegateContext: ({hostKind: "free"})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphs[index % glyphs.length]}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/FlatHologramConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QColor background(QStringLiteral("#1b2333"));
    const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
    // The items the scene draws, the layers' effects among them.
    const std::function<QQuickItem *(QQuickItem *, const QString &)> find =
        [&find](QQuickItem *item, const QString &name) -> QQuickItem * {
            if (!item) return nullptr;
            if (item->objectName() == name) return item;
            for (QQuickItem *child : item->childItems())
                if (QQuickItem *found = find(child, name)) return found;
            return nullptr;
        };
    const auto drawn = [&](QQuickWindow &window, const QString &name) {
        for (int k = 0; k < 6; ++k)
        {
            QSignalSpy swapped(&window, &QQuickWindow::frameSwapped);
            window.update();
            if (!swapped.wait(5000)) return QImage();
        }
        QTest::qWait(300);
        const QImage frame = window.grabWindow();
        if (!evidence.isEmpty()) frame.save(QDir(evidence).filePath(QStringLiteral("flat-hologram-%1.png").arg(name)));
        return frame;
    };
    // What is drawn over the window's colour.
    const auto extent = [&](const QImage &frame) {
        QRect box;
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
            {
                const QColor c = frame.pixelColor(x, y);
                if (std::abs(c.red() - background.red()) + std::abs(c.green() - background.green())
                        + std::abs(c.blue() - background.blue()) > 40)
                    box |= QRect(x, y, 1, 1);
            }
        return box;
    };
    const auto open = [&](QQuickWindow &window, const QVariantMap &settings) -> std::unique_ptr<QObject> {
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("glyphs"), glyphs}, {QStringLiteral("settings"), settings}}));
        if (auto *scene = qobject_cast<QQuickItem *>(object.get()))
        {
            scene->setParentItem(window.contentItem());
            window.resize(qCeil(scene->width()) + 160, qCeil(scene->height()) + 160);
            scene->setPosition(QPointF(80, 80));
        }
        return object;
    };

    // A bar: its hologram, its glow off, covers what the panel covers.
    {
        QQuickWindow window;
        window.setColor(background);
        auto plain = open(window, {{QStringLiteral("layout"), QStringLiteral("horizontal")}});
        QVERIFY(plain);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QRect panel = extent(drawn(window, QStringLiteral("bar-plain")));
        plain.reset();
        auto hologram = open(window, {{QStringLiteral("layout"), QStringLiteral("horizontal")},
                                      {QStringLiteral("hologramPanel"), true},
                                      {QStringLiteral("hologramPanelGlow"), 0.0}});
        QVERIFY(hologram);
        const QRect light = extent(drawn(window, QStringLiteral("bar-hologram")));
        QVERIFY2(panel.isValid() && light.isValid(), "both are drawn");
        QVERIFY2(light.height() >= panel.height() * 0.85 && light.width() >= panel.width() * 0.9,
                 qPrintable(QStringLiteral("the panel is %1x%2, its hologram %3x%4").arg(panel.width())
                     .arg(panel.height()).arg(light.width()).arg(light.height())));
        // With its glow, the light reads the panel's own part of the layer's
        // widened picture.
        hologram.reset();
        hologram = open(window, {{QStringLiteral("layout"), QStringLiteral("horizontal")},
                                 {QStringLiteral("hologramPanel"), true}});
        auto *scene = qobject_cast<QQuickItem *>(hologram.get());
        drawn(window, QStringLiteral("bar-hologram-glow"));
        QQuickItem *lightItem = find(scene, QStringLiteral("hologram-light"));
        QVERIFY(lightItem);
        auto *source = qvariant_cast<QQuickItem *>(lightItem->parentItem()->property("source"));
        QVERIFY(source);
        const QRectF picture = source->property("sourceRect").toRectF();
        const QVector4D area = lightItem->property("area").value<QVector4D>();
        if (picture.width() > lightItem->width())
        {
            QVERIFY(qAbs(area.z() - lightItem->width() / picture.width()) < 1e-3);
            QVERIFY(qAbs(area.x() + picture.x() / picture.width()) < 1e-3);
        }
    }

    // A decorated ring: each of Red Core's lenses drawn as light where the
    // lens is, not inside it (squeezed, the reddest light near a lens lay a
    // tenth of the ring's size inward of it).
    {
        QQuickWindow window;
        window.setColor(background);
        const QVariantMap ring{{QStringLiteral("layout"), QStringLiteral("circular")},
                               {QStringLiteral("layoutRadius"), 150},
                               {QStringLiteral("panelDecoration"), QStringLiteral("starship-red-core")}};
        QMap<int, QPoint> lenses;
        for (const bool hologram : {false, true})
        {
            QVariantMap settings = ring;
            if (hologram) settings.insert(QStringLiteral("hologramPanel"), true);
            auto object = open(window, settings);
            QVERIFY(object);
            auto *scene = qobject_cast<QQuickItem *>(object.get());
            if (!window.isVisible())
            {
                window.show();
                QVERIFY(QTest::qWaitForWindowExposed(&window));
            }
            QTRY_VERIFY_WITH_TIMEOUT(find(scene, QStringLiteral("panel-decoration"))
                && find(scene, QStringLiteral("panel-decoration"))->property("rendererReady").toBool(), 60000);
            const QImage frame = drawn(window, hologram ? QStringLiteral("ring-hologram") : QStringLiteral("ring-plain"));
            const double scale = frame.width() / std::max(1.0, double(window.width()));
            for (int index = 0; index < 6; ++index)
            {
                QQuickItem *spot = find(scene, QStringLiteral("panel-decoration-light-spot-%1").arg(index));
                QVERIFY(spot);
                const QPoint at = (spot->mapToScene(QPointF(spot->width() / 2, spot->height() / 2)) * scale).toPoint();
                if (!hologram)
                {
                    lenses.insert(index, at);
                    continue;
                }
                QCOMPARE(at, lenses.value(index));
                // The reddest light round the lens.
                const int reach = qRound(30 * scale);
                QPoint reddest = at;
                int most = -255;
                for (int dy = -reach; dy <= reach; ++dy)
                    for (int dx = -reach; dx <= reach; ++dx)
                    {
                        const QPoint point = at + QPoint(dx, dy);
                        if (!frame.rect().contains(point)) continue;
                        const QColor c = frame.pixelColor(point);
                        const int red = c.red() - (c.green() + c.blue()) / 2;
                        if (red > most) { most = red; reddest = point; }
                    }
                const double away = std::hypot(reddest.x() - at.x(), reddest.y() - at.y()) / scale;
                QVERIFY2(most > 20 && away <= 8,
                         qPrintable(QStringLiteral("lens %1: its reddest light (%2) lies %3 px from it")
                             .arg(index).arg(most).arg(away, 0, 'f', 1)));
            }
        }
    }
}

void RendererCapabilityTest::threeDHologramsOnFlatPanels()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A flat panel's 3D icons are drawn only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
    QStringList glyphs;
    for (const char *name : {"data/truth-glyph-terminal.svg", "data/truth-glyph-files.svg", "data/truth-glyph-logo.svg"})
    {
        const QString file = QFINDTESTDATA(name);
        QVERIFY2(!file.isEmpty(), name);
        glyphs << QUrl::fromLocalFile(file).toString();
    }
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property var glyphs
            property var settings: ({})
            panelDefinition: Object.assign({rendererTier: "procedural2d", layout: "horizontal", iconSize: 44,
                                            layoutPadding: 10, appearance: "glass"}, settings)
            entryDelegateContext: ({hostKind: "free"})
            orderedEntries: [0, 1, 2].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphs[index]}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/FlatSolidHologramConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    // Only the 3D icons and their hologram: no projector light under them.
    QVariantMap settings{{QStringLiteral("hologramIcons"), true}, {QStringLiteral("hologramBeam"), false},
        {QStringLiteral("scene3DIconSolid"), true}, {QStringLiteral("scene3DIconDepth"), 0.6}};
    QQuickWindow window;
    const QColor background(QStringLiteral("#1b2333"));
    window.setColor(background);
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("glyphs"), glyphs}, {QStringLiteral("settings"), settings}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()) + 160, qCeil(scene->height()) + 160);
    scene->setPosition(QPointF(80, 80));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const std::function<void(QQuickItem *, const QString &, QList<QQuickItem *> &)> collect =
        [&collect](QQuickItem *item, const QString &name, QList<QQuickItem *> &found) {
            if (!item) return;
            if (item->objectName() == name) found << item;
            for (QQuickItem *child : item->childItems()) collect(child, name, found);
        };
    const auto items = [&](const QString &name) {
        QList<QQuickItem *> found;
        collect(scene, name, found);
        return found;
    };
    const auto allShown = [&](const QString &name, bool shown) {
        const QList<QQuickItem *> found = items(name);
        return found.size() == 3 && std::all_of(found.cbegin(), found.cend(), [shown](QQuickItem *item) {
            return item->isVisible() == shown;
        });
    };
    // Each icon's solid in its own view, and its model's material.
    const auto solidMaterial = [&](int index) -> QString {
        const QList<QQuickItem *> layers = items(QStringLiteral("icon-layer-solid"));
        if (index >= layers.size()) return QStringLiteral("(no layer)");
        for (QQuickItem *child : layers.at(index)->childItems())
        {
            QQuickItem *view = qvariant_cast<QQuickItem *>(child->property("item"));
            QObject *model = view ? view->findChild<QObject *>(QStringLiteral("flat-icon-solid")) : nullptr;
            if (!model) continue;
            QQmlListReference materials(model, "materials");
            return materials.isValid() && materials.count() == 1 ? materials.at(0)->objectName() : QStringLiteral("(none)");
        }
        return QStringLiteral("(no view)");
    };
    const auto drawn = [&](const QString &name) {
        for (int k = 0; k < 6; ++k)
        {
            QSignalSpy swapped(&window, &QQuickWindow::frameSwapped);
            window.update();
            if (!swapped.wait(5000)) return QImage();
        }
        QTest::qWait(300);
        const QImage frame = window.grabWindow();
        const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
        if (!evidence.isEmpty()) frame.save(QDir(evidence).filePath(QStringLiteral("flat-solid-hologram-%1.png").arg(name)));
        return frame;
    };

    // The hologram is each icon's solid made of light; its flat picture made
    // light is not drawn.
    QTRY_VERIFY_WITH_TIMEOUT(allShown(QStringLiteral("icon-layer-solid"), true), 10000);
    QVERIFY(allShown(QStringLiteral("icon-hologram"), false));
    for (int index = 0; index < 3; ++index)
        QTRY_COMPARE_WITH_TIMEOUT(solidMaterial(index), QStringLiteral("flat-icon-solid-hologram"), 5000);
    // Its light is added where each icon stands.
    const QImage frame = drawn(QStringLiteral("on"));
    QVERIFY(!frame.isNull());
    const double scale = frame.width() / std::max(1.0, double(window.width()));
    for (QQuickItem *layer : items(QStringLiteral("icon-layer-solid")))
    {
        int lit = 0;
        for (int dy = -6; dy <= 6; ++dy)
            for (int dx = -6; dx <= 6; ++dx)
            {
                const QPointF at = layer->mapToScene(QPointF(layer->width() * (0.5 + dx / 16.0),
                                                             layer->height() * (0.5 + dy / 16.0)));
                const QPoint pixel = (at * scale).toPoint();
                if (!frame.rect().contains(pixel)) continue;
                const QColor c = frame.pixelColor(pixel);
                lit += c.red() + c.green() + c.blue() > background.red() + background.green() + background.blue() + 90;
            }
        QVERIFY2(lit >= 12, qPrintable(QStringLiteral("only %1 lit points on an icon").arg(lit)));
    }
    // Without the hologram the solid is lit as a 3D icon again.
    settings.insert(QStringLiteral("hologramIcons"), false);
    object->setProperty("settings", settings);
    for (int index = 0; index < 3; ++index)
        QTRY_VERIFY_WITH_TIMEOUT(solidMaterial(index) != QStringLiteral("flat-icon-solid-hologram"), 5000);
    // Without 3D icons the hologram is the flat picture made light.
    settings.insert(QStringLiteral("hologramIcons"), true);
    settings.insert(QStringLiteral("scene3DIconSolid"), false);
    object->setProperty("settings", settings);
    QTRY_VERIFY_WITH_TIMEOUT(allShown(QStringLiteral("icon-hologram"), true), 5000);
    QVERIFY(allShown(QStringLiteral("icon-layer-solid"), false));
    drawn(QStringLiteral("flat"));
}

// A 3D panel turned with the mouse wheel keeps its layout: its platform's
// size follows how far its stands rise, and a turn only wobbles that in its
// last digits (the camera's directions in the panel's frame come from a
// single-precision rotation), which once laid the whole scene out again on
// every frame of the turn - projector stands made a fifth of the frames late.
void RendererCapabilityTest::turningPanelKeepsItsLayout()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The 3D scene turns only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QVariantMap theme{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
        {QStringLiteral("id"), QStringLiteral("procedural-look")},
        {QStringLiteral("name"), QStringLiteral("Procedural look")},
        {QStringLiteral("capabilities"), QVariantMap{
            {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
            {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
            {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}},
        {QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}}},
        {QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}}}};
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 210, iconSize: 52,
                               layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: 25, scene3DTransitions: false,
                               pedestalShape: "projector", panelMotionTarget: "panel", motionTarget: "panel"})
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/TurningPanelConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), theme},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
    QVERIFY(scene->property("wheelRotationAvailable").toBool());
    QTest::qWait(500);
    const double angle = scene->property("effectiveLayoutAngle").toDouble();
    QSignalSpy relaid(renderer, SIGNAL(platformScaleChanged()));
    // A wheel spun for a second and a half, a notch every 60 ms: a whole
    // turn, 15 degrees a notch.
    double midway = angle;
    for (int notch = 0; notch < 24; ++notch)
    {
        QVERIFY(QMetaObject::invokeMethod(scene, "stepMotion", Q_ARG(QVariant, 1)));
        QTest::qWait(60);
        if (notch == 8)
            midway = scene->property("effectiveLayoutAngle").toDouble();
    }
    QTest::qWait(200);
    QVERIFY2(std::abs(std::remainder(midway - angle, 360.0)) > 60, "the panel turned");
    QCOMPARE(relaid.count(), 0);
}

void RendererCapabilityTest::standsWearTheirLook()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Stands are drawn in 3D only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline|Cannot open")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            property var stands: ({})
            panelDefinition: Object.assign({rendererTier: "true3d", layout: "circular", layoutRadius: 150,
                               iconSize: 40, layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: 25, scene3DTransitions: false, panelRotationMode: "none",
                               pedestalShape: "disc"}, stands)
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/StandLooksConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()},
        {QStringLiteral("stands"), QVariantMap{{QStringLiteral("pedestalMaterial"), QStringLiteral("neon")},
                                               {QStringLiteral("pedestalGlow"), 0.3}}}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_VERIFY(renderer->property("pedestalDrawn").toBool());
    // One shape for the stand under every icon, and one for its light: the
    // same points are not worked out and kept again for each.
    for (const QString &name : {QStringLiteral("mesh-pedestal-%1"), QStringLiteral("mesh-pedestal-glow-%1")}) {
        const auto shapeOf = [&](int index) {
            QObject *node = renderer->findChild<QObject *>(name.arg(index));
            return node ? objectValue(node->property("geometry")) : nullptr;
        };
        QObject *shape = shapeOf(0);
        QVERIFY2(shape && shape->property("ready").toBool(), qPrintable(name));
        for (int index = 1; index < 6; ++index) QCOMPARE(shapeOf(index), shape);
    }
    const auto material = [&]() { return plainValue(renderer->property("pedestalMaterialData")).toMap(); };
    const auto near = [](const QColor &a, const QColor &b) {
        return std::abs(a.red() - b.red()) <= 3 && std::abs(a.green() - b.green()) <= 3
            && std::abs(a.blue() - b.blue()) <= 3;
    };
    const auto setStands = [&](const QVariantMap &values) {
        object->setProperty("stands", values);
        QTest::qWait(50);
    };
    // Neon in its own cyan, its light kept under a glow.
    QTRY_VERIFY(near(QColor(material().value(QStringLiteral("baseColor")).toString()), QColor(QStringLiteral("#50e6ff"))));
    QVERIFY(material().value(QStringLiteral("emissiveThroughTexture")).toBool());
    QCOMPARE(renderer->property("pedestalGlowAmount").toDouble(), 0.3);
    // Lime takes no light round it, whatever was saved.
    setStands({{QStringLiteral("pedestalMaterial"), QStringLiteral("lime")}, {QStringLiteral("pedestalGlow"), 0.3}});
    QTRY_COMPARE(renderer->property("pedestalGlowAmount").toDouble(), 0.0);
    // Same as a glass panel: the glass picture laid once on the stand, not
    // the panel's own texture laid round the band.
    setStands({{QStringLiteral("pedestalMaterial"), QStringLiteral("panel")}});
    QTRY_VERIFY(renderer->property("pedestalTextureSource").toUrl().toString().endsWith(QStringLiteral("/glass.png")));
    QTRY_VERIFY(objectValue(renderer->property("pedestalTexture")) != nullptr);
    QVERIFY(objectValue(renderer->property("pedestalTexture")) != objectValue(renderer->property("themeTexture")));
}

void RendererCapabilityTest::standsWearThePanelsDecoration()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Stands are drawn in 3D only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline|Cannot open")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // The owner's kind of panel: a free ring wearing Collective Hull in
    // black and gold marble, seen from well above, disc stands under its
    // icons in the panel's look.
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            property string standLook: "panel"
            property string standTexture: "material"
            property bool standHologram: false
            property string panelpaper: "theme"
            property string worn: "collective-hull"
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 150,
                               iconSize: 40, layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: 55, scene3DTransitions: false, panelRotationMode: "none",
                               iconTilesEnabled: false, pedestalShape: "disc", pedestalMaterial: standLook,
                               pedestalTexture: standTexture, hologramPedestals: standHologram,
                               hologramPedestalFlicker: 0,
                               scene3DMaterial: panelpaper, panelDecoration: worn,
                               panelDecorationMaterial: "black-and-gold-marble"})
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/StandDecorationConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 20000);
    // Every stand wears a piece of the panel's own decoration, worked out
    // from it, the viewer's marble included.
    QTRY_VERIFY_WITH_TIMEOUT(renderer->property("standDecorationShown").toBool(), 20000);
    QObject *piece = renderer->findChild<QObject *>(QStringLiteral("mesh-stand-decoration"));
    QVERIFY(piece);
    auto *baker = objectValue(piece->property("baker"));
    QVERIFY(baker);
    QCOMPARE(baker->property("decoration").toString(), QStringLiteral("collective-hull"));
    QCOMPARE(baker->property("choices").toMap().value(QStringLiteral("material")).toString(),
             QStringLiteral("black-and-gold-marble"));
    QVERIFY(baker->property("relief").toBool());
    QObject *surface = renderer->findChild<QObject *>(QStringLiteral("stand-decoration-surface"));
    QVERIFY(surface);
    for (int index = 0; index < 6; ++index) {
        QObject *stand = renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-%1").arg(index));
        QVERIFY(stand);
        QCOMPARE(objectValue(stand->property("reliefMaterial")), surface);
    }
    // Its top cut finely for the relief to stand out of it, within its
    // share of the triangle limit, and the icons floating over that relief;
    // the body's own picture let go meanwhile; no light runs down its sides.
    QCOMPARE(renderer->property("standTopAllowance").toInt(), 8000);
    QVERIFY2(renderer->property("pedestalTriangles").toInt() > 2000,
             qPrintable(QStringLiteral("%1 triangles a stand").arg(renderer->property("pedestalTriangles").toInt())));
    QVERIFY(renderer->property("geometryWithinBudget").toBool());
    QVERIFY(piece->property("rise").toDouble() > 0);
    QTRY_COMPARE(renderer->property("pedestalTextureSource").toUrl().toString(), QString());
    QCOMPARE(surface->property("wallLights").toDouble(), 0.0);
    // Its lights as bright as the panel's at every moment, so they pulse
    // together; the hull's lights pulse.
    QObject *panelPiece = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration-node"));
    QVERIFY(panelPiece);
    const auto panelLevel = [&]() {
        QVariant value;
        QMetaObject::invokeMethod(panelPiece, "level", Q_RETURN_ARG(QVariant, value),
                                  Q_ARG(QVariant, QVariant(QStringLiteral("lights"))));
        return value.toDouble();
    };
    QSet<int> levelsSeen;
    for (int sample = 0; sample < 8; ++sample) {
        QTest::qWait(250);
        const double panel = panelLevel();
        QVERIFY2(std::abs(surface->property("lightsLevel").toDouble() - panel) < 1e-6,
                 qPrintable(QStringLiteral("stand lights %1, panel's %2")
                     .arg(surface->property("lightsLevel").toDouble()).arg(panel)));
        levelsSeen.insert(qRound(panel * 100));
    }
    QVERIFY2(levelsSeen.size() > 1, "the hull's lights pulse");
    // In the picture: the stands carry the hull's green lights, which plain
    // stands do not.
    const QString evidence = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    const auto greenPixels = [&](const QString &name) {
        QTest::qWait(1500);
        const QImage image = window.grabWindow();
        if (!evidence.isEmpty()) image.save(QDir(evidence).filePath(name + QStringLiteral(".png")));
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                count += c.green() > 150 && c.green() > c.red() + 60 && c.green() > c.blue() + 40;
            }
        return count;
    };
    const int decorated = greenPixels(QStringLiteral("stands-same-as-the-panel"));
    object->setProperty("standLook", QStringLiteral("minimal"));
    QTRY_VERIFY(!renderer->property("standDecorationShown").toBool());
    const int plain = greenPixels(QStringLiteral("stands-minimal"));
    qInfo().noquote() << QStringLiteral("Stand decoration: %1 green pixels with stands wearing the hull, %2 with plain stands")
        .arg(decorated).arg(plain);
    QVERIFY2(decorated > plain + 60, qPrintable(QStringLiteral(
        "the stands wear the hull's lights: %1 green pixels, %2 with plain stands").arg(decorated).arg(plain)));
    // A stand whose texture is a look of its own keeps it.
    object->setProperty("standLook", QStringLiteral("panel"));
    object->setProperty("standTexture", QStringLiteral("glass"));
    QTest::qWait(300);
    QVERIFY(!renderer->property("standsWearDecoration").toBool());
    object->setProperty("standTexture", QStringLiteral("material"));
    QTRY_VERIFY_WITH_TIMEOUT(renderer->property("standDecorationShown").toBool(), 20000);
    // A holographic stand wears the same piece, its colours, pattern, relief
    // and lights drawn as light. Its glow is in the decoration's own light.
    object->setProperty("standHologram", true);
    QTRY_VERIFY(renderer->property("standHologramShown").toBool());
    QVERIFY(renderer->property("standDecorationShown").toBool());
    QObject *hologram = renderer->findChild<QObject *>(QStringLiteral("stand-hologram-light"));
    QVERIFY(hologram);
    const QColor light = hologram->property("ownColour").value<QColor>();
    QVERIFY2(std::abs(light.red() - 0x45) <= 3 && std::abs(light.green() - 0xff) <= 3 && std::abs(light.blue() - 0x6a) <= 3,
             qPrintable(light.name()));
    QTRY_COMPARE(objectValue(surface->property("light")), hologram);
    QCOMPARE(surface->property("hologram").toDouble(), 1.0);
    for (int index = 0; index < 6; ++index) {
        QObject *stand = renderer->findChild<QObject *>(QStringLiteral("mesh-pedestal-%1").arg(index));
        QVERIFY(stand);
        QTRY_COMPARE(objectValue(stand->property("reliefMaterial")), surface);
    }
    // The body's own picture is let go while the piece is worn as light too.
    QTRY_COMPARE(renderer->property("pedestalTextureSource").toUrl().toString(), QString());
    // (The picture, kept as evidence: the hull's pattern made light.)
    greenPixels(QStringLiteral("stands-same-as-the-panel-hologram"));

    // The panelpaper under the decoration is not seen, so it rests.
    object->setProperty("standHologram", false);
    const auto wearPanelpaper = [&](const QString &look) {
        object->setProperty("panelpaper", look);
        QTRY_COMPARE(renderer->property("textureMaterial").toString(), look);
        QTRY_VERIFY(renderer->property("materialTextureReady").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 20000);
        QTRY_VERIFY(renderer->property("motionAllowed").toBool());
    };
    wearPanelpaper(QStringLiteral("plasma"));
    QVERIFY(renderer->property("lookAnimated").toBool());
    QVERIFY(!renderer->property("materialAnimationActive").toBool());
    const double flow = renderer->property("flowOffset").toDouble();
    const double pulse = renderer->property("materialPulse").toDouble();
    QTest::qWait(500);
    QCOMPARE(renderer->property("flowOffset").toDouble(), flow);
    QCOMPARE(renderer->property("materialPulse").toDouble(), pulse);
    // Stands in a glowing look of their own go on breathing over it.
    object->setProperty("standLook", QStringLiteral("neon"));
    QTRY_VERIFY(renderer->property("materialPulse").toDouble() != pulse);
    QCOMPARE(renderer->property("flowOffset").toDouble(), flow);
    // Lightning strikes on stands wearing it, not in a hidden panelpaper.
    wearPanelpaper(QStringLiteral("lightning"));
    QTRY_VERIFY(!renderer->property("lightningActive").toBool());
    object->setProperty("standLook", QStringLiteral("lightning"));
    QTRY_VERIFY(renderer->property("lightningActive").toBool());
    // Hidden water mirrors no icons.
    object->setProperty("standLook", QStringLiteral("panel"));
    wearPanelpaper(QStringLiteral("river"));
    QVERIFY(!renderer->property("waterReflections").toBool());
    // A decoration that has no light to pulse rests as well.
    QTRY_VERIFY(panelPiece->property("playing").toBool());
    object->setProperty("worn", QStringLiteral("castle-battlement"));
    QTRY_COMPARE_WITH_TIMEOUT(panelPiece->property("madeDecoration").toString(),
                              QStringLiteral("castle-battlement"), 20000);
    QVERIFY(panelPiece->property("ready").toBool());
    QTRY_VERIFY(!panelPiece->property("playing").toBool());
    // So does one lit on its stands alone while they wear another look.
    object->setProperty("worn", QStringLiteral("grey-gold-frame"));
    QTRY_COMPARE_WITH_TIMEOUT(panelPiece->property("madeDecoration").toString(),
                              QStringLiteral("grey-gold-frame"), 20000);
    QTRY_VERIFY(panelPiece->property("playing").toBool());
    object->setProperty("standLook", QStringLiteral("metallic"));
    QTRY_VERIFY(!panelPiece->property("playing").toBool());
    object->setProperty("standLook", QStringLiteral("panel"));
    QTRY_VERIFY(panelPiece->property("playing").toBool());
    // Taken off, the panelpaper moves again.
    object->setProperty("worn", QString());
    QTRY_VERIFY(!renderer->property("decorationShown").toBool());
    QTRY_VERIFY(renderer->property("materialAnimationActive").toBool());
    QTRY_VERIFY(renderer->property("flowOffset").toDouble() != flow);
    QTRY_VERIFY(renderer->property("waterReflections").toBool());
}

void RendererCapabilityTest::hologramLightGlowFollowsItsSetting()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The light glows only in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(
        QStringLiteral("Failed to compile|Failed to parse shader|Failed to build graphics pipeline")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // Holographic icons and their light, everything else still, so only
    // the light's own setting changes what is drawn.
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            property real lightGlow: 1
            property real lightGlowReach: 0
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 150, iconSize: 40,
                               layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: 25, scene3DTransitions: false, panelRotationMode: "none",
                               hologramIcons: true, hologramBeam: true, hologramIconGlow: 0,
                               hologramIconFlicker: 0, hologramIconFloat: false, hologramIconTurning: "still",
                               hologramBeamMotion: "still", hologramBeamGlow: lightGlow,
                               hologramBeamGlowReach: lightGlowReach})
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/LightGlowConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QObject *light = renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-light-0"));
    QVERIFY(light);
    QTRY_VERIFY(light->property("visible").toBool());
    // Pixels near white: the light and its lens where they glow most.
    const auto burning = [&]() {
        QTest::qWait(1200);
        const QImage image = window.grabWindow();
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
            {
                const QColor c = image.pixelColor(x, y);
                count += std::min({c.red(), c.green(), c.blue()}) >= 235;
            }
        return count;
    };
    const int full = burning();
    QVERIFY2(full > 40, qPrintable(QStringLiteral("the light glows: %1 pixels near white").arg(full)));
    QCOMPARE(renderer->property("bloomReach").toDouble(), 0.0);
    object->setProperty("lightGlow", 0.0);
    const int none = burning();
    qInfo().noquote() << QStringLiteral("Light glow: %1 pixels near white at full glow, %2 at none")
        .arg(full).arg(none);
    QVERIFY2(none < full / 2, qPrintable(QStringLiteral(
        "no light glow keeps fewer pixels near white: %1 at full glow, %2 at none").arg(full).arg(none)));
    // The reach widens the view's glow only while the light glows.
    QObject *lens = renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-opening-on-panel-0"));
    QVERIFY(lens);
    const double lensRoom = lens->property("scale").value<QVector3D>().x();
    object->setProperty("lightGlowReach", 1.0);
    QTRY_COMPARE(renderer->property("bloomReach").toDouble(), 0.0);
    object->setProperty("lightGlow", 1.0);
    QTRY_COMPARE(renderer->property("bloomReach").toDouble(), 1.0);
    // The lens's square gives the light round it the room it reaches into,
    // so the square's edge never cuts it off.
    QTRY_VERIFY(std::abs(lens->property("scale").value<QVector3D>().x() - 2 * lensRoom) < 0.01 * lensRoom);
}

void RendererCapabilityTest::freePanelIconsKeepThePointerAsTheyMove()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The icons' 3D motion and pointer tests run in the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const QVariantMap turn = builtinAnimationProfile(QStringLiteral("slow-y-turn"));
    const QVariantMap hop = builtinAnimationProfile(QStringLiteral("bounce"));
    const QVariantMap glow = builtinAnimationProfile(QStringLiteral("glow"));
    QVERIFY(!turn.isEmpty() && !hop.isEmpty() && !glow.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // The owner's kind of panel: a free ring tilted well back, its icons
    // without tiles, standing on the ring.
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 210, iconSize: 52,
                               layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: 50, scene3DTransitions: false, iconTilesEnabled: false,
                               panelRotationMode: "none"})
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
            orderedEntries: [0, 1, 2, 3, 4, 5].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/MovingIconsConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 6);
    QTest::qWait(300);
    const QVariantMap rest = plainValue(renderer->property("projectedEntryGeometry")).toList().value(0).toMap();
    const QPointF middle(rest.value(QStringLiteral("centerX")).toDouble(), rest.value(QStringLiteral("centerY")).toDouble());
    const double width = rest.value(QStringLiteral("width")).toDouble();
    QVERIFY(width > 10);
    const auto pointerFinds = [&](const QPointF &point) {
        QVariant found;
        QMetaObject::invokeMethod(renderer, "entryPointVisible", Q_RETURN_ARG(QVariant, found),
            Q_ARG(QVariant, QVariant(0)), Q_ARG(QVariant, QVariant::fromValue(point)));
        return found.toBool();
    };
    const auto restIsStill = [&]() {
        const QVariantMap now = plainValue(renderer->property("projectedEntryGeometry")).toList().value(0).toMap();
        return std::abs(now.value(QStringLiteral("centerX")).toDouble() - middle.x()) < 0.5
            && std::abs(now.value(QStringLiteral("centerY")).toDouble() - middle.y()) < 0.5;
    };
    QVERIFY(pointerFinds(middle));
    QVERIFY(pointerFinds(middle + QPointF(0.3 * width, 0)));

    // Turned edge-on by Slow y turn, the icon is still under the pointer at
    // its resting square, and that square does not move.
    scene->setProperty("animationProfiles", QVariantMap{{QStringLiteral("animationProfile"), turn},
        {QStringLiteral("animationTrigger"), QStringLiteral("idle")}});
    QObject *picture = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-0"));
    QVERIFY(picture);
    const auto edgeOn = [&]() {
        const double angle = std::fmod(std::abs(picture->property("eulerRotation").value<QVector3D>().y()), 180.0);
        return angle > 80 && angle < 100;
    };
    QTRY_VERIFY_WITH_TIMEOUT(edgeOn(), 6000);
    QVERIFY2(pointerFinds(middle + QPointF(0.3 * width, 0)), "an edge-on icon keeps its pointer");
    QVERIFY(pointerFinds(middle));
    QVERIFY(restIsStill());

    // A hop goes up the screen, as on a flat panel, not back into the ring;
    // the resting square stays where it was.
    scene->setProperty("animationProfiles", QVariantMap{{QStringLiteral("animationProfile"), hop},
        {QStringLiteral("animationTrigger"), QStringLiteral("idle")}});
    QObject *icon = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-0"));
    QObject *iconRest = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-rest-0"));
    QVERIFY(icon && iconRest);
    const auto place = [](QObject *node) { return node->property("scenePosition").value<QVector3D>(); };
    const auto projected = [&](const QVector3D &point) {
        QVariant value;
        QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
            Q_ARG(QVariant, QVariant::fromValue(point)));
        return plainValue(value).value<QVector3D>();
    };
    QTRY_VERIFY_WITH_TIMEOUT((place(icon) - place(iconRest)).length() > 4, 4000);
    const QVector3D movedPlace = place(icon);
    const QVector3D restPlace = place(iconRest);
    const QVector3D moved = projected(movedPlace);
    const QVector3D still = projected(restPlace);
    const double travel = (movedPlace - restPlace).length();
    QVERIFY2(moved.y() < still.y() - 1, "the hop goes up the screen");
    QVERIFY2(std::abs(moved.z() - still.z()) < 0.1 * travel, qPrintable(QStringLiteral(
        "the hop stays across the screen, not into it: depth %1 -> %2 over %3")
        .arg(still.z()).arg(moved.z()).arg(travel)));
    QVERIFY(restIsStill());
    QVERIFY(pointerFinds(middle));

    // The Glow animation, started by the pointer, lights the icon's own glow;
    // the view's glow pass is ready before the pointer comes and stays after.
    scene->setProperty("animationProfiles", QVariantMap{{QStringLiteral("animationProfile"), glow},
        {QStringLiteral("animationTrigger"), QStringLiteral("hover")}});
    QTRY_VERIFY(renderer->property("bloomWanted").toBool());
    QObject *entryNode = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-0"));
    QVERIFY(entryNode);
    QCOMPARE(entryNode->property("iconGlowShown").toDouble(), 0.0);
    // Nothing glows yet: the halo reaches no further than with no glow at
    // all, while the view already has the room the icons' glow will need.
    // The room is measured as its first frame with the glow is done.
    QTRY_VERIFY(renderer->property("overflowX").toDouble() >= renderer->property("overflowPadding").toDouble());
    QTest::qWait(300);
    QCOMPARE(renderer->property("motionGlowCount").toInt(), 0);
    QCOMPARE(renderer->property("bloomLevels").toInt(), 3);
    const double roomX = renderer->property("overflowX").toDouble();
    const double roomY = renderer->property("overflowY").toDouble();
    // The view is measured again while the icon glows, so the room it
    // keeps is checked against a hovered measurement.
    const int hoverRevision = renderer->property("overflowRevision").toInt();
    scene->setProperty("runtimeState", QVariantMap{{QStringLiteral("hovered"), true},
        {QStringLiteral("hoveredEntry"), 0}});
    QTRY_VERIFY(entryNode->property("iconGlowShown").toDouble() > 0.2);
    QCOMPARE(renderer->property("motionGlowCount").toInt(), 1);
    QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 3 + qRound(4 * 0.75));
    QTRY_VERIFY(renderer->property("overflowRevision").toInt() != hoverRevision);
    QCOMPARE(renderer->property("overflowX").toDouble(), roomX);
    QCOMPARE(renderer->property("overflowY").toDouble(), roomY);
    QObject *solidGlow = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-glow-0"));
    QObject *pictureGlow = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-glow-0"));
    QVERIFY(solidGlow || pictureGlow);
    QTRY_VERIFY((solidGlow && solidGlow->property("visible").toBool())
        || (pictureGlow && pictureGlow->property("visible").toBool()));
    QVERIFY(renderer->property("bloomWanted").toBool());
    const int leaveRevision = renderer->property("overflowRevision").toInt();
    scene->setProperty("runtimeState", QVariantMap{{QStringLiteral("hovered"), false},
        {QStringLiteral("hoveredEntry"), -1}});
    QTRY_COMPARE(entryNode->property("iconGlowShown").toDouble(), 0.0);
    QVERIFY(renderer->property("bloomWanted").toBool());
    QTRY_COMPARE(renderer->property("motionGlowCount").toInt(), 0);
    QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 3);
    QTRY_VERIFY(renderer->property("overflowRevision").toInt() != leaveRevision);
    QCOMPARE(renderer->property("overflowX").toDouble(), roomX);
    QCOMPARE(renderer->property("overflowY").toDouble(), roomY);
}

void RendererCapabilityTest::edgePanelIconsKeepThePointerAsTheyMove_data()
{
    QTest::addColumn<QString>("part");
    QTest::addColumn<QString>("edge");
    QTest::addColumn<double>("tilt");
    QTest::addColumn<bool>("bar");
    QTest::addColumn<QString>("stands");
    QTest::addColumn<bool>("holograms");
    QTest::addColumn<QString>("quality");
    QTest::addColumn<int>("length");
    const auto row = [](const QString &name, const QString &part, const QString &edge, double tilt,
                        bool bar = false, const QString &stands = QStringLiteral("none"), bool holograms = false,
                        const QString &quality = QStringLiteral("high"), int length = 360) {
        QTest::newRow(qPrintable(name)) << part << edge << tilt << bar << stands << holograms << quality << length;
    };
    for (const QString &part : {QStringLiteral("turn"), QStringLiteral("hop")})
    {
        row(part + QStringLiteral("-bottom-25"), part, QStringLiteral("bottom"), 25);
        row(part + QStringLiteral("-top-40"), part, QStringLiteral("top"), 40);
        row(part + QStringLiteral("-left-25"), part, QStringLiteral("left"), 25);
        row(part + QStringLiteral("-right-40"), part, QStringLiteral("right"), 40);
        row(part + QStringLiteral("-bottom-minus-40"), part, QStringLiteral("bottom"), -40);
        row(part + QStringLiteral("-bar-bottom-25"), part, QStringLiteral("bottom"), 25, true);
        // On a bottom panel an icon on a stand fills the panel's own box: its
        // hop is measured from its cell, as on a flat panel, so it has room.
        row(part + QStringLiteral("-disc-bottom-25"), part, QStringLiteral("bottom"), 25, false, QStringLiteral("disc"));
        row(part + QStringLiteral("-disc-top-40"), part, QStringLiteral("top"), 40, false, QStringLiteral("disc"));
    }
    row(QStringLiteral("glow-bottom-25"), QStringLiteral("glow"), QStringLiteral("bottom"), 25);
    row(QStringLiteral("glow-right-40"), QStringLiteral("glow"), QStringLiteral("right"), 40);
    row(QStringLiteral("glow-bar-bottom-25"), QStringLiteral("glow"), QStringLiteral("bottom"), 25, true);
    row(QStringLiteral("glow-long-low"), QStringLiteral("glow"), QStringLiteral("bottom"), 25, false,
        QStringLiteral("none"), false, QStringLiteral("low"), 1000);
    row(QStringLiteral("hologram-bottom-25"), QStringLiteral("hologram"), QStringLiteral("bottom"), 25, false,
        QStringLiteral("none"), true);
    row(QStringLiteral("hologram-top-40"), QStringLiteral("hologram"), QStringLiteral("top"), 40, false,
        QStringLiteral("none"), true);
    row(QStringLiteral("hologram-left-25"), QStringLiteral("hologram"), QStringLiteral("left"), 25, false,
        QStringLiteral("none"), true);
    row(QStringLiteral("hologram-right-40"), QStringLiteral("hologram"), QStringLiteral("right"), 40, false,
        QStringLiteral("none"), true);
    row(QStringLiteral("rest-disc-bottom-25"), QStringLiteral("rest"), QStringLiteral("bottom"), 25, false,
        QStringLiteral("disc"));
    row(QStringLiteral("rest-disc-top-40"), QStringLiteral("rest"), QStringLiteral("top"), 40, false,
        QStringLiteral("disc"));
    row(QStringLiteral("rest-disc-left-25"), QStringLiteral("rest"), QStringLiteral("left"), 25, false,
        QStringLiteral("disc"));
    row(QStringLiteral("rest-disc-right-40"), QStringLiteral("rest"), QStringLiteral("right"), 40, false,
        QStringLiteral("disc"));
    row(QStringLiteral("rest-disc-hologram-top-40"), QStringLiteral("rest"), QStringLiteral("top"), 40, false,
        QStringLiteral("disc"), true);
}

void RendererCapabilityTest::edgePanelIconsKeepThePointerAsTheyMove()
{
    QFETCH(QString, part);
    QFETCH(QString, edge);
    QFETCH(double, tilt);
    QFETCH(bool, bar);
    QFETCH(QString, stands);
    QFETCH(bool, holograms);
    QFETCH(QString, quality);
    QFETCH(int, length);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A 3D edge panel is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    // The definition as the dock builds it (SceneDefinition.build): the row
    // is laid out along the bottom or the left, and screenEdge is the edge
    // the panel really stands on.
    QVariantMap definition{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
        {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
        {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
        {QStringLiteral("screenEdge"), edge},
        {QStringLiteral("iconSize"), 40}, {QStringLiteral("layoutPadding"), 10},
        {QStringLiteral("appearance"), QStringLiteral("glass")},
        {QStringLiteral("scene3DQuality"), quality}, {QStringLiteral("scene3DTransitions"), false},
        {QStringLiteral("scene3DCameraPitch"), tilt}, {QStringLiteral("iconTilesEnabled"), false},
        {QStringLiteral("pedestalShape"), stands}};
    if (holograms)
    {
        definition.insert(QStringLiteral("hologramIcons"), true);
        definition.insert(QStringLiteral("hologramIconTurning"),
                          part == QStringLiteral("hologram") ? QStringLiteral("turn") : QStringLiteral("still"));
        definition.insert(QStringLiteral("hologramIconFloat"), false);
    }
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            required property int count
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: Array.from({length: count}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeMovingIconsConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    // A bar gives its scene the band's thickness and no panel thickness, as
    // the dock does inside a bar. An edge view is as long as its icons, so a
    // long panel holds enough of them to fill it.
    const int count = length >= 1000 ? 20 : 4;
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition},
        {QStringLiteral("panelThickness"), bar ? 0 : 64},
        {QStringLiteral("surfaceSpanThickness"), bar ? 64 : 0},
        {QStringLiteral("count"), count},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setSize(standing ? QSizeF(96, length) : QSizeF(length, 96));
    scene->setPosition(QPointF(120, 120));
    window.resize(qCeil(scene->width()) + 240, qCeil(scene->height()) + 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QVERIFY(renderer->property("edgePanel").toBool());
    QCOMPARE(renderer->property("screenEdge").toString(), edge);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), count);

    // The second icon, once its square holds still.
    QPointF middle;
    double width = 0;
    const auto entryRect = [&]() {
        return plainValue(renderer->property("projectedEntryGeometry")).toList().value(1).toMap();
    };
    const auto settle = [&]() {
        QVariantMap before = entryRect();
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 4000)
        {
            QTest::qWait(200);
            const QVariantMap now = entryRect();
            if (!now.isEmpty() && now == before)
            {
                middle = QPointF(now.value(QStringLiteral("centerX")).toDouble(),
                                 now.value(QStringLiteral("centerY")).toDouble());
                width = now.value(QStringLiteral("width")).toDouble();
                return width > 10;
            }
            before = now;
        }
        return false;
    };
    QVERIFY(settle());
    const auto pointerFinds = [&](const QPointF &point) {
        QVariant found;
        QMetaObject::invokeMethod(renderer, "entryPointVisible", Q_RETURN_ARG(QVariant, found),
            Q_ARG(QVariant, QVariant(1)), Q_ARG(QVariant, QVariant::fromValue(point)));
        return found.toBool();
    };
    const auto restIsStill = [&]() {
        const QVariantMap now = entryRect();
        return std::abs(now.value(QStringLiteral("centerX")).toDouble() - middle.x()) < 0.5
            && std::abs(now.value(QStringLiteral("centerY")).toDouble() - middle.y()) < 0.5;
    };
    const auto place = [](QObject *node) { return node->property("scenePosition").value<QVector3D>(); };
    const auto projected = [&](const QVector3D &point) {
        QVariant value;
        QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
            Q_ARG(QVariant, QVariant::fromValue(point)));
        return plainValue(value).value<QVector3D>();
    };
    const auto edgeOn = [](QObject *node) {
        const double angle = std::fmod(std::abs(node->property("eulerRotation").value<QVector3D>().y()), 180.0);
        return angle > 80 && angle < 100;
    };
    // Toward the camera's middle line, where an icon turned edge-on about its
    // upright axis is drawn narrowest; and the way the flat panel's hop goes:
    // away from the panel's real screen edge, into the screen.
    const QPointF toAxis(middle.x() < renderer->property("width").toDouble() / 2 ? 1 : -1, 0);
    const QPointF flatOut = edge == QStringLiteral("top") ? QPointF(0, 1)
        : edge == QStringLiteral("left") ? QPointF(1, 0)
        : edge == QStringLiteral("right") ? QPointF(-1, 0) : QPointF(0, -1);
    const auto along = [](const QPointF &direction, const QPointF &step) {
        return direction.x() * step.x() + direction.y() * step.y();
    };
    QVERIFY(pointerFinds(middle));
    QObject *entryNode = renderer->findChild<QObject *>(QStringLiteral("mesh-entry-1"));
    QVERIFY(entryNode);

    if (part == QStringLiteral("turn"))
    {
        scene->setProperty("animationProfiles", QVariantMap{
            {QStringLiteral("animationProfile"), builtinAnimationProfile(QStringLiteral("slow-y-turn"))},
            {QStringLiteral("animationTrigger"), QStringLiteral("idle")}});
        QObject *picture = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-1"));
        QVERIFY(picture);
        QTRY_VERIFY_WITH_TIMEOUT(edgeOn(picture), 6000);
        QVERIFY2(pointerFinds(middle + toAxis * 0.3 * width), "an edge-on icon keeps its pointer");
        QVERIFY(pointerFinds(middle));
        QVERIFY(restIsStill());
    }
    else if (part == QStringLiteral("hop"))
    {
        QObject *icon = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-1"));
        QVERIFY(icon);
        // Against the icon's own resting place: on an edge panel the icon
        // lies inside the move along the line of sight, its input anchor
        // outside it.
        const QVector3D restPlace = place(icon);
        const QVector3D still = projected(restPlace);
        scene->setProperty("animationProfiles", QVariantMap{
            {QStringLiteral("animationProfile"), builtinAnimationProfile(QStringLiteral("jump"))},
            {QStringLiteral("animationTrigger"), QStringLiteral("idle")}});
        QVector3D movedPlace, moved;
        QPointF motion;
        const auto hopSeen = [&]() {
            movedPlace = place(icon);
            moved = projected(movedPlace);
            const QVariantMap offsets = plainValue(entryNode->property("iconMotion")).toMap();
            motion = QPointF(offsets.value(QStringLiteral("x")).toDouble(), offsets.value(QStringLiteral("y")).toDouble());
            return std::hypot(moved.x() - still.x(), moved.y() - still.y()) > 0.15 * width;
        };
        QElapsedTimer hopTimer;
        hopTimer.start();
        double farthest = 0;
        QPointF farthestMotion;
        while (hopTimer.elapsed() < 4000 && !hopSeen())
        {
            const double now = std::hypot(moved.x() - still.x(), moved.y() - still.y());
            if (now > farthest) { farthest = now; farthestMotion = motion; }
            QTest::qWait(20);
        }
        QVERIFY2(hopSeen(), qPrintable(QStringLiteral("the hop reached only %1 px (icon %2 px), motion (%3, %4), "
            "allowance %5").arg(farthest).arg(width).arg(farthestMotion.x()).arg(farthestMotion.y())
            .arg(QString::fromUtf8(QJsonDocument::fromVariant(plainValue(entryNode->property("iconMotion"))).toJson(QJsonDocument::Compact)))));
        // Not held back by its room anywhere on its way up and down.
        QElapsedTimer hopWatch;
        hopWatch.start();
        bool held = false;
        while (hopWatch.elapsed() < 300)
        {
            held = held || plainValue(entryNode->property("iconMotion")).toMap()
                               .value(QStringLiteral("clamped")).toBool();
            QTest::qWait(10);
        }
        QVERIFY2(!held, "the hop is not held back by its room");
        const QPointF step(moved.x() - still.x(), moved.y() - still.y());
        const double cosine = along(motion, step) / std::max(1e-6, std::hypot(step.x(), step.y())
            * std::hypot(motion.x(), motion.y()));
        QVERIFY2(cosine > 0.95, qPrintable(QStringLiteral("the hop goes the way the flat panel's goes: "
            "drawn (%1, %2), motion (%3, %4)").arg(step.x()).arg(step.y()).arg(motion.x()).arg(motion.y())));
        QVERIFY(along(flatOut, step) > 0);
        QVERIFY2(std::abs(moved.z() - still.z()) < 0.1 * (movedPlace - restPlace).length(),
                 qPrintable(QStringLiteral("the hop stays across the screen, not into it: depth %1 -> %2 over %3")
                     .arg(still.z()).arg(moved.z()).arg((movedPlace - restPlace).length())));
        QVERIFY(restIsStill());
        QVERIFY2(pointerFinds(middle - flatOut * 0.4 * width), "the part a hop uncovers keeps the pointer");
    }
    else if (part == QStringLiteral("glow"))
    {
        const double scale0 = renderer->property("boundedScale").toDouble();
        scene->setProperty("animationProfiles", QVariantMap{
            {QStringLiteral("animationProfile"), builtinAnimationProfile(QStringLiteral("glow"))},
            {QStringLiteral("animationTrigger"), QStringLiteral("hover")}});
        QTRY_VERIFY(renderer->property("bloomWanted").toBool());
        QCOMPARE(entryNode->property("iconGlowShown").toDouble(), 0.0);
        // The view keeps room for the light once it has been measured with it.
        QTRY_VERIFY(renderer->property("overflowX").toDouble() > 0 || renderer->property("overflowY").toDouble() > 0);
        QTest::qWait(300);
        QCOMPARE(renderer->property("motionGlowCount").toInt(), 0);
        QCOMPARE(renderer->property("bloomLevels").toInt(), 3);
        const double roomX = renderer->property("overflowX").toDouble();
        const double roomY = renderer->property("overflowY").toDouble();
        // Choosing Glow never lowers the panel's resolution.
        QCOMPARE(renderer->property("boundedScale").toDouble(), scale0);
        if (quality == QStringLiteral("low"))
        {
            qInfo().noquote() << QStringLiteral("Edge glow room: overflow %1 x %2, along %3, texture %4 at %5, "
                "glow room %6 (besides motion %7), view %8 x %9")
                .arg(roomX).arg(roomY).arg(renderer->property("edgeAlong").toDouble())
                .arg(renderer->property("textureLimit").toInt()).arg(renderer->property("resolutionScale").toDouble())
                .arg(renderer->property("glowRoom").toDouble()).arg(renderer->property("glowRoomBesidesMotion").toDouble())
                .arg(renderer->property("viewWidth").toDouble()).arg(renderer->property("viewHeight").toDouble());
            QCOMPARE(renderer->property("boundedScale").toDouble(), renderer->property("resolutionScale").toDouble());
            QVERIFY2(roomX > 0 && roomX < roomY, qPrintable(QStringLiteral(
                "a long panel keeps less room along than across: %1 and %2").arg(roomX).arg(roomY)));
        }
        // The view is measured again while the icon glows, so the room it
        // keeps is checked against a hovered measurement.
        const int hoverRevision = renderer->property("overflowRevision").toInt();
        scene->setProperty("runtimeState", QVariantMap{{QStringLiteral("hovered"), true},
            {QStringLiteral("hoveredEntry"), 1}});
        QTRY_VERIFY(entryNode->property("iconGlowShown").toDouble() > 0.2);
        QCOMPARE(renderer->property("motionGlowCount").toInt(), 1);
        QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 3 + qRound(4 * 0.75));
        QTRY_VERIFY(renderer->property("overflowRevision").toInt() != hoverRevision);
        QCOMPARE(renderer->property("overflowX").toDouble(), roomX);
        QCOMPARE(renderer->property("overflowY").toDouble(), roomY);
        QCOMPARE(renderer->property("boundedScale").toDouble(), scale0);
        QObject *solidGlow = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-glow-1"));
        QObject *pictureGlow = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-glow-1"));
        QVERIFY(solidGlow || pictureGlow);
        QTRY_VERIFY((solidGlow && solidGlow->property("visible").toBool())
            || (pictureGlow && pictureGlow->property("visible").toBool()));
        QVERIFY(renderer->property("bloomWanted").toBool());
        const int leaveRevision = renderer->property("overflowRevision").toInt();
        scene->setProperty("runtimeState", QVariantMap{{QStringLiteral("hovered"), false},
            {QStringLiteral("hoveredEntry"), -1}});
        QTRY_COMPARE(entryNode->property("iconGlowShown").toDouble(), 0.0);
        QVERIFY(renderer->property("bloomWanted").toBool());
        QTRY_COMPARE(renderer->property("motionGlowCount").toInt(), 0);
        QTRY_COMPARE(renderer->property("bloomLevels").toInt(), 3);
        QTRY_VERIFY(renderer->property("overflowRevision").toInt() != leaveRevision);
        QCOMPARE(renderer->property("overflowX").toDouble(), roomX);
        QCOMPARE(renderer->property("overflowY").toDouble(), roomY);
    }
    else if (part == QStringLiteral("hologram"))
    {
        QObject *body = renderer->findChild<QObject *>(QStringLiteral("mesh-icon-body-1"));
        QVERIFY(body);
        QTRY_VERIFY_WITH_TIMEOUT(edgeOn(body), 10000);
        QVERIFY2(pointerFinds(middle + toAxis * 0.4 * width), "a hologram turned edge-on keeps its pointer");
        QVERIFY(pointerFinds(middle));
        QVERIFY(restIsStill());
    }
    else
    {
        // At rest the icon is drawn on its resting square at its full width,
        // and the pointer finds it where it is drawn.
        QObject *picture = renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-1"));
        QVERIFY(picture);
        const QVector3D centre = projected(place(picture));
        QVector3D leftScene, rightScene;
        QVERIFY(QMetaObject::invokeMethod(picture, "mapPositionToScene", Q_RETURN_ARG(QVector3D, leftScene),
                                          Q_ARG(QVector3D, QVector3D(-50, 0, 0))));
        QVERIFY(QMetaObject::invokeMethod(picture, "mapPositionToScene", Q_RETURN_ARG(QVector3D, rightScene),
                                          Q_ARG(QVector3D, QVector3D(50, 0, 0))));
        const QVector3D a = projected(leftScene), b = projected(rightScene);
        QVERIFY2(std::hypot(centre.x() - middle.x(), centre.y() - middle.y()) <= 1, qPrintable(QStringLiteral(
            "the icon is drawn on its resting square: (%1, %2) against (%3, %4)")
            .arg(centre.x()).arg(centre.y()).arg(middle.x()).arg(middle.y())));
        QVERIFY2(std::abs(std::abs(b.x() - a.x()) - width) <= 1, qPrintable(QStringLiteral(
            "the icon is drawn %1 px wide on a %2 px square").arg(std::abs(b.x() - a.x())).arg(width)));
        QVERIFY(pointerFinds(QPointF(centre.x(), centre.y())));
    }
}

void RendererCapabilityTest::edgeHologramsFloatAwayFromTheEdge_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"top", "bottom", "left", "right"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

void RendererCapabilityTest::edgeHologramsFloatAwayFromTheEdge()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // An edge panel is drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QVariantMap theme{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2}, {QStringLiteral("valid"), true},
        {QStringLiteral("id"), QStringLiteral("procedural-look")},
        {QStringLiteral("name"), QStringLiteral("Procedural look")},
        {QStringLiteral("capabilities"), QVariantMap{
            {QStringLiteral("rendererTiers"), QVariantList{QStringLiteral("true3d"), QStringLiteral("procedural2d")}},
            {QStringLiteral("preferredRendererTier"), QStringLiteral("procedural2d")},
            {QStringLiteral("fallbackRendererTiers"), QVariantList{QStringLiteral("procedural2d")}}}},
        {QStringLiteral("scene3D"), QVariantMap{
            {QStringLiteral("generic"), true}, {QStringLiteral("generated"), QVariantMap{}},
            {QStringLiteral("fieldOfView"), 40}, {QStringLiteral("cameraPitch"), 25},
            {QStringLiteral("cameraYaw"), 0}, {QStringLiteral("defaultQuality"), QStringLiteral("high")},
            {QStringLiteral("transitions"), false}, {QStringLiteral("parts"), QVariantList{}}}},
        {QStringLiteral("scene3DResources"), QVariantMap{
            {QStringLiteral("material"), QVariantMap{
                {QStringLiteral("format"), QStringLiteral("org.archdock.material")},
                {QStringLiteral("version"), 1}, {QStringLiteral("baseColor"), QStringLiteral("#406080")},
                {QStringLiteral("emissiveColor"), QStringLiteral("#000000")},
                {QStringLiteral("emissiveStrength"), 0.0}, {QStringLiteral("metalness"), 0.3},
                {QStringLiteral("roughness"), 0.45}}},
            {QStringLiteral("parts"), QVariantList{}}, {QStringLiteral("indexBudget"), 262144}}}};
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    const auto definition = [&edge, standing](double tilt) {
        return QVariantMap{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
            {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
            {QStringLiteral("edge"), edge}, {QStringLiteral("screenEdge"), edge},
            {QStringLiteral("iconSize"), 40}, {QStringLiteral("layoutPadding"), 10},
            {QStringLiteral("appearance"), QStringLiteral("glass")},
            {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
            {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("scene3DCameraPitch"), tilt},
            {QStringLiteral("hologramIcons"), true}, {QStringLiteral("hologramIconTurning"), QStringLiteral("still")},
            {QStringLiteral("hologramIconFloat"), false}};
    };
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            entryDelegateContext: ({hostKind: "native"})
            panelThickness: 64
            orderedEntries: [0, 1, 2, 3].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeHologramConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), theme}, {QStringLiteral("panelDefinition"), definition(25)},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setSize(standing ? QSizeF(96, 360) : QSizeF(360, 96));
    // Room round the panel for what it shows past it.
    scene->setPosition(QPointF(120, 120));
    window.resize(qCeil(scene->width()) + 240, qCeil(scene->height()) + 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QCOMPARE(renderer->property("screenEdge").toString(), edge);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), 4);
    QObject *viewport = objectValue(renderer->property("viewport"));
    QVERIFY(viewport);
    // Away from the screen's edge, on the screen (y down).
    const QPointF away = edge == QStringLiteral("top") ? QPointF(0, 1)
        : edge == QStringLiteral("bottom") ? QPointF(0, -1)
        : edge == QStringLiteral("left") ? QPointF(1, 0) : QPointF(-1, 0);
    const auto along = [&away](const QPointF &step) { return step.x() * away.x() + step.y() * away.y(); };
    // Each icon's lens, its resting square and its light's far end as drawn,
    // in the panel's own coordinates.
    struct Seen { QPointF lens; QRectF icon; QPointF lightEnd; };
    const auto measure = [&](QList<Seen> *seen) {
        seen->clear();
        const QVariantList rects = plainValue(renderer->property("projectedEntryGeometry")).toList();
        for (int index = 0; index < rects.size(); ++index)
        {
            auto *lens = renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-opening-on-panel-%1").arg(index));
            auto *light = renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-light-%1").arg(index));
            if (!lens || !lens->property("visible").toBool() || !light || !light->property("visible").toBool())
                return false;
            QVector3D lensPoint, endScene, endPoint;
            if (!projectScenePoint(viewport, lens->property("scenePosition").value<QVector3D>(), lensPoint)
                    || !QMetaObject::invokeMethod(light, "mapPositionToScene", Q_RETURN_ARG(QVector3D, endScene),
                                                  Q_ARG(QVector3D, QVector3D(0, 50, 0)))
                    || !projectScenePoint(viewport, endScene, endPoint))
                return false;
            const QVariantMap rect = rects.at(index).toMap();
            seen->append({QPointF(lensPoint.x(), lensPoint.y()),
                          QRectF(rect.value("x").toDouble(), rect.value("y").toDouble(),
                                 rect.value("width").toDouble(), rect.value("height").toDouble()),
                          QPointF(endPoint.x(), endPoint.y())});
        }
        return seen->size() == 4;
    };
    QList<Seen> seen;
    QTRY_VERIFY(measure(&seen));
    const QRectF drawn = renderer->property("drawnBounds").toRectF();
    for (int index = 0; index < seen.size(); ++index)
    {
        const Seen &entry = seen.at(index);
        const QPointF gap = entry.icon.center() - entry.lens;
        const double size = std::max(entry.icon.width(), entry.icon.height());
        const double across = std::abs(gap.x() * away.y() - gap.y() * away.x());
        QVERIFY2(along(gap) > 0.6 * size, qPrintable(QStringLiteral("icon %1's middle lies %2 px from its lens away from the %3 edge (icon %4 px)")
            .arg(index).arg(along(gap)).arg(edge).arg(size)));
        QVERIFY2(across < 0.2 * size, qPrintable(QStringLiteral("icon %1 lies %2 px aside of its lens").arg(index).arg(across)));
        // The light reaches into the icon's near part and no further than
        // about its middle, so the icon is not lost in it.
        const double reach = along(entry.lightEnd - entry.lens);
        QVERIFY2(reach > along(gap) - 0.4 * size && reach < along(gap) + 0.1 * size,
                 qPrintable(QStringLiteral("icon %1's light reaches %2 px, its middle lies %3 px on")
                     .arg(index).arg(reach).arg(along(gap))));
        QVERIFY2(drawn.contains(entry.icon), qPrintable(QStringLiteral("icon %1 is drawn whole").arg(index)));
    }
    // Where each icon takes the pointer (the scene's shown rectangles): the
    // floating icon with its glow (0.2 of the icon size) and its place in the
    // row, no empty strip past the icon away from the edge.
    auto *rendererItem = qobject_cast<QQuickItem *>(renderer);
    QVERIFY(rendererItem);
    const QVariantList shownRects = plainValue(scene->property("entryShownRects")).toList();
    QCOMPARE(shownRects.size(), seen.size());
    for (int index = 0; index < seen.size(); ++index)
    {
        const QVariantMap rect = shownRects.at(index).toMap();
        const QRectF shown(rect.value("x").toDouble(), rect.value("y").toDouble(),
                           rect.value("width").toDouble(), rect.value("height").toDouble());
        const QRectF icon = rendererItem->mapRectToItem(scene, seen.at(index).icon);
        const double past = away.x() > 0 ? shown.right() - icon.right() : away.x() < 0 ? icon.left() - shown.left()
            : away.y() > 0 ? shown.bottom() - icon.bottom() : icon.top() - shown.top();
        const QString said = QStringLiteral("entry %1 shown %2,%3 %4x%5, icon %6,%7 %8x%9").arg(index)
            .arg(shown.x()).arg(shown.y()).arg(shown.width()).arg(shown.height())
            .arg(icon.x()).arg(icon.y()).arg(icon.width()).arg(icon.height());
        QVERIFY2(shown.adjusted(-1, -1, 1, 1).contains(icon), qPrintable(QStringLiteral("holds its icon: ") + said));
        QVERIFY2(past <= 0.2 * 40 + 2, qPrintable(QStringLiteral("nothing past the icon: ") + said));
    }
    // It leans either way: its places on the plate draw toward the edge that
    // stays in the panel's plane, the screen's edge above 0 and the one
    // toward the middle below.
    const auto lensesAt = [&](double tilt, QList<Seen> *out) {
        scene->setProperty("panelDefinition", definition(tilt));
        QTest::qWait(600);
        return measure(out);
    };
    QList<Seen> level, leaning, other;
    QVERIFY(lensesAt(0, &level));
    QVERIFY(lensesAt(35, &leaning));
    QVERIFY(lensesAt(-35, &other));
    QCOMPARE(renderer->property("edgeTilt").toDouble(), -35.0);
    for (int index = 0; index < level.size(); ++index)
    {
        QVERIFY2(along(leaning.at(index).lens - level.at(index).lens) < -1,
                 qPrintable(QStringLiteral("lens %1 drew toward the screen's edge").arg(index)));
        QVERIFY2(along(other.at(index).lens - level.at(index).lens) > 1,
                 qPrintable(QStringLiteral("lens %1 drew toward the middle").arg(index)));
    }
    scene->setProperty("panelDefinition", definition(-80));
    QTRY_COMPARE(renderer->property("edgeTilt").toDouble(), -60.0);
}

void RendererCapabilityTest::edgeDecorationsKeepTheirSize_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"bottom", "top", "left", "right"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

// The Raptor Hull on a 3D panel Plasma holds along an edge: the scene asks
// for a panel thick enough for its dome and room for its ends, and in a
// panel that thick it is seen whole at every tilt, its row nearer the
// screen's edge. Growing changes neither the platform's scale nor the
// stands', and starts no new making of the hull.
void RendererCapabilityTest::edgeDecorationsKeepTheirSize()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A 3D edge panel is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError|ReferenceError|Binding loop|Cannot read property|Unable to assign")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    const double set = 64;
    const auto definition = [&edge, standing](double tilt, const QString &decoration) {
        return QVariantMap{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
            {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
            {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
            {QStringLiteral("screenEdge"), edge},
            {QStringLiteral("iconSize"), 40}, {QStringLiteral("layoutPadding"), 10},
            {QStringLiteral("appearance"), QStringLiteral("glass")},
            {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
            {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("scene3DCameraPitch"), tilt},
            {QStringLiteral("panelDecoration"), decoration}, {QStringLiteral("panelDecorationAnimation"), false}};
    };
    const QString hull = QStringLiteral("raptor-hull");
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: [0, 1, 2, 3, 4].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeDecorationConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()}, {QStringLiteral("panelDefinition"), definition(25, hull)},
        {QStringLiteral("panelThickness"), set}, {QStringLiteral("setThickness"), set},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setPosition(QPointF(160, 160));
    window.resize(qCeil(scene->width()) + 320, qCeil(scene->height()) + 320);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QCOMPARE(renderer->property("screenEdge").toString(), edge);
    QTRY_VERIFY_WITH_TIMEOUT(scene->property("thicknessWanted").toDouble() > 1.1 * set, 60000);
    const double wanted = scene->property("thicknessWanted").toDouble();
    const double half = renderer->property("decorationHalfWidth").toDouble();
    QVERIFY2(wanted > 3 * half && wanted < 6 * half, qPrintable(QStringLiteral("asks for %1 px round a band %2 wide")
        .arg(wanted).arg(2 * half)));
    QCOMPARE(scene->property("rowShift").toPointF(), QPointF(0, 0));
    QObject *baker = objectValue(renderer->property("decorationBaker"));
    QVERIFY(baker);
    // Every making for the row's own places is done before the panel grows.
    int revision = -1;
    QTRY_VERIFY_WITH_TIMEOUT([&]() {
        const int now = baker->property("revision").toInt();
        const bool still = now == revision && !baker->property("busy").toBool();
        revision = now;
        if (!still) QTest::qWait(400);
        return still;
    }(), 30000);
    const double unit = renderer->property("edgeUnit").toDouble(), stands = renderer->property("edgeStandFit").toDouble();
    const QVariantMap room = plainValue(scene->property("decorationAlongRoom")).toMap();
    QVERIFY2(room.value(standing ? "height" : "width").toDouble() > half,
             qPrintable(QStringLiteral("room for its ends: %1").arg(room.value(standing ? "height" : "width").toDouble())));

    scene->setProperty("panelThickness", wanted);
    QTRY_VERIFY(!scene->property("rowShift").toPointF().isNull());
    const QPointF shift = scene->property("rowShift").toPointF();
    const QPointF toEdge = edge == QStringLiteral("bottom") ? QPointF(0, 1) : edge == QStringLiteral("top") ? QPointF(0, -1)
        : edge == QStringLiteral("left") ? QPointF(-1, 0) : QPointF(1, 0);
    QVERIFY2(QPointF::dotProduct(shift, toEdge) > 5, qPrintable(QStringLiteral("the row moved %1,%2").arg(shift.x()).arg(shift.y())));
    QTest::qWait(700);
    QCOMPARE(baker->property("revision").toInt(), revision);
    QCOMPARE(renderer->property("edgeUnit").toDouble(), unit);
    QCOMPARE(renderer->property("edgeStandFit").toDouble(), stands);
    QCOMPARE(scene->property("thicknessWanted").toDouble(), wanted);

    const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
    const double middle = -(standing ? shift.x() : shift.y());
    for (const double tilt : {25.0, 0.0, -25.0})
    {
        scene->setProperty("panelDefinition", definition(tilt, hull));
        QTRY_COMPARE(renderer->property("edgeTilt").toDouble(), tilt);
        const QVariantMap seen = plainValue(renderer->property("edgeDecorationSeen")).toMap();
        QVERIFY(!seen.isEmpty());
        const QRectF box(QPointF(seen.value("left").toDouble(), seen.value("top").toDouble()),
                         QPointF(seen.value("right").toDouble(), seen.value("bottom").toDouble()));
        const double low = standing ? box.left() : box.top(), high = standing ? box.right() : box.bottom();
        QVERIFY2(low >= middle - wanted / 2 - 1 && high <= middle + wanted / 2 + 1,
                 qPrintable(QStringLiteral("tilt %1: seen from %2 to %3 in a panel from %4 to %5").arg(tilt).arg(low).arg(high)
                     .arg(middle - wanted / 2).arg(middle + wanted / 2)));
        // The view reaches as far as it is seen.
        const QRectF placed = box.translated(renderer->property("width").toDouble() / 2, renderer->property("height").toDouble() / 2);
        QTRY_VERIFY2(renderer->property("drawnBounds").toRectF().adjusted(-1, -1, 1, 1).contains(placed),
                     qPrintable(QStringLiteral("tilt %1: the view cuts it").arg(tilt)));
        if (!evidence.isEmpty())
        {
            QTest::qWait(500);
            window.grabWindow().save(QDir(evidence).filePath(QStringLiteral("edge-decoration-%1-%2.png").arg(edge).arg(tilt)));
        }
    }

    // Without it the panel is as thick as set again, its row in the middle.
    scene->setProperty("panelDefinition", definition(25, QString()));
    QTRY_COMPARE(scene->property("thicknessWanted").toDouble(), 0.0);
    QTRY_COMPARE(scene->property("rowShift").toPointF(), QPointF(0, 0));
    QTRY_COMPARE(plainValue(scene->property("decorationAlongRoom")).toMap().value(standing ? "height" : "width").toDouble(), 0.0);
}

void RendererCapabilityTest::roundBladeTakesNoTilt_data()
{
    edgeDecorationsKeepTheirSize_data();
}

// A round blade on a 3D panel Plasma holds has its whole depth, and is drawn
// straight on whatever Tilt was set to; the flat one is pressed as flat as
// the plate and tilts with it.
void RendererCapabilityTest::roundBladeTakesNoTilt()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A 3D edge panel is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("TypeError|ReferenceError|Binding loop|Cannot read property|Unable to assign")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    const auto definition = [&edge, standing](double tilt, const QString &shape) {
        return QVariantMap{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
            {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
            {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
            {QStringLiteral("screenEdge"), edge},
            {QStringLiteral("iconSize"), 40}, {QStringLiteral("layoutPadding"), 10},
            {QStringLiteral("appearance"), QStringLiteral("glass")},
            {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("scene3DCameraPitch"), tilt},
            {QStringLiteral("panelDecoration"), QStringLiteral("plasma-blade-blue")},
            {QStringLiteral("panelDecorationShape"), shape}, {QStringLiteral("panelDecorationAnimation"), false}};
    };
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: [0, 1, 2, 3, 4].map(function(index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/RoundBladeConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition(0, QStringLiteral("flat"))},
        {QStringLiteral("panelThickness"), 72.0}, {QStringLiteral("setThickness"), 72.0},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setPosition(QPointF(120, 120));
    window.resize(qCeil(scene->width()) + 240, qCeil(scene->height()) + 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    // How far it is seen to reach across the panel, once it is made.
    const auto seenAcross = [&](double tilt, const QString &shape) -> double {
        scene->setProperty("panelDefinition", definition(tilt, shape));
        QObject *baker = nullptr;
        double across = 0;
        [&]() {
            const bool round = shape == QStringLiteral("round");
            QTRY_COMPARE(renderer->property("decorationRound").toBool(), round);
            QTRY_COMPARE(renderer->property("edgeTilt").toDouble(), round ? 0.0 : tilt);
            baker = objectValue(renderer->property("decorationBaker"));
            QVERIFY(baker);
            int revision = -1;
            QTRY_VERIFY_WITH_TIMEOUT([&]() {
                const int now = baker->property("revision").toInt();
                const bool still = now > 0 && now == revision && !baker->property("busy").toBool();
                revision = now;
                if (!still) QTest::qWait(300);
                return still;
            }(), 30000);
            const QVariantMap seen = plainValue(renderer->property("edgeDecorationSeen")).toMap();
            QVERIFY(!seen.isEmpty());
            across = standing ? seen.value("right").toDouble() - seen.value("left").toDouble()
                              : seen.value("bottom").toDouble() - seen.value("top").toDouble();
        }();
        return across;
    };
    const QString evidence = qEnvironmentVariable("ARCHDOCK_RENDERING_LOG_DIR");
    const double flat = seenAcross(0, QStringLiteral("flat"));
    const double pressed = renderer->property("decorationThickness").toDouble();
    QVERIFY(!QTest::currentTestFailed());
    const double level = seenAcross(0, QStringLiteral("round"));
    QVERIFY(!QTest::currentTestFailed());
    QCOMPARE(renderer->property("decorationThickness").toDouble(), 1.0);
    QVERIFY(pressed < 0.5);
    QVERIFY2(std::abs(level - flat) < 0.15 * flat, qPrintable(QStringLiteral("%1 px round, %2 flat").arg(level).arg(flat)));
    const auto keep = [&](const QString &name) {
        if (evidence.isEmpty()) return;
        QTest::qWait(400);
        window.grabWindow().save(QDir(evidence).filePath(QStringLiteral("blade-%1-%2.png").arg(edge, name)));
    };
    keep(QStringLiteral("round"));
    for (const double tilt : {60.0, -45.0})
    {
        const double round = seenAcross(tilt, QStringLiteral("round"));
        QVERIFY(!QTest::currentTestFailed());
        QCOMPARE(round, level);
    }
    const double tilted = seenAcross(60, QStringLiteral("flat"));
    QVERIFY(!QTest::currentTestFailed());
    QVERIFY2(tilted < 0.8 * flat, qPrintable(QStringLiteral("%1 px tilted, %2 level").arg(tilted).arg(flat)));
    keep(QStringLiteral("flat-60"));
}

void RendererCapabilityTest::edgeGlowFadesWhereNoWindowReaches_data()
{
    QTest::addColumn<QString>("edge");
    QTest::addColumn<bool>("hologram");
    for (const QString &edge : {QStringLiteral("bottom"), QStringLiteral("top"), QStringLiteral("left"),
                                QStringLiteral("right")})
        QTest::newRow(qPrintable(QStringLiteral("flat-") + edge)) << edge << false;
    QTest::newRow("hologram-flat-bottom") << QStringLiteral("bottom") << true;
}

// A flat edge panel with no window past it (one that hides, drawn in
// Plasma's panel window) fades its glow out over the last pixels before the
// window's inner edge: nothing is drawn past that edge, the glow is faint
// just inside it, and the band and the glow along the dock's ends are drawn
// as with a window past the panel.
void RendererCapabilityTest::edgeGlowFadesWhereNoWindowReaches()
{
    QFETCH(QString, edge);
    QFETCH(bool, hologram);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI"))
        return; // A shader effect is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const bool side = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    QVariantMap definition{{QStringLiteral("rendererTier"), QStringLiteral("procedural2d")},
        {QStringLiteral("layout"), side ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
        {QStringLiteral("edge"), side ? QStringLiteral("left") : QStringLiteral("bottom")},
        {QStringLiteral("screenEdge"), edge}, {QStringLiteral("iconSize"), 48}, {QStringLiteral("layoutPadding"), 10},
        {QStringLiteral("appearance"), QStringLiteral("glass")}, {QStringLiteral("reducedMotion"), true},
        {QStringLiteral("panelGlow"), hologram ? 0.0 : 1.0}, {QStringLiteral("panelGlowReach"), 1.0},
        {QStringLiteral("panelGlowColor"), QStringLiteral("#ff2020")}};
    if (hologram)
    {
        definition.insert(QStringLiteral("hologramPanel"), true);
        definition.insert(QStringLiteral("hologramPanelGlow"), 1.0);
        definition.insert(QStringLiteral("hologramPanelGlowReach"), 1.0);
    }
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(QByteArray(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: Array.from({length: 8}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index}
            })
        }
    )"), QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeGlowConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition},
        {QStringLiteral("animationProfiles"), QVariantMap{{QStringLiteral("reducedMotion"), true}}},
        {QStringLiteral("panelThickness"), 60}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    for (const char *name : {"roomPastPanel", "edgeGlowFade", "panelGlows"})
        QVERIFY2(scene->metaObject()->indexOfProperty(name) >= 0, name);
    scene->setParentItem(window.contentItem());
    // Inside the private session's 1280 x 720 output, past the dock's end too.
    scene->setSize(side ? QSizeF(96, 440) : QSizeF(760, 96));
    const QPointF at(120, 120);
    scene->setPosition(at);
    window.resize(qCeil(scene->width()) + 240, qCeil(scene->height()) + 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_VERIFY_WITH_TIMEOUT(scene->property("panelGlows").toBool(), 5000);
    const auto settle = [&]() {
        for (int frame = 0; frame < 3; ++frame)
        {
            window.update();
            QTest::qWait(120);
        }
    };
    scene->setProperty("roomPastPanel", true);
    settle();
    const QImage open = window.grabWindow();
    scene->setProperty("roomPastPanel", false);
    QTRY_VERIFY_WITH_TIMEOUT(!scene->property("edgeGlowFade").isNull(), 2000);
    settle();
    const QImage faded = window.grabWindow();
    const QVariantMap fade = plainValue(scene->property("edgeGlowFade")).toMap();
    const double gone = fade.value(QStringLiteral("gone")).toDouble();
    const bool inward = edge == QStringLiteral("bottom") || edge == QStringLiteral("right");
    const double outward = inward ? -1 : 1;
    // Columns (rows on a side panel) midway between two icons.
    const QVariantList rects = plainValue(scene->property("entryRects")).toList();
    QVERIFY(rects.size() >= 4);
    const QVariantMap first = rects.at(2).toMap(), second = rects.at(3).toMap();
    const double along = side ? (first.value(QStringLiteral("y")).toDouble() + first.value(QStringLiteral("height")).toDouble()
                                 + second.value(QStringLiteral("y")).toDouble()) / 2
                              : (first.value(QStringLiteral("x")).toDouble() + first.value(QStringLiteral("width")).toDouble()
                                 + second.value(QStringLiteral("x")).toDouble()) / 2;
    bool sampledOutside = false;
    const auto pixel = [&](const QImage &image, double acrossAt, double alongAt) {
        const QPointF point = side ? QPointF(at.x() + acrossAt, at.y() + alongAt) : QPointF(at.x() + alongAt, at.y() + acrossAt);
        const qreal scale = image.devicePixelRatio();
        const QPoint place(qFloor(point.x() * scale), qFloor(point.y() * scale));
        if (!image.rect().contains(place))
        {
            sampledOutside = true;
            return QColor();
        }
        return image.pixelColor(place);
    };
    const QColor background(QStringLiteral("#1b2333"));
    // How much brighter than the background, in its brightest channel.
    const auto redAbove = [&](const QColor &colour) {
        return std::max({colour.red() - background.red(), colour.green() - background.green(),
                         colour.blue() - background.blue()});
    };
    const auto close = [](const QColor &a, const QColor &b) {
        return std::abs(a.red() - b.red()) <= 2 && std::abs(a.green() - b.green()) <= 2 && std::abs(a.blue() - b.blue()) <= 2;
    };
    // Past the window's inner edge: nothing where no window reaches, the
    // halo where one does.
    const double past = gone + outward * 1.5;
    const QColor pastFaded = pixel(faded, past, along), pastOpen = pixel(open, past, along);
    QVERIFY2(close(pastFaded, background), qPrintable(QStringLiteral("drawn past the window's edge: %1")
        .arg(pastFaded.name())));
    QVERIFY2(redAbove(pastOpen) > 20, qPrintable(QStringLiteral("no halo there with a window past the panel: %1")
        .arg(pastOpen.name())));
    // Just inside it the glow is faint.
    const double inside = gone - outward * 0.5;
    const int insideFaded = redAbove(pixel(faded, inside, along)), insideOpen = redAbove(pixel(open, inside, along));
    QVERIFY2(insideOpen > 0 && insideFaded <= 0.4 * insideOpen,
             qPrintable(QStringLiteral("the glow just inside the edge: %1 faded against %2").arg(insideFaded).arg(insideOpen)));
    // Inside the band, and along past the dock's end, nothing changes.
    const double band = gone - outward * 8;
    QVERIFY2(close(pixel(faded, band, along), pixel(open, band, along)), "the band is drawn as before");
    const double length = side ? scene->height() : scene->width();
    const double middle = (side ? scene->width() : scene->height()) / 2;
    QVERIFY2(close(pixel(faded, middle, length + 10), pixel(open, middle, length + 10)),
             "the glow past the dock's end is drawn as before");
    QVERIFY2(!sampledOutside, "every sample lies inside the window's grab");
    qInfo().noquote() << QStringLiteral("Edge glow fade %1: past %2 / %3, inside %4 / %5")
        .arg(QString::fromLatin1(QTest::currentDataTag())).arg(pastFaded.name(), pastOpen.name())
        .arg(insideFaded).arg(insideOpen);
}

// A 3D edge panel's glow counts as reaching past the panel exactly when its
// view draws it, so that the window past the panel opens for it.
void RendererCapabilityTest::edgePanelGlowAgreesWithTheView()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // An edge panel is drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QVariantMap base{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
        {QStringLiteral("layout"), QStringLiteral("horizontal")}, {QStringLiteral("edge"), QStringLiteral("bottom")},
        {QStringLiteral("screenEdge"), QStringLiteral("bottom")}, {QStringLiteral("iconSize"), 48},
        {QStringLiteral("layoutPadding"), 10}, {QStringLiteral("appearance"), QStringLiteral("glass")},
        {QStringLiteral("scene3DQuality"), QStringLiteral("high")}, {QStringLiteral("scene3DTransitions"), false},
        {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("panelGlow"), 1.0},
        {QStringLiteral("panelGlowReach"), 1.0}};
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(QByteArray(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: Array.from({length: 6}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index}
            })
        }
    )"), QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeGlowViewConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), base},
        {QStringLiteral("panelThickness"), 60}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setSize(QSizeF(760, 96));
    scene->setPosition(QPointF(120, 220));
    window.resize(1000, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    const QList<QPair<QString, QVariantMap>> looks{
        {QStringLiteral("glass"), {{QStringLiteral("scene3DMaterial"), QStringLiteral("glass")}}},
        {QStringLiteral("river"), {{QStringLiteral("scene3DTexture"), QStringLiteral("river")}}},
        {QStringLiteral("organic without texture"), {{QStringLiteral("scene3DMaterial"), QStringLiteral("organic")},
            {QStringLiteral("scene3DTexture"), QStringLiteral("none")}}},
        {QStringLiteral("theme on organic"), {{QStringLiteral("appearance"), QStringLiteral("organic")}}},
        {QStringLiteral("holographic panel"), {{QStringLiteral("panelGlow"), 0.0},
            {QStringLiteral("hologramPanel"), true}}},
        {QStringLiteral("plasma"), {{QStringLiteral("panelDecoration"), QStringLiteral("plasma-blade-blue")}}},
        {QStringLiteral("hull"), {{QStringLiteral("panelDecoration"), QStringLiteral("collective-hull")}}}};
    for (const auto &look : looks)
    {
        QVariantMap definition = base;
        for (auto it = look.second.cbegin(); it != look.second.cend(); ++it)
            definition.insert(it.key(), it.value());
        scene->setProperty("panelDefinition", definition);
        if (look.second.contains(QStringLiteral("panelDecoration")))
        {
            // The glow reaches far only round plasma, whose light it is; a
            // decoration's own lights keep their near halo.
            QTRY_VERIFY_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), 60000);
            const bool plasma = look.first == QLatin1String("plasma");
            QTRY_COMPARE_WITH_TIMEOUT(renderer->property("plasmaGlowAmount").toDouble(), plasma ? 1.0 : 0.0, 60000);
            QCOMPARE(renderer->property("panelGlowAmount").toDouble(), 0.0);
            QCOMPARE(renderer->property("bloomReach").toDouble(), plasma ? 1.0 : 0.0);
        }
        QTest::qWait(300);
        const bool drawn = renderer->property("panelGlowAmount").toDouble() > 0
            || renderer->property("plasmaGlowAmount").toDouble() > 0
            || renderer->property("panelHologramShown").toBool();
        QVERIFY2(scene->property("panelGlows").toBool() == drawn,
                 qPrintable(QStringLiteral("%1: counted %2, drawn %3").arg(look.first)
                     .arg(scene->property("panelGlows").toBool()).arg(drawn)));
    }
    // A holographic panel's glow reaches as far as its own Glow reach says,
    // not as Panels > Glow, which draws nothing on it.
    for (const double reach : {0.0, 0.5, 1.0})
    {
        QVariantMap definition = base;
        definition.insert(QStringLiteral("hologramPanel"), true);
        definition.insert(QStringLiteral("hologramPanelGlowReach"), reach);
        definition.insert(QStringLiteral("panelGlowReach"), 1.0 - reach);
        scene->setProperty("panelDefinition", definition);
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("bloomReach").toDouble(), reach, 3000);
        QCOMPARE(renderer->property("bloomLevels").toInt(), 3 + qRound(4 * reach));
        QCOMPARE(renderer->property("glowRoomBesidesMotion").toDouble(), renderer->property("glowRoom").toDouble());
        definition.insert(QStringLiteral("hologramPanelGlow"), 0.0);
        scene->setProperty("panelDefinition", definition);
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("bloomReach").toDouble(), 0.0, 3000);
    }
    // With the glow drawn, the panel is drawn past its inner edge by the
    // glow's room, and no layer fades it where no window reaches.
    scene->setProperty("panelDefinition", base);
    QTRY_VERIFY_WITH_TIMEOUT(renderer->property("panelGlowAmount").toDouble() > 0, 3000);
    // The view grows its margins in steps after it is drawn.
    QTRY_VERIFY2_WITH_TIMEOUT(-scene->property("drawnBounds").toRectF().top()
                                  >= renderer->property("glowRoom").toDouble() - 1,
        qPrintable(QStringLiteral("drawn %1 px above the panel for a glow room of %2")
            .arg(-scene->property("drawnBounds").toRectF().top()).arg(renderer->property("glowRoom").toDouble())),
        5000);
    scene->setProperty("roomPastPanel", false);
    QVERIFY(scene->property("edgeGlowFade").isNull() || !scene->property("edgeGlowFade").isValid()
            || plainValue(scene->property("edgeGlowFade")).isNull());
}

namespace
{
// A 3D edge panel of six entries for the quality and panelpaper checks,
// drawn in a window of its own; null if it could not be made.
struct EdgeView
{
    QQmlEngine engine;
    QQmlComponent component{&engine};
    QQuickWindow window;
    std::unique_ptr<QObject> object;
    QQuickItem *scene = nullptr;
    QObject *renderer = nullptr;
};

bool showEdgeView(EdgeView &view, const QString &edge, const QVariantMap &definition)
{
    view.engine.addImportPath(importRoot());
    view.component.setData(QByteArray(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            entryDelegateContext: ({hostKind: "native"})
            orderedEntries: Array.from({length: 6}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index}
            })
        }
    )"), QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeQualityConsumer.qml")));
    if (!view.component.isReady())
        return false;
    view.window.setColor(QColor(QStringLiteral("#1b2333")));
    view.object.reset(view.component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition},
        {QStringLiteral("panelThickness"), 60}}));
    view.scene = qobject_cast<QQuickItem *>(view.object.get());
    if (!view.scene)
        return false;
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    view.scene->setParentItem(view.window.contentItem());
    view.scene->setSize(standing ? QSizeF(96, 760) : QSizeF(760, 96));
    view.scene->setPosition(QPointF(120, 120));
    view.window.resize(qCeil(view.scene->width()) + 240, qCeil(view.scene->height()) + 240);
    view.window.show();
    return QTest::qWaitForWindowExposed(&view.window);
}

// The definition of a 3D edge panel on `edge`, as the dock builds it.
QVariantMap edgeView3D(const QString &edge, const QVariantMap &extra)
{
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    QVariantMap made{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
        {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
        {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
        {QStringLiteral("screenEdge"), edge}, {QStringLiteral("iconSize"), 48},
        {QStringLiteral("layoutPadding"), 10}, {QStringLiteral("appearance"), QStringLiteral("glass")},
        {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("scene3DCameraPitch"), 25}};
    for (auto it = extra.cbegin(); it != extra.cend(); ++it)
        made.insert(it.key(), it.value());
    return made;
}
}

void RendererCapabilityTest::edgePanelDrawsAtItsRenderQuality_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"bottom", "left"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

void RendererCapabilityTest::edgePanelDrawsAtItsRenderQuality()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // An edge panel is drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QVariantMap disc{{QStringLiteral("pedestalShape"), QStringLiteral("disc")}};
    EdgeView view;
    QVERIFY2(showEdgeView(view, edge, edgeView3D(edge, disc)), qPrintable(view.component.errorString()));
    QTRY_COMPARE_WITH_TIMEOUT(view.scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    view.renderer = objectValue(view.scene->property("activeSurfaceRenderer"));
    QVERIFY(view.renderer);
    QObject *view3D = objectValue(view.renderer->property("viewport"));
    QVERIFY(view3D);
    // An enum property's value by its name.
    const auto named = [](QObject *object, const char *property) {
        const QMetaProperty meta = object->metaObject()->property(object->metaObject()->indexOfProperty(property));
        return QString::fromLatin1(meta.enumerator().valueToKey(object->property(property).toInt()));
    };
    const QHash<QString, QPair<QString, QString>> smoothing{
        {QStringLiteral("low"), {QStringLiteral("NoAA"), QStringLiteral("High")}},
        {QStringLiteral("medium"), {QStringLiteral("MSAA"), QStringLiteral("High")}},
        {QStringLiteral("high"), {QStringLiteral("SSAA"), QStringLiteral("VeryHigh")}}};
    // Each quality's render scale and largest texture side, as
    // docs/shared-renderer.md lists them: in the display's own pixels, so on
    // a scaled one both are as many times larger, up to 4096 a side.
    const double ratio = view.window.devicePixelRatio();
    if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR"))
        QCOMPARE(ratio, qEnvironmentVariable("QT_SCALE_FACTOR").toDouble());
    const QHash<QString, QPair<double, double>> sizing{
        {QStringLiteral("low"), {0.75, 1024.0}}, {QStringLiteral("medium"), {1.0, 2048.0}},
        {QStringLiteral("high"), {1.0, 2048.0}}};
    // How many pixels two pictures of the window differ in.
    const auto differing = [](const QImage &one, const QImage &other) {
        const QImage a = one.convertToFormat(QImage::Format_RGB32);
        const QImage b = other.convertToFormat(QImage::Format_RGB32);
        if (a.size() != b.size())
            return std::numeric_limits<int>::max();
        int count = 0;
        for (int y = 0; y < a.height(); ++y)
        {
            const auto *left = reinterpret_cast<const QRgb *>(a.constScanLine(y));
            const auto *right = reinterpret_cast<const QRgb *>(b.constScanLine(y));
            for (int x = 0; x < a.width(); ++x)
                count += left[x] != right[x];
        }
        return count;
    };
    QList<QPair<QString, QImage>> pictures;
    for (const QString &quality : {QStringLiteral("medium"), QStringLiteral("high"), QStringLiteral("low"),
                                   QStringLiteral("medium")})
    {
        QVariantMap extra = disc;
        extra.insert(QStringLiteral("scene3DQuality"), quality);
        view.scene->setProperty("panelDefinition", edgeView3D(edge, extra));
        QTRY_COMPARE_WITH_TIMEOUT(view.renderer->property("effectiveQuality").toString(), quality, 5000);
        const double width = view.renderer->property("viewWidth").toDouble();
        const double height = view.renderer->property("viewHeight").toDouble();
        const double scale = std::min(sizing.value(quality).first * ratio,
            std::min(4096.0, sizing.value(quality).second * ratio) / std::max({1.0, width, height}));
        const QVariantMap state = plainValue(view.renderer->property("qualityState")).toMap();
        QCOMPARE(state.value(QStringLiteral("targetWidth")).toInt(), std::max(1, int(std::ceil(width * scale))));
        QCOMPARE(state.value(QStringLiteral("targetHeight")).toInt(), std::max(1, int(std::ceil(height * scale))));
        // By which a glow reaches as far, and a hologram's lines lie as far
        // apart, as on a display that is not scaled.
        QCOMPARE(view.renderer->property("finerPixels").toDouble(), ratio);
        QObject *environment = objectValue(view3D->property("environment"));
        QVERIFY(environment);
        QCOMPARE(named(environment, "antialiasingMode"), smoothing.value(quality).first);
        QCOMPARE(named(environment, "antialiasingQuality"), smoothing.value(quality).second);
        QTest::qWait(500);
        pictures.append({quality, view.window.grabWindow()});
    }
    // Each quality is drawn as it says: the same quality drawn again is (all
    // but) the same picture, another one a different picture.
    const int again = differing(pictures.at(0).second, pictures.at(3).second);
    const int high = differing(pictures.at(0).second, pictures.at(1).second);
    const int low = differing(pictures.at(0).second, pictures.at(2).second);
    printf("Edge render quality (%s): medium against medium %d px, high %d px, low %d px\n",
           qPrintable(edge), again, high, low);
    QVERIFY2(high > 4 * again + 50, qPrintable(QStringLiteral("high differs from medium in %1 px, medium "
        "drawn again in %2").arg(high).arg(again)));
    QVERIFY2(low > 4 * again + 50, qPrintable(QStringLiteral("low differs from medium in %1 px, medium "
        "drawn again in %2").arg(low).arg(again)));
}

void RendererCapabilityTest::edgePlateWearsItsPanelpaper_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"bottom", "left"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

// An edge panel's 3D plate wears the panelpaper chosen on Appearance: glass
// and metal draw different plates.
void RendererCapabilityTest::edgePlateWearsItsPanelpaper()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // An edge panel is drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QVariantMap plain{{QStringLiteral("scene3DQuality"), QStringLiteral("high")},
        {QStringLiteral("panelGlow"), 0.0}};
    EdgeView view;
    QVERIFY2(showEdgeView(view, edge, edgeView3D(edge, plain)), qPrintable(view.component.errorString()));
    QTRY_COMPARE_WITH_TIMEOUT(view.scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    view.renderer = objectValue(view.scene->property("activeSurfaceRenderer"));
    QVERIFY(view.renderer);
    // The plate's mean colour where the panel is drawn.
    const auto meanColour = [&]() {
        const QRect area = view.scene->mapRectToScene(QRectF(QPointF(0, 0), view.scene->size())).toAlignedRect();
        const QImage image = view.window.grabWindow().copy(area).convertToFormat(QImage::Format_RGB32);
        double red = 0, green = 0, blue = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
            {
                const QRgb pixel = image.pixel(x, y);
                red += qRed(pixel);
                green += qGreen(pixel);
                blue += qBlue(pixel);
            }
        const double count = std::max(1, image.width() * image.height());
        return QVector3D(red / count, green / count, blue / count);
    };
    QHash<QString, QVector3D> colours;
    for (const QString &look : {QStringLiteral("glass"), QStringLiteral("metallic")})
    {
        QVariantMap extra = plain;
        extra.insert(QStringLiteral("appearance"), look);
        view.scene->setProperty("panelDefinition", edgeView3D(edge, extra));
        QTRY_COMPARE_WITH_TIMEOUT(view.renderer->property("effectiveMaterialLook").toString(), look, 5000);
        QCOMPARE(view.renderer->property("textureMaterial").toString(), look);
        QTest::qWait(600);
        colours.insert(look, meanColour());
    }
    const QVector3D difference = colours.value(QStringLiteral("glass")) - colours.value(QStringLiteral("metallic"));
    const double apart = std::abs(difference.x()) + std::abs(difference.y()) + std::abs(difference.z());
    printf("Edge plate panelpaper (%s): glass and metal %.1f apart\n", qPrintable(edge), apart);
    QVERIFY2(apart > 6, qPrintable(QStringLiteral("glass and metal plates differ by %1").arg(apart)));
}

void RendererCapabilityTest::reflectionsAreOnOrOff_data()
{
    QTest::addColumn<QVariantMap>("look");
    for (const char *look : {"glass", "metallic", "river"})
        QTest::newRow(look) << QVariantMap{{QStringLiteral("appearance"), QString::fromLatin1(look)}};
    QTest::newRow("bubbles") << QVariantMap{{QStringLiteral("iconTilesEnabled"), true},
        {QStringLiteral("iconTileMode"), QStringLiteral("custom")}, {QStringLiteral("iconShape"), QStringLiteral("circle")}};
}

// Reflections are one switch: on, what a 3D panel mirrors adds the same light
// whether something glows or not; off, it mirrors nothing.
void RendererCapabilityTest::reflectionsAreOnOrOff()
{
    QFETCH(QVariantMap, look);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Only the real RHI scene mirrors its lamps.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const auto definition = [&](bool reflections, bool glows) {
        QVariantMap made = look;
        made.insert(QStringLiteral("scene3DQuality"), QStringLiteral("high"));
        made.insert(QStringLiteral("showReflections"), reflections);
        made.insert(QStringLiteral("reducedMotion"), true);
        // A glow of the stands alone, so the scene's light is spread.
        made.insert(QStringLiteral("pedestalShape"), QStringLiteral("disc"));
        made.insert(QStringLiteral("pedestalMaterial"), QStringLiteral("minimal"));
        made.insert(QStringLiteral("pedestalGlow"), glows ? 0.01 : 0.0);
        made.insert(QStringLiteral("pedestalGlowReach"), 0.0);
        return edgeView3D(QStringLiteral("bottom"), made);
    };
    EdgeView view;
    QVERIFY2(showEdgeView(view, QStringLiteral("bottom"), definition(true, false)), qPrintable(view.component.errorString()));
    QTRY_COMPARE_WITH_TIMEOUT(view.scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    view.renderer = objectValue(view.scene->property("activeSurfaceRenderer"));
    QVERIFY(view.renderer);
    QTRY_VERIFY_WITH_TIMEOUT(view.renderer->property("rendererReady").toBool(), 10000);
    const auto picture = [&](bool reflections, bool glows) {
        view.scene->setProperty("panelDefinition", definition(reflections, glows));
        QTest::qWait(900);
        return view.window.grabWindow().convertToFormat(QImage::Format_RGB32);
    };
    // The light the reflections add: at its strongest pixel, and in how many
    // pixels much of it is seen.
    struct Mirrored { int most = 0; int much = 0; };
    const auto mirrored = [&](bool glows) {
        const QImage on = picture(true, glows), off = picture(false, glows);
        Mirrored found;
        for (int y = 0; y < std::min(on.height(), off.height()); ++y)
            for (int x = 0; x < std::min(on.width(), off.width()); ++x)
            {
                const int light = qGray(on.pixel(x, y)) - qGray(off.pixel(x, y));
                found.most = std::max(found.most, light);
                found.much += light > 90;
            }
        return found;
    };
    const Mirrored plain = mirrored(false), lit = mirrored(true);
    QVERIFY(view.renderer->property("bloomWanted").toBool());
    qInfo().noquote() << QStringLiteral("Reflections add %1 at most and much in %2 pixels; with a glow %3 and %4")
        .arg(plain.most).arg(plain.much).arg(lit.most).arg(lit.much);
    QVERIFY2(plain.most >= 10, qPrintable(QStringLiteral("nothing is mirrored: %1").arg(plain.most)));
    QVERIFY2(lit.much <= plain.much * 1.5 + 60, qPrintable(QStringLiteral(
        "a glow spreads the reflections: much light in %1 pixels, %2 without it").arg(lit.much).arg(plain.much)));
}

// A projector's light is added to what lies behind it: nothing of the panel
// may turn darker for it, at the default quality too, whose smoothing reads
// the light's strip a little past its edge.
void RendererCapabilityTest::projectorLightOnlyAddsLight()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The light is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const auto definition = [](double tilt) {
        return edgeView3D(QStringLiteral("bottom"), {{QStringLiteral("scene3DQuality"), QStringLiteral("medium")},
            {QStringLiteral("reducedMotion"), true}, {QStringLiteral("iconTilesEnabled"), false},
            {QStringLiteral("pedestalShape"), QStringLiteral("projector")}, {QStringLiteral("hologramIcons"), true},
            {QStringLiteral("hologramIconFlicker"), 0}, {QStringLiteral("hologramIconFloat"), false},
            {QStringLiteral("hologramIconTurning"), QStringLiteral("still")},
            {QStringLiteral("hologramBeamMotion"), QStringLiteral("still")}, {QStringLiteral("scene3DCameraPitch"), tilt}});
    };
    EdgeView view;
    QVERIFY2(showEdgeView(view, QStringLiteral("bottom"), definition(25)), qPrintable(view.component.errorString()));
    QTRY_COMPARE_WITH_TIMEOUT(view.scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    view.renderer = objectValue(view.scene->property("activeSurfaceRenderer"));
    QVERIFY(view.renderer);
    QTRY_VERIFY_WITH_TIMEOUT(view.renderer->property("rendererReady").toBool(), 10000);
    QList<QObject *> lights;
    for (int index = 0; index < 6; ++index)
    {
        lights << view.renderer->findChild<QObject *>(QStringLiteral("mesh-hologram-light-%1").arg(index));
        QVERIFY(lights.last());
        QTRY_VERIFY(lights.last()->property("visible").toBool());
    }
    const auto picture = [&](bool shown) {
        for (QObject *light : std::as_const(lights))
            light->setProperty("visible", shown);
        QTest::qWait(500);
        return view.window.grabWindow().convertToFormat(QImage::Format_RGB32);
    };
    for (const double tilt : {18.0, 25.0, 32.0})
    {
        view.scene->setProperty("panelDefinition", definition(tilt));
        const QImage lit = picture(true), dark = picture(false);
        int darker = 0, brighter = 0;
        for (int y = 0; y < std::min(lit.height(), dark.height()); ++y)
            for (int x = 0; x < std::min(lit.width(), dark.width()); ++x)
            {
                const int light = qGray(lit.pixel(x, y)) - qGray(dark.pixel(x, y));
                darker += light < -12;
                brighter += light > 24;
            }
        qInfo().noquote() << QStringLiteral("Projector light at %1: %2 pixels brighter, %3 darker").arg(tilt).arg(brighter).arg(darker);
        QVERIFY2(brighter > 400, qPrintable(QStringLiteral("no light is seen at %1: %2 pixels").arg(tilt).arg(brighter)));
        QVERIFY2(darker < 12, qPrintable(QStringLiteral("the light darkens %1 pixels at %2").arg(darker).arg(tilt)));
    }
}

void RendererCapabilityTest::hologramGlowRisesWithItsSetting_data()
{
    QTest::addColumn<bool>("solid");
    QTest::addColumn<double>("turned");
    QTest::newRow("3d-icons") << true << 0.0;
    QTest::newRow("flat-icons") << false << 0.0;
    QTest::newRow("3d-icons-turned-round") << true << 180.0;
    QTest::newRow("flat-icons-turned-round") << false << 180.0;
}

// Icons > Hologram > Glow intensity: more light round the icons at every
// step, and the icon's own drawing still seen in it, its back turned too.
void RendererCapabilityTest::hologramGlowRisesWithItsSetting()
{
    QFETCH(bool, solid);
    QFETCH(double, turned);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The glow is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const auto definition = [&](double glow) {
        return edgeView3D(QStringLiteral("bottom"), {{QStringLiteral("scene3DQuality"), QStringLiteral("high")},
            {QStringLiteral("iconTilesEnabled"), false}, {QStringLiteral("reducedMotion"), true},
            {QStringLiteral("scene3DIconSolid"), solid}, {QStringLiteral("scene3DIconDepth"), 0.3},
            {QStringLiteral("hologramIcons"), true}, {QStringLiteral("hologramBeam"), false},
            {QStringLiteral("hologramIconFlicker"), 0}, {QStringLiteral("hologramIconFloat"), false},
            {QStringLiteral("hologramIconTurning"), QStringLiteral("still")}, {QStringLiteral("hologramIconGlow"), glow}});
    };
    EdgeView view;
    QVERIFY2(showEdgeView(view, QStringLiteral("bottom"), definition(0)), qPrintable(view.component.errorString()));
    QVariantList entries;
    for (int index = 0; index < 6; ++index)
        entries.append(QVariantMap{{QStringLiteral("id"), QStringLiteral("entry-%1").arg(index)},
            {QStringLiteral("displayName"), QStringLiteral("Entry %1").arg(index)},
            {QStringLiteral("iconName"), QUrl::fromLocalFile(glyph).toString()}});
    view.scene->setProperty("orderedEntries", entries);
    QTRY_COMPARE_WITH_TIMEOUT(view.scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    view.renderer = objectValue(view.scene->property("activeSurfaceRenderer"));
    QVERIFY(view.renderer);
    auto *made = view.renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-2"));
    QTRY_VERIFY_WITH_TIMEOUT((made = view.renderer->findChild<QObject *>(QStringLiteral("mesh-icon-solid-2")))
                                 && made->property("visible").toBool(), 10000);
    // The whole window's light, how far apart the light and dark parts of the
    // third icon's picture are, and how bright it is under the icon, past the
    // shell its glow is made of: only light the view spreads gets there.
    struct Seen { double light = 0; int drawing = 0; double under = 0; };
    const auto seen = [&](double glow) {
        view.scene->setProperty("panelDefinition", definition(glow));
        QTest::qWait(500);
        // An icon's solid turns as its picture does.
        for (int index = 0; turned != 0 && index < 6; ++index)
            if (QObject *picture = view.renderer->findChild<QObject *>(QStringLiteral("mesh-glyph-%1").arg(index)))
                picture->setProperty("eulerRotation", QVector3D(0, float(turned), 0));
        QTest::qWait(400);
        const QImage frame = view.window.grabWindow().convertToFormat(QImage::Format_RGB32);
        if (const QByteArray folder = qgetenv("ARCHDOCK_SCENE_EVIDENCE_DIR"); !folder.isEmpty())
            frame.save(QStringLiteral("%1/hologram-glow-%2-%3.png").arg(QString::fromLocal8Bit(folder),
                QString::fromLatin1(QTest::currentDataTag())).arg(glow));
        Seen found;
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                found.light += qGray(frame.pixel(x, y));
        const double ratio = frame.width() / double(view.window.width());
        const QVariantMap place = plainValue(view.renderer->property("projectedEntryGeometry")).toList().value(2).toMap();
        const QPointF middle = view.scene->mapToScene(QPointF(place.value(QStringLiteral("centerX")).toDouble(),
                                                              place.value(QStringLiteral("centerY")).toDouble()));
        const double half = place.value(QStringLiteral("width")).toDouble() * 0.3;
        int least = 255, most = 0;
        for (double dy = -half; dy <= half; dy += 1)
            for (double dx = -half; dx <= half; dx += 1)
            {
                const int light = qGray(frame.pixel(((middle + QPointF(dx, dy)) * ratio).toPoint()));
                least = std::min(least, light);
                most = std::max(most, light);
            }
        found.drawing = most - least;
        // An icon with no tile is drawn half as large as its place.
        const double high = place.value(QStringLiteral("height")).toDouble();
        int points = 0;
        for (double dy = 0.29 * high; dy <= 0.36 * high; dy += 1)
            for (double dx = -half; dx <= half; dx += 1, ++points)
                found.under += qGray(frame.pixel(((middle + QPointF(dx, dy)) * ratio).toPoint()));
        found.under /= std::max(1, points);
        return found;
    };
    const Seen none = seen(0), half = seen(0.5), full = seen(1);
    qInfo().noquote() << QStringLiteral("Hologram glow 0, 0.5, 1: light %1, %2, %3; the drawing %4, %5, %6; under it %7, %8, %9")
        .arg(none.light, 0, 'f', 0).arg(half.light, 0, 'f', 0).arg(full.light, 0, 'f', 0)
        .arg(none.drawing).arg(half.drawing).arg(full.drawing)
        .arg(none.under, 0, 'f', 1).arg(half.under, 0, 'f', 1).arg(full.under, 0, 'f', 1);
    const double first = half.light - none.light, second = full.light - half.light;
    QVERIFY2(first > 0 && second > 0.25 * first && second < 6 * first, qPrintable(QStringLiteral(
        "the glow does not rise steadily: %1, then %2 more light").arg(first).arg(second)));
    QVERIFY2(full.under > none.under + 5, qPrintable(QStringLiteral(
        "no light spreads past the icon: %1, then %2 under it").arg(none.under).arg(full.under)));
    QVERIFY2(full.drawing > none.drawing / 2, qPrintable(QStringLiteral(
        "the icon's drawing drowns in its glow: %1 apart, %2 without it").arg(full.drawing).arg(none.drawing)));
}

void RendererCapabilityTest::edgeStandsStandUnderTheirIcons_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"top", "bottom", "left", "right", "free"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

void RendererCapabilityTest::edgeStandsStandUnderTheirIcons()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // An edge panel is drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const bool free = edge == QStringLiteral("free");
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    const int count = free ? 8 : 12;
    // The definition as the dock builds it (SceneDefinition.build).
    const QVariantMap base = free
        ? QVariantMap{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
              {QStringLiteral("layout"), QStringLiteral("circular")}, {QStringLiteral("layoutRadius"), 150},
              {QStringLiteral("iconSize"), 48}, {QStringLiteral("layoutPadding"), 10},
              {QStringLiteral("appearance"), QStringLiteral("glass")}, {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
              {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("panelRotationMode"), QStringLiteral("none")}}
        : QVariantMap{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
              {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
              {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
              {QStringLiteral("screenEdge"), edge}, {QStringLiteral("iconSize"), 48}, {QStringLiteral("layoutPadding"), 10},
              {QStringLiteral("appearance"), QStringLiteral("glass")}, {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
              {QStringLiteral("scene3DTransitions"), false}};
    const auto definition = [&base](const QVariantMap &extra) {
        QVariantMap made = base;
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            made.insert(it.key(), it.value());
        return made;
    };
    const QVariantMap discPanel{{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
        {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")}, {QStringLiteral("scene3DCameraPitch"), 25}};
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(QByteArray(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            required property string host
            required property int count
            entryDelegateContext: ({hostKind: host})
            orderedEntries: Array.from({length: count}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )"), QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeStandsConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition(discPanel)},
        {QStringLiteral("panelThickness"), free ? 0 : 60},
        {QStringLiteral("host"), free ? QStringLiteral("free") : QStringLiteral("native")},
        {QStringLiteral("count"), count},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setSize(free ? QSizeF(420, 420) : standing ? QSizeF(96, 760) : QSizeF(760, 96));
    // Room round the panel for icons held over tall stands, as the dock's
    // own window grows for them, so that the pictures show them whole.
    scene->setPosition(QPointF(320, 320));
    window.resize(qCeil(scene->width()) + 640, qCeil(scene->height()) + 640);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), count);
    // Until the icons' places are measured anew: a look's first frame waits
    // for its shaders, longer on a busy computer.
    const auto apply = [&](const QVariantMap &extra) {
        scene->setProperty("panelDefinition", definition(extra));
        QTest::qWait(600);
        QTRY_VERIFY_WITH_TIMEOUT(!renderer->property("projectionStale").toBool(), 5000);
    };
    const auto named = [&](const QString &name) { return renderer->findChild<QObject *>(name); };
    const auto near = [](const QQuaternion &a, const QQuaternion &b) {
        return std::abs(QQuaternion::dotProduct(a.normalized(), b.normalized())) > 1 - 1e-5;
    };

    if (free)
    {
        // A free panel's stands are never fitted to a plate nor slanted along
        // a row; each only turns to its own line of sight.
        QCOMPARE(renderer->property("edgeStandFit").toDouble(), 1.0);
        QCOMPARE(renderer->property("pedestalShownSize").toDouble(), renderer->property("pedestalSize").toDouble());
        for (int index = 0; index < count; ++index)
        {
            QObject *panelNode = named(QStringLiteral("mesh-stand-panel-%1").arg(index));
            QObject *stand = named(QStringLiteral("mesh-pedestal-%1").arg(index));
            QObject *entryNode = named(QStringLiteral("mesh-entry-%1").arg(index));
            QVERIFY(panelNode && stand && entryNode);
            QCOMPARE(panelNode->property("scale").value<QVector3D>(), QVector3D(1, 1, 1));
            QCOMPARE(panelNode->property("x").toDouble(), 0.0);
            QCOMPARE(panelNode->property("y").toDouble(), 0.0);
            QVERIFY(near(panelNode->property("rotation").value<QQuaternion>(),
                         entryNode->property("panelStandRotation").value<QQuaternion>()));
            QCOMPARE(stand->property("eulerRotation").value<QVector3D>(), QVector3D(0, 0, 0));
        }
        apply({{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
               {QStringLiteral("pedestalFacing"), QStringLiteral("viewer")}});
        for (int index = 0; index < count; ++index)
        {
            QObject *frame = named(QStringLiteral("mesh-stand-frame-%1").arg(index));
            QObject *entryNode = named(QStringLiteral("mesh-entry-%1").arg(index));
            QVERIFY(frame && entryNode);
            QCOMPARE(frame->property("scale").value<QVector3D>(), QVector3D(1, 1, 1));
            const QQuaternion turn = plainValue(entryNode->property("sightTurn")).toMap()
                .value(QStringLiteral("turn")).value<QQuaternion>();
            QVERIFY(!near(turn, QQuaternion()));
            QVERIFY(near(frame->property("rotation").value<QQuaternion>(),
                         turn * entryNode->property("facing").value<QQuaternion>()));
        }
        QCOMPARE(renderer->property("edgeStandFit").toDouble(), 1.0);
        return;
    }

    // A folder opened on an edge panel or a bar stands its children on
    // stands seen as the panel's own are: the scene says at what angle, in
    // whole degrees.
    const QVariant axisTilt = renderer->property("pedestalAxisTilt");
    QVERIFY(axisTilt.isValid());
    QTRY_VERIFY(std::isfinite(scene->property("standSeenAngle").toDouble()));
    QCOMPARE(scene->property("standSeenAngle").toDouble(),
             double(qRound(renderer->property("pedestalAxisTilt").toDouble())));

    // Away from the screen's edge on the screen (y down), and along the row.
    const QPointF away = edge == QStringLiteral("top") ? QPointF(0, 1)
        : edge == QStringLiteral("bottom") ? QPointF(0, -1)
        : edge == QStringLiteral("left") ? QPointF(1, 0) : QPointF(-1, 0);
    const QPointF row = standing ? QPointF(0, 1) : QPointF(1, 0);
    const auto along = [](const QPointF &direction, const QPointF &point) {
        return direction.x() * point.x() + direction.y() * point.y();
    };
    const auto projected = [&](const QVector3D &point) {
        QVariant value;
        QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
            Q_ARG(QVariant, QVariant::fromValue(point)));
        const QVector3D seen = plainValue(value).value<QVector3D>();
        return QPointF(seen.x(), seen.y());
    };
    // Every point of a stand as drawn, on the screen.
    const auto hull = [&](int index, bool facing) {
        QList<QPointF> points;
        QObject *node = named(QString::fromLatin1(facing ? "mesh-pedestal-facing-%1" : "mesh-pedestal-%1").arg(index));
        if (!node) return points;
        const QMatrix4x4 transform = node->property("sceneTransform").value<QMatrix4x4>();
        const QVariantList positions = plainValue(renderer->property("pedestalShownMesh")).toMap()
            .value(QStringLiteral("positions")).toList();
        for (const QVariant &vertex : positions)
        {
            const QVariantList p = vertex.toList();
            if (p.size() < 3) continue;
            points.append(projected(transform.map(QVector3D(p.at(0).toFloat(), p.at(1).toFloat(), p.at(2).toFloat()))));
        }
        return points;
    };
    const auto spread = [&along](const QList<QPointF> &points, const QPointF &direction) {
        double low = std::numeric_limits<double>::max(), high = -low;
        for (const QPointF &point : points)
        {
            low = std::min(low, along(direction, point));
            high = std::max(high, along(direction, point));
        }
        return std::make_pair(low, high);
    };
    const auto square = [&](int index) {
        const QVariantMap rect = plainValue(renderer->property("projectedEntryGeometry")).toList().value(index).toMap();
        return QRectF(rect.value(QStringLiteral("x")).toDouble(), rect.value(QStringLiteral("y")).toDouble(),
                      rect.value(QStringLiteral("width")).toDouble(), rect.value(QStringLiteral("height")).toDouble());
    };
    const auto corners = [](const QRectF &rect) {
        return QList<QPointF>{rect.topLeft(), rect.topRight(), rect.bottomLeft(), rect.bottomRight()};
    };
    // The plate as drawn: its box's corners, projected.
    const auto plate = [&]() {
        QList<QPointF> points;
        QObject *platform = named(QStringLiteral("mesh-platform"));
        const QVariantList box = plainValue(renderer->property("platformBox")).toList();
        if (!platform || box.size() != 6) return points;
        const QMatrix4x4 transform = platform->property("sceneTransform").value<QMatrix4x4>();
        for (int corner = 0; corner < 8; ++corner)
            points.append(projected(transform.map(QVector3D(box.at(corner & 1 ? 3 : 0).toFloat(),
                box.at(corner & 2 ? 4 : 1).toFloat(), box.at(corner & 4 ? 5 : 2).toFloat()))));
        return points;
    };
    const auto normalOf = [&](QObject *node) {
        const QMatrix3x3 matrix = node->property("sceneTransform").value<QMatrix4x4>().normalMatrix();
        return QVector3D(matrix(0, 2), matrix(1, 2), matrix(2, 2)).normalized();
    };
    const auto check = [&](const QString &what, bool facingStands, bool shapes, bool lying, bool fitted) {
        const QRectF drawn = renderer->property("drawnBounds").toRectF();
        const QList<QPointF> platePoints = plate();
        QVERIFY2(!platePoints.isEmpty(), qPrintable(what + ": the plate is measured"));
        const auto plateAlong = spread(platePoints, row);
        const auto plateAway = spread(platePoints, away);
        QList<double> widths;
        for (int index = 0; index < count; ++index)
        {
            const QList<QPointF> points = hull(index, facingStands);
            QVERIFY2(!points.isEmpty(), qPrintable(what + QStringLiteral(": stand %1 is measured").arg(index)));
            const QRectF icon = square(index);
            const auto rowSpan = spread(points, row);
            const auto awaySpan = spread(points, away);
            widths.append(rowSpan.second - rowSpan.first);
            // The stand stands under its icon along the row.
            const double middle = (rowSpan.first + rowSpan.second) / 2;
            QVERIFY2(std::abs(middle - along(row, icon.center())) < 0.1 * icon.width(),
                     qPrintable(what + QStringLiteral(": stand %1's middle lies %2 px from its icon along the row")
                         .arg(index).arg(middle - along(row, icon.center()))));
            // The icon floats past it away from the screen's edge.
            const double standMiddle = (awaySpan.first + awaySpan.second) / 2;
            QVERIFY2(along(away, icon.center()) - standMiddle > 0.5 * icon.width(),
                     qPrintable(what + QStringLiteral(": icon %1 lies %2 px past its stand's middle")
                         .arg(index).arg(along(away, icon.center()) - standMiddle)));
            double nearSide = std::numeric_limits<double>::max();
            for (const QPointF &corner : corners(icon))
                nearSide = std::min(nearSide, along(away, corner));
            QVERIFY2(nearSide >= awaySpan.second - 0.07 * icon.width(),
                     qPrintable(what + QStringLiteral(": icon %1's near side %2 against its stand's far side %3")
                         .arg(index).arg(nearSide).arg(awaySpan.second)));
            if (edge == QStringLiteral("top"))
                QVERIFY2(icon.top() >= spread(platePoints, QPointF(0, 1)).first - 1,
                         qPrintable(what + QStringLiteral(": icon %1 stays on the screen").arg(index)));
            QVERIFY2(drawn.adjusted(-1, -1, 1, 1).contains(icon),
                     qPrintable(what + QStringLiteral(": icon %1 is drawn whole").arg(index)));
            for (const QPointF &point : points)
                QVERIFY2(drawn.adjusted(-1, -1, 1, 1).contains(point),
                         qPrintable(what + QStringLiteral(": stand %1 is drawn whole").arg(index)));
            QVERIFY2(rowSpan.first >= plateAlong.first - 2 && rowSpan.second <= plateAlong.second + 2,
                     qPrintable(what + QStringLiteral(": stand %1 stays within the plate's ends").arg(index)));
            if (fitted)
                QVERIFY2(awaySpan.second - awaySpan.first <= plateAway.second - plateAway.first + 2,
                         qPrintable(what + QStringLiteral(": stand %1 is %2 px deep on a %3 px plate").arg(index)
                             .arg(awaySpan.second - awaySpan.first).arg(plateAway.second - plateAway.first)));
            if (lying)
            {
                QObject *stand = named(QStringLiteral("mesh-pedestal-%1").arg(index));
                QObject *platform = named(QStringLiteral("mesh-platform"));
                const double angle = qRadiansToDegrees(std::acos(std::clamp(
                    double(QVector3D::dotProduct(normalOf(stand), normalOf(platform))), -1.0, 1.0)));
                QVERIFY2(angle < 1, qPrintable(what + QStringLiteral(": stand %1's top lies %2 degrees off the plate")
                    .arg(index).arg(angle)));
            }
        }
        if (shapes)
        {
            const auto [low, high] = std::minmax_element(widths.cbegin(), widths.cend());
            QVERIFY2(*high / std::max(1e-6, *low) <= 1.05, qPrintable(what + QStringLiteral(
                ": stands are drawn %1 to %2 px wide").arg(*low).arg(*high)));
        }
    };

    // A: discs lying on the plate, Size 1, at three tilts.
    for (const int tilt : {25, 60, -35})
    {
        apply({{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
               {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")}, {QStringLiteral("scene3DCameraPitch"), tilt}});
        check(QStringLiteral("disc at Tilt %1").arg(tilt), false, true, true, false);
    }
    // B: columns lying on the plate.
    for (const int tilt : {25, 60})
    {
        apply({{QStringLiteral("pedestalShape"), QStringLiteral("column")},
               {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")}, {QStringLiteral("scene3DCameraPitch"), tilt}});
        check(QStringLiteral("column at Tilt %1").arg(tilt), false, true, true, false);
    }
    // C: discs facing the viewer.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
           {QStringLiteral("pedestalFacing"), QStringLiteral("viewer")}, {QStringLiteral("scene3DCameraPitch"), 25}});
    check(QStringLiteral("disc facing the viewer"), true, true, false, false);
    // D: a large disc fits the thin plate.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("disc")}, {QStringLiteral("pedestalSize"), 2},
           {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")}, {QStringLiteral("scene3DCameraPitch"), 25}});
    check(QStringLiteral("disc at Size 2"), false, true, true, true);
    // F: Auto stands level, away from the edge, at every tilt, and flattens
    // with the panel: never seen rounder on a panel tilted further.
    double roundest = 1;
    for (const int tilt : {0, 25, -40, 45, 60})
    {
        apply({{QStringLiteral("pedestalShape"), QStringLiteral("disc")},
               {QStringLiteral("pedestalFacing"), QStringLiteral("auto")}, {QStringLiteral("scene3DCameraPitch"), tilt}});
        const QVector3D axis = renderer->property("pedestalAxis").value<QVector3D>();
        const QVector2D way = renderer->property("edgeHologramWay").value<QVector2D>();
        QVERIFY(!renderer->property("pedestalOnPanel").toBool());
        QVERIFY2(axis.x() * way.x() + axis.y() * way.y() > 0.9, qPrintable(QStringLiteral(
            "an Auto stand at Tilt %1 leans away from the edge: %2").arg(tilt).arg(axis.x() * way.x() + axis.y() * way.y())));
        QVERIFY2(axis.z() < roundest && axis.z() > 0.1, qPrintable(QStringLiteral(
            "an Auto stand at Tilt %1 is seen %2 as high as wide, at the tilt before it %3").arg(tilt).arg(axis.z()).arg(roundest)));
        roundest = axis.z();
        check(QStringLiteral("disc with Auto facing at Tilt %1").arg(tilt), true, true, false, false);
    }

    // G: Auto stands are columns as tall as Pedestal height sets: taller,
    // they reach further from the screen's edge, under their icons all the
    // same: each icon clears its stand as the near camera sees it, which an
    // outline measured as from far away missed for a tall stand. With
    // ARCHDOCK_SCENE_EVIDENCE_DIR set, the tall stands are pictured first.
    const QString standPictures = qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR");
    const auto picture = [&](const QString &name) {
        if (!standPictures.isEmpty())
            window.grabWindow().save(QDir(standPictures).filePath(QStringLiteral("%1-%2.png").arg(name, edge)));
    };
    const auto reaches = [&]() {
        QList<double> spans;
        for (int index = 0; index < count; ++index)
        {
            const auto span = spread(hull(index, false), away);
            spans.append(span.second - span.first);
        }
        return spans;
    };
    // A column at its greatest Thickness, lying on the plate, reaches far
    // toward the near camera, and clears its icon.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("column")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("pedestalThickness"), 4.0}});
    picture(QStringLiteral("p6-stands-column-thickness-4"));
    check(QStringLiteral("column at Thickness 4"), false, true, true, false);
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("auto")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("scene3DIconElevation"), 0.3}});
    check(QStringLiteral("Auto at 0.3"), false, true, true, false);
    const QList<double> shortColumns = reaches();
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("auto")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("scene3DIconElevation"), 1.2}});
    picture(QStringLiteral("p6-stands-auto-1.2"));
    check(QStringLiteral("Auto at 1.2"), false, true, true, false);
    const QList<double> tallColumns = reaches();
    // Taller than 1.2 the near camera would show a spike running off the
    // screen: a column saved taller (on a free panel, say) stands 1.2 tall.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("auto")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("scene3DIconElevation"), 2.0}});
    picture(QStringLiteral("p6-stands-auto-2"));
    check(QStringLiteral("Auto at 2"), false, true, true, false);
    const QList<double> savedTaller = reaches();
    if (QTest::currentTestFailed())
        return;
    for (int index = 0; index < count; ++index)
    {
        QVERIFY2(tallColumns.at(index) - shortColumns.at(index) > 0.25 * square(index).width(),
                 qPrintable(QStringLiteral("Auto stand %1 reaches %2 px at 0.3 and %3 px at 1.2")
                     .arg(index).arg(shortColumns.at(index)).arg(tallColumns.at(index))));
        QVERIFY2(std::abs(savedTaller.at(index) - tallColumns.at(index)) <= 1,
                 qPrintable(QStringLiteral("Auto stand %1 saved at 2 reaches %2 px, at 1.2 %3 px")
                     .arg(index).arg(savedTaller.at(index)).arg(tallColumns.at(index))));
    }
    printf("Auto stands (%s): %.1f px at 0.3, %.1f px at 1.2\n", qPrintable(edge), shortColumns.value(0),
           tallColumns.value(0));
    // E: holograms on stands; the light leaves the lens as drawn.
    for (const QString &shape : {QStringLiteral("column"), QStringLiteral("projector")})
    {
        for (const int tilt : {35, -35})
        {
            apply({{QStringLiteral("pedestalShape"), shape}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
                   {QStringLiteral("scene3DCameraPitch"), tilt}, {QStringLiteral("hologramIcons"), true},
                   {QStringLiteral("hologramIconTurning"), QStringLiteral("still")},
                   {QStringLiteral("hologramIconFloat"), false}});
            const QString what = QStringLiteral("%1 with a hologram at Tilt %2").arg(shape).arg(tilt);
            for (int index = 0; index < count; ++index)
            {
                QObject *lens = named(QStringLiteral("mesh-hologram-opening-panel-%1").arg(index));
                QObject *light = named(QStringLiteral("mesh-hologram-light-%1").arg(index));
                QVERIFY2(lens && light && light->property("visible").toBool(), qPrintable(what + ": the light is shown"));
                const QPointF lensPoint = projected(lens->property("scenePosition").value<QVector3D>());
                QVector3D start, end, left, right;
                QVERIFY(QMetaObject::invokeMethod(light, "mapPositionToScene", Q_RETURN_ARG(QVector3D, start),
                                                  Q_ARG(QVector3D, QVector3D(0, -50, 0))));
                QVERIFY(QMetaObject::invokeMethod(light, "mapPositionToScene", Q_RETURN_ARG(QVector3D, end),
                                                  Q_ARG(QVector3D, QVector3D(0, 50, 0))));
                QVERIFY(QMetaObject::invokeMethod(light, "mapPositionToScene", Q_RETURN_ARG(QVector3D, left),
                                                  Q_ARG(QVector3D, QVector3D(-50, -50, 0))));
                QVERIFY(QMetaObject::invokeMethod(light, "mapPositionToScene", Q_RETURN_ARG(QVector3D, right),
                                                  Q_ARG(QVector3D, QVector3D(50, -50, 0))));
                const QPointF from = projected(start), to = projected(end);
                const QPointF leftPoint = projected(left), rightPoint = projected(right);
                QVERIFY2(QLineF(lensPoint, from).length() <= 2, qPrintable(what + QStringLiteral(
                    ": light %1 starts %2 px from its lens").arg(index).arg(QLineF(lensPoint, from).length())));
                const QPointF middle = (leftPoint + rightPoint) / 2;
                QVERIFY2(QLineF(middle, from).length() <= 2,
                         qPrintable(what + QStringLiteral(": light %1 starts square across its lens").arg(index)));
                const QLineF width(leftPoint, rightPoint), run(from, to);
                const double turn = std::abs(std::fmod(std::abs(width.angleTo(run)), 180.0) - 90);
                QVERIFY2(turn <= 3, qPrintable(what + QStringLiteral(": light %1 is %2 degrees off square").arg(index).arg(turn)));
                const QRectF icon = square(index);
                const QPointF gap = icon.center() - lensPoint;
                const QPointF acrossWay(away.y(), -away.x());
                QVERIFY2(along(away, gap) > 0.6 * icon.width(),
                         qPrintable(what + QStringLiteral(": icon %1 floats %2 px past its lens").arg(index).arg(along(away, gap))));
                QVERIFY2(std::abs(along(acrossWay, gap)) < 0.2 * icon.width(),
                         qPrintable(what + QStringLiteral(": icon %1 lies %2 px aside of its lens").arg(index)
                             .arg(along(acrossWay, gap))));
                const double reach = along(away, to - lensPoint);
                QVERIFY2(reach > along(away, gap) - 0.4 * icon.width() && reach < along(away, gap) + 0.1 * icon.width(),
                         qPrintable(what + QStringLiteral(": light %1 reaches %2 px, its icon's middle lies %3 px on")
                             .arg(index).arg(reach).arg(along(away, gap))));
            }
        }
    }

    // H, last, since an Orb reaching the camera leaves the view at its
    // largest for a while. A tall stand's own motion moves the stand, not its
    // icon: the icon is held clear of the stand's highest bob.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("auto")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("scene3DIconElevation"), 1.2},
           {QStringLiteral("pedestalAnimation"), QStringLiteral("bob")}});
    // Each stand bobs at its own moment, nearer the camera or not: their
    // widths as seen differ while they move.
    check(QStringLiteral("Auto at 1.2, bobbing"), false, false, false, false);
    const QRectF still = square(0);
    const auto standNow = [&]() { return spread(hull(0, false), away); };
    const auto bobFrom = standNow();
    bool standMoved = false;
    for (int sample = 0; sample < 12; ++sample)
    {
        QTest::qWait(90);
        QVERIFY2(QLineF(square(0).center(), still.center()).length() < 0.5,
                 qPrintable(QStringLiteral("a bobbing stand's icon moved from (%1, %2) to (%3, %4)")
                     .arg(still.center().x()).arg(still.center().y()).arg(square(0).center().x())
                     .arg(square(0).center().y())));
        standMoved = standMoved || std::abs(standNow().second - bobFrom.second) > 0.5;
    }
    QVERIFY2(standMoved, "the stand bobs");
    // Float turns the stands slowly on, a whole turn round, instead of
    // jumping back after a quarter of one.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("hexagon")},
           {QStringLiteral("pedestalAnimation"), QStringLiteral("float")},
           {QStringLiteral("pedestalAnimationSpeed"), 5.0}});
    QTRY_VERIFY2_WITH_TIMEOUT(renderer->property("pedestalTurn").toDouble() > 100,
                              "a floating stand turns past a quarter turn", 10000);
    // A stand reaching almost to the near camera (an Orb at its greatest
    // Thickness) cannot be measured as seen: its icon keeps to the panel,
    // where its outline from far away puts it, instead of being thrown far
    // out into the screen.
    apply({{QStringLiteral("pedestalShape"), QStringLiteral("orb")}, {QStringLiteral("pedestalFacing"), QStringLiteral("on-panel")},
           {QStringLiteral("scene3DCameraPitch"), 25}, {QStringLiteral("pedestalThickness"), 4.0},
           {QStringLiteral("pedestalAnimation"), QStringLiteral("none")}});
    picture(QStringLiteral("p6-stands-orb-thickness-4"));
    {
        const auto plateAway = spread(plate(), away);
        const QRectF icon = square(0);
        QVERIFY2(along(away, icon.center()) - plateAway.second < 3 * icon.width(),
                 qPrintable(QStringLiteral("an Orb at Thickness 4 puts its icon %1 px past the plate")
                     .arg(along(away, icon.center()) - plateAway.second)));
    }
}

void RendererCapabilityTest::clearPicturePartsDoNotGlow()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Only the real RHI scene draws a glow.
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader")));
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // A picture whose corners are fully clear, half of it half clear. In the
    // first four views a flat icon and a lit tile in Qt's own material and in
    // the scene's; in the last three, under the panel's glow, the scene's flat
    // icon, its tile and a solid surface that wears the picture in Qt's own
    // material, which works out no colour at all in the clear corners.
    component.setData(R"(
        import QtQuick
        import QtQuick3D
        Item {
            id: root
            width: 910; height: 120
            Item {
                id: art
                width: 64; height: 64
                Rectangle { x: 8; y: 8; width: 48; height: 24; color: "#3080c0"; opacity: 0.5 }
                Rectangle { x: 8; y: 32; width: 48; height: 24; radius: 8; color: "#c04030" }
            }
            ShaderEffectSource {
                id: sheet
                width: 64; height: 64
                sourceItem: art
                hideSource: true
                visible: false
                mipmap: true
            }
            Repeater {
                model: 7
                View3D {
                    id: view
                    required property int index
                    x: index * 130; width: 120; height: 120
                    camera: eye
                    environment: index < 4 ? plain : lit
                    SceneEnvironment { id: plain; backgroundMode: SceneEnvironment.Transparent }
                    SceneEnvironment {
                        id: lit
                        backgroundMode: SceneEnvironment.Transparent
                        tonemapMode: SceneEnvironment.TonemapModeNone
                        effects: PanelGlow { levels: 6 }
                    }
                    PerspectiveCamera { id: eye; z: 300 }
                    DirectionalLight { brightness: 0.4; eulerRotation: Qt.vector3d(-35, -35, 0) }
                    Texture { id: texture; sourceItem: sheet; generateMipmaps: true; mipFilter: Texture.Linear }
                    property Material builtInIcon: PrincipledMaterial {
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        baseColorMap: texture
                    }
                    property Material icon: PanelScene3D.PictureCard {
                        picture.texture: texture
                        unlit: 1; own: 1; specularAmount: 0
                    }
                    property Material builtInTile: PrincipledMaterial {
                        alphaMode: PrincipledMaterial.Blend
                        baseColorMap: texture
                        baseColor: "#e0d0b0"; metalness: 0.3; roughness: 0.4; opacity: 0.8
                    }
                    property Material tile: PanelScene3D.PictureCard {
                        picture.texture: texture
                        surfaceColour: "#e0d0b0"; metalness: 0.3; roughness: 0.4; surfaceOpacity: 0.8
                    }
                    property Material solid: PrincipledMaterial {
                        lighting: PrincipledMaterial.NoLighting
                        baseColorMap: texture
                    }
                    Model {
                        source: "#Rectangle"
                        materials: [[view.builtInIcon, view.icon, view.builtInTile, view.tile,
                                     view.icon, view.tile, view.solid][view.index]]
                    }
                }
            }
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d/ClearPartsConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#203040")));
    std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(910, 120);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(1500);
    const QImage frame = window.grabWindow();
    const qreal ratio = frame.devicePixelRatio();
    const auto at = [&](int view, int x, int y) {
        return QColor(frame.pixel(qRound((view * 130 + x) * ratio), qRound(y * ratio)));
    };
    const auto apart = [](const QColor &a, const QColor &b) {
        return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
    };
    // Each card looks as in Qt's own material, all over.
    for (const int own : {1, 3})
    {
        int worst = 0, drawn = 0;
        for (int y = 2; y < 118; ++y)
            for (int x = 2; x < 118; ++x)
            {
                worst = std::max(worst, apart(at(own, x, y), at(own - 1, x, y)));
                drawn += apart(at(own, x, y), QColor(QStringLiteral("#203040"))) > 12 ? 1 : 0;
            }
        QVERIFY2(drawn > 200, qPrintable(QStringLiteral("card %1 is drawn (%2 px)").arg(own).arg(drawn)));
        QVERIFY2(worst <= 6, qPrintable(QStringLiteral("card %1 differs from Qt's own by %2/255").arg(own).arg(worst)));
    }
    // Nothing here is brighter than white: beside the picture it stays dark.
    for (const int view : {4, 5, 6})
        QVERIFY2(apart(at(view, 6, 6), QColor(QStringLiteral("#203040"))) <= 6, qPrintable(QStringLiteral(
            "view %1: the clear parts of a picture shine: %2 beside it").arg(view).arg(at(view, 6, 6).name())));
}

void RendererCapabilityTest::aGlowSwitchedOnAgainIsItself()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Only the real RHI scene draws a glow.
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // Beside PanelGlow.qml, as a glow's shader is found from the file that
    // makes the glow.
    component.setData(R"(
        import QtQuick
        import QtQuick3D
        Item {
            id: root
            property bool glows: true
            property int round: 0
            width: 660; height: 200
            Repeater {
                model: 3
                View3D {
                    id: view
                    required property int index
                    x: index * 220; width: 200; height: 200
                    camera: eye
                    environment: root.glows || (root.round + index) % 3 === 0 ? lit : plain
                    SceneEnvironment { id: plain; backgroundMode: SceneEnvironment.Transparent }
                    SceneEnvironment {
                        id: lit
                        backgroundMode: SceneEnvironment.Transparent
                        tonemapMode: SceneEnvironment.TonemapModeNone
                        effects: PanelGlow { levels: 3 + (root.round * 2 + view.index) % 5 }
                    }
                    PerspectiveCamera { id: eye; z: 300 }
                    Model {
                        source: "#Rectangle"
                        scale: Qt.vector3d(0.9, 0.9, 1)
                        materials: PrincipledMaterial {
                            lighting: PrincipledMaterial.NoLighting
                            baseColor: "#a0a0a0"
                        }
                    }
                }
            }
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d/GlowAgainConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(Qt::black);
    std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(660, 200);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTest::qWait(500);
    for (int round = 0; round < 40; ++round)
    {
        scene->setProperty("glows", false);
        QTest::qWait(40);
        scene->setProperty("round", round);
        scene->setProperty("glows", true);
        QTest::qWait(60);
        const QImage frame = window.grabWindow();
        const qreal ratio = frame.devicePixelRatio();
        for (int view = 0; view < 3; ++view)
        {
            const auto red = [&](int x) { return qRed(frame.pixel(qRound((view * 220 + x) * ratio), qRound(100 * ratio))); };
            QVERIFY2(red(20) <= 8, qPrintable(QStringLiteral("round %1, view %2: light %3 beside a plain square")
                .arg(round).arg(view).arg(red(20))));
            QVERIFY2(qAbs(red(100) - 160) <= 6, qPrintable(QStringLiteral("round %1, view %2: a square of 160 is drawn %3")
                .arg(round).arg(view).arg(red(100))));
        }
    }
}

void RendererCapabilityTest::freeIconsStandUprightOnEveryTilt()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Icons and stands are drawn in 3D only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_DECORATIONS"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_DECORATIONS).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const int count = 8;
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            property real tilt: 10
            property string worn: "none"
            panelDefinition: ({rendererTier: "true3d", layout: "circular", layoutRadius: 150, iconSize: 48,
                               layoutPadding: 10, appearance: "glass", scene3DQuality: "high",
                               scene3DCameraPitch: tilt, scene3DTransitions: false, panelRotationMode: "none",
                               iconTilesEnabled: true, iconTileMode: "custom", iconShape: "circle",
                               scene3DIconSolid: true, scene3DIconDepth: 0.6, scene3DIconTurn: 0,
                               pedestalShape: "disc", pedestalMaterial: "metallic", panelDecoration: worn})
            entryDelegateContext: ({hostKind: "free"})
            orderedEntries: Array.from({length: 8}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/UprightConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), count);
    const auto named = [&](const char *name, int index) {
        return renderer->findChild<QObject *>(QString::fromLatin1(name).arg(index));
    };
    const auto seenAt = [&](QObject *node, const QVector3D &local) {
        QVector3D scenePoint;
        QMetaObject::invokeMethod(node, "mapPositionToScene", Q_RETURN_ARG(QVector3D, scenePoint),
                                  Q_ARG(QVector3D, local));
        QVariant value;
        QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
            Q_ARG(QVariant, QVariant::fromValue(scenePoint)));
        const QVector3D seen = plainValue(value).value<QVector3D>();
        return QPointF(seen.x(), seen.y());
    };
    const auto distance = [](const QPointF &a, const QPointF &b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); };

    for (const QString &worn : {QStringLiteral("none"), QStringLiteral("collective-hull")})
    {
        scene->setProperty("worn", worn);
        const bool decorated = worn != QStringLiteral("none");
        QTRY_COMPARE_WITH_TIMEOUT(renderer->property("decorationShown").toBool(), decorated, 20000);
        // The panel's highest point over its own plane.
        double top = renderer->property("platformTop").toDouble();
        if (decorated)
        {
            auto *decoration = renderer->findChild<QObject *>(QStringLiteral("mesh-platform-decoration-node"));
            QVERIFY(decoration);
            QTRY_COMPARE(plainValue(decoration->property("box")).toList().size(), 6);
            top += plainValue(decoration->property("box")).toList().at(5).toDouble()
                * renderer->property("platformThickness").toDouble();
        }
        for (const int tilt : {10, 30, -30, 62})
        {
            scene->setProperty("tilt", tilt);
            QTest::qWait(600);
            const QString what = QStringLiteral("%1 at tilt %2").arg(worn).arg(tilt);
            // Level on a panel seen from well above, lying on one tilted back.
            const bool lying = renderer->property("pedestalOnPanel").toBool();
            QCOMPARE(lying, tilt == 62);
            const QVariantList mesh = plainValue(renderer->property("pedestalShownMesh")).toMap()
                .value(QStringLiteral("positions")).toList();
            QVERIFY(!mesh.isEmpty());
            double flattest = 1, roundest = 0;
            for (int index = 0; index < count; ++index)
            {
                QObject *entryNode = named("mesh-entry-%1", index);
                QObject *body = named("mesh-icon-body-%1", index);
                QObject *solid = named("mesh-icon-solid-%1", index);
                QObject *rest = named("mesh-icon-rest-picture-%1", index);
                QObject *anchor = named("mesh-input-anchor-%1", index);
                QObject *stand = named(lying ? "mesh-pedestal-%1" : "mesh-pedestal-facing-%1", index);
                QVERIFY(entryNode && body && solid && rest && anchor && stand);
                QTRY_VERIFY(solid->property("visible").toBool());
                const QString icon = QStringLiteral("%1, icon %2: ").arg(what).arg(index);
                // Each line through the icon along its depth is seen as one point.
                const double size = entryNode->property("size").toDouble();
                const QPointF bodyMiddle = seenAt(body, QVector3D(0, size / 2, 0.01 * size));
                const QPointF solidMiddle = seenAt(solid, QVector3D(0, 0, 0));
                for (const float sign : {1.0f, -1.0f})
                {
                    const double bodySide = distance(bodyMiddle, seenAt(body, QVector3D(0, size / 2, (0.01 + sign * 0.6) * size)));
                    const double solidSide = distance(solidMiddle, seenAt(solid, QVector3D(0, 0, sign * 30)));
                    QVERIFY2(bodySide <= 0.75 && solidSide <= 0.75, qPrintable(icon
                        + QStringLiteral("seen from its side by %1 and %2 px").arg(bodySide).arg(solidSide)));
                }
                // Lifted clear of the panel, it is still where the pointer looks for it.
                const double moved = distance(seenAt(rest, QVector3D(0, 0, 0)), seenAt(anchor, QVector3D(0, 0, 0)));
                QVERIFY2(moved <= 0.5, qPrintable(icon + QStringLiteral("drawn %1 px from its place").arg(moved)));
                // Its stand's foot, a circle: how flat it is seen and how level.
                QPolygonF ring;
                for (int step = 0; step < 48; ++step)
                    ring << seenAt(stand, QVector3D(std::cos(step * M_PI / 24), std::sin(step * M_PI / 24), 0));
                const auto [left, right] = std::minmax_element(ring.cbegin(), ring.cend(),
                    [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
                const QRectF box = ring.boundingRect();
                flattest = std::min(flattest, box.height() / box.width());
                roundest = std::max(roundest, box.height() / box.width());
                QVERIFY2(std::abs(left->y() - right->y()) <= 0.1 * box.width(), qPrintable(icon
                    + QStringLiteral("its stand slants by %1 of %2 px").arg(right->y() - left->y()).arg(box.width())));
                // Nothing of the icon or its stand is inside the panel.
                const auto heightOf = [&](QObject *node, const QVector3D &local) {
                    QVector3D scenePoint, own;
                    QMetaObject::invokeMethod(node, "mapPositionToScene", Q_RETURN_ARG(QVector3D, scenePoint),
                                              Q_ARG(QVector3D, local));
                    QMetaObject::invokeMethod(entryNode, "mapPositionFromScene", Q_RETURN_ARG(QVector3D, own),
                                              Q_ARG(QVector3D, scenePoint));
                    return entryNode->property("position").value<QVector3D>().z() + own.z();
                };
                double lowest = std::numeric_limits<double>::infinity();
                for (const QVariant &vertex : mesh)
                {
                    const QVariantList p = vertex.toList();
                    lowest = std::min(lowest, double(heightOf(stand,
                        QVector3D(p.at(0).toFloat(), p.at(1).toFloat(), p.at(2).toFloat()))));
                }
                for (const float x : {-50.0f, 50.0f})
                    for (const float y : {-50.0f, 50.0f})
                        lowest = std::min(lowest, double(heightOf(rest, QVector3D(x, y, 0))));
                QVERIFY2(lowest >= top - 0.5, qPrintable(icon
                    + QStringLiteral("reaches %1 px into the panel").arg(top - lowest)));
            }
            qInfo().noquote() << QStringLiteral("Upright: %1 stands %2 to %3 as high as wide")
                .arg(what).arg(flattest, 0, 'f', 3).arg(roundest, 0, 'f', 3);
            QVERIFY2(roundest <= 1.25 * flattest, qPrintable(what
                + QStringLiteral(": stands seen from %1 to %2 as high as wide").arg(flattest).arg(roundest)));
            if (!lying)
                QVERIFY2(roundest < 0.45, qPrintable(what + QStringLiteral(": stands are not level (%1)").arg(roundest)));
        }
    }
}

void RendererCapabilityTest::edgeIconsAreSeenStraightOn_data()
{
    QTest::addColumn<QString>("edge");
    for (const char *edge : {"top", "bottom", "left", "right"})
        QTest::newRow(edge) << QString::fromLatin1(edge);
}

void RendererCapabilityTest::edgeIconsAreSeenStraightOn()
{
    QFETCH(QString, edge);
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // A 3D edge panel is drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader|Binding loop")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    const bool standing = edge == QStringLiteral("left") || edge == QStringLiteral("right");
    const int count = 11, middleIndex = 5;
    const auto definition = [&](double tilt, const QVariantMap &extra) {
        QVariantMap made{{QStringLiteral("rendererTier"), QStringLiteral("true3d")},
            {QStringLiteral("layout"), standing ? QStringLiteral("vertical") : QStringLiteral("horizontal")},
            {QStringLiteral("edge"), standing ? QStringLiteral("left") : QStringLiteral("bottom")},
            {QStringLiteral("screenEdge"), edge}, {QStringLiteral("iconSize"), 40}, {QStringLiteral("layoutPadding"), 10},
            {QStringLiteral("appearance"), QStringLiteral("glass")}, {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
            {QStringLiteral("scene3DTransitions"), false}, {QStringLiteral("scene3DCameraPitch"), tilt},
            {QStringLiteral("iconTilesEnabled"), true}, {QStringLiteral("iconTileMode"), QStringLiteral("custom")},
            {QStringLiteral("iconShape"), QStringLiteral("circle")}, {QStringLiteral("scene3DIconSolid"), true},
            {QStringLiteral("scene3DIconDepth"), 0.6}, {QStringLiteral("scene3DIconTurn"), 0}};
        for (auto it = extra.cbegin(); it != extra.cend(); ++it)
            made.insert(it.key(), it.value());
        return made;
    };
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            required property string glyph
            entryDelegateContext: ({hostKind: "native"})
            panelThickness: 64
            orderedEntries: Array.from({length: 11}, function(unused, index) {
                return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyph}
            })
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/EdgeStraightOnConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), proceduralLookTheme()},
        {QStringLiteral("panelDefinition"), definition(25, {})},
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(scene);
    scene->setParentItem(window.contentItem());
    scene->setSize(standing ? QSizeF(96, 720) : QSizeF(720, 96));
    scene->setPosition(QPointF(120, 120));
    window.resize(qCeil(scene->width()) + 240, qCeil(scene->height()) + 240);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    auto *renderer = objectValue(scene->property("activeSurfaceRenderer"));
    QVERIFY(renderer);
    QTRY_COMPARE(plainValue(renderer->property("projectedEntryGeometry")).toList().size(), count);
    const auto named = [&](const QString &name) { return renderer->findChild<QObject *>(name); };
    const auto projected = [&](const QVector3D &point) {
        QVariant value;
        QMetaObject::invokeMethod(renderer, "projectScenePoint", Q_RETURN_ARG(QVariant, value),
            Q_ARG(QVariant, QVariant::fromValue(point)));
        const QVector3D seen = plainValue(value).value<QVector3D>();
        return QPointF(seen.x(), seen.y());
    };
    const auto seenAt = [&](QObject *node, const QVector3D &local) {
        QVector3D scenePoint;
        QMetaObject::invokeMethod(node, "mapPositionToScene", Q_RETURN_ARG(QVector3D, scenePoint),
                                  Q_ARG(QVector3D, local));
        return projected(scenePoint);
    };
    const auto distance = [](const QPointF &a, const QPointF &b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); };
    const auto meshPoints = [](QObject *entryNode) {
        return plainValue(entryNode->property("bubbleMesh")).toMap().value(QStringLiteral("positions")).toList();
    };

    for (const int tilt : {25, 60, -35})
    {
        scene->setProperty("panelDefinition", definition(tilt, {}));
        QTest::qWait(600);
        const QString what = QStringLiteral("Tilt %1").arg(tilt);
        QTRY_VERIFY_WITH_TIMEOUT([&]() {
            for (int index = 0; index < count; ++index)
            {
                QObject *bubble = named(QStringLiteral("mesh-tile-bubble-%1").arg(index));
                QObject *solid = named(QStringLiteral("mesh-icon-solid-%1").arg(index));
                if (!bubble || !solid || !bubble->property("visible").toBool() || !solid->property("visible").toBool())
                    return false;
            }
            return true;
        }(), 5000);
        QList<QRectF> rings;
        // Alike bubbles are one shape.
        QCOMPARE(objectValue(named(QStringLiteral("mesh-tile-bubble-1"))->property("geometry")),
                 objectValue(named(QStringLiteral("mesh-tile-bubble-0"))->property("geometry")));
        for (int index = 0; index < count; ++index)
        {
            QObject *entryNode = named(QStringLiteral("mesh-entry-%1").arg(index));
            QObject *body = named(QStringLiteral("mesh-icon-body-%1").arg(index));
            QObject *bubble = named(QStringLiteral("mesh-tile-bubble-%1").arg(index));
            QObject *solid = named(QStringLiteral("mesh-icon-solid-%1").arg(index));
            QObject *picture = named(QStringLiteral("mesh-glyph-%1").arg(index));
            QObject *rest = named(QStringLiteral("mesh-icon-rest-picture-%1").arg(index));
            QVERIFY(entryNode && body && bubble && solid && picture && rest);
            const double size = entryNode->property("size").toDouble();
            // Seen straight on, each line through the icon along its depth
            // is seen as one point.
            const QPointF bodyMiddle = seenAt(body, QVector3D(0, size / 2, 0.01 * size));
            for (const double depth : {0.6, -0.6})
                QVERIFY2(distance(bodyMiddle, seenAt(body, QVector3D(0, size / 2, (0.01 + depth) * size))) <= 0.75,
                         qPrintable(what + QStringLiteral(": icon %1's body is seen from its side").arg(index)));
            double deepest = 0;
            for (const QVariant &vertex : meshPoints(entryNode))
                deepest = std::max(deepest, std::abs(vertex.toList().value(2).toDouble()));
            QVERIFY(deepest > 0);
            const QPointF bubbleMiddle = seenAt(bubble, QVector3D(0, 0, 0));
            for (const double sign : {1.0, -1.0})
                QVERIFY2(distance(bubbleMiddle, seenAt(bubble, QVector3D(0, 0, float(sign * deepest)))) <= 0.75,
                         qPrintable(what + QStringLiteral(": bubble %1 is seen from its side").arg(index)));
            const QPointF solidMiddle = seenAt(solid, QVector3D(0, 0, 0));
            for (const double depth : {30.0, -30.0})
                QVERIFY2(distance(solidMiddle, seenAt(solid, QVector3D(0, 0, float(depth)))) <= 0.75,
                         qPrintable(what + QStringLiteral(": 3D icon %1 is seen from its side").arg(index)));
            // The picture stays where it rests.
            QVERIFY2(distance(seenAt(picture, QVector3D(0, 0, 0)), seenAt(rest, QVector3D(0, 0, 0))) <= 0.25,
                     qPrintable(what + QStringLiteral(": icon %1's picture left its resting place").arg(index)));
            // The bubble and the 3D icon are drawn with the materials that
            // light them as they are seen straight on, with this icon's slide.
            const QVector3D slide = entryNode->property("straightOnSlide").value<QVector3D>();
            QObject *glass = objectValue(bubble->property("reliefMaterial"));
            QVERIFY2(glass, qPrintable(what + QStringLiteral(": bubble %1 keeps its built-in glass").arg(index)));
            QCOMPARE(glass->property("straightOnSlide").value<QVector3D>(), slide);
            QQmlListReference solidMaterials(solid, "materials");
            QVERIFY(solidMaterials.count() > 0);
            QObject *lit = solidMaterials.at(0);
            QVERIFY2(lit == objectValue(solid->property("litMaterial"))
                         || lit == objectValue(solid->property("surfaceMaterial")),
                     qPrintable(what + QStringLiteral(": 3D icon %1 keeps its built-in material").arg(index)));
            QCOMPARE(lit->property("straightOnSlide").value<QVector3D>(), slide);
            // The bubble's widest ring as drawn.
            QPolygonF ring;
            for (const QVariant &vertex : meshPoints(entryNode))
            {
                const QVariantList p = vertex.toList();
                if (p.size() >= 3 && std::abs(p.at(2).toDouble()) < 1e-6)
                    ring << seenAt(bubble, QVector3D(p.at(0).toFloat(), p.at(1).toFloat(), 0));
            }
            QVERIFY2(ring.size() >= 8, qPrintable(what + QStringLiteral(": bubble %1's ring is measured").arg(index)));
            rings.append(ring.boundingRect());
        }
        // The far ends are really tested.
        const double viewMiddle = standing ? renderer->property("height").toDouble() / 2
                                           : renderer->property("width").toDouble() / 2;
        QObject *lastRest = named(QStringLiteral("mesh-icon-rest-picture-%1").arg(count - 1));
        const QPointF last = seenAt(lastRest, QVector3D(0, 0, 0));
        QVERIFY2(std::abs((standing ? last.y() : last.x()) - viewMiddle) > 150,
                 qPrintable(what + QStringLiteral(": the last icon lies only %1 px off the middle")
                     .arg(std::abs((standing ? last.y() : last.x()) - viewMiddle))));
        // Round bubbles, all as large as the middle one.
        const QRectF middle = rings.at(middleIndex);
        for (int index = 0; index < count; ++index)
        {
            const QRectF ring = rings.at(index);
            QVERIFY2(std::abs(ring.width() / middle.width() - 1) <= 0.02 && std::abs(ring.height() / middle.height() - 1) <= 0.02,
                     qPrintable(what + QStringLiteral(": bubble %1 is drawn %2 x %3 against the middle's %4 x %5")
                         .arg(index).arg(ring.width()).arg(ring.height()).arg(middle.width()).arg(middle.height())));
            QVERIFY2(std::abs(ring.width() / ring.height() - 1) <= 0.02,
                     qPrintable(what + QStringLiteral(": bubble %1 is drawn %2 x %3").arg(index)
                         .arg(ring.width()).arg(ring.height())));
        }
    }

    // A 3D hologram's shaders undo the same slide.
    scene->setProperty("panelDefinition", definition(25, {{QStringLiteral("hologramIcons"), true},
        {QStringLiteral("hologramIconTurning"), QStringLiteral("still")}, {QStringLiteral("hologramIconFloat"), false}}));
    QTest::qWait(600);
    double steepest = 0;
    for (int index = 0; index < count; ++index)
    {
        QObject *entryNode = named(QStringLiteral("mesh-entry-%1").arg(index));
        QObject *solid = named(QStringLiteral("mesh-icon-solid-%1").arg(index));
        QVERIFY(entryNode && solid);
        QQmlListReference materials(solid, "materials");
        QTRY_VERIFY(materials.count() > 0 && materials.at(0)
            && materials.at(0)->objectName() == QStringLiteral("mesh-icon-solid-hologram-%1").arg(index));
        const QVector3D slide = materials.at(0)->property("straightOnSlide").value<QVector3D>();
        const QVector2D slope = entryNode->property("sightSlope").value<QVector2D>();
        QVERIFY2(std::abs(slide.x() - slope.x()) < 1e-4 && std::abs(slide.y() - slope.y()) < 1e-4 && std::abs(slide.z()) < 1e-4,
                 qPrintable(QStringLiteral("hologram %1 undoes (%2, %3, %4) for a slope of (%5, %6)").arg(index)
                     .arg(slide.x()).arg(slide.y()).arg(slide.z()).arg(slope.x()).arg(slope.y())));
        steepest = std::max(steepest, double(slope.length()));
    }
    QVERIFY2(steepest > 1, qPrintable(QStringLiteral("the end icons are seen at a slope of only %1").arg(steepest)));

    // The light round the end icons and the middle one, logged for the
    // report (and their pictures saved when ARCHDOCK_SCENE_EVIDENCE_DIR is
    // set); the light itself is checked in edgeIconMaterialsMatchTheBuiltInLook.
    QObject *viewport = objectValue(renderer->property("viewport"));
    QVERIFY(viewport);
    for (const bool solid : {false, true})
    {
        scene->setProperty("panelDefinition", definition(25, {{QStringLiteral("scene3DIconSolid"), solid}}));
        QTest::qWait(900);
        const QImage pixels = panelPixels(qobject_cast<QQuickItem *>(viewport));
        QVERIFY(!pixels.isNull());
        if (qEnvironmentVariableIsSet("ARCHDOCK_SCENE_EVIDENCE_DIR"))
            pixels.save(QDir(qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR"))
                .filePath(QStringLiteral("edge-straight-on-%1-%2.png").arg(edge, solid ? "3d" : "flat")));
        // The picture is the 3D view's own box, in which the icons are
        // projected (projectScenePoint).
        const double scale = pixels.width() / std::max(1.0, renderer->property("width").toDouble());
        struct Light { double mean; double split; double r, g, b; };
        const auto lightOf = [&](int index) {
            QObject *rest = named(QStringLiteral("mesh-icon-rest-picture-%1").arg(index));
            const QPointF centre = seenAt(rest, QVector3D(0, 0, 0)) * scale;
            const QVariantMap rect = plainValue(renderer->property("projectedEntryGeometry")).toList()
                .value(index).toMap();
            const int half = qMax(4, qRound(rect.value(QStringLiteral("width")).toDouble() * scale / 2));
            double sum = 0, first = 0, second = 0, r = 0, g = 0, b = 0;
            int n = 0, nFirst = 0, nSecond = 0;
            for (int y = qRound(centre.y()) - half; y < qRound(centre.y()) + half; ++y)
                for (int x = qRound(centre.x()) - half; x < qRound(centre.x()) + half; ++x)
                {
                    if (x < 0 || y < 0 || x >= pixels.width() || y >= pixels.height()) continue;
                    const QColor c = pixels.pixelColor(x, y);
                    const double l = 0.299 * c.redF() + 0.587 * c.greenF() + 0.114 * c.blueF();
                    sum += l; r += c.redF(); g += c.greenF(); b += c.blueF(); ++n;
                    const bool firstHalf = standing ? y < centre.y() : x < centre.x();
                    (firstHalf ? first : second) += l;
                    ++(firstHalf ? nFirst : nSecond);
                }
            return Light{sum / qMax(1, n), first / qMax(1, nFirst) - second / qMax(1, nSecond),
                         r / qMax(1, n), g / qMax(1, n), b / qMax(1, n)};
        };
        const Light middle = lightOf(middleIndex);
        // Logged for the report only: a crop round an icon also holds the
        // see-through glass's background, which at the row's ends is the
        // plate's slanted end; the light itself is checked on its own in
        // edgeIconMaterialsMatchTheBuiltInLook.
        for (const int index : {0, count - 1})
        {
            const Light end = lightOf(index);
            qInfo().noquote() << QStringLiteral("Straight on light: %1 %2 icon %3 mean %4 (middle %5) split %6 (middle %7)")
                .arg(edge, solid ? QStringLiteral("3D") : QStringLiteral("flat")).arg(index).arg(end.mean, 0, 'f', 3)
                .arg(middle.mean, 0, 'f', 3).arg(end.split, 0, 'f', 3).arg(middle.split, 0, 'f', 3);
        }
    }
}

void RendererCapabilityTest::edgeIconMaterialsMatchTheBuiltInLook()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Materials are drawn only by the real RHI scene.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_EDGE_3D"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_EDGE_3D).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Failed to compile|Failed to parse shader")));
    const QString glyph = QFINDTESTDATA("data/truth-glyph-terminal.svg");
    QVERIFY(!glyph.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // The glass of a bubble and a picture lit as a 3D icon, under the
    // scene's own three lights, each drawn with the built-in material and
    // with the edge material that stands in for it on edge panels.
    component.setData(R"(
        import QtQuick
        import QtQuick3D
        import "../PlatformGeometry.js" as PlatformGeometry
        Item {
            id: probe
            width: 320; height: 160
            required property string glyph
            property bool edge: false
            property real modelOpacity: 1
            property real lighting: 0.5
            property real glassCheck: 0
            readonly property color tint: "#334155"
            // An icon's picture as the scene takes it, from an item, with a
            // red bar above it and a blue one below: one drawn upside down
            // is told from one drawn upright.
            Item {
                id: art
                width: 128; height: 128
                Image { anchors.fill: parent; source: probe.glyph; sourceSize: Qt.size(128, 128) }
                Rectangle { width: 128; height: 40; color: "#e02020" }
                Rectangle { y: 88; width: 128; height: 40; color: "#2020e0" }
            }
            ShaderEffectSource {
                id: sheet
                width: 128; height: 128
                sourceItem: art
                hideSource: true
                visible: false
                mipmap: true
            }
            // The holograms' materials beside Qt's own: which way up each
            // draws the picture, taken from an item or saved in a file.
            property bool holograms: false
            required property string saved
            View3D {
                anchors.fill: parent
                visible: probe.holograms
                environment: SceneEnvironment {
                    backgroundMode: SceneEnvironment.Transparent
                    antialiasingMode: SceneEnvironment.NoAA
                }
                OrthographicCamera { z: 300 }
                Texture { id: hologramTexture; sourceItem: sheet }
                Model {
                    x: -122
                    source: "#Rectangle"
                    scale: Qt.vector3d(0.6, 0.9, 1)
                    materials: PrincipledMaterial {
                        lighting: PrincipledMaterial.NoLighting
                        baseColorMap: hologramTexture
                    }
                }
                Model {
                    x: -40
                    source: "#Rectangle"
                    scale: Qt.vector3d(0.7, 0.9, 1)
                    materials: HologramSurface {
                        picture.texture: hologramTexture
                        own: Qt.vector4d(1, 1, 1, 1)
                    }
                }
                Model {
                    x: 52
                    source: "#Rectangle"
                    scale: Qt.vector3d(0.7, 0.9, 1)
                    materials: HologramSolid {
                        picture.texture: hologramTexture
                        fromItem: true
                        own: Qt.vector4d(1, 1, 1, 1)
                    }
                }
                Texture { id: savedTexture; source: probe.saved }
                Model {
                    x: 122
                    source: "#Rectangle"
                    scale: Qt.vector3d(0.6, 0.9, 1)
                    materials: HologramSolid {
                        picture.texture: savedTexture
                        own: Qt.vector4d(1, 1, 1, 1)
                    }
                }
            }
            View3D {
                anchors.fill: parent
                visible: !probe.holograms
                environment: SceneEnvironment {
                    backgroundMode: SceneEnvironment.Transparent
                    antialiasingMode: SceneEnvironment.NoAA
                }
                PerspectiveCamera { z: 300; fieldOfView: 40 }
                DirectionalLight { eulerRotation: Qt.vector3d(-35, -35, 0); brightness: 1; ambientColor: "#202630" }
                DirectionalLight { eulerRotation: Qt.vector3d(25, 140, 0); brightness: 0.4; color: "#78c8ff" }
                DirectionalLight { eulerRotation: Qt.vector3d(-35, 145, 0); brightness: 0.85; ambientColor: "#000000" }
                IconStyle3D {
                    id: bubble
                    x: -70
                    scale: Qt.vector3d(55, 55, 55)
                    opacity: probe.modelOpacity
                    meshData: PlatformGeometry.bubble({ shape: "circle", height: 0.9, diameter: 0.92 })
                    materialData: ({ format: "org.archdock.material",
                        baseColor: Qt.rgba(0.62 + 0.38 * probe.tint.r, 0.62 + 0.38 * probe.tint.g,
                                           0.62 + 0.38 * probe.tint.b, 1),
                        metalness: 0, roughness: 0.06, opacity: 0.32, surfaceOpacity: 1,
                        emissiveColor: "#000000", emissiveStrength: 0, look: "glass" })
                    property Material glass: StraightOnSurface {
                        surfaceColour: bubble.materialData.baseColor
                        surfaceOpacity: bubble.materialData.opacity + probe.glassCheck
                        roughness: bubble.materialData.roughness
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.OneMinusSrcAlpha
                        sourceAlphaBlend: CustomMaterial.One
                        destinationAlphaBlend: CustomMaterial.OneMinusSrcAlpha
                        depthDrawMode: Material.AlwaysDepthDraw
                    }
                    reliefMaterial: probe.edge ? glass : null
                }
                Model {
                    x: 70
                    source: "#Sphere"
                    scale: Qt.vector3d(1.1, 1.1, 1.1)
                    opacity: probe.modelOpacity
                    Texture {
                        id: pictureTexture
                        sourceItem: sheet
                        generateMipmaps: true
                        mipFilter: Texture.Linear
                    }
                    property Material lit: PrincipledMaterial {
                        lighting: PrincipledMaterial.FragmentLighting
                        baseColorMap: pictureTexture
                        emissiveMap: pictureTexture
                        emissiveFactor: Qt.vector3d(0.5 * (1 - probe.lighting), 0.5 * (1 - probe.lighting),
                                                    0.5 * (1 - probe.lighting))
                        alphaMode: PrincipledMaterial.Mask
                        alphaCutoff: 0.25
                        roughness: 0.7 - 0.5 * probe.lighting
                        metalness: 0
                        cullMode: Material.BackFaceCulling
                    }
                    property Material edgeLit: StraightOnSurface {
                        readonly property bool fading: probe.modelOpacity < 1
                        usePicture: 1
                        picture.texture: pictureTexture
                        alphaCut: 0.25
                        own: 0.5 * (1 - probe.lighting)
                        roughness: 0.7 - 0.5 * probe.lighting
                        sourceBlend: fading ? CustomMaterial.SrcAlpha : CustomMaterial.NoBlend
                        destinationBlend: fading ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
                        sourceAlphaBlend: fading ? CustomMaterial.One : CustomMaterial.NoBlend
                        destinationAlphaBlend: fading ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
                    }
                    materials: [probe.edge ? edgeLit : lit]
                }
            }
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d/EdgeMaterialsProbe.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QQuickWindow window;
    window.setColor(QColor(QStringLiteral("#1b2333")));
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    QImage saved(64, 64, QImage::Format_ARGB32);
    saved.fill(QColor("#e02020"));
    for (int y = 32; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            saved.setPixelColor(x, y, QColor("#2020e0"));
    const QString savedPath = folder.filePath(QStringLiteral("saved.png"));
    QVERIFY(saved.save(savedPath));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("glyph"), QUrl::fromLocalFile(glyph).toString()},
        {QStringLiteral("saved"), QUrl::fromLocalFile(savedPath).toString()}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *probe = qobject_cast<QQuickItem *>(object.get());
    QVERIFY(probe);
    probe->setParentItem(window.contentItem());
    window.resize(320, 160);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto grab = [&]() {
        QTest::qWait(400);
        return window.grabWindow().convertToFormat(QImage::Format_RGBA8888);
    };
    const auto worst = [](const QImage &a, const QImage &b) {
        int most = 0;
        for (int y = 0; y < std::min(a.height(), b.height()); ++y)
            for (int x = 0; x < std::min(a.width(), b.width()); ++x)
            {
                const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
                most = std::max({most, std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)),
                                 std::abs(qBlue(p) - qBlue(q)), std::abs(qAlpha(p) - qAlpha(q))});
            }
        return most;
    };
    // How many pixels differ by more than `limit`.
    const auto apartBy = [&worst](const QImage &a, const QImage &b, int limit) {
        int count = 0;
        for (int y = 0; y < std::min(a.height(), b.height()); ++y)
            for (int x = 0; x < std::min(a.width(), b.width()); ++x)
                count += worst(a.copy(x, y, 1, 1), b.copy(x, y, 1, 1)) > limit ? 1 : 0;
        return count;
    };
    // The comparison sees a difference when there is one: the edge glass made
    // more opaque on purpose.
    probe->setProperty("edge", false);
    const QImage plain = grab();
    probe->setProperty("edge", true);
    probe->setProperty("glassCheck", 0.6);
    QVERIFY2(worst(plain, grab()) > 10, "the comparison sees a changed glass");
    probe->setProperty("glassCheck", 0.0);
    for (const double opacity : {1.0, 0.5})
    {
        for (const double lighting : {0.0, 0.5, 1.0})
        {
            probe->setProperty("modelOpacity", opacity);
            probe->setProperty("lighting", lighting);
            probe->setProperty("edge", false);
            const QImage builtIn = grab();
            probe->setProperty("edge", true);
            const QImage edge = grab();
            if (qEnvironmentVariableIsSet("ARCHDOCK_SCENE_EVIDENCE_DIR") && opacity == 1.0 && lighting == 0.0)
            {
                const QDir folder(qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR"));
                builtIn.save(folder.filePath(QStringLiteral("material-built-in.png")));
                edge.save(folder.filePath(QStringLiteral("material-straight-on.png")));
            }
            const int difference = worst(builtIn, edge);
            qInfo().noquote() << QStringLiteral("Edge materials: opacity %1 lighting %2 differ by %3/255")
                .arg(opacity).arg(lighting).arg(difference);
            // At a picture's half-clear edge Qt's own material dims the
            // picture's own light, which leaves a dark fringe; ours does
            // not. Only there may they differ, and by little.
            const int apart = apartBy(builtIn, edge, 2);
            QVERIFY2(difference <= 24 && apart <= 40, qPrintable(QStringLiteral(
                "at opacity %1 and Icon lighting %2 the edge materials differ from the built-in ones by %3/255, in %4 pixels")
                .arg(opacity).arg(lighting).arg(difference).arg(apart)));
        }
    }

    // A hologram's picture stands as Qt's own material draws it: red above,
    // blue below.
    probe->setProperty("holograms", true);
    {
        const QImage seen = grab();
        const double ratio = seen.width() / 320.0;
        const struct { const char *name; int x; } cards[] = {{"Qt's own material", 38}, {"HologramSurface", 120},
            {"HologramSolid", 212}, {"HologramSolid from a file", 282}};
        for (const auto &card : cards)
        {
            const int x = qRound(card.x * ratio);
            const QRgb above = seen.pixel(x, qRound(45 * ratio)), below = seen.pixel(x, qRound(115 * ratio));
            QVERIFY2(qRed(above) > qBlue(above) + 20 && qBlue(below) > qRed(below) + 20, qPrintable(QStringLiteral(
                "%1 draws the picture upside down: %2 above, %3 below").arg(QString::fromLatin1(card.name),
                QColor(above).name(), QColor(below).name())));
        }
    }
    probe->setProperty("holograms", false);

    // Seen far off the view's middle and slid to be seen straight on, a ball
    // is lit exactly as the same ball on the middle: its light is undone
    // with the slide. The slide moves it a whole number of pixels, so the two
    // pictures line up; highlights are off (they follow the real eye).
    QQmlComponent aside(&engine);
    aside.setData(R"(
        import QtQuick
        import QtQuick3D
        import "../PlatformGeometry.js" as PlatformGeometry
        Item {
            id: probe
            width: 1000; height: 200
            property real undo: 1
            // 330 px aside at the ball's depth: the focal length is
            // 100 / tan(20 degrees) px, the ball 300 units ahead.
            readonly property real slope: 330 / (100 / Math.tan(20 * Math.PI / 180))
            readonly property var turns: PlatformGeometry.straightOnTurns(slope, 0)
            View3D {
                anchors.fill: parent
                environment: SceneEnvironment {
                    backgroundMode: SceneEnvironment.Transparent
                    antialiasingMode: SceneEnvironment.NoAA
                }
                PerspectiveCamera { z: 300; fieldOfView: 40 }
                DirectionalLight { eulerRotation: Qt.vector3d(-35, -35, 0); brightness: 1; ambientColor: "#202630" }
                DirectionalLight { eulerRotation: Qt.vector3d(25, 140, 0); brightness: 0.4; color: "#78c8ff" }
                DirectionalLight { eulerRotation: Qt.vector3d(-35, 145, 0); brightness: 0.85; ambientColor: "#000000" }
                Model {
                    source: "#Sphere"
                    materials: StraightOnSurface { surfaceColour: "#8fb3d9"; roughness: 0.4; specularAmount: 0 }
                }
                Node {
                    x: 300 * probe.slope
                    Node {
                        rotation: Qt.quaternion(probe.turns.outer[0], probe.turns.outer[1],
                                                probe.turns.outer[2], probe.turns.outer[3])
                        scale: Qt.vector3d(probe.turns.scale[0], probe.turns.scale[1], probe.turns.scale[2])
                        Node {
                            rotation: Qt.quaternion(probe.turns.inner[0], probe.turns.inner[1],
                                                    probe.turns.inner[2], probe.turns.inner[3])
                            Model {
                                source: "#Sphere"
                                materials: StraightOnSurface {
                                    surfaceColour: "#8fb3d9"; roughness: 0.4; specularAmount: 0
                                    straightOnSlide: Qt.vector3d(probe.slope * probe.undo, 0, 0)
                                }
                            }
                        }
                    }
                }
            }
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d/EdgeLightProbe.qml")));
    QVERIFY2(aside.isReady(), qPrintable(aside.errorString()));
    QQuickWindow wide;
    std::unique_ptr<QObject> asideObject(aside.create());
    QVERIFY2(asideObject != nullptr, qPrintable(aside.errorString()));
    auto *asideProbe = qobject_cast<QQuickItem *>(asideObject.get());
    QVERIFY(asideProbe);
    asideProbe->setParentItem(wide.contentItem());
    wide.resize(1000, 200);
    wide.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wide));
    // The mean difference over the ball short of its rim: the light that
    // depends on where the eye really is (Qt's highlights and its
    // view-dependent diffuse term) grows toward the rim, where the far ball,
    // seen from aside, keeps glints of its own, as a real one would; the
    // light the slide would turn is undone everywhere.
    const auto litDifference = [&]() {
        QTest::qWait(400);
        const QImage seen = wide.grabWindow().convertToFormat(QImage::Format_RGBA8888);
        const double ratio = seen.width() / 1000.0;
        const int shift = qRound(330 * ratio), cx = qRound(500 * ratio), cy = qRound(100 * ratio);
        const int radius = qRound(45.8 * 0.85 * ratio);
        double sum = 0;
        int count = 0;
        for (int y = cy - radius; y <= cy + radius; ++y)
            for (int x = cx - radius; x <= cx + radius; ++x)
            {
                if (std::hypot(x - cx, y - cy) > radius) continue;
                const QRgb middle = seen.pixel(x, y), side = seen.pixel(x + shift, y);
                if (qAlpha(middle) < 255 || qAlpha(side) < 255) continue;
                sum += (std::abs(qRed(middle) - qRed(side)) + std::abs(qGreen(middle) - qGreen(side))
                        + std::abs(qBlue(middle) - qBlue(side))) / 3.0;
                ++count;
            }
        return count ? sum / count : 255.0;
    };
    const double undone = litDifference();
    {
        // Where on the ball the light differs, for the report.
        const QImage seen = wide.grabWindow().convertToFormat(QImage::Format_RGBA8888);
        const double ratio = seen.width() / 1000.0;
        const int shift = qRound(330 * ratio), cx = qRound(500 * ratio), cy = qRound(100 * ratio);
        QStringList rings;
        for (const double share : {0.2, 0.4, 0.6, 0.8, 0.95})
        {
            int most = 0;
            const int radius = qRound(45.8 * share * ratio);
            for (int y = cy - radius; y <= cy + radius; ++y)
                for (int x = cx - radius; x <= cx + radius; ++x)
                {
                    if (std::hypot(x - cx, y - cy) > radius) continue;
                    const QRgb middle = seen.pixel(x, y), side = seen.pixel(x + shift, y);
                    most = std::max({most, std::abs(qRed(middle) - qRed(side)), std::abs(qGreen(middle) - qGreen(side)),
                                     std::abs(qBlue(middle) - qBlue(side))});
                }
            rings << QStringLiteral("%1: %2").arg(share).arg(most);
        }
        qInfo().noquote() << QStringLiteral("Edge light aside by radius: ") + rings.join(QStringLiteral(", "));
        if (qEnvironmentVariableIsSet("ARCHDOCK_SCENE_EVIDENCE_DIR"))
            seen.save(QDir(qEnvironmentVariable("ARCHDOCK_SCENE_EVIDENCE_DIR")).filePath(QStringLiteral("edge-light-aside.png")));
    }
    asideProbe->setProperty("undo", 0.0);
    const double kept = litDifference();
    qInfo().noquote() << QStringLiteral("Edge light aside: %1/255 on average with the light undone, %2/255 without")
        .arg(undone, 0, 'f', 2).arg(kept, 0, 'f', 2);
    QVERIFY2(undone <= 8, qPrintable(QStringLiteral("a ball seen straight on far aside is lit %1/255 off the middle one")
        .arg(undone)));
    QVERIFY2(kept >= 3 * undone && kept > 15, qPrintable(QStringLiteral(
        "undoing the light helps too little: %1/255 against %2/255 without").arg(undone).arg(kept)));
}

void RendererCapabilityTest::flatIconSolidViewKeepsEveryNodeInItsScene()
{
    if (qEnvironmentVariableIsSet("ARCHDOCK_TEST_MISSING_3D") || !ARCHDOCK_SCENE3D_BUILT)
        return; // Without Qt Quick 3D there is no such view.
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d/IconSolidView.qml")));
    // A file that does not load leaves every flat 3D icon out with no other
    // sign (an extra brace did so for five days).
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> view(component.create());
    QVERIFY2(view != nullptr, qPrintable(component.errorString()));
    QObject *scene = objectValue(view->property("scene"));
    QVERIFY(scene);
    QList<QObject *> nodes;
    for (QObject *object : view->findChildren<QObject *>())
        if (object->inherits("QQuick3DNode") && object != scene) nodes << object;
    QVERIFY2(nodes.size() >= 5, qPrintable(QString::number(nodes.size())));
    QStringList names;
    for (QObject *node : std::as_const(nodes))
    {
        names << node->objectName();
        QVERIFY2(objectValue(node->property("parent")) == scene,
                 qPrintable(QStringLiteral("%1 stands inside %2").arg(node->objectName(),
                     objectValue(node->property("parent")) ? objectValue(node->property("parent"))->objectName()
                                                          : QStringLiteral("nothing"))));
    }
    QVERIFY(names.contains(QStringLiteral("flat-icon-solid")));
    QVERIFY(names.contains(QStringLiteral("flat-icon-solid-glow")));
}

void RendererCapabilityTest::liveTexturesAskForTheirWindow()
{
    if (!ARCHDOCK_SCENE3D_BUILT)
        return; // Without Qt Quick 3D the 3D files are not there.
    const QDir folder(importRoot() + QStringLiteral("/ArchDock/Rendering/optional3d"));
    int bindings = 0;
    for (const QString &name : folder.entryList({QStringLiteral("*.qml")}, QDir::Files))
    {
        QFile file(folder.filePath(name));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        QString opener;
        for (qsizetype index = 0; index < lines.size(); ++index)
        {
            const QString line = lines.at(index).trimmed();
            if (line.endsWith(QLatin1Char('{')) && !line.startsWith(QLatin1String("//")))
                opener = line;
            if (!line.startsWith(QLatin1String("sourceItem:")) || !opener.startsWith(QLatin1String("Texture")))
                continue;
            // The binding, over its lines.
            QString binding = line;
            for (qsizetype next = index + 1; next < lines.size() && next < index + 6; ++next)
            {
                const QString more = lines.at(next).trimmed();
                if (more.contains(QLatin1Char(':')) && !more.startsWith(QLatin1Char('?'))
                    && !more.startsWith(QLatin1Char(':')) && !more.startsWith(QLatin1String("&&"))
                    && !more.startsWith(QLatin1String("||")))
                    break;
                binding += QLatin1Char(' ') + more;
            }
            ++bindings;
            QVERIFY2(binding.contains(QLatin1String("Window.window")),
                     qPrintable(QStringLiteral("%1:%2: %3").arg(name).arg(index + 1).arg(binding)));
        }
    }
    QVERIFY(bindings >= 8);
}

namespace
{
// Two panels for the window tests: a 3D ring and a flat row with 3D icons.
const char *windowMovePanels = R"(
    import QtQuick
    import ArchDock.Rendering 1.0
    Item {
        required property var glyphs
        required property var theme
        readonly property Item threeD: threeD
        readonly property Item flat: flat
        width: 300
        height: 380
        readonly property var rows: [0, 1, 2].map(function(index) {
            return {id: "entry-" + index, displayName: "Entry " + index, iconName: glyphs[index]}
        })
        PanelScene {
            id: threeD
            panelDefinition: ({rendererTier: "true3d", layout: "ring", layoutRadius: 100,
                               scene3DQuality: "low", iconSize: 40, layoutPadding: 10})
            themeDefinition: theme
            entryDelegateContext: ({hostKind: "free"})
            orderedEntries: rows
        }
        PanelScene {
            id: flat
            y: 270
            panelDefinition: ({rendererTier: "procedural2d", layout: "horizontal", iconSize: 44,
                               layoutPadding: 10, scene3DIconSolid: true, scene3DIconDepth: 0.6})
            entryDelegateContext: ({hostKind: "free"})
            orderedEntries: rows
        }
    }
)";

QStringList windowMoveGlyphs()
{
    QStringList glyphs;
    for (const char *name : {"data/truth-glyph-terminal.svg", "data/truth-glyph-files.svg", "data/truth-glyph-logo.svg"})
        glyphs << QUrl::fromLocalFile(QFINDTESTDATA(name)).toString();
    return glyphs;
}

QVariantMap windowMoveTheme()
{
    const QString themeRoot = qEnvironmentVariable("ARCHDOCK_RENDERING_STAGED_THEME_ROOT",
        QStringLiteral(ARCHDOCK_SOURCE_THEME_PACKAGE_ROOT));
    const auto package = ArchDock::ThemePackage::load(themeRoot
        + QStringLiteral("/mesh-platform-cyan/archdock-theme.json"));
    return package.isValid() ? package.package->runtimeProjection() : QVariantMap{};
}

// Every 3D view (View3D) drawn in an item's tree, in a window: a view let
// go leaves the tree and every window at once, though deleted a moment
// later. The tree of items, not of objects: a repeater's items are not its
// objects' children.
QList<QQuickItem *> placedThreeDViews(QQuickItem *root)
{
    QList<QQuickItem *> views;
    const std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        if (item->inherits("QQuick3DViewport") && item->window()) views << item;
        for (QQuickItem *child : item->childItems()) walk(child);
    };
    walk(root);
    return views;
}

// A window drawn now, twice, with the scene synchronized each time.
void drawNow(QQuickWindow &window)
{
    for (int round = 0; round < 2; ++round)
        (void)window.grabWindow();
}
}

void RendererCapabilityTest::threeDViewsNeverEnterANewWindow()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The private RHI invocation is the real scene gate.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_WINDOW_MOVES"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_WINDOW_MOVES).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral(
        "Cannot use same item on different windows|doomed|created in another window|TypeError")));
    const QVariantMap theme = windowMoveTheme();
    QVERIFY(!theme.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    component.setData(windowMovePanels, QUrl::fromLocalFile(importRoot() + QStringLiteral("/WindowMoveConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("glyphs"), windowMoveGlyphs()}, {QStringLiteral("theme"), theme}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *host = qobject_cast<QQuickItem *>(object.get());
    QObject *threeD = objectValue(host->property("threeD"));
    QObject *flat = objectValue(host->property("flat"));
    QVERIFY(host && threeD && flat);
    QQuickWindow first;
    QQuickWindow second;
    for (QQuickWindow *window : {&first, &second})
    {
        window->resize(320, 400);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
    }
    host->setParentItem(first.contentItem());
    // The 3D ring's view and one view for each flat 3D icon.
    QTRY_COMPARE_WITH_TIMEOUT(threeD->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(placedThreeDViews(host).size(), 4, 5000);
    drawNow(first);
    QList<QPointer<QQuickItem>> before;
    for (QQuickItem *view : placedThreeDViews(host))
    {
        QCOMPARE(view->window(), &first);
        before << view;
    }

    for (int round = 0; round < 3; ++round)
    {
        QQuickWindow &from = round % 2 == 0 ? first : second;
        QQuickWindow &to = round % 2 == 0 ? second : first;
        host->setParentItem(to.contentItem());
        // At once, before the new window draws: no view went along, and the
        // ring shows its flat look meanwhile.
        for (const QPointer<QQuickItem> &view : std::as_const(before))
            QVERIFY(!view || view->window() != &to);
        QVERIFY(placedThreeDViews(host).isEmpty());
        QVERIFY(threeD->property("effectiveRendererTier").toString() != QStringLiteral("true3d"));
        drawNow(to);
        drawNow(from);
        // Made anew in the new window.
        QTRY_COMPARE_WITH_TIMEOUT(threeD->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(placedThreeDViews(host).size(), 4, 5000);
        for (const QPointer<QQuickItem> &view : std::as_const(before))
            QVERIFY(!view || !view->window());
        before.clear();
        for (QQuickItem *view : placedThreeDViews(host))
        {
            QCOMPARE(view->window(), &to);
            before << view;
        }
        drawNow(to);
    }

    // Hidden and shown again, a window keeps its views.
    QQuickWindow &last = *before.constFirst()->window();
    last.hide();
    QTest::qWait(50);
    last.show();
    QVERIFY(QTest::qWaitForWindowExposed(&last));
    drawNow(last);
    for (const QPointer<QQuickItem> &view : std::as_const(before))
        QVERIFY(!view.isNull() && view->window() == &last);
}

void RendererCapabilityTest::threeDPanelLetsGoInTwoSteps()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The private RHI invocation is the real scene gate.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_WINDOW_MOVES"))
        QSKIP("Runs in its own private session (ARCHDOCK_RENDERING_WINDOW_MOVES).");
    QTest::failOnWarning(QRegularExpression(QStringLiteral("doomed|TypeError|ReferenceError")));
    const QVariantMap theme = windowMoveTheme();
    QVERIFY(!theme.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent component(&engine);
    // The lightning look draws the panel through a live layer of its own.
    component.setData(R"(
        import QtQuick
        import ArchDock.Rendering 1.0
        PanelScene {
            property string testTier: "true3d"
            property string testQuality: "low"
            panelDefinition: ({rendererTier: testTier, layout: "ring", layoutRadius: 100, scene3DQuality: testQuality,
                               iconSize: 40, layoutPadding: 10, scene3DTransitions: false,
                               scene3DMaterial: "lightning"})
            entryDelegateContext: ({hostKind: "free"})
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/LetGoConsumer.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    const QStringList glyphs = windowMoveGlyphs();
    QVariantList rows;
    for (int index = 0; index < 3; ++index)
        rows << QVariantMap{{"id", QStringLiteral("entry-%1").arg(index)}, {"displayName", QStringLiteral("Entry")},
                            {"iconName", glyphs.at(index)}};
    std::unique_ptr<QObject> object(component.createWithInitialProperties({
        {QStringLiteral("themeDefinition"), theme}, {QStringLiteral("orderedEntries"), rows}}));
    QVERIFY2(object != nullptr, qPrintable(component.errorString()));
    auto *scene = qobject_cast<QQuickItem *>(object.get());
    QQuickWindow window;
    scene->setParentItem(window.contentItem());
    window.resize(qCeil(scene->width()), qCeil(scene->height()));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    QPointer<QQuickItem> renderer = qobject_cast<QQuickItem *>(objectValue(scene->property("activeSurfaceRenderer")));
    QVERIFY(renderer);
    drawNow(window);

    scene->setProperty("testTier", QStringLiteral("procedural2d"));
    // At once: the scene is still there but has let go of every live
    // picture, its view is hidden, and the flat look is in use.
    QVERIFY(renderer);
    QVERIFY(renderer->property("releasing").toBool());
    QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("procedural2d"));
    int textures = 0;
    for (QObject *texture : renderer->findChildren<QObject *>())
    {
        if (!texture->inherits("QQuick3DTexture")) continue;
        ++textures;
        QVERIFY2(!objectValue(texture->property("sourceItem")), qPrintable(texture->objectName()));
    }
    QVERIFY(textures >= 5);
    for (QQuickItem *view : placedThreeDViews(renderer))
        QVERIFY(!view->isVisible());
    // A few frames later the scene itself goes.
    QTRY_VERIFY_WITH_TIMEOUT(renderer.isNull() || !renderer->parentItem(), 1000);

    // On again: a new scene, still following the panel's settings.
    scene->setProperty("testTier", QStringLiteral("true3d"));
    QTRY_COMPARE_WITH_TIMEOUT(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
    renderer = qobject_cast<QQuickItem *>(objectValue(scene->property("activeSurfaceRenderer")));
    QVERIFY(renderer);
    QCOMPARE(renderer->property("quality").toString(), QStringLiteral("low"));
    scene->setProperty("testQuality", QStringLiteral("medium"));
    QTRY_COMPARE(renderer->property("quality").toString(), QStringLiteral("medium"));

    // Off and on again in one go: the same scene stays, whole.
    scene->setProperty("testTier", QStringLiteral("procedural2d"));
    scene->setProperty("testTier", QStringLiteral("true3d"));
    QVERIFY(!renderer->property("releasing").toBool());
    drawNow(window);
    QTest::qWait(300);
    QCOMPARE(objectValue(scene->property("activeSurfaceRenderer")), renderer.data());
    QCOMPARE(scene->property("effectiveRendererTier").toString(), QStringLiteral("true3d"));
}

void RendererCapabilityTest::newWindowNeverReadsAnotherWindowsNodes()
{
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_RHI") || !ARCHDOCK_SCENE3D_BUILT)
        return; // The private RHI invocation is the real scene gate.
    if (!qEnvironmentVariableIsSet("ARCHDOCK_TEST_CARRIED_VIEWS"))
        QSKIP("Runs in its own invocation (ARCHDOCK_TEST_CARRIED_VIEWS).");
    const int counts = qEnvironmentVariableIntValue("ARCHDOCK_TEST_CARRIED_VIEWS");
    const QVariantMap theme = windowMoveTheme();
    QVERIFY(!theme.isEmpty());
    QQmlEngine engine;
    engine.addImportPath(importRoot());
    QQmlComponent panels(&engine);
    panels.setData(windowMovePanels, QUrl::fromLocalFile(importRoot() + QStringLiteral("/CarriedConsumer.qml")));
    QVERIFY2(panels.isReady(), qPrintable(panels.errorString()));
    // A busy window's own 3D view, numbered first, and a new window's small
    // one whose count is stepped on by making and dropping one node.
    QQmlComponent views(&engine);
    views.setData(R"(
        import QtQuick
        import QtQuick3D
        View3D {
            property int nodes: 1
            property int extra: 0
            width: 40
            height: 40
            PerspectiveCamera { z: 300 }
            Repeater3D {
                model: nodes
                Model { source: "#Cube"; scale: Qt.vector3d(0.05, 0.05, 0.05); x: index % 40; y: index / 40 }
            }
            Repeater3D {
                model: extra
                Model { source: "#Sphere"; scale: Qt.vector3d(0.05, 0.05, 0.05) }
            }
        }
    )", QUrl::fromLocalFile(importRoot() + QStringLiteral("/CarriedViews.qml")));
    QVERIFY2(views.isReady(), qPrintable(views.errorString()));
    for (int count = 0; count <= counts; ++count)
    {
        QQuickWindow busy;
        busy.resize(320, 400);
        busy.show();
        QVERIFY(QTest::qWaitForWindowExposed(&busy));
        std::unique_ptr<QObject> crowd(views.createWithInitialProperties({{QStringLiteral("nodes"), 300}}));
        qobject_cast<QQuickItem *>(crowd.get())->setParentItem(busy.contentItem());
        drawNow(busy);
        std::unique_ptr<QObject> object(panels.createWithInitialProperties({
            {QStringLiteral("glyphs"), windowMoveGlyphs()}, {QStringLiteral("theme"), theme}}));
        auto *host = qobject_cast<QQuickItem *>(object.get());
        host->setParentItem(busy.contentItem());
        QObject *threeD = objectValue(host->property("threeD"));
        QTRY_COMPARE_WITH_TIMEOUT(threeD->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(placedThreeDViews(host).size(), 4, 5000);
        drawNow(busy);
        QTest::qWait(200);
        drawNow(busy);

        QQuickWindow fresh;
        fresh.resize(320, 400);
        fresh.show();
        QVERIFY(QTest::qWaitForWindowExposed(&fresh));
        std::unique_ptr<QObject> small(views.create());
        auto *smallView = qobject_cast<QQuickItem *>(small.get());
        smallView->setParentItem(fresh.contentItem());
        (void)fresh.grabWindow();
        for (int step = 0; step < count; ++step)
        {
            small->setProperty("extra", step % 2 == 0 ? 1 : 0);
            (void)fresh.grabWindow();
        }
        qInfo("carried into a new window at count %d", count);
        host->setParentItem(fresh.contentItem());
        drawNow(fresh);
        QTRY_COMPARE_WITH_TIMEOUT(threeD->property("effectiveRendererTier").toString(), QStringLiteral("true3d"), 5000);
        drawNow(fresh);
        host->setParentItem(nullptr);
        object.reset();
        small.reset();
        crowd.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
}

QTEST_MAIN(RendererCapabilityTest)
#include "RendererCapabilityTest.moc"
