// An icon's object as the 3D scenes take it (IconModel), with a stand-in for
// the icon helper that hands every picture the same object: asked for once,
// kept in the cache and read from there next time, laid where the picture
// lies in the scene's square; a picture the helper fails is left without.
// And the solids cut from the icons' own pictures (IconCutter).
#include "DecorationWorker.h"
#include "IconCutter.h"
#include "IconModel.h"
#include "IconPicture.h"

#include <QFile>
#include <QGuiApplication>
#include <QMutex>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <sys/stat.h>

#include <memory>

using namespace ArchDock;

class IconModelTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_root;
    QString m_log;

    // A picture of its own colour on a clear ground, wider than tall.
    QString picture(const QString &name, QColor colour)
    {
        QImage image(300, 200, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(colour);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QRectF(60, 10, 180, 180));
        painter.end();
        const QString path = m_root.filePath(name);
        image.save(path);
        return path;
    }

    int helperRuns() const
    {
        QFile log(m_log);
        return log.open(QIODevice::ReadOnly) ? int(log.readAll().count('\n')) : 0;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_root.isValid());
        qputenv("XDG_CACHE_HOME", m_root.filePath(QStringLiteral("cache")).toLocal8Bit());
        // The models only need to be there.
        QDir().mkpath(m_root.filePath(QStringLiteral("models")));
        for (const char *name : {"triposr-network.onnx", "triposr-field.onnx"})
        {
            QFile file(m_root.filePath(QStringLiteral("models/")) + QString::fromLatin1(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        qputenv("ARCHDOCK_ICON_OBJECT_MODELS", m_root.filePath(QStringLiteral("models")).toLocal8Bit());
        // The object every picture is given: a triangle 40 across, 10 deep,
        // on the picture's left half.
        IconObjectMesh object;
        object.vertices = {-40, -20, 10, 0, 0, 1, 0.1f, 0.3f, 1, 0, 0, 1,
                           0, -20, 10, 0, 0, 1, 0.5f, 0.3f, 0, 1, 0, 1,
                           -20, 20, -10, 0, 0, 1, 0.3f, 0.7f, 0, 0, 1, 1};
        object.indices = {0, 1, 2};
        object.minimum = QVector3D(-40, -20, -10);
        object.maximum = QVector3D(0, 20, 10);
        object.depth = 10;
        const QString prepared = m_root.filePath(QStringLiteral("prepared.adicon"));
        QVERIFY(saveIconObject(object, prepared));
        // The stand-in helper: each picture's object is the prepared one,
        // none at all while a file named `fail` is there; with one named
        // `refuse` it has too little memory for now.
        m_log = m_root.filePath(QStringLiteral("helper.log"));
        const QString helper = m_root.filePath(QStringLiteral("helper.sh"));
        QFile script(helper);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write(QStringLiteral("#!/bin/sh\necho \"$@\" >> '%1'\n"
                                    "[ -e '%2' ] && exit 4\n"
                                    "[ -e '%4' ] && exit 5\n"
                                    "[ \"$1\" = --remove-unreadable ] && shift\n"
                                    "while [ $# -ge 2 ]; do cp '%3' \"$2\"; shift 2; done\n")
                         .arg(m_log, m_root.filePath(QStringLiteral("fail")), prepared,
                              m_root.filePath(QStringLiteral("refuse")))
                         .toLocal8Bit());
        script.close();
        QVERIFY(script.setPermissions(script.permissions() | QFileDevice::ExeOwner));
        qputenv("ARCHDOCK_ICON_OBJECT_HELPER", helper.toLocal8Bit());
        QVERIFY(IconModel::available());
    }

    // Asked once, the object comes from the helper, laid where the picture
    // lies: here the scene's middle half, so 40 across becomes 20, the
    // depth 10 becomes 5, and where on the picture each point lies becomes
    // where on the square.
    // What a decoration asks of an icon it is shaped as: its picture without
    // the empty room round it, whether it holds together, and how light it is.
    void whatAnIconsPictureShows()
    {
        const auto drawn = [](const QList<QRectF> &pieces, QColor colour) {
            QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            for (const QRectF &piece : pieces) painter.fillRect(piece, colour);
            return image;
        };
        const QImage one = drawn({{30, 60, 120, 80}}, Qt::white);
        QCOMPARE(withoutEmptyRoom(one).size(), QSize(120, 80));
        QVERIFY(withoutEmptyRoom(drawn({}, Qt::white)).isNull());
        QVERIFY(withoutEmptyRoom({}).isNull());
        QVERIFY(isOnePiece(one));
        QVERIFY(isOnePiece(drawn({{30, 60, 120, 80}, {180, 180, 8, 8}}, Qt::white))); // a speck beside it
        QVERIFY(!isOnePiece(drawn({{10, 10, 60, 60}, {110, 110, 60, 60}}, Qt::white)));
        QVERIFY(!isOnePiece({}));
        QVERIFY(lightnessOf(one) > 0.95f);
        QVERIFY(lightnessOf(drawn({{30, 60, 120, 80}}, Qt::black)) < 0.05f);

        // How a button is made a piece of a hilt: a photo cut round, a solid
        // icon as it is, a symbol of one grey light on a dark plate, and what
        // is thin or in loose pieces on the plate it shows on.
        const auto round = [](QColor from, QColor to) {
            QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            QLinearGradient shade(0, 0, 0, 200);
            shade.setColorAt(0, from);
            shade.setColorAt(1, to);
            painter.setBrush(shade);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(0, 0, 200, 200);
            return image;
        };
        const QList<QRectF> loose{{0, 0, 70, 200}, {130, 0, 70, 200}};
        QImage photo(200, 160, QImage::Format_RGB32);
        photo.fill(QColor(120, 90, 60));
        QCOMPARE(hiltPieceOf(photo), QStringLiteral("round"));
        QCOMPARE(hiltPieceOf(round(QColor(200, 40, 40), QColor(120, 20, 20))), QStringLiteral("whole"));
        QCOMPARE(hiltPieceOf(round(QColor(240, 240, 240), QColor(60, 60, 60))), QStringLiteral("whole")); // brushed steel
        QCOMPARE(hiltPieceOf(round(Qt::white, Qt::white)), QStringLiteral("symbol"));
        QCOMPARE(hiltPieceOf(drawn(loose, QColor(35, 38, 41))), QStringLiteral("symbol"));
        QCOMPARE(hiltPieceOf(drawn(loose, QColor(240, 90, 90))), QStringLiteral("dark"));
        QCOMPARE(hiltPieceOf(drawn(loose, QColor(20, 20, 120))), QStringLiteral("light"));
        QCOMPARE(hiltPieceOf(withoutEmptyRoom(drawn({{0, 90, 200, 30}}, QColor(240, 90, 90)))), QStringLiteral("dark"));
        // And a launcher's icon: itself in one piece, a symbol in the hilt's
        // metal, and in loose pieces on a plate.
        QCOMPARE(launcherPieceOf(one, false), QStringLiteral("whole"));
        QCOMPARE(launcherPieceOf(one, true), QStringLiteral("shape"));
        QCOMPARE(launcherPieceOf(drawn(loose, Qt::white), true), QStringLiteral("symbol"));
        QCOMPARE(launcherPieceOf(drawn(loose, Qt::white), false), QStringLiteral("dark"));
        QCOMPARE(launcherPieceOf(drawn(loose, QColor(20, 20, 120)), false), QStringLiteral("light"));
        // A disc is a button already; a square, a sign and an oval are not.
        QVERIFY(isDisc(round(QColor(20, 20, 20), QColor(0, 90, 0))));
        QVERIFY(isDisc(round(Qt::white, Qt::black).scaled(300, 290)));
        QVERIFY(!isDisc(round(Qt::white, Qt::black).scaled(300, 200)));
        QVERIFY(!isDisc(photo.copy(0, 0, 160, 160)));
        QVERIFY(!isDisc(drawn({{0, 0, 200, 60}, {70, 0, 60, 200}}, Qt::red)));
        QVERIFY(!isDisc({}));

        const QString file = picture(QStringLiteral("own.png"), Qt::red);
        for (const QString &icon : {file, QUrl::fromLocalFile(file).toString()})
        {
            const IconPictureSource source = iconPictureSource(icon);
            QCOMPARE(source.file, file);
            QCOMPARE(iconPicture(source).size(), QSize(300, 200));
        }
        QVERIFY(iconPictureSource({}).isEmpty());
        QVERIFY(iconPictureSource(QStringLiteral("https://example.org/icon.png")).isEmpty());
        QVERIFY(isThemeIcon(QStringLiteral("start-here-kde")));
        for (const QString &icon : {QString(), file, QUrl::fromLocalFile(file).toString(), QStringLiteral(":/icon.png"),
                                    QStringLiteral("https://example.org/icon.png")})
            QVERIFY2(!isThemeIcon(icon), qPrintable(icon));
        // A name that tells of twice as many pixels changes nothing.
        const QImage twice = iconPicture(iconPictureSource(picture(QStringLiteral("own@2x.png"), Qt::red)));
        QCOMPARE(twice.size(), QSize(300, 200));
        QCOMPARE(twice.devicePixelRatio(), 1.0);
    }

    void madeOnceAndLaidInTheFrame()
    {
        IconModel model;
        QSignalSpy making(&model, &IconModel::makingChanged);
        model.setFrame(QRectF(0.25, 0.25, 0.5, 0.5));
        model.setIconSource(picture(QStringLiteral("red.png"), Qt::red));
        QTRY_VERIFY_WITH_TIMEOUT(model.ready(), 10000);
        // It was being made, and is no longer.
        QCOMPARE(making.count(), 2);
        QVERIFY(!model.making());
        QCOMPARE(helperRuns(), 1);
        QCOMPARE(model.triangles(), 1);
        QCOMPARE(model.depth(), 5.0);
        const auto mesh = model.mesh();
        QCOMPARE(mesh->vertices[0], -20.0f);
        QCOMPARE(mesh->vertices[1], -10.0f);
        QCOMPARE(mesh->vertices[2], 5.0f);
        QCOMPARE(mesh->vertices[6], 0.25f + 0.1f * 0.5f);
        QCOMPARE(mesh->vertices[7], 1 - (0.25f + 0.7f * 0.5f));
        QVERIFY(qFuzzyCompare(mesh->minimum, QVector3D(-20, -10, -5)));
        // A new frame lays it anew, not made again.
        model.setFrame(QRectF(0, 0, 1, 1));
        QCOMPARE(model.mesh()->vertices[0], -40.0f);
        QCOMPARE(model.depth(), 10.0);
        QCOMPARE(helperRuns(), 1);

        // The same picture elsewhere is read, not made again.
        IconModel again;
        again.setIconSource(picture(QStringLiteral("red-again.png"), Qt::red));
        QTRY_VERIFY_WITH_TIMEOUT(again.ready(), 5000);
        QCOMPARE(helperRuns(), 1);
    }

    // A picture the helper fails is left without an object, and is not
    // asked for again at once.
    void failedPicturesStayWithout()
    {
        QFile fail(m_root.filePath(QStringLiteral("fail")));
        QVERIFY(fail.open(QIODevice::WriteOnly));
        fail.close();
        const QString blue = picture(QStringLiteral("blue.png"), Qt::blue);
        IconModel model;
        QSignalSpy making(&model, &IconModel::makingChanged);
        model.setIconSource(blue);
        QTRY_COMPARE_WITH_TIMEOUT(making.count(), 2, 10000);
        QVERIFY(!model.making());
        QVERIFY(!model.ready());
        const int runs = helperRuns();
        QVERIFY(fail.remove());
        IconModel again;
        again.setIconSource(blue);
        QTest::qWait(500);
        QVERIFY(!again.ready());
        QCOMPARE(helperRuns(), runs);
    }

    // The helper has too little memory for now: the icon does without, and
    // gets its object later by itself. Until then the helper is not started
    // for that picture, for another icon either.
    void refusedPicturesComeLater()
    {
        QFile refuse(m_root.filePath(QStringLiteral("refuse")));
        QVERIFY(refuse.open(QIODevice::WriteOnly));
        refuse.close();
        qputenv("ARCHDOCK_ICON_OBJECT_RETRY_MS", "2500");
        const QString green = picture(QStringLiteral("green.png"), Qt::green);
        const int runs = helperRuns();
        IconModel model;
        QSignalSpy making(&model, &IconModel::makingChanged);
        model.setIconSource(green);
        QTRY_COMPARE_WITH_TIMEOUT(making.count(), 2, 10000);
        QVERIFY(!model.making());
        QVERIFY(!model.ready());
        QVERIFY(refuse.remove());
        IconModel another;
        another.setIconSource(green);
        QTest::qWait(500);
        QCOMPARE(helperRuns(), runs + 1);
        QTRY_VERIFY_WITH_TIMEOUT(model.ready() && another.ready(), 15000);
        QCOMPARE(helperRuns(), runs + 2);
        qunsetenv("ARCHDOCK_ICON_OBJECT_RETRY_MS");
    }

    // A helper that fails each time without a verdict on the picture is
    // started a few times more, and then no longer.
    void retriesEnd()
    {
        QFile fail(m_root.filePath(QStringLiteral("fail")));
        QVERIFY(fail.open(QIODevice::WriteOnly));
        fail.close();
        qputenv("ARCHDOCK_ICON_OBJECT_RETRY_MS", "50");
        const int runs = helperRuns();
        IconModel model;
        model.setIconSource(picture(QStringLiteral("magenta.png"), Qt::magenta));
        QTRY_COMPARE_WITH_TIMEOUT(helperRuns(), runs + 4, 15000);
        QTest::qWait(500);
        QCOMPARE(helperRuns(), runs + 4);
        QVERIFY(!model.making());
        QVERIFY(!model.ready());
        QVERIFY(fail.remove());
        qunsetenv("ARCHDOCK_ICON_OBJECT_RETRY_MS");
    }

    // An object's file that cannot be read any more is made again.
    void aDamagedObjectIsMadeAgain()
    {
        const QString drawn = picture(QStringLiteral("olive.png"), QColor(90, 110, 30));
        const QDir objects(m_root.filePath(QStringLiteral("cache/arch-dock/icon-objects")));
        const auto kept = [&objects] {
            const QStringList names = objects.entryList({QStringLiteral("*.adicon")}, QDir::Files);
            return QSet<QString>(names.cbegin(), names.cend());
        };
        const QSet<QString> before = kept();
        {
            IconModel model;
            model.setIconSource(drawn);
            QTRY_VERIFY_WITH_TIMEOUT(model.ready(), 10000);
        }
        const QSet<QString> made = kept() - before;
        QCOMPARE(made.size(), 1);
        QFile file(objects.filePath(*made.cbegin()));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("cut short");
        file.close();
        // Enough others that the one read before is let go of.
        QObject others;
        for (int other = 0; other < 60; ++other)
        {
            auto *model = new IconModel(&others);
            model->setIconSource(picture(QStringLiteral("other-%1.png").arg(other), QColor(200, other * 4, 5)));
        }
        const auto othersReady = [&others] {
            const auto models = others.findChildren<IconModel *>();
            return std::all_of(models.cbegin(), models.cend(), [](const IconModel *model) { return model->ready(); });
        };
        QTRY_VERIFY_WITH_TIMEOUT(othersReady(), 60000);
        IconModel again;
        again.setIconSource(drawn);
        QTRY_VERIFY_WITH_TIMEOUT(again.ready(), 10000);
        QVERIFY(loadIconObject(file.fileName()).has_value());
    }

    // An icon showing its object is given another picture, which has none:
    // the relief cut from that picture stands in, never an object with
    // nothing in it.
    void aPictureWithoutAnObjectKeepsItsRelief()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            Item {
                width: 96; height: 96
                property alias iconSource: icon.iconSource
                readonly property var solid: icon.solidMesh
                readonly property string kind: solid ? String(solid.kind) : ""
                readonly property int triangles: solid ? solid.triangles : 0
                readonly property bool empty: solid ? solid.triangles === 0 : false
                property bool wasEmpty: false
                onEmptyChanged: if (empty) wasEmpty = true
                IconScene {
                    id: icon
                    logicalSize: 64
                    meshVisualActive: true
                    solidDepth: 0.5
                    solidRelief: "modelled"
                    reducedMotion: true
                }
            }
        )", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(96, 96);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("iconSource"),
             QUrl::fromLocalFile(picture(QStringLiteral("cyan.png"), Qt::cyan)).toString()}}));
        auto *item = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(item);
        item->setParentItem(window.contentItem());
        QTRY_COMPARE_WITH_TIMEOUT(object->property("kind").toString(), QStringLiteral("modelled"), 10000);
        QCOMPARE(object->property("triangles").toInt(), 1);

        QFile fail(m_root.filePath(QStringLiteral("fail")));
        QVERIFY(fail.open(QIODevice::WriteOnly));
        fail.close();
        QVERIFY(object->setProperty("iconSource",
            QUrl::fromLocalFile(picture(QStringLiteral("yellow.png"), Qt::yellow)).toString()));
        QTRY_VERIFY_WITH_TIMEOUT(object->property("kind").toString() != QStringLiteral("modelled"), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(object->property("triangles").toInt() > 0, 10000);
        QVERIFY(object->property("kind").toString() != QStringLiteral("modelled"));
        QVERIFY(!object->property("wasEmpty").toBool());
        QVERIFY(fail.remove());
    }

    // An icon on a flat panel wearing its object. Drawn in software, where
    // there is no 3D, its flat picture stays; a hover that shrinks the
    // picture lays the object anew and takes no other picture for it; and
    // on a finer screen the light it is made of as a hologram is as strong.
    void aFlatIconWearsItsObject()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            IconScene {
                logicalSize: 64
                solidOnFlat: true
                solidDepth: 0.5
                solidRelief: "modelled"
                reducedMotion: true
                readonly property string kind: solidMesh ? String(solidMesh.kind) : ""
                readonly property real pictureScale: glyphItem.scale
                iconStyleDefinition: ({
                    format: "org.archdock.icon-style", version: 1, id: "shrinks", valid: true, loadable: true,
                    glyphPolicy: { mode: "original", compatibleOnly: true },
                    layers: { rear: [], base: [], front: [] }, assetPaths: ({}),
                    states: [{ id: "normal", glyphOpacity: 1, glyphScale: 1 },
                             { id: "hover", glyphOpacity: 1, glyphScale: 0.8 }] })
            }
        )", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(96, 96);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.rendererInterface()->graphicsApi(), QSGRendererInterface::Software);
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("iconSource"),
             QUrl::fromLocalFile(picture(QStringLiteral("violet.png"), Qt::magenta)).toString()}}));
        auto *item = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(item);
        item->setParentItem(window.contentItem());
        const auto taken = [&object] { return object->property("solidPictureUrl").toString(); };
        QTRY_COMPARE_WITH_TIMEOUT(object->property("kind").toString(), QStringLiteral("modelled"), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!taken().isEmpty(), 5000);
        QTest::qWait(300);

        auto *loader = item->findChild<QQuickItem *>(QStringLiteral("flat-icon-solid-view"));
        auto *solid = item->findChild<QQuickItem *>(QStringLiteral("icon-layer-solid"));
        QVERIFY(loader && solid);
        QVERIFY(!object->property("flatSolidShown").toBool());
        QVERIFY(!solid->isVisible());

        const QString resting = taken();
        QVERIFY(object->setProperty("hovered", true));
        QTRY_COMPARE(object->property("pictureScale").toDouble(), 0.8);
        QTest::qWait(500);
        QCOMPARE(object->property("kind").toString(), QStringLiteral("modelled"));
        QCOMPARE(taken(), resting);

        auto *view = qvariant_cast<QQuickItem *>(loader->property("item"));
        if (!view)
            QSKIP("built without Qt Quick 3D");
        auto *model = view->findChild<QObject *>(QStringLiteral("flat-icon-solid"));
        QVERIFY(model);
        auto *light = qvariant_cast<QObject *>(model->property("objectHologramMaterial"));
        QVERIFY(light);
        QCOMPARE(view->property("finerPixels").toDouble(), 1.0);
        QVERIFY(view->setProperty("finerPixels", 2.0));
        QCOMPARE(light->property("finerPixels").toDouble(), 2.0);
    }

    // An icon's solid cut from its picture is the same wherever the icon
    // stands on its tile: as large, as deep, with all its parts, and at its
    // new place at once, before another is cut. What it wears lies on it,
    // from a 3D panel's live picture of the icon as from the saved one of a
    // flat panel.
    void aMovedIconsSolidIsTheSame_data()
    {
        QTest::addColumn<bool>("in3D");
        QTest::addColumn<QString>("relief");
        QTest::newRow("block, 3D panel") << true << QStringLiteral("block");
        QTest::newRow("rounded, 3D panel") << true << QStringLiteral("rounded");
        QTest::newRow("block, flat panel") << false << QStringLiteral("block");
        QTest::newRow("rounded, flat panel") << false << QStringLiteral("rounded");
    }
    void aMovedIconsSolidIsTheSame()
    {
        QFETCH(bool, in3D);
        QFETCH(QString, relief);
        // A disc with parts of its own on it.
        QImage drawn(256, 256, QImage::Format_ARGB32_Premultiplied);
        drawn.fill(Qt::transparent);
        {
            QPainter painter(&drawn);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(30, 90, 200));
            painter.drawEllipse(QRectF(8, 8, 240, 240));
            painter.setBrush(Qt::white);
            painter.drawRoundedRect(QRectF(60, 60, 60, 136), 12, 12);
            painter.setBrush(QColor(210, 40, 40));
            painter.drawEllipse(QRectF(140, 90, 70, 70));
        }
        const QString file = m_root.filePath(QStringLiteral("parts.png"));
        QVERIFY(drawn.save(file));
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import ArchDock.Rendering 1.0
            IconScene {
                property int aside: 0
                readonly property Item pictureLayer: glyphLayerItem
                logicalSize: 52
                solidDepth: 0.5
                tileShape: "rounded"
                appearance: "glass"
                showReflection: false
                reducedMotion: true
                tileSettings: ({ iconTileMode: "custom", iconTilesEnabled: true, iconTileIconOffsetX: aside })
            }
        )", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(200, 120);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({
            {QStringLiteral("iconSource"), QUrl::fromLocalFile(file).toString()},
            {QStringLiteral("solidRelief"), relief},
            {QStringLiteral("meshVisualActive"), in3D},
            {QStringLiteral("solidOnFlat"), !in3D}}));
        auto *item = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(item);
        item->setParentItem(window.contentItem());
        // The solid as the icon shows it, in pixels.
        struct Seen
        {
            double width = 0, depth = 0, middle = 0;
            int triangles = 0;
        };
        // (The rendering module's class of that name, not the one built in here.)
        const auto solid = [&object] {
            auto *mesh = object->property("solidMesh").value<QObject *>();
            return mesh && mesh->inherits("IconSolidSource") ? static_cast<IconSolidSource *>(mesh) : nullptr;
        };
        const auto pixel = [&object] { return object->property("pictureLayer").value<QQuickItem *>()->width() / 100; };
        const auto seen = [&] {
            const auto mesh = solid()->mesh();
            return Seen{(mesh->maximum.x() - mesh->minimum.x()) * pixel(), solid()->property("depth").toDouble() * pixel(),
                        (mesh->maximum.x() + mesh->minimum.x()) / 2 * pixel(), solid()->property("triangles").toInt()};
        };
        const auto alike = [](const Seen &now, const Seen &then, double middle, double share) {
            const bool same = std::abs(now.width - then.width) < share * then.width
                && std::abs(now.depth - then.depth) < share * then.depth && std::abs(now.middle - middle) < 1
                && std::abs(now.triangles - then.triangles) < 2 * share * then.triangles;
            if (!same)
                qWarning() << "width" << now.width << then.width << "depth" << now.depth << then.depth << "middle"
                           << now.middle << middle << "triangles" << now.triangles << then.triangles;
            return same;
        };
        QTRY_VERIFY_WITH_TIMEOUT(solid(), 10000);
        QTest::qWait(400);
        const Seen resting = seen();
        QVERIFY(resting.width > 20 && resting.depth > 2 && std::abs(resting.middle) < 1);

        // Moved, it is the same one, at once and once it rests there.
        QVERIFY(object->setProperty("aside", 30));
        QVERIFY2(alike(seen(), resting, 30, 0.01), "while the slider moves");
        QTest::qWait(600);
        QVERIFY2(alike(seen(), resting, 30, 0.01), "once it rests");

        // Cut there, it is the same to within a pixel of the small picture it
        // is cut from (some 43 across).
        const QPointer<QObject> last(solid());
        QVERIFY(object->setProperty("solidRelief", QStringLiteral("auto")));
        QTRY_VERIFY_WITH_TIMEOUT(solid() && solid() != last, 10000);
        const QPointer<QObject> other(solid());
        QVERIFY(object->setProperty("solidRelief", relief));
        QTRY_VERIFY_WITH_TIMEOUT(solid() && solid() != other, 10000);
        QTest::qWait(400);
        QVERIFY2(alike(seen(), resting, 30, 0.1), "cut there");

        // Moved in the moment between the drawing of its picture and the
        // answer, it is cut from the picture as it lies there now.
        const QPointer<QObject> third(solid());
        QVERIFY(object->setProperty("solidRelief", QStringLiteral("auto")));
        QTRY_VERIFY_WITH_TIMEOUT(solid() && solid() != third, 10000);
        QTest::qWait(400);
        bool moved = false;
        connect(&window, &QQuickWindow::frameSwapped, object.get(), [&] {
            if (!std::exchange(moved, true)) object->setProperty("aside", 0);
        });
        QVERIFY(object->setProperty("solidRelief", relief));
        QTRY_VERIFY(moved);
        QTest::qWait(1000);
        QVERIFY2(alike(seen(), resting, 0, 0.1), "moved while its picture was taken");
        QVERIFY(object->setProperty("aside", 30));

        // Where on the picture its points lie: on the icon.
        QImage worn;
        if (in3D)
        {
            worn = drawn.scaled(64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        else
        {
            worn = QImage(QUrl(object->property("solidPictureUrl").toString()).toLocalFile());
            QVERIFY(!worn.isNull());
        }
        const QRectF frame = object->property("solidPictureFrame").toRectF();
        const auto mesh = solid()->mesh();
        int on = 0, all = 0;
        for (std::size_t v = 0; v < mesh->vertices.size(); v += IconObjectMesh::stride, ++all)
        {
            QPointF at(mesh->vertices[v + 6], 1 - mesh->vertices[v + 7]);
            if (in3D) at = QPointF((at.x() - frame.x()) / frame.width(), (at.y() - frame.y()) / frame.height());
            const QPoint point(int(std::floor(at.x() * worn.width())), int(std::floor(at.y() * worn.height())));
            // (Its outline lies on the picture's own edge.)
            const QRect near(point - QPoint(2, 2), QSize(5, 5));
            bool found = false;
            for (int y = near.top(); y <= near.bottom() && !found; ++y)
                for (int x = near.left(); x <= near.right() && !found; ++x)
                    found = worn.rect().contains(x, y) && qAlpha(worn.pixel(x, y)) > 128;
            on += found;
        }
        QVERIFY2(on == all, qPrintable(QStringLiteral("%1 of %2 points").arg(on).arg(all)));
    }

    // Two panels of one program save the picture an icon's solid wears to one
    // file: a panel reading it meanwhile keeps the whole one it began with.
    void aSolidsPictureIsWrittenWhole()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(ARCHDOCK_RENDERING_IMPORT_ROOT));
        QQmlComponent component(&engine);
        component.setData(R"(
            import ArchDock.Rendering 1.0
            IconScene { logicalSize: 48; solidOnFlat: true; solidDepth: 0.5; solidRelief: "block"; reducedMotion: true }
        )", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(120, 60);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QVariantMap values{{QStringLiteral("iconSource"),
            QUrl::fromLocalFile(picture(QStringLiteral("shared.png"), QColor(20, 160, 90))).toString()}};
        const auto shown = [&] {
            auto *item = qobject_cast<QQuickItem *>(component.createWithInitialProperties(values, engine.rootContext()));
            if (item)
            {
                item->setParent(&window);
                item->setParentItem(window.contentItem());
            }
            return item;
        };
        auto *first = shown();
        QVERIFY(first);
        const auto taken = [](QQuickItem *icon) { return icon->property("solidPictureUrl").toString(); };
        QTRY_VERIFY_WITH_TIMEOUT(!taken(first).isEmpty(), 5000);
        QTest::qWait(300);
        QFile reading(QUrl(taken(first)).toLocalFile());
        QVERIFY(reading.open(QIODevice::ReadOnly));
        const auto standing = [&reading] {
            struct stat file = {};
            return fstat(reading.handle(), &file) == 0 ? int(file.st_nlink) : -1;
        };
        QCOMPARE(standing(), 1);
        auto *second = shown();
        QVERIFY(second);
        QTRY_COMPARE_WITH_TIMEOUT(taken(second), taken(first), 5000);
        QCOMPARE(standing(), 0);
        QVERIFY(!QImage::fromData(reading.readAll(), "PNG").isNull());
        QVERIFY(!QImage(reading.fileName()).isNull());
    }

    // A picture cut into a solid (IconCutter) comes from the decorations'
    // thread, wears the picture, and is at hand when asked for again.
    void aPictureIsCutOffThePanelsThread()
    {
        QImage disc(64, 64, QImage::Format_ARGB32_Premultiplied);
        disc.fill(Qt::transparent);
        {
            QPainter painter(&disc);
            painter.setBrush(Qt::green);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QRectF(8, 8, 48, 48));
        }
        const QUrl folder = QUrl::fromLocalFile(QFINDTESTDATA("../qml/ArchDock/Rendering/IconJob.js")).adjusted(QUrl::RemoveFilename);
        IconCutter cutter;
        cutter.setDirectory(folder);
        QSignalSpy given(&cutter, &IconCutter::cut);
        const auto last = [&given]() { return qobject_cast<IconCutSolid *>(given.last().first().value<QObject *>()); };
        cutter.ask(disc, QStringLiteral("auto"), true);
        QCOMPARE(given.count(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(given.count(), 1, 10000);
        QPointer<IconCutSolid> ball = last();
        QVERIFY(ball);
        QCOMPARE(ball->kind(), QStringLiteral("rounded"));
        QVERIFY(!ball->coloured());
        QVERIFY(ball->triangles() > 1000);
        // As wide as the disc on the picture's square, its rim drawn smooth.
        QVERIFY(std::abs(ball->mesh()->maximum.x() - 37.5f) < 1.0f);
        QVERIFY(ball->depth() > 10 && ball->reach() >= ball->depth());
        QVERIFY(ball->colour().at(1).toDouble() > 0.9 && ball->colour().at(0).toDouble() < 0.1);

        // Another relief is another solid; the last one goes once it is given.
        cutter.ask(disc, QStringLiteral("block"), true);
        QTRY_COMPARE_WITH_TIMEOUT(given.count(), 2, 10000);
        QCOMPARE(last()->kind(), QStringLiteral("block"));
        QVERIFY(last()->triangles() < 1000);
        QTRY_VERIFY(!ball);

        // Cut before, here or for another icon: given at once.
        IconCutter another;
        another.setDirectory(folder);
        QSignalSpy atOnce(&another, &IconCutter::cut);
        another.ask(disc, QStringLiteral("auto"), true);
        QCOMPARE(atOnce.count(), 1);

        // No longer wanted, none comes; an empty picture gives none.
        disc.fill(Qt::transparent);
        another.ask(disc, QStringLiteral("rounded"), true);
        another.cancel();
        QTest::qWait(300);
        QCOMPARE(atOnce.count(), 1);
        another.ask(disc, QStringLiteral("rounded"), true);
        QTRY_COMPARE_WITH_TIMEOUT(atOnce.count(), 2, 10000);
        QVERIFY(!atOnce.last().first().value<QObject *>());
    }

    // An icon's solid does not wait for the decorations asked for before it.
    void iconsGoBeforeWaitingDecorations()
    {
        QMutex mutex;
        QStringList order;
        const auto note = [&](const QString &name) {
            return [&, name](DecorationScripts &) { QMutexLocker lock(&mutex); order << name; };
        };
        QSemaphore started, go;
        DecorationWorker::post([&](DecorationScripts &) { started.release(); go.acquire(); });
        started.acquire();
        DecorationWorker::post(note(QStringLiteral("decoration 1")));
        DecorationWorker::post(note(QStringLiteral("decoration 2")));
        DecorationWorker::post(note(QStringLiteral("icon 1")), DecorationWorker::Soon);
        DecorationWorker::post(note(QStringLiteral("icon 2")), DecorationWorker::Soon);
        go.release();
        const auto done = [&]() { QMutexLocker lock(&mutex); return order.size() == 4; };
        QTRY_VERIFY(done());
        QCOMPARE(order, QStringList({QStringLiteral("icon 1"), QStringLiteral("icon 2"), QStringLiteral("decoration 1"),
                                     QStringLiteral("decoration 2")}));
    }

    // Nothing to show, nothing asked.
    void noSourceNoObject()
    {
        IconModel model;
        model.setIconSource(QString());
        QTest::qWait(100);
        QVERIFY(!model.ready());
        QVERIFY(!model.making());
    }

    // A new icon theme gives an icon by the same name another picture: its
    // object is looked for again, once, however often the change is told; a
    // picture's file is the same as before.
    void theIconThemeIsFollowed()
    {
        const QString themes = m_root.filePath(QStringLiteral("icons"));
        const auto theme = [&](const QString &name, QColor colour) {
            QDir().mkpath(themes + QStringLiteral("/%1/64").arg(name));
            QFile index(themes + QStringLiteral("/%1/index.theme").arg(name));
            QVERIFY(index.open(QIODevice::WriteOnly));
            index.write("[Icon Theme]\nName=" + name.toUtf8() + "\nDirectories=64\n[64]\nSize=64\nType=Fixed\n");
            const QString drawn = picture(name + QStringLiteral(".png"), colour);
            QVERIFY(QFile::copy(drawn, themes + QStringLiteral("/%1/64/archdock-themed.png").arg(name)));
        };
        theme(QStringLiteral("first"), QColor(10, 120, 200));
        theme(QStringLiteral("second"), QColor(200, 60, 10));
        const QStringList paths = QIcon::themeSearchPaths();
        const QString before = QIcon::themeName();
        const auto back = qScopeGuard([&] {
            QIcon::setThemeSearchPaths(paths);
            QIcon::setThemeName(before);
        });
        QIcon::setThemeSearchPaths({themes});
        QIcon::setThemeName(QStringLiteral("first"));
        IconModel themed, own;
        themed.setIconSource(QStringLiteral("archdock-themed"));
        own.setIconSource(picture(QStringLiteral("own-file.png"), QColor(1, 2, 3)));
        QTRY_VERIFY(themed.ready() && own.ready());
        const int runs = helperRuns();
        QSignalSpy looked(&themed, &IconModel::modelled), left(&own, &IconModel::modelled);
        QSignalSpy told(&IconThemeWatch::instance(), &IconThemeWatch::changed);
        // Icons cut from their own picture are told as well.
        IconCutter cutter;
        const int cut = cutter.iconThemes();
        QIcon::setThemeName(QStringLiteral("second"));
        const int revision = IconThemeWatch::instance().revision();
        for (int kind = 0; kind < 6; ++kind) IconThemeWatch::instance().themeChanged();
        QTRY_COMPARE(told.size(), 1);
        QCOMPARE(IconThemeWatch::instance().revision(), revision + 1);
        QCOMPARE(cutter.iconThemes(), cut + 1);
        QTRY_VERIFY(looked.size() > 0 && themed.ready() && !themed.making());
        QTRY_COMPARE(helperRuns(), runs + 1);
        QCOMPARE(left.size(), 0);
        // Drawn in the program's colours it is another picture once those have
        // changed: its object is looked for again then too, once, however many
        // colours were passed on the way.
        looked.clear();
        const QPalette colours = QGuiApplication::palette();
        const auto asBefore = qScopeGuard([&] { QGuiApplication::setPalette(colours); });
        QFile::remove(themes + QStringLiteral("/second/64/archdock-themed.png"));
        QVERIFY(QFile::copy(picture(QStringLiteral("accent.png"), QColor(90, 200, 90)),
                            themes + QStringLiteral("/second/64/archdock-themed.png")));
        // (Qt keeps a theme's pictures until it is told to look again.)
        QIcon::setThemeSearchPaths({themes});
        for (int kind = 0; kind < 4; ++kind)
        {
            QPalette other = colours;
            other.setColor(QPalette::Highlight, QColor(200, 40 * kind, 10));
            QGuiApplication::setPalette(other);
            QCoreApplication::processEvents();
        }
        QTRY_COMPARE(helperRuns(), runs + 2);
        QTRY_VERIFY(looked.size() > 0 && themed.ready() && !themed.making());
        QCOMPARE(left.size(), 0);
    }

    // Some icons of a theme are drawn in the program's colours: a picture made
    // of one is told when those change.
    void newColoursAreTold()
    {
        const QPalette before = QGuiApplication::palette();
        const auto back = qScopeGuard([&] { QGuiApplication::setPalette(before); });
        QSignalSpy told(&IconThemeWatch::instance(), &IconThemeWatch::coloursChanged);
        const QString colours = ArchDock::themeIconColours();
        QPalette other = before;
        other.setColor(QPalette::Highlight, QColor(200, 40, 10));
        QGuiApplication::setPalette(other);
        QTRY_VERIFY(told.size() > 0);
        QVERIFY(ArchDock::themeIconColours() != colours);
    }
};

QTEST_MAIN(IconModelTest)
#include "IconModelTest.moc"
