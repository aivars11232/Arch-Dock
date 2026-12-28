// The decoration lighting by itself: what the pictures of a scene hold, and
// the decoration as a solid for a 3D scene: its maps and its mesh.
//
// Set ARCHDOCK_DECORATION_BAKE=<scene.json>:<picture.png> to light a scene
// file and save it over the design pictures' background, for comparing with
// them by eye.
#include "DecorationLighting.h"
#include "DecorationRelief.h"
#include "DecorationTubes.h"
#include "DecorationWorker.h"
#include "LightMesh.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFile>
#include <QFloat16>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QtTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <thread>
#include <utility>

using namespace ArchDock;

namespace
{

QString materials() { return QStringLiteral(ARCHDOCK_DECORATION_MATERIALS); }

QJsonArray ring(const QList<QPointF> &points)
{
    QJsonArray result;
    for (const QPointF &p : points) result.append(QJsonArray{p.x(), p.y()});
    return result;
}

QJsonObject rectangle(qreal x, qreal y, qreal w, qreal h)
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("fill")},
                       {QStringLiteral("rings"), QJsonArray{ring({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}})}}};
}

QJsonObject straightPath(qreal x0, qreal x1, qreal y)
{
    QJsonArray points;
    for (int k = 0; k <= 20; ++k) points.append(QJsonArray{x0 + (x1 - x0) * k / 20.0, y});
    return QJsonObject{{QStringLiteral("points"), points}, {QStringLiteral("closed"), false}};
}

QJsonObject sceneOf(const QJsonArray &elements, QRect bounds, qreal hw = 24, QJsonObject path = {})
{
    return QJsonObject{{QStringLiteral("hw"), hw},
                       {QStringLiteral("elements"), elements},
                       {QStringLiteral("bounds"), QJsonObject{{QStringLiteral("x"), bounds.x()}, {QStringLiteral("y"), bounds.y()},
                                                              {QStringLiteral("width"), bounds.width()},
                                                              {QStringLiteral("height"), bounds.height()}}},
                       {QStringLiteral("path"), path.isEmpty() ? straightPath(bounds.left() + 20, bounds.right() - 20,
                                                                              bounds.center().y()) : path}};
}

// A layer's pixel at a point of the scene; a layer's picture covers only
// its own part of the whole.
QColor pixel(const DecorationBake &bake, const QString &layer, QPointF scenePoint)
{
    const QImage image = bake.layers.value(layer);
    const QPoint at = QPoint(int((scenePoint.x() - bake.bounds.x()) * bake.scale), int((scenePoint.y() - bake.bounds.y()) * bake.scale))
                      - bake.rects.value(layer).toRect().topLeft();
    return image.isNull() || !image.rect().contains(at) ? QColor(0, 0, 0, 0) : QColor::fromRgba(image.pixel(at));
}

QJsonObject glowingDot(QPointF centre, const QString &group, qreal lit = 1)
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("dot")}, {QStringLiteral("role"), QStringLiteral("line")},
                       {QStringLiteral("centre"), QJsonArray{centre.x(), centre.y()}}, {QStringLiteral("radius"), 4},
                       {QStringLiteral("group"), group}, {QStringLiteral("emissive"), 0.9}, {QStringLiteral("lit"), lit},
                       {QStringLiteral("glow"), QStringLiteral("#ffffff")},
                       {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#ffffff")}}}};
}

// A look on a ring of radius 150 round (0, 0), its band 30 either way, as a 3D
// panel has it: its scene, and the solid's surface maps.
std::pair<QJsonObject, DecorationSurface> solidRing(const QString &look, const QJsonObject &choices = {})
{
    DecorationScripts own;
    QString error;
    const QJSValue job = own.module(QStringLiteral(ARCHDOCK_DECORATION_SCRIPTS) + QStringLiteral("/DecorationJob.js"), &error);
    DecorationSurface failed;
    failed.error = error;
    if (job.isUndefined()) return {{}, failed};
    QJsonArray points;
    for (int k = 0; k < 120; ++k)
        points.append(QJsonObject{{"x", 150 * std::cos(k * M_PI / 60)}, {"y", 150 * std::sin(k * M_PI / 60)}});
    const QString text = QString::fromUtf8(QJsonDocument(QJsonObject{{"decoration", look}, {"halfWidth", 30}, {"relief", true},
        {"choices", choices}, {"path", QJsonObject{{"points", points}, {"closed", true}}}}).toJson(QJsonDocument::Compact));
    const QJsonObject scene = QJsonDocument::fromJson(job.property("sceneText").call({text, -1.0, 30.0}).toString().toUtf8()).object();
    return {scene, decorationSurface(scene, materials(), 2)};
}

// A 3D scene's light as a screen shows it, with the glow the scene's bloom lays
// over it (glow.frag), about three tenths of it.
float litOnScreen(float light)
{
    return std::min(1.0f, std::pow(std::clamp(light, 0.0f, 1.0f), 1 / 2.2f) + std::pow(std::clamp(0.3f * light, 0.0f, 1.0f), 1 / 2.2f));
}

} // namespace

class DecorationLightingTest : public QObject
{
    Q_OBJECT

private slots:
    void bakeFileOnRequest()
    {
        const QByteArray request = qgetenv("ARCHDOCK_DECORATION_BAKE");
        if (request.isEmpty()) QSKIP("no scene file asked for");
        const QList<QByteArray> parts = request.split(':');
        QFile file(QString::fromLocal8Bit(parts.value(0)));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject scene = QJsonDocument::fromJson(file.readAll()).object();
        QElapsedTimer timer;
        timer.start();
        // A third file: the icon a part of it is shaped as.
        const DecorationBake bake = bakeDecoration(scene, materials(), 1, 3'000'000, {}, {QImage(QString::fromLocal8Bit(parts.value(2)))});
        qInfo("lit in %lld ms, layers %s", timer.elapsed(), qPrintable(QStringList(bake.layers.keys()).join(u',')));
        QVERIFY(bake.error.isEmpty());
        // The design pictures' background, the base and every layer over it.
        QImage out(bake.layers.value(QStringLiteral("base")).size(), QImage::Format_ARGB32_Premultiplied);
        QPainter painter(&out);
        QLinearGradient background(0, 0, 0, out.height());
        background.setColorAt(0, QColor(0x26, 0x32, 0x4a));
        background.setColorAt(1, QColor(0x12, 0x18, 0x22));
        painter.fillRect(out.rect(), background);
        painter.drawImage(0, 0, bake.layers.value(QStringLiteral("base")));
        for (auto it = bake.layers.cbegin(); it != bake.layers.cend(); ++it)
            if (it.key() != QLatin1String("base")) painter.drawImage(bake.rects.value(it.key()).toRect().topLeft(), it.value());
        painter.end();
        QVERIFY(out.save(QString::fromLocal8Bit(parts.value(1))));
    }

    void emptySceneSaysSo()
    {
        const DecorationBake bake = bakeDecoration(QJsonObject{}, materials(), 1);
        QCOMPARE(bake.error, QStringLiteral("empty-scene"));
        QVERIFY(bake.layers.isEmpty());
    }

    void bodyCoversItsShapeAndCastsAShadow()
    {
        QJsonObject body = rectangle(60, 40, 200, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c03030")}});
        body.insert(QStringLiteral("profile"), QStringLiteral("bevel"));
        const DecorationBake bake = bakeDecoration(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1);
        QVERIFY(bake.error.isEmpty());
        QVERIFY(bake.layers.contains(QStringLiteral("base")));
        const QColor inside = pixel(bake, QStringLiteral("base"), {160, 60});
        QCOMPARE(inside.alpha(), 255);
        QVERIFY2(inside.red() > inside.green() * 2, "the body keeps its red");
        // Far from it: nothing; just below and right of it: its shadow.
        QCOMPARE(pixel(bake, QStringLiteral("base"), {10, 10}).alpha(), 0);
        QVERIFY(pixel(bake, QStringLiteral("base"), {200, 84}).alpha() > 20);
        // Its top edge, bevelled toward the light, is lit more than its
        // bottom edge.
        const QColor top = pixel(bake, QStringLiteral("base"), {160, 41.5});
        const QColor bottom = pixel(bake, QStringLiteral("base"), {160, 78.5});
        QVERIFY(top.lightness() > bottom.lightness());
        // Lit from below, the other way round.
        QJsonObject turned = sceneOf({body}, QRect(0, 0, 320, 120));
        turned.insert(QStringLiteral("light"), QJsonObject{{QStringLiteral("x"), 1}, {QStringLiteral("y"), -1}});
        const DecorationBake below = bakeDecoration(turned, materials(), 1);
        QVERIFY(pixel(below, QStringLiteral("base"), {160, 78.5}).lightness()
                > pixel(below, QStringLiteral("base"), {160, 41.5}).lightness());
    }

    // The materials' pictures are let go of once nothing is built any more,
    // and read again for the next look, which is the same.
    void materialPicturesAreLetGo()
    {
        QJsonObject body = rectangle(20, 40, 280, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("leather-red")}});
        const auto drawn = [&] {
            return bakeDecoration(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1).layers.value(QStringLiteral("base"));
        };
        const QImage first = drawn();
        QVERIFY(!first.isNull());
        QVERIFY(forgetMaterialPictures() > 0);
        QCOMPARE(forgetMaterialPictures(), 0);
        QCOMPARE(drawn(), first);
    }

    // A part shaped as an icon has the picture's outline and colours, upright
    // and as large as its place holds; made of a material it keeps that.
    void aPartTakesAnIconsShapeAndColours()
    {
        // Wider than tall: red on the left, blue on the right, with a notch
        // out of its upper right corner.
        QImage icon(80, 40, QImage::Format_ARGB32_Premultiplied);
        icon.fill(QColor(200, 30, 30));
        QPainter painter(&icon);
        painter.fillRect(40, 0, 40, 40, QColor(30, 40, 200));
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.fillRect(60, 0, 20, 20, Qt::transparent);
        painter.end();
        QJsonObject part = rectangle(80, 40, 80, 80);
        part.insert(QStringLiteral("role"), QStringLiteral("part"));
        part.insert(QStringLiteral("icon"), QStringLiteral("picture"));
        part.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#20c020")}});
        const auto lit = [&](const QJsonObject &element, const QImage &picture) {
            return bakeDecoration(sceneOf({element}, QRect(0, 0, 240, 160)), materials(), 1, 3'000'000, {}, {picture});
        };
        const QString base = QStringLiteral("base");
        const DecorationBake coloured = lit(part, icon);
        QVERIFY2(coloured.error.isEmpty(), qPrintable(coloured.error));
        // In the middle of its place, 80 by 40.
        const QColor left = pixel(coloured, base, {95, 85}), right = pixel(coloured, base, {130, 90});
        QVERIFY2(left.alpha() > 240 && left.red() > 2 * left.blue(), qPrintable(left.name(QColor::HexArgb)));
        QVERIFY2(right.alpha() > 240 && right.blue() > 2 * right.red(), qPrintable(right.name(QColor::HexArgb)));
        QVERIFY(pixel(coloured, base, {120, 50}).red() < 40 && pixel(coloured, base, {120, 50}).blue() < 40);
        const QColor notch = pixel(coloured, base, {152, 66});
        QVERIFY2(notch.red() < 40 && notch.blue() < 40, qPrintable(notch.name(QColor::HexArgb)));

        part.insert(QStringLiteral("icon"), QStringLiteral("shape"));
        const DecorationBake shaped = lit(part, icon);
        const QColor metal = pixel(shaped, base, {95, 85});
        QVERIFY2(metal.alpha() > 240 && metal.green() > 2 * metal.red(), qPrintable(metal.name(QColor::HexArgb)));
        // Nothing is drawn of an icon that could not be read.
        QVERIFY(pixel(lit(part, {}), base, {95, 85}).green() < 40);

        // Of several icons it is the one it counts to, and one that fills its
        // place is as tall as that, its sides cut off.
        part.insert(QStringLiteral("icon"), QStringLiteral("picture"));
        part.insert(QStringLiteral("piece"), 1);
        part.insert(QStringLiteral("fills"), true);
        QImage other(80, 40, QImage::Format_ARGB32_Premultiplied);
        other.fill(QColor(30, 200, 30));
        const DecorationBake filled = bakeDecoration(sceneOf({part}, QRect(0, 0, 240, 160)), materials(), 1, 3'000'000, {}, {icon, other});
        const QColor edge = pixel(filled, base, {120, 50});
        QVERIFY2(edge.alpha() > 240 && edge.green() > 2 * edge.red(), qPrintable(edge.name(QColor::HexArgb)));
    }

    // A picture cut out by its own outline (a leaf's) lies on its element as
    // that is turned: hung the other way up, or at an angle, all of it turns.
    void aCutOutPictureTurnsWithItsElement()
    {
        const auto lit = [](const QTransform &turn) {
            QList<QPointF> corners;
            // Its lower edge first, as ContourFrames has them.
            for (const QPointF &corner : {QPointF(-33, 45), QPointF(33, 45), QPointF(33, -45), QPointF(-33, -45)})
                corners.append(turn.map(corner) + QPointF(120, 80));
            const QJsonObject leaf{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("part")},
                                   {QStringLiteral("rings"), QJsonArray{ring(corners)}},
                                   {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("leaf-oak")},
                                       {QStringLiteral("fit"), true}, {QStringLiteral("cut"), true}}}};
            return bakeDecoration(sceneOf({leaf}, QRect(0, 0, 240, 160)), materials(), 1);
        };
        const auto shown = [](const DecorationBake &bake, QPointF at) {
            const QColor colour = pixel(bake, QStringLiteral("base"), at);
            return colour.alpha() > 200 && colour.red() + colour.green() + colour.blue() > 60;
        };
        const DecorationBake upright = lit({});
        QVERIFY2(upright.error.isEmpty(), qPrintable(upright.error));
        for (const QTransform &turn : {QTransform().rotate(180), QTransform().rotate(90), QTransform().rotate(-26)})
        {
            const DecorationBake turned = lit(turn);
            int same = 0, all = 0, leaf = 0;
            for (int x = -30; x <= 30; x += 3)
                for (int y = -42; y <= 42; y += 3)
                {
                    const bool was = shown(upright, QPointF(120.5 + x, 80.5 + y));
                    same += was == shown(turned, turn.map(QPointF(x, y)) + QPointF(120.5, 80.5));
                    leaf += was;
                    ++all;
                }
            QVERIFY2(leaf > all / 4 && leaf < all * 9 / 10, qPrintable(QStringLiteral("%1 of %2").arg(leaf).arg(all)));
            QVERIFY2(same > all * 93 / 100, qPrintable(QStringLiteral("%1 of %2").arg(same).arg(all)));
        }
    }

    // Nothing of a cut out picture that touches its one side is seen at the other.
    void aCutOutPictureEndsAtItsSides()
    {
        for (const char *texture : {"log-end", "leaf-ivy", "leaf-oak", "leaf-plane", "leaf-round", "leaf-vine"})
        {
            const QRectF place(60, 30, 100, 100);
            const QJsonObject slice{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("part")},
                                    {QStringLiteral("rings"), QJsonArray{ring({place.bottomLeft(), place.bottomRight(), place.topRight(), place.topLeft()})}},
                                    {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QLatin1String(texture)},
                                        {QStringLiteral("fit"), true}, {QStringLiteral("cut"), true}}}};
            const DecorationSurface made = decorationSurface(sceneOf({slice}, QRect(0, 0, 220, 160)), materials(), 1);
            QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
            const QImage photo(materials() + QStringLiteral("/deco-") + QLatin1String(texture) + QStringLiteral(".png"));
            QVERIFY(!photo.isNull());
            // Along each side, where the photo has nothing there is nothing.
            int seen = 0;
            for (int k = 2; k < 98; ++k)
                for (const QPoint &at : {QPoint(0, k), QPoint(99, k), QPoint(k, 0), QPoint(k, 99)})
                {
                    int own = 0;
                    const int u = at.x() * photo.width() / 100, v = at.y() * photo.height() / 100;
                    const int reach = 3 * std::max(photo.width(), photo.height()) / 100;
                    for (int y = std::max(0, v - reach); y <= std::min(photo.height() - 1, v + reach); y += 2)
                        for (int x = std::max(0, u - reach); x <= std::min(photo.width() - 1, u + reach); x += 2)
                            own = std::max(own, qAlpha(photo.pixel(x, y)));
                    seen += own < 8 && made.cover[std::size_t(30 + at.y()) * 220 + 60 + at.x()] > 0.03f;
                }
            QVERIFY2(seen == 0, qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(texture)).arg(seen)));
        }
    }

    // Light that runs over the panel leaves the panel's own picture as it is,
    // and the next frame of a loop then has that one again.
    void lightRunsOverWhatStaysAsItIs()
    {
        QJsonObject body = rectangle(20, 40, 280, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("leather-red")}});
        body.insert(QStringLiteral("profile"), QStringLiteral("bevel"));
        const auto running = [&body](double x, bool streams) {
            QJsonObject light = glowingDot({x, 60}, QStringLiteral("lights"));
            light.insert(QStringLiteral("streams"), streams);
            return sceneOf({body, light}, QRect(0, 0, 320, 120));
        };
        const QString base = QStringLiteral("base"), lights = QStringLiteral("lights");
        const QImage alone = bakeDecoration(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1).layers.value(base);
        DecorationStill still;
        const DecorationBake first = bakeDecoration(running(100, true), materials(), 1, 3'000'000, {}, {}, &still);
        const DecorationBake next = bakeDecoration(running(150, true), materials(), 1, 3'000'000, {}, {}, &still);
        QCOMPARE(first.layers.value(base), alone);
        QCOMPARE(next.layers.value(base), alone);
        QCOMPARE(next.layers.value(base).cacheKey(), first.layers.value(base).cacheKey());
        // The light itself is as it is alone, wherever it is.
        QCOMPARE(next.layers.value(lights), bakeDecoration(running(150, true), materials(), 1).layers.value(lights));
        QVERIFY(pixel(next, lights, {150, 60}).lightness() > 180);
        QCOMPARE(pixel(next, lights, {100, 60}).alpha(), 0);
        // One that is a part of the panel is in its picture, and that is lit again.
        const DecorationBake part = bakeDecoration(running(150, false), materials(), 1, 3'000'000, {}, {}, &still);
        QVERIFY(part.layers.value(base) != alone);
        QCOMPARE(part.layers.value(base), bakeDecoration(running(150, false), materials(), 1).layers.value(base));
        // It shines past the panel's edge too.
        QJsonObject beside = glowingDot({310, 60}, lights);
        beside.insert(QStringLiteral("streams"), true);
        QVERIFY(pixel(bakeDecoration(sceneOf({body, beside}, QRect(0, 0, 340, 120)), materials(), 1), lights, {310, 60}).lightness() > 180);
    }

    // The window a bar is seen through never cuts its shadow off in a line.
    void aShadowIsGoneBeforeTheWindowEnds()
    {
        QJsonObject body = rectangle(20, 20, 200, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c03030")}});
        QJsonObject scene = sceneOf({body}, QRect(0, 0, 240, 100));
        const QString base = QStringLiteral("base");
        const int whole = pixel(bakeDecoration(scene, materials(), 1), base, {120, 64}).alpha();
        QVERIFY2(whole > 20, qPrintable(QString::number(whole)));
        scene.insert(QStringLiteral("clip"), QJsonObject{{QStringLiteral("x"), 0}, {QStringLiteral("y"), 0}, {QStringLiteral("width"), 240},
                                                         {QStringLiteral("height"), 66}, {QStringLiteral("fade"), 1}});
        const DecorationBake seen = bakeDecoration(scene, materials(), 1);
        const int left = pixel(seen, base, {120, 64}).alpha();
        QVERIFY2(left < whole / 3, qPrintable(QStringLiteral("%1 of %2").arg(left).arg(whole)));
        QCOMPARE(pixel(seen, base, {120, 40}).alpha(), 255);
        QCOMPARE(pixel(seen, base, {120, 57}).alpha(), 255);
    }

    // Nor is a light's glow: it has died out where the window ends, and is as
    // round as before nearer to the light.
    void aGlowIsGoneBeforeTheWindowEnds()
    {
        const QString lights = QStringLiteral("lights");
        QJsonObject light = glowingDot({120, 40}, lights);
        light.insert(QStringLiteral("radius"), 6);
        light.insert(QStringLiteral("glowGain"), 3.5);
        QJsonObject scene = sceneOf({light}, QRect(0, 0, 240, 100));
        const int whole = pixel(bakeDecoration(scene, materials(), 1), lights, {120, 26}).alpha();
        scene.insert(QStringLiteral("clip"), QJsonObject{{QStringLiteral("x"), 0}, {QStringLiteral("y"), 22}, {QStringLiteral("width"), 240},
                                                         {QStringLiteral("height"), 78}, {QStringLiteral("fade"), 1}});
        const DecorationBake seen = bakeDecoration(scene, materials(), 1);
        const int edge = pixel(seen, lights, {120, 26}).alpha();
        QVERIFY2(whole > 12 && edge < 0.4 * whole, qPrintable(QStringLiteral("%1 of %2").arg(edge).arg(whole)));
        const int up = pixel(seen, lights, {120, 32}).alpha(), aside = pixel(seen, lights, {128, 40}).alpha();
        QVERIFY2(aside > 0 && std::abs(up - aside) < 0.45 * aside, qPrintable(QStringLiteral("%1 above, %2 beside").arg(up).arg(aside)));
    }

    // What grew out of another part is one piece with it: at its root nothing
    // of its outline is seen in that, and past it it is as it would be alone.
    void aShootIsOnePieceWithItsTrunk()
    {
        QJsonObject trunk = rectangle(20, 90, 240, 50);
        trunk.insert(QStringLiteral("profile"), QStringLiteral("cylinder"));
        QJsonObject shoot = rectangle(125, 20, 18, 90);
        shoot.insert(QStringLiteral("role"), QStringLiteral("part"));
        shoot.insert(QStringLiteral("profile"), QStringLiteral("tube"));
        shoot.insert(QStringLiteral("stack"), true);
        QJsonObject grown = shoot;
        grown.insert(QStringLiteral("grown"), QJsonObject{{QStringLiteral("at"), QJsonArray{134, 110}}, {QStringLiteral("reach"), 24}});
        const auto lit = [](const QJsonArray &elements) { return bakeDecoration(sceneOf(elements, QRect(0, 0, 280, 160)), materials(), 1); };
        const DecorationBake alone = lit({trunk}), laid = lit({trunk, shoot}), one = lit({trunk, grown});
        QVERIFY2(one.error.isEmpty(), qPrintable(one.error));
        const QString base = QStringLiteral("base");
        // How much the two pictures differ along a line across the shoot.
        const auto apart = [&base](const DecorationBake &a, const DecorationBake &b, int y) {
            int most = 0;
            for (int x = 118; x < 150; ++x)
                most = std::max(most, std::abs(pixel(a, base, QPointF(x, y)).lightness() - pixel(b, base, QPointF(x, y)).lightness()));
            return most;
        };
        QVERIFY2(apart(laid, alone, 108) > 25, "laid on it, it is seen there");
        QVERIFY2(apart(one, alone, 108) < 10, qPrintable(QString::number(apart(one, alone, 108))));
        QVERIFY2(apart(one, laid, 45) < 4, qPrintable(QString::number(apart(one, laid, 45))));
    }

    // A trunk that divides into limbs has no step where a thin one leaves it:
    // it is as round as it is thick everywhere, and as high in its middle.
    void aTrunkDividesWithoutAStep()
    {
        QJsonObject wood = rectangle(20, 50, 160, 40);
        QJsonArray rings = wood.value(QStringLiteral("rings")).toArray();
        rings.append(ring({{150, 56}, {260, 26}, {262, 34}, {150, 72}}));
        rings.append(ring({{150, 70}, {250, 104}, {247, 110}, {150, 88}}));
        wood.insert(QStringLiteral("rings"), rings);
        wood.insert(QStringLiteral("evenodd"), false);
        wood.insert(QStringLiteral("role"), QStringLiteral("body"));
        wood.insert(QStringLiteral("profile"), QStringLiteral("cylinder"));
        wood.insert(QStringLiteral("height"), 0.55);
        QJsonObject limbs = wood;
        limbs.insert(QStringLiteral("limbs"), true);
        const DecorationSurface one = decorationSurface(sceneOf({limbs}, QRect(0, 0, 300, 140)), materials(), 1);
        QVERIFY2(one.error.isEmpty(), qPrintable(one.error));
        const auto at = [](const DecorationSurface &surface, int x, int y) { return surface.rise[std::size_t(y) * 300 + std::size_t(x)]; };
        // Along the trunk's middle and round it, half as high as it is wide.
        QVERIFY2(std::abs(at(one, 80, 70) - 20) < 1, qPrintable(QString::number(at(one, 80, 70))));
        QVERIFY2(std::abs(at(one, 80, 58) - std::sqrt(20.0 * 20 - 12 * 12)) < 1.5, qPrintable(QString::number(at(one, 80, 58))));
        // Up a limb it is lower and lower, and its steepest is at its sides.
        QVERIFY(at(one, 200, 50) > at(one, 230, 40) && at(one, 230, 40) > at(one, 252, 33));
        float most = 0;
        for (int x = 60; x < 190; ++x)
            for (int y = 40; y < 105; ++y)
            {
                bool deep = true;
                for (int dy = -5; dy <= 5 && deep; ++dy)
                    for (int dx = -5; dx <= 5 && deep; ++dx) deep = one.cover[std::size_t(y + dy) * 300 + std::size_t(x + dx)] > 0.99f;
                if (deep) most = std::max({most, std::abs(at(one, x + 1, y) - at(one, x, y)), std::abs(at(one, x, y + 1) - at(one, x, y))});
            }
        QVERIFY2(most < 1.5, qPrintable(QString::number(most)));
    }

    // A trunk that ends in limbs before its line does is a tube up to there,
    // closed at its first point of no width: nothing goes on along the line.
    void aTrunkEndsWhereItsWidthDoes()
    {
        const auto trunk = [](bool closed) {
            QJsonArray points;
            for (int x = 0; x <= 300; x += 10)
                points.append(QJsonArray{x, 50, x < 30 || x > 250 ? 0 : x > 230 ? 260 - x : 20});
            return QJsonObject{{QStringLiteral("points"), points}, {QStringLiteral("body"), true}, {QStringLiteral("closed"), closed},
                               {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#806040")}}}};
        };
        const DecorationTubes made = decorationTubes({trunk(false)}, {}, 20, materials());
        QCOMPARE(made.spines.size(), std::size_t(1));
        QCOMPARE(made.spines.front().points.front().x(), 20.0f);
        QCOMPARE(made.spines.front().points.back().x(), 260.0f);
        QCOMPARE(decorationTubes({trunk(true)}, {}, 20, materials()).spines.front().points.size(), std::size_t(31));
    }

    // A knot hole on a round trunk lies wholly over the bark, or the bark hid
    // all but its edge, with its lip round it, of bark; a mushroom stands out of
    // the trunk's side, with a top and an underside.
    void whatIsOnARoundTrunkIsSeen()
    {
        QJsonArray points;
        for (int x = 0; x <= 300; x += 10) points.append(QJsonArray{x, 50, 20});
        const QJsonObject trunk{{QStringLiteral("points"), points}, {QStringLiteral("body"), true},
                                {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#806040")}}}};
        const auto disc = [](double x, double y, double size) {
            QList<QPointF> all;
            for (int k = 0; k <= 32; ++k) all.append(QPointF(x + size * std::cos(k * M_PI / 16), y + size * std::sin(k * M_PI / 16)));
            return ring(all);
        };
        const QJsonObject hole{{QStringLiteral("rings"), QJsonArray{disc(150, 52, 12)}}, {QStringLiteral("lip"), disc(150, 52, 16)},
                               {QStringLiteral("colour"), QStringLiteral("#203040")}, {QStringLiteral("hollow"), true}};
        const QJsonObject shelf{{QStringLiteral("rings"), QJsonArray{disc(80, 72, 8)}}, {QStringLiteral("colour"), QStringLiteral("#c0a060")},
                                {QStringLiteral("stands"), true}};
        const auto pointsOf = [](const TubeMesh &mesh, float kind, std::size_t from) {
            std::vector<QVector3D> found;
            for (std::size_t at = from; at < mesh.vertices.size(); at += TubeMesh::stride)
                if (mesh.vertices[at + 8] == kind) found.emplace_back(mesh.vertices[at], mesh.vertices[at + 1], mesh.vertices[at + 2]);
            return found;
        };
        const std::size_t bare = decorationTubes({trunk}, {}, 20, materials()).mesh.vertices.size();
        const auto off = [](const QVector3D &p) { return std::hypot(p.y() + 50, p.z()); };
        const TubeMesh cut = decorationTubes({trunk}, {hole}, 20, materials()).mesh;
        const auto dark = pointsOf(cut, 3, bare), lip = pointsOf(cut, 1, bare);
        QVERIFY(dark.size() > 100 && lip.size() > 100);
        for (const QVector3D &p : dark)
        {
            QVERIFY2(off(p) > 20.2, qPrintable(QString::number(off(p))));
            QVERIFY(p.z() > 0 && std::hypot(p.x() - 150, p.y() + 52) < 12.6);
        }
        float most = 0, least = 100;
        for (const QVector3D &p : lip)
        {
            most = std::max(most, float(off(p)));
            least = std::min(least, float(off(p)));
        }
        QVERIFY2(most > 22 && least < 20, qPrintable(QStringLiteral("%1 to %2").arg(least).arg(most)));
        const auto cap = pointsOf(decorationTubes({trunk}, {shelf}, 20, materials()).mesh, 3, bare);
        QVERIFY(cap.size() > 100);
        float low = 100, high = -100, out = 0;
        for (const QVector3D &p : cap)
        {
            low = std::min(low, p.z());
            high = std::max(high, p.z());
            out = std::max(out, -p.y() - 70);
        }
        QVERIFY2(out > 9 && high - low > 4, qPrintable(QStringLiteral("%1 out, %2 thick").arg(out).arg(high - low)));
    }

    // A bevel along a slant is one even slope: as high everywhere as it is
    // far from the edge, with no steps in it.
    void aBevelIsEvenAlongASlant()
    {
        QJsonObject body{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                         {QStringLiteral("rings"), QJsonArray{ring({{30, 40}, {270, 101}, {270, 130}, {30, 130}})}},
                         {QStringLiteral("profile"), QStringLiteral("bevel")}, {QStringLiteral("height"), 0.4}, {QStringLiteral("bevel"), 0.25}};
        const DecorationSurface made = decorationSurface(sceneOf({body}, QRect(0, 0, 300, 160)), materials(), 1);
        QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
        const double length = std::hypot(240.0, 61.0), nx = -61 / length, ny = 240 / length;
        // The slope's own height there, a pixel in from the edge being one down it.
        double least = 0, most = 0;
        for (int x = 60; x < 230; ++x)
            for (int y = 50; y < 125; ++y)
            {
                const double away = (x + 0.5 - 30) * nx + (y + 0.5 - 40) * ny;
                if (away < 0.8 || away > 4.5) continue;
                const double u = (away + 1) / 6, off = made.rise[std::size_t(y) * 300 + std::size_t(x)] - 9.6 * u * u * (3 - 2 * u);
                least = std::min(least, off);
                most = std::max(most, off);
            }
        QVERIFY2(least > -0.1 && most < 0.1, qPrintable(QStringLiteral("%1 to %2").arg(least).arg(most)));
    }

    // A round knob is as round as if turned: it falls straight away from its
    // middle all round, though its outline is a row of points. So does the end
    // of a long one, and its straight sides stay straight.
    void aDomeHasNoRays_data()
    {
        QTest::addColumn<int>("longer");
        QTest::newRow("a disc") << 0;
        QTest::newRow("a pill") << 60;
    }
    void aDomeHasNoRays()
    {
        QFETCH(int, longer);
        QList<QPointF> outline;
        for (const int end : {0, 1})
            for (int k = -10; k <= 10; ++k)
            {
                const double turn = end * M_PI + k * M_PI / 20;
                outline.append(QPointF(80.3 + (end ? 0 : longer) + 40 * std::cos(turn), 60.2 + 40 * std::sin(turn)));
            }
        QJsonObject knob{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                         {QStringLiteral("rings"), QJsonArray{ring(outline)}},
                         {QStringLiteral("profile"), QStringLiteral("dome")}, {QStringLiteral("height"), 0.5}};
        const int width = 160 + longer;
        const DecorationSurface made = decorationSurface(sceneOf({knob}, QRect(0, 0, width, 120)), materials(), 1);
        QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
        const auto rise = [&](int x, int y) { return double(made.rise[std::size_t(y) * std::size_t(width) + std::size_t(x)]); };
        double most = 0;
        for (int y = 22; y < 98; ++y)
            for (int x = 42; x < 118 + longer; ++x)
            {
                const double middle = std::clamp(x + 0.5, 80.3, 80.3 + longer), dx = x + 0.5 - middle, dy = y + 0.5 - 60.2, away = std::hypot(dx, dy);
                if (away < 16 || away > 35) continue;
                const double sx = rise(x - 1, y) - rise(x + 1, y), sy = rise(x, y - 1) - rise(x, y + 1);
                most = std::max(most, std::abs(sx * dy - sy * dx) / away / std::hypot(sx, sy));
            }
        QVERIFY2(most < 0.05, qPrintable(QStringLiteral("%1 degrees aside").arg(std::asin(std::min(1.0, most)) * 180 / M_PI)));
    }

    // A thin line has no bump where it starts to curve: along the straight
    // piece its edge pixels are covered in part, and no more of them where it
    // bends away from there.
    void aThinLineHasNoBumpWhereItBends()
    {
        QJsonArray points;
        for (int x = 30; x <= 150; x += 3) points.append(QJsonArray{x, 50.06});
        for (int k = 1; k <= 20; ++k)
            points.append(QJsonArray{150 + 40 * std::sin(k * 0.075), 50.06 + 40 * (1 - std::cos(k * 0.075))});
        for (const bool taper : {false, true})
        {
            const QJsonObject line{{QStringLiteral("type"), QStringLiteral("stroke")}, {QStringLiteral("role"), QStringLiteral("line")},
                                   {QStringLiteral("points"), points}, {QStringLiteral("width"), 3.3}, {QStringLiteral("taper"), taper}};
            const DecorationSurface made = decorationSurface(sceneOf({line}, QRect(0, 0, 220, 120)), materials(), 1);
            QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
            const auto cover = [&](int x, int y) { return made.cover[std::size_t(y) * 220 + std::size_t(x)]; };
            QVERIFY(cover(60, 50) > 0.99f);
            // Along both of its edges the cover falls off or stays as it is:
            // the line is level or narrows, and turns down.
            for (int x = 40; x < 165; ++x)
                QVERIFY2(cover(x + 1, 48) <= cover(x, 48) + 0.02f, qPrintable(QStringLiteral("%1: %2 after %3").arg(x).arg(cover(x + 1, 48)).arg(cover(x, 48))));
        }
    }

    // The bright rim of polished metal runs on where its edge slopes, as
    // bright there as along the straight piece.
    void aBrightRimRunsOnOverASlope()
    {
        QJsonObject body{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                         {QStringLiteral("rings"), QJsonArray{ring({{30, 100}, {110, 100}, {170, 45}, {230, 100}, {310, 100}, {310, 150}, {30, 150}})}},
                         {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#d8b04a")}}},
                         {QStringLiteral("metal"), 1}, {QStringLiteral("rough"), 0.05},
                         {QStringLiteral("profile"), QStringLiteral("bevel")}, {QStringLiteral("height"), 0.4}, {QStringLiteral("bevel"), 0.25}};
        const DecorationBake bake = bakeDecoration(sceneOf({body}, QRect(0, 0, 340, 190)), materials(), 1);
        QVERIFY2(bake.error.isEmpty(), qPrintable(bake.error));
        // The brightest there is across the edge at a place along it.
        const auto rim = [&](double x, double y, double nx, double ny) {
            int most = 0;
            for (double away = 1; away < 7; away += 0.5)
                most = std::max(most, pixel(bake, QStringLiteral("base"), QPointF(x + away * nx, y + away * ny)).green());
            return most;
        };
        const int level = rim(70, 100, 0, 1);
        QVERIFY2(level > 150, qPrintable(QString::number(level)));
        const double length = std::hypot(60.0, 55.0);
        for (double u = 0.25; u < 0.8; u += 0.1)
        {
            const int up = rim(110 + 60 * u, 100 - 55 * u, 55 / length, 60 / length), down = rim(170 + 60 * u, 45 + 55 * u, -55 / length, 60 / length);
            QVERIFY2(up > 0.8 * level && down > 0.8 * level, qPrintable(QStringLiteral("%1: %2 up, %3 down, %4 level").arg(u).arg(up).arg(down).arg(level)));
        }
    }

    // An opening leaves nothing of what lies under it, nor of its light, and
    // everything of what comes after it.
    void anOpeningClearsWhatLiesUnderIt()
    {
        QJsonObject under = rectangle(40, 40, 160, 80);
        under.insert(QStringLiteral("role"), QStringLiteral("part"));
        under.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c03030")}});
        QJsonObject opening = rectangle(80, 60, 80, 40);
        opening.insert(QStringLiteral("role"), QStringLiteral("part"));
        opening.insert(QStringLiteral("opens"), true);
        QJsonObject over = rectangle(130, 60, 30, 40);
        over.insert(QStringLiteral("role"), QStringLiteral("part"));
        over.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#30c030")}});
        const DecorationBake bake = bakeDecoration(
            sceneOf({under, glowingDot({100, 80}, QStringLiteral("a")), opening, over}, QRect(0, 0, 240, 160)), materials(), 1);
        QVERIFY2(bake.error.isEmpty(), qPrintable(bake.error));
        const QString base = QStringLiteral("base");
        QVERIFY(pixel(bake, base, {60, 80}).red() > 100);
        const QColor open = pixel(bake, base, {100, 80});
        QVERIFY2(open.red() < 40 && open.green() < 40, qPrintable(open.name(QColor::HexArgb)));
        for (auto it = bake.layers.cbegin(); it != bake.layers.cend(); ++it)
            if (it.key() != base) QVERIFY2(pixel(bake, it.key(), {100, 80}).alpha() < 40, qPrintable(it.key()));
        QVERIFY(pixel(bake, base, {145, 80}).green() > 100);
    }

    void lensGivesItsOwnLightAndAHalo()
    {
        QJsonObject lens{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("part")},
                         {QStringLiteral("kind"), QStringLiteral("lens")}, {QStringLiteral("group"), QStringLiteral("lights")},
                         {QStringLiteral("profile"), QStringLiteral("dome")}, {QStringLiteral("emissive"), 0.95},
                         {QStringLiteral("glow"), QStringLiteral("#ff3b1f")},
                         {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#ff3b1f")}}},
                         {QStringLiteral("lens"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#ff3b1f")},
                                                               {QStringLiteral("centre"), QJsonArray{160, 60}},
                                                               {QStringLiteral("radius"), 20}}}};
        QJsonArray circle;
        QList<QPointF> points;
        for (int k = 0; k < 48; ++k)
            points.append(QPointF(160 + 20 * std::cos(k * 2 * M_PI / 48), 60 + 20 * std::sin(k * 2 * M_PI / 48)));
        lens.insert(QStringLiteral("rings"), QJsonArray{ring(points)});
        const DecorationBake bake = bakeDecoration(sceneOf({lens}, QRect(0, 0, 320, 120)), materials(), 1);
        QVERIFY(bake.layers.contains(QStringLiteral("lights")));
        const QColor core = pixel(bake, QStringLiteral("lights"), {156, 57});
        QVERIFY2(core.red() > 200, "the lens is lit by its own light");
        // The halo reaches past the glass, over nothing in the base.
        const QColor halo = pixel(bake, QStringLiteral("lights"), {160, 86});
        QVERIFY(halo.alpha() > 0);
        QVERIFY(halo.red() >= halo.blue());
        QVERIFY(pixel(bake, QStringLiteral("base"), {160, 104}).alpha() < 60);
    }

    void groupsHaveTheirOwnPictures()
    {
        QJsonArray elements;
        int index = 0;
        for (const QString group : {QStringLiteral("stars"), QStringLiteral("blinkA"), QStringLiteral("blinkB")})
            elements.append(glowingDot(QPointF(60 + 80 * index++, 60), group));
        const DecorationBake bake = bakeDecoration(sceneOf(elements, QRect(0, 0, 320, 120)), materials(), 1);
        for (const QString group : {QStringLiteral("stars"), QStringLiteral("blinkA"), QStringLiteral("blinkB")})
            QVERIFY2(bake.layers.contains(group), qPrintable(group));
        // Each light is in its own group's picture only.
        QVERIFY(pixel(bake, QStringLiteral("stars"), {60, 60}).alpha() > 100);
        QCOMPARE(pixel(bake, QStringLiteral("stars"), {140, 60}).alpha(), 0);
        QVERIFY(pixel(bake, QStringLiteral("blinkA"), {140, 60}).alpha() > 100);
        // A group's picture covers only as far as its light reaches.
        const QRect whole = bake.rects.value(QStringLiteral("base")).toRect();
        const QRect stars = bake.rects.value(QStringLiteral("stars")).toRect();
        QVERIFY(whole.contains(stars));
        QVERIFY(stars.width() < whole.width());
        QCOMPARE(bake.layers.value(QStringLiteral("stars")).size(), stars.size());
    }

    void chasedLightsGiveLessLight()
    {
        const DecorationBake bake = bakeDecoration(
            sceneOf({glowingDot({80, 60}, QStringLiteral("lights")), glowingDot({240, 60}, QStringLiteral("lights"), 0.3)},
                    QRect(0, 0, 320, 120)),
            materials(), 1);
        const QColor full = pixel(bake, QStringLiteral("lights"), {80, 70});
        const QColor dimmed = pixel(bake, QStringLiteral("lights"), {240, 70});
        QVERIFY(full.alpha() > 0);
        QVERIFY2(dimmed.alpha() < full.alpha() * 0.6, "a light chased away gives a third of its halo");
    }

    void aBakeNoLongerWantedStops()
    {
        int asked = 0;
        const DecorationBake bake = bakeDecoration(sceneOf({rectangle(60, 40, 200, 40)}, QRect(0, 0, 320, 120)), materials(), 1,
                                                   3'000'000, [&asked]() { return ++asked > 1; });
        QCOMPARE(bake.error, QStringLiteral("cancelled"));
        QVERIFY(bake.layers.isEmpty());
    }

    void pictureFollowsARingWithoutHoles()
    {
        // A ring band of a nebula picture laid along a closed path.
        QJsonArray outer, inner, path;
        QList<QPointF> outerPoints, innerPoints;
        for (int k = 0; k < 72; ++k)
        {
            const double a = k * 2 * M_PI / 72;
            outerPoints.append(QPointF(150 + 110 * std::cos(a), 150 + 110 * std::sin(a)));
            innerPoints.prepend(QPointF(150 + 70 * std::cos(a), 150 + 70 * std::sin(a)));
            path.append(QJsonArray{150 + 90 * std::cos(a), 150 + 90 * std::sin(a)});
        }
        QJsonObject body{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                         {QStringLiteral("evenodd"), true}, {QStringLiteral("rings"), QJsonArray{ring(outerPoints), ring(innerPoints)}},
                         {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-carina")},
                                                                 {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0.1}}},
                         {QStringLiteral("profile"), QStringLiteral("bevel")}, {QStringLiteral("emissive"), 0.6}};
        const DecorationBake bake = bakeDecoration(
            sceneOf({body}, QRect(0, 0, 300, 300), 20, QJsonObject{{QStringLiteral("points"), path}, {QStringLiteral("closed"), true}}),
            materials(), 1);
        QVERIFY(bake.error.isEmpty());
        int dark = 0, samples = 0;
        for (int k = 0; k < 360; k += 3)
        {
            const double a = k * M_PI / 180;
            const QColor c = pixel(bake, QStringLiteral("base"), {150 + 90 * std::cos(a), 150 + 90 * std::sin(a)});
            QCOMPARE(c.alpha(), 255);
            ++samples;
            if (c.lightness() < 4) ++dark;
        }
        QVERIFY2(dark < samples / 10, "the picture covers the band all the way round");
        // The hole in the middle stays clear.
        QVERIFY(pixel(bake, QStringLiteral("base"), {150, 150}).alpha() < 40);
    }

    // A picture drawn like a frieze (rows of ornament) runs along the panel
    // on every edge, its middle row on the band's: an upright panel has what
    // a lying one has, turned.
    void aFriezeRunsAlongThePanel()
    {
        const auto band = [](bool down) {
            QJsonObject body = down ? rectangle(20, 20, 48, 360) : rectangle(20, 20, 360, 48);
            body.insert(QStringLiteral("role"), QStringLiteral("body"));
            body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("gilded-porcelain")},
                                                               {QStringLiteral("frieze"), true}, {QStringLiteral("scale"), 1}, {QStringLiteral("relief"), 0}});
            QJsonArray points;
            for (int k = 0; k <= 20; ++k) points.append(down ? QJsonArray{44, 20 + 18 * k} : QJsonArray{20 + 18 * k, 44});
            return decorationSurface(sceneOf({body}, down ? QRect(0, 0, 88, 400) : QRect(0, 0, 400, 88), 24,
                                             QJsonObject{{QStringLiteral("points"), points}, {QStringLiteral("closed"), false}}), materials(), 1);
        };
        const DecorationSurface lying = band(false), upright = band(true);
        QVERIFY2(lying.error.isEmpty() && upright.error.isEmpty(), qPrintable(lying.error + upright.error));
        // (The blue of it: the ground is white, the ornament gold.)
        const auto blue = [](const DecorationSurface &made, int x, int y) {
            return int(uchar(made.albedo[4 * (qsizetype(y) * made.size.width() + x) + 2])); };
        double off = 0, least = 255, most = 0;
        int count = 0, gold = 0;
        for (int along = 30; along < 370; ++along)
        {
            int own = 0;
            for (int across = 24; across < 64; ++across)
            {
                const int a = blue(lying, along, across), b = blue(upright, 87 - across, along);
                off += std::abs(a - b);
                least = std::min<double>(least, a);
                most = std::max<double>(most, a);
                own += b < 170 ? 1 : 0;
                ++count;
            }
            // Somewhere across it there is ornament all along: no bare stretch.
            if (own > 1) ++gold;
        }
        QVERIFY2(most - least > 80, "something is painted on it");
        QVERIFY2(off / count < 6, qPrintable(QString::number(off / count)));
        QVERIFY2(gold > 330, qPrintable(QString::number(gold)));
        // The curls lie in the middle: as much ornament to the one side as to the other.
        int above = 0, below = 0;
        for (int along = 30; along < 370; ++along)
            for (int across = 1; across < 20; ++across)
            {
                above += blue(lying, along, 44 - across) < 170 ? 1 : 0;
                below += blue(lying, along, 43 + across) < 170 ? 1 : 0;
            }
        QVERIFY2(std::abs(above - below) < 0.2 * (above + below), qPrintable(QStringLiteral("%1 and %2").arg(above).arg(below)));
    }

    // A picture laid along a closed band is on each side of it what it is as
    // far along a straight one, whatever other side lies near: once round its
    // first half and back round its second.
    void aPictureKeepsItsPlaceOnClosedBands_data()
    {
        QTest::addColumn<QList<QPointF>>("path");
        QList<QPointF> triangle, star, circle;
        for (int k = 0; k < 3; ++k) triangle << QPointF(200 + 140 * std::sin(k * 2 * M_PI / 3), 200 - 140 * std::cos(k * 2 * M_PI / 3));
        for (int k = 0; k < 12; ++k) star << QPointF(200 + (k % 2 ? 98 : 170) * std::sin(k * M_PI / 6), 200 - (k % 2 ? 98 : 170) * std::cos(k * M_PI / 6));
        for (int k = 0; k < 72; ++k) circle << QPointF(200 + 60 * std::sin(k * M_PI / 36), 200 - 60 * std::cos(k * M_PI / 36));
        QTest::newRow("triangle") << triangle;
        QTest::newRow("star") << star;
        QTest::newRow("small ring") << circle;
        // (A grid's frame: its long sides lie near each other, its corners do not.)
        QTest::newRow("long frame") << QList<QPointF>{{20, 175}, {380, 175}, {380, 225}, {20, 225}};
    }
    void aPictureKeepsItsPlaceOnClosedBands()
    {
        QFETCH(QList<QPointF>, path);
        const qreal hw = 20;
        const auto worn = [hw](QJsonObject body, QRect bounds, const QJsonObject &along) {
            body.insert(QStringLiteral("role"), QStringLiteral("body"));
            body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-southern-ring")},
                                                               {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0}});
            return decorationSurface(sceneOf({body}, bounds, hw, along), materials(), 1);
        };
        double length = 0;
        for (int k = 0; k < path.size(); ++k) length += QLineF(path[k], path[(k + 1) % path.size()]).length();
        const int half = int(length / 2);
        const DecorationSurface straight = worn(rectangle(0, 10, half + 40, 40), QRect(0, 0, half + 40, 60), straightPath(0, half + 40, 30));
        const DecorationSurface closed = worn(rectangle(0, 0, 400, 400), QRect(0, 0, 400, 400),
                                              QJsonObject{{QStringLiteral("points"), ring(path)},
                                                          {QStringLiteral("closed"), true}});
        QVERIFY2(straight.error.isEmpty() && closed.error.isEmpty(), qPrintable(straight.error + closed.error));
        const auto off = [](const DecorationSurface &one, QPointF p, const DecorationSurface &other, QPointF q) {
            int most = 0;
            for (int c = 0; c < 3; ++c)
                most = std::max(most, std::abs(int(uchar(one.albedo[4 * (qsizetype(p.y()) * one.size.width() + qsizetype(p.x())) + c]))
                                               - int(uchar(other.albedo[4 * (qsizetype(q.y()) * other.size.width() + qsizetype(q.x())) + c]))));
            return most;
        };
        int places = 0, wrong = 0;
        double from = 0;
        for (int k = 0; k < path.size(); ++k)
        {
            const QLineF side(path[k], path[(k + 1) % path.size()]);
            const QPointF dir = (side.p2() - side.p1()) / side.length(), across(-dir.y(), dir.x());
            for (double s = 0.5; s < side.length(); s += 1)
                for (const int t : {-6, 0, 6})
                {
                    // (Not in a sharp corner, where the two sides meet.)
                    if (side.length() > 30 && (s < 12 || s > side.length() - 12)) continue;
                    const double at = from + s;
                    ++places;
                    if (off(closed, side.p1() + dir * s + across * t, straight, QPointF(std::min(at, length - at), 30 + t)) > 60) ++wrong;
                }
            from += side.length();
        }
        QVERIFY(places > 500);
        QVERIFY2(wrong < 0.04 * places, qPrintable(QStringLiteral("%1 of %2 places have another part of the picture").arg(wrong).arg(places)));
    }

    // A ring cut into pieces has the picture an uncut one has, also where the
    // band reaches as far in as the ring's middle.
    void aCutRingKeepsItsPicture_data()
    {
        QTest::addColumn<int>("corners");
        QTest::addColumn<qreal>("radius");
        QTest::newRow("circle") << 64 << 145.0;
        QTest::newRow("larger circle") << 64 << 170.0;
        QTest::newRow("octagon") << 8 << 145.0;
        QTest::newRow("hexagon") << 6 << 145.0;
    }
    void aCutRingKeepsItsPicture()
    {
        QFETCH(int, corners);
        QFETCH(qreal, radius);
        const qreal hw = 30.6;
        const QPointF middle(200, 200);
        const auto around = [middle](double turn, double far) { return middle + QPointF(std::cos(turn), std::sin(turn)) * far; };
        QList<QPointF> path;
        for (int k = 0; k < corners; ++k) path << around(2 * M_PI * k / corners, radius);
        const QJsonObject along{{QStringLiteral("points"), ring(path)}, {QStringLiteral("closed"), true}};
        const auto worn = [&](const QList<QJsonArray> &pieces) {
            QJsonArray bodies;
            for (const QJsonArray &piece : pieces)
                bodies.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                                          {QStringLiteral("rings"), QJsonArray{piece}},
                                          {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-southern-ring")},
                                                                                 {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0}}}});
            return decorationSurface(sceneOf(bodies, QRect(0, 0, 400, 400), hw, along), materials(), 1);
        };
        QList<QJsonArray> cut;
        const int parts = 24;
        for (int k = 0; k < parts; ++k)
        {
            const double from = 2 * M_PI * k / parts, to = 2 * M_PI * (k + 1) / parts;
            cut << ring({around(from, 60), around(from, 199), around(to, 199), around(to, 60)});
        }
        const DecorationSurface whole = worn({ring({{0, 0}, {400, 0}, {400, 400}, {0, 400}})}), pieces = worn(cut);
        QVERIFY2(whole.error.isEmpty() && pieces.error.isEmpty(), qPrintable(whole.error + pieces.error));
        int places = 0, wrong = 0;
        for (int k = 0; k < parts; ++k)
            for (double turn = 0.2; turn < 0.85; turn += 0.05)
                for (double far = radius * std::cos(M_PI / corners) - 20; far < radius + 20; far += 2)
                {
                    const QPointF at = around(2 * M_PI * (k + turn) / parts, far);
                    const qsizetype n = 4 * (qsizetype(at.y()) * whole.size.width() + qsizetype(at.x()));
                    int most = 0;
                    for (int c = 0; c < 3; ++c) most = std::max(most, std::abs(int(uchar(whole.albedo[n + c])) - int(uchar(pieces.albedo[n + c]))));
                    ++places;
                    wrong += most > 12;
                }
        QVERIFY(places > 3000);
        QVERIFY2(wrong < 0.01 * places, qPrintable(QStringLiteral("%1 of %2 places have another part of the picture").arg(wrong).arg(places)));
    }

    // Where two sides of a frame lie nearer to each other than the band is
    // wide (a panel of one row), each has its picture as far as the middle
    // between them, whichever is laid first.
    void aNarrowFrameIsHalvedBetweenItsSides_data()
    {
        QTest::addColumn<bool>("below");
        QTest::newRow("upper side first") << false;
        QTest::newRow("lower side first") << true;
    }
    void aNarrowFrameIsHalvedBetweenItsSides()
    {
        QFETCH(bool, below);
        const qreal hw = 30.6;
        QList<QPointF> corners{{60, 80}, {340, 80}, {340, 116}, {60, 116}};
        if (below) corners = {corners[2], corners[3], corners[0], corners[1]};
        const auto worn = [&](const QList<QPointF> &path, bool closed) {
            const QJsonObject body{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                                   {QStringLiteral("rings"), QJsonArray{ring({{20, 40}, {380, 40}, {380, 156}, {20, 156}})}},
                                   {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-southern-ring")},
                                                                          {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0}}}};
            return decorationSurface(sceneOf({body}, QRect(0, 0, 400, 200), hw,
                                             QJsonObject{{QStringLiteral("points"), ring(path)}, {QStringLiteral("closed"), closed}}), materials(), 1);
        };
        const DecorationSurface whole = worn(corners, true), side = worn({corners[0], corners[1]}, false);
        QVERIFY2(whole.error.isEmpty() && side.error.isEmpty(), qPrintable(whole.error + side.error));
        int places = 0, wrong = 0;
        for (int far = 1; far < 17; ++far)
            for (int x = 100; x < 300; ++x)
            {
                const qsizetype n = 4 * (qsizetype(below ? 115 - far : 80 + far) * whole.size.width() + x);
                int most = 0;
                for (int c = 0; c < 3; ++c) most = std::max(most, std::abs(int(uchar(whole.albedo[n + c])) - int(uchar(side.albedo[n + c]))));
                ++places;
                wrong += most > 12;
            }
        QVERIFY2(wrong < 0.01 * places, qPrintable(QStringLiteral("%1 of %2 places have the other side's picture").arg(wrong).arg(places)));
    }

    // A band thicker than a long picture reaches has no line where that
    // begins again.
    void aThickBandShowsNoLineInItsPicture()
    {
        QJsonObject body = rectangle(20, 20, 560, 120);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-pillars")},
                                                           {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0}});
        const DecorationSurface made = decorationSurface(sceneOf({body}, QRect(0, 0, 600, 160), 24), materials(), 1);
        QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
        // How much a row differs from the one above it, on the whole.
        std::vector<double> step;
        for (int y = 24; y < 136; ++y)
        {
            double sum = 0;
            for (int x = 40; x < 560; ++x)
                for (int c = 0; c < 3; ++c)
                    sum += std::abs(int(uchar(made.albedo[4 * (qsizetype(y) * 600 + x) + c])) - int(uchar(made.albedo[4 * (qsizetype(y - 1) * 600 + x) + c])));
            step.push_back(sum / (520 * 3));
        }
        std::vector<double> sorted = step;
        std::sort(sorted.begin(), sorted.end());
        const double usual = sorted[sorted.size() / 2], most = sorted.back();
        QVERIFY2(usual > 0.5 && most < 3.5 * usual, qPrintable(QStringLiteral("%1 where most are %2").arg(most).arg(usual)));
    }

    // A rod hidden at its end runs on there (`beyond`): it is lit there as it
    // is in its middle, with no slanting cut.
    void aRodRunsOnWhereItsEndIsHidden()
    {
        for (const double end : {280.0, 280.4, 280.7})
        {
            QJsonObject rod{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                            {QStringLiteral("rings"), QJsonArray{ring({{20, 30}, {end, 30}, {end, 70}, {20, 70}})}},
                            {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#d0d0d0")}}},
                            {QStringLiteral("profile"), QStringLiteral("cylinder")}, {QStringLiteral("height"), 0.55}, {QStringLiteral("rough"), 0.3}};
            const auto rises = [&](const QJsonObject &body, int x) {
                const DecorationSurface made = decorationSurface(sceneOf({body}, QRect(0, 0, 320, 100)), materials(), 1);
                double off = 0;
                for (int y = 32; y < 68; ++y)
                    off = std::max<double>(off, std::abs(made.rise[std::size_t(y) * 320 + std::size_t(x)] - made.rise[std::size_t(y) * 320 + 150]));
                return off;
            };
            QVERIFY(rises(rod, 278) > 1);
            rod.insert(QStringLiteral("beyond"), QJsonArray{ring({{end - 2.4, 30}, {end + 24, 30}, {end + 24, 70}, {end - 2.4, 70}})});
            const double off = rises(rod, 278);
            QVERIFY2(off < 0.1, qPrintable(QStringLiteral("%1: %2").arg(end).arg(off)));
        }
    }

    // Lit finer than shown and averaged, a picture lies where it did, its
    // edges as covered as they are, and no pixel stands out.
    void averagedPicturesStayWhereTheyAre()
    {
        const auto body = [](double x) {
            QJsonObject own{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                            {QStringLiteral("rings"), QJsonArray{ring({{x, 30}, {150, 30}, {150, 70}, {x, 70}})}},
                            {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#808080")}}}};
            return sceneOf({own, glowingDot({100, 50}, QStringLiteral("lights"))}, QRect(0, 0, 200, 101));
        };
        double before = -1;
        for (double x = 50; x < 51.05; x += 0.1)
        {
            const DecorationBake fine = averaged(bakeDecoration(body(x), materials(), 2, 12'000'000), 2);
            QVERIFY2(fine.error.isEmpty(), qPrintable(fine.error));
            QCOMPARE(fine.scale, 1.0);
            QCOMPARE(fine.layers.value(QStringLiteral("base")).size(), QSize(200, 101));
            // The further in the edge, the less of its pixels it covers, evenly.
            double cover = 0;
            for (double px = 48.5; px < 54; ++px) cover += pixel(fine, QStringLiteral("base"), {px, 50}).alphaF();
            if (before >= 0) QVERIFY2(before - cover > 0.03 && before - cover < 0.17, qPrintable(QStringLiteral("%1: %2 after %3").arg(x).arg(cover).arg(before)));
            before = cover;
        }
        const DecorationBake once = bakeDecoration(body(50), materials(), 1), fine = averaged(bakeDecoration(body(50), materials(), 2, 12'000'000), 2);
        QCOMPARE(fine.layers.keys().size(), once.layers.keys().size());
        // The light's middle is where it was, with as much light round it.
        const auto weight = [](const DecorationBake &bake) {
            const QImage light = bake.layers.value(QStringLiteral("lights"));
            const QPoint corner = bake.rects.value(QStringLiteral("lights")).toRect().topLeft();
            double sum = 0, x = 0, y = 0;
            for (int row = 0; row < light.height(); ++row)
                for (int column = 0; column < light.width(); ++column)
                {
                    const double own = qAlpha(light.pixel(column, row));
                    sum += own;
                    x += own * (corner.x() + column + 0.5);
                    y += own * (corner.y() + row + 0.5);
                }
            return std::array<double, 3>{sum, x / sum, y / sum};
        };
        const auto a = weight(once), b = weight(fine);
        QVERIFY2(std::abs(a[1] - b[1]) < 0.3 && std::abs(a[2] - b[2]) < 0.3, qPrintable(QStringLiteral("%1, %2 after %3, %4").arg(b[1]).arg(b[2]).arg(a[1]).arg(a[2])));
        QVERIFY2(std::abs(b[0] / a[0] - 1) < 0.1, qPrintable(QString::number(b[0] / a[0])));
    }

    // The coloured patches of a chameleon or iridescent finish are where they
    // were once it is lit finer.
    void finishesHaveTheirPatchesInOnePlace_data()
    {
        QTest::addColumn<QString>("finish");
        QTest::newRow("chameleon") << QStringLiteral("chameleon");
        QTest::newRow("iridescent") << QStringLiteral("iridescent");
    }
    void finishesHaveTheirPatchesInOnePlace()
    {
        QFETCH(QString, finish);
        QJsonObject body = rectangle(10, 10, 580, 80);
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c0c0c0")}});
        body.insert(QStringLiteral("finish"), finish);
        const QJsonObject scene = sceneOf({body}, QRect(0, 0, 600, 101));
        const DecorationBake once = bakeDecoration(scene, materials(), 1);
        const DecorationBake fine = averaged(bakeDecoration(scene, materials(), 2, 12'000'000, {}, {}, nullptr, 2), 2);
        int most = 0;
        for (int y = 30; y < 71; y += 5)
            for (int x = 30; x < 571; x += 5)
            {
                const QColor a = pixel(once, QStringLiteral("base"), QPointF(x, y)), b = pixel(fine, QStringLiteral("base"), QPointF(x, y));
                most = std::max({most, std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
            }
        QVERIFY2(most < 12, qPrintable(QStringLiteral("%1 of 255").arg(most)));
    }

    // A round part's side too long to be bent is measured to as it is drawn:
    // along it nothing rises or falls.
    void aRoundPartWithLongSidesHasNoCreases()
    {
        QList<QPointF> outline;
        for (int k = 0; k < 15; ++k)
        {
            const double turn = -M_PI / 2 + (2 * k + 1) * M_PI / 15;
            outline.append(QPointF(150 + 130 * std::cos(turn), 150 + 130 * std::sin(turn)));
        }
        QJsonObject knob{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("role"), QStringLiteral("body")},
                         {QStringLiteral("rings"), QJsonArray{ring(outline)}},
                         {QStringLiteral("profile"), QStringLiteral("dome")}, {QStringLiteral("height"), 0.5}};
        const DecorationSurface made = decorationSurface(sceneOf({knob}, QRect(0, 0, 300, 300)), materials(), 1);
        QVERIFY2(made.error.isEmpty(), qPrintable(made.error));
        const auto rise = [&](int x, int y) { return double(made.rise[std::size_t(y) * 300 + std::size_t(x)]); };
        // Its topmost side, from x 123 to 177 at y 22.8.
        for (const int y : {28, 32, 38})
        {
            const double slope = rise(150, y + 1) - rise(150, y);
            QVERIFY(slope > 0.01);
            for (int x = 130; x < 170; ++x)
                QVERIFY2(std::abs(rise(x + 1, y) - rise(x, y)) < 0.3 * slope,
                         qPrintable(QStringLiteral("%1, %2: %3 of %4").arg(x).arg(y).arg(rise(x + 1, y) - rise(x, y)).arg(slope)));
        }
    }

    void driftMovesThePictureAlongTheBand()
    {
        // The same strip of nebula twice, the second drifted 30 pixels on:
        // what the first shows at x, the second shows 30 pixels sooner.
        const auto bandWith = [](qreal shift) {
            QJsonObject body = rectangle(20, 40, 560, 48);
            body.insert(QStringLiteral("role"), QStringLiteral("body"));
            body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("nebula-carina")},
                                                               {QStringLiteral("strip"), true}, {QStringLiteral("relief"), 0},
                                                               {QStringLiteral("shift"), shift}});
            return bakeDecoration(sceneOf({body}, QRect(0, 0, 600, 128)), materials(), 1);
        };
        const DecorationBake still = bandWith(0), drifted = bandWith(30);
        double difference = 0, unrelated = 0;
        int count = 0;
        for (int x = 120; x < 480; x += 4)
        {
            const QColor a = pixel(still, QStringLiteral("base"), {double(x + 30), 64});
            const QColor b = pixel(drifted, QStringLiteral("base"), {double(x), 64});
            const QColor c = pixel(still, QStringLiteral("base"), {double(x), 64});
            difference += std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
            unrelated += std::abs(c.red() - b.red()) + std::abs(c.green() - b.green()) + std::abs(c.blue() - b.blue());
            ++count;
        }
        QVERIFY2(difference / count < 6, qPrintable(QString::number(difference / count)));
        QVERIFY(unrelated > difference * 2);
    }

    void recolourReachesTheChosenHue()
    {
        QJsonObject body = rectangle(40, 40, 240, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("texture"), QStringLiteral("leather-red")},
                                                           {QStringLiteral("relief"), 0.4}});
        body.insert(QStringLiteral("recolour"), QJsonObject{{QStringLiteral("hue"), 220}, {QStringLiteral("saturation"), 0.7},
                                                             {QStringLiteral("value"), 0.6}});
        const DecorationBake bake = bakeDecoration(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1);
        double sumHue = 0;
        int count = 0;
        for (int x = 60; x < 260; x += 10)
        {
            const QColor c = pixel(bake, QStringLiteral("base"), {double(x), 60});
            if (c.hsvSaturation() > 40) { sumHue += c.hsvHue(); ++count; }
        }
        QVERIFY(count > 5);
        QVERIFY2(std::abs(sumHue / count - 220) < 20, "the leather is blue now");
    }

    // A material without colour of its own, or nearly black, is as strong and as
    // bright as the chosen colour too, on a panel and for a window that shows it.
    void recolourReachesGreyAndBlackMaterials()
    {
        const auto textured = [](const char *texture) { return QJsonObject{{QStringLiteral("texture"), QLatin1String(texture)}, {QStringLiteral("relief"), 0}}; };
        const QJsonObject red{{QStringLiteral("hue"), 0}, {QStringLiteral("saturation"), 0.85}, {QStringLiteral("value"), 0.8}};
        for (const QJsonObject &albedo : {textured("concrete"), textured("marble-polished"), textured("black-marble"), textured("leather-red"),
                                          QJsonObject{{QStringLiteral("colour"), QStringLiteral("#050806")}}})
        {
            const QString name = QString::fromUtf8(QJsonDocument(albedo).toJson(QJsonDocument::Compact));
            const auto check = [&name](double saturation, double value) {
                // (Its strongest places cannot be stronger than full.)
                QVERIFY2(saturation > 0.7 && saturation < 0.93, qPrintable(name + QStringLiteral(": strength %1").arg(saturation)));
                QVERIFY2(std::abs(value - 0.8) < 0.08, qPrintable(name + QStringLiteral(": brightness %1").arg(value)));
            };
            const QImage swatch = materialAlbedo(materials(), albedo, red, {}, true);
            double saturation = 0, value = 0;
            int count = 0;
            for (int y = 0; y < swatch.height(); y += 3)
                for (int x = 0; x < swatch.width(); x += 3, ++count)
                {
                    const QColor c = swatch.pixelColor(x, y);
                    saturation += c.hsvSaturationF();
                    value += c.valueF();
                }
            check(saturation / count, value / count);
            // Drawn, with light on it: the colour is as strong.
            QJsonObject body = rectangle(20, 20, 280, 80);
            body.insert(QStringLiteral("role"), QStringLiteral("body"));
            body.insert(QStringLiteral("albedo"), albedo);
            body.insert(QStringLiteral("recolour"), red);
            const DecorationBake bake = bakeDecoration(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1);
            saturation = count = 0;
            for (int x = 60; x < 260; x += 4, ++count) saturation += pixel(bake, QStringLiteral("base"), {double(x), 60}).hsvSaturationF();
            QVERIFY2(saturation / count > 0.6, qPrintable(name + QStringLiteral(" drawn: strength %1").arg(saturation / count)));
        }
    }

    void largeScenesAreMadeSmaller()
    {
        QJsonObject body = rectangle(10, 10, 4000, 2000);
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#808080")}});
        const DecorationBake bake = bakeDecoration(sceneOf({body}, QRect(0, 0, 4020, 2020)), materials(), 2, 1'000'000);
        const QImage base = bake.layers.value(QStringLiteral("base"));
        QVERIFY(qsizetype(base.width()) * base.height() <= 1'010'000);
        QVERIFY(bake.scale < 1);
    }

    // ---- The decoration as a solid, for a 3D scene ----------------------

    void surfaceHoldsTheFieldUnlit()
    {
        QJsonObject body = rectangle(60, 40, 200, 40);
        body.insert(QStringLiteral("role"), QStringLiteral("body"));
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c03030")}});
        body.insert(QStringLiteral("profile"), QStringLiteral("bevel"));
        body.insert(QStringLiteral("height"), 0.5);
        body.insert(QStringLiteral("metal"), 0.8);
        body.insert(QStringLiteral("ownLight"), 0.5);
        const DecorationSurface surface = decorationSurface(
            sceneOf({body, glowingDot({100, 60}, QStringLiteral("stars"))}, QRect(0, 0, 320, 120)), materials(), 1);
        QVERIFY(surface.error.isEmpty());
        QCOMPARE(surface.size, QSize(320, 120));
        const std::size_t inside = std::size_t(60) * 320 + 160, outside = std::size_t(10) * 320 + 10;
        QCOMPARE(surface.cover[inside], 1.0f);
        QCOMPARE(surface.cover[outside], 0.0f);
        // As high as its bevel rises (half the half width), nothing outside.
        QVERIFY(std::abs(surface.rise[inside] - 12.0f) < 0.5f);
        QCOMPARE(surface.rise[outside], 0.0f);
        // Its colour as drawn, unlit, and its metal.
        const auto *albedo = reinterpret_cast<const uchar *>(surface.albedo.constData());
        QCOMPARE(int(albedo[inside * 4]), 0xc0);
        QCOMPARE(int(albedo[inside * 4 + 1]), 0x30);
        const auto *finish = reinterpret_cast<const uchar *>(surface.finish.constData());
        QCOMPARE(int(finish[inside * 4]), 204);
        // Half of its colour is its own light.
        const auto *shape = reinterpret_cast<const qfloat16 *>(surface.shape.constData());
        QVERIFY(std::abs(float(shape[inside * 4 + 3]) - 0.5f) < 0.01f);
        QCOMPARE(float(shape[outside * 4 + 3]), 0.0f);
        // The light has a map of its own, over only the light, brighter at
        // its core than a picture shows.
        QVERIFY(surface.lights.contains(QStringLiteral("stars")));
        const DecorationSurface::Light &star = surface.lights.value(QStringLiteral("stars"));
        QVERIFY(star.rect.width() < 40 && star.rect.contains(QPoint(100, 60)));
        const auto *light = reinterpret_cast<const qfloat16 *>(star.data.constData());
        const std::size_t core = (std::size_t(60 - star.rect.top()) * star.rect.width() + (100 - star.rect.left())) * 4;
        QVERIFY(float(light[core]) > 1.0f);
    }

    // Looks of nearly white light, one line over another, are no brighter in
    // a 3D scene than on a flat panel: there they burnt white, colour and
    // all.
    void linesOfLightAreAsTheFlatPictureShowsThem_data()
    {
        QTest::addColumn<QString>("look");
        QTest::newRow("plasma-arc") << "plasma-arc";
        QTest::newRow("force-field") << "force-field";
    }
    void linesOfLightAreAsTheFlatPictureShowsThem()
    {
        QFETCH(QString, look);
        const auto [scene, surface] = solidRing(look);
        QVERIFY2(surface.error.isEmpty(), qPrintable(surface.error));
        QVERIFY(!surface.lights.isEmpty());
        float brightest = 0, reddest = 0, redder = 0;
        for (const DecorationSurface::Light &light : surface.lights)
        {
            const auto *v = reinterpret_cast<const qfloat16 *>(light.data.constData());
            for (qsizetype k = 0; k < qsizetype(light.rect.width()) * light.rect.height(); ++k)
            {
                const float red = v[k * 4], green = v[k * 4 + 1], blue = v[k * 4 + 2];
                brightest = std::max({brightest, red, green, blue});
                reddest = std::max(reddest, red);
                redder = std::max(redder, red - blue);
            }
        }
        const QString told = QStringLiteral("brightest %1, red at most %2, over blue by %3").arg(brightest).arg(reddest).arg(redder);
        QVERIFY2(brightest > 0.5f && brightest < 0.8f, qPrintable(told));
        QVERIFY2(reddest < 0.65f && redder < 0.01f, qPrintable(told));
    }

    // The laser gate's beams burn white in a 3D scene as designed. In a
    // colour chosen for them, or as a rainbow, they are of that colour, as
    // bright, so they glow in it. (Every colour came out white there.)
    void beamsAreOfTheChosenColour_data()
    {
        QTest::addColumn<QJsonObject>("choices");
        // The hue they are seen in, in degrees; below 0 none, a white.
        QTest::addColumn<int>("hue");
        const auto light = [](const char *colour) { return QJsonObject{{QStringLiteral("light"), QLatin1String(colour)}}; };
        QTest::newRow("as designed") << QJsonObject{} << -1;
        QTest::newRow("white") << light("#ffffff") << -1;
        QTest::newRow("red") << light("#ff2020") << 0;
        QTest::newRow("orange") << light("#ff8000") << 30;
        QTest::newRow("yellow") << light("#ffe000") << 53;
        QTest::newRow("green") << light("#20c040") << 132;
        QTest::newRow("blue") << light("#2060ff") << 223;
        QTest::newRow("violet") << light("#9030ff") << 268;
        QTest::newRow("a dark blue") << light("#000050") << 240;
        QTest::newRow("a pale pink") << light("#ffd0e0") << 340;
        QTest::newRow("rainbow") << QJsonObject{{QStringLiteral("lightFinish"), QStringLiteral("rainbow")}} << 360;
    }
    void beamsAreOfTheChosenColour()
    {
        QFETCH(QJsonObject, choices);
        QFETCH(int, hue);
        const auto [scene, surface] = solidRing(QStringLiteral("laser-gate"), choices);
        QVERIFY2(surface.error.isEmpty(), qPrintable(surface.error));
        int points = 0, dim = 0, other = 0;
        std::set<int> hues;
        for (int k = 0; k < 120; ++k)
            for (const double across : {-0.6, 0.0, 0.6})
            {
                const double turn = k * M_PI / 60, away = 150 + across * 30;
                const QPoint at(qRound((away * std::cos(turn) - surface.bounds.x()) * surface.scale - 0.5),
                                qRound((away * std::sin(turn) - surface.bounds.y()) * surface.scale - 0.5));
                std::array<float, 3> light{};
                for (const DecorationSurface::Light &one : surface.lights)
                    if (one.rect.contains(at))
                        for (int c = 0; c < 3; ++c)
                            light[c] += float(reinterpret_cast<const qfloat16 *>(one.data.constData())
                                [(qsizetype(at.y() - one.rect.top()) * one.rect.width() + at.x() - one.rect.left()) * 4 + c]);
                ++points;
                // (Over 1 it glows: a scene's bloom spreads what is.)
                if (std::max({light[0], light[1], light[2]}) < 1.2f) ++dim;
                const QColor seen = QColor::fromRgbF(litOnScreen(light[0]), litOnScreen(light[1]), litOnScreen(light[2]));
                if (hue < 0)
                {
                    if (seen.hsvSaturationF() > 0.2f) ++other;
                    continue;
                }
                hues.insert(seen.hsvHue() / 60);
                const int off = std::abs(seen.hsvHue() - hue) % 360;
                if (seen.hsvSaturationF() < 0.45f || (hue < 360 && std::min(off, 360 - off) > 12)) ++other;
            }
        QVERIFY2(dim == 0 && other == 0, qPrintable(QStringLiteral("of %1 points %2 without a glow, %3 of another colour")
                                                        .arg(points).arg(dim).arg(other)));
        if (hue == 360) QCOMPARE(int(hues.size()), 6);
    }

    // A rainbow round a closed panel ends in the colour it starts with, its
    // lights' and its body's. (It stepped from orange back to red there.)
    void aRainbowClosesRoundARing_data()
    {
        QTest::addColumn<QString>("finish");
        QTest::newRow("laser-gate") << "lightFinish";
        QTest::newRow("mecha-plate") << "mainFinish";
        QTest::newRow("bright-gold-crown") << "mainFinish";
    }
    void aRainbowClosesRoundARing()
    {
        QFETCH(QString, finish);
        const auto [scene, surface] = solidRing(QString::fromLatin1(QTest::currentDataTag()), {{finish, QStringLiteral("rainbow")}});
        QVERIFY2(surface.error.isEmpty(), qPrintable(surface.error));
        // The colour of the band's part between two angles, in degrees.
        const auto colour = [&surface = surface, lights = finish == QLatin1String("lightFinish")](int from, int to) {
            std::array<double, 3> sum{};
            const auto *albedo = reinterpret_cast<const uchar *>(surface.albedo.constData());
            for (int angle = from * 4; angle < to * 4; ++angle)
                for (int across = -20; across <= 20; ++across)
                {
                    const double turn = angle * M_PI / 720, away = 150 + across;
                    const QPoint at(qRound((away * std::cos(turn) - surface.bounds.x()) * surface.scale),
                                    qRound((away * std::sin(turn) - surface.bounds.y()) * surface.scale));
                    const std::size_t i = std::size_t(at.y()) * surface.size.width() + at.x();
                    if (surface.cover[i] < 0.5f) continue;
                    if (!lights)
                        for (int c = 0; c < 3; ++c) sum[c] += albedo[i * 4 + c];
                    else
                        for (const DecorationSurface::Light &one : surface.lights)
                            if (one.rect.contains(at))
                                for (int c = 0; c < 3; ++c)
                                    sum[c] += litOnScreen(float(reinterpret_cast<const qfloat16 *>(one.data.constData())
                                        [(qsizetype(at.y() - one.rect.top()) * one.rect.width() + at.x() - one.rect.left()) * 4 + c]));
                }
            const double most = std::max({sum[0], sum[1], sum[2], 1e-9});
            return QColor::fromRgbF(float(sum[0] / most), float(sum[1] / most), float(sum[2] / most)).hsvHue();
        };
        std::set<int> hues;
        for (int angle = 0; angle < 360; angle += 5)
        {
            const int here = colour(angle, angle + 5), next = colour(angle + 5, angle + 10), step = std::abs(here - next);
            hues.insert(here / 60);
            QVERIFY2(std::min(step, 360 - step) < 25, qPrintable(QStringLiteral("from %1 to %2 at %3 degrees").arg(here).arg(next).arg(angle)));
        }
        QCOMPARE(int(hues.size()), 6);
    }

    // The force field's net is seen in a 3D scene as on a flat panel: its
    // pane whole, every side of a cell a line of light on it, the cells
    // between them dark. (Only dots were left of it, where its lines cross.)
    void aNetOfLightKeepsItsLines()
    {
        const auto [scene, surface] = solidRing(QStringLiteral("force-field"));
        QVERIFY2(surface.error.isEmpty(), qPrintable(surface.error));
        const auto near = [&, &surface = surface](QPointF at, const auto &value) {
            // The most of the 3 x 3 pixels there.
            float most = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    most = std::max(most, value(QPoint(qRound((at.x() - surface.bounds.x()) * surface.scale - 0.5) + dx,
                                                       qRound((at.y() - surface.bounds.y()) * surface.scale - 0.5) + dy)));
            return most;
        };
        const auto cover = [&surface = surface](QPoint at) {
            return QRect(QPoint(), surface.size).contains(at) ? surface.cover[std::size_t(at.y()) * surface.size.width() + at.x()] : 0.0f;
        };
        const auto lit = [&surface = surface](int channel) {
            return [&surface, channel](QPoint at) {
                float most = 0;
                for (const DecorationSurface::Light &light : surface.lights)
                    if (light.rect.contains(at))
                        most = std::max(most, float(reinterpret_cast<const qfloat16 *>(light.data.constData())
                            [(qsizetype(at.y() - light.rect.top()) * light.rect.width() + at.x() - light.rect.left()) * 4 + channel]));
                return most;
            };
        };
        int sides = 0, cells = 0, lost = 0, dark = 0, white = 0, filled = 0;
        const auto within = [](QPointF p) { return std::abs(std::hypot(p.x(), p.y()) - 150) < 0.7 * 30; };
        for (const QJsonValue &value : scene.value("elements").toArray())
        {
            const QJsonObject element = value.toObject();
            if (element.value("kind").toString() != QLatin1String("hexgrid")) continue;
            const QJsonArray corners = element.value("points").toArray();
            QVERIFY(corners.size() >= 6);
            const auto corner = [&](int k) {
                const QJsonArray p = corners.at(k % 6).toArray();
                return QPointF(p.at(0).toDouble(), p.at(1).toDouble());
            };
            QPointF middle;
            for (int k = 0; k < 6; ++k)
            {
                middle += corner(k) / 6;
                const QPointF side = (corner(k) + corner(k + 1)) / 2;
                if (!within(side)) continue;
                ++sides;
                if (near(side, cover) < 0.5f) ++lost;
                if (near(side, lit(2)) < 0.4f) ++dark;
                if (near(side, lit(0)) > 0.35f) ++white;
            }
            if (!within(middle)) continue;
            ++cells;
            if (near(middle, cover) < 0.5f || near(middle, lit(2)) > 0.05f) ++filled;
        }
        QVERIFY2(sides > 200 && cells > 60, qPrintable(QStringLiteral("%1 sides, %2 cells").arg(sides).arg(cells)));
        QVERIFY2(lost == 0 && dark == 0 && white == 0 && filled == 0,
                 qPrintable(QStringLiteral("of %1 sides %2 without a solid, %3 dark, %4 burnt white; of %5 cells %6 without the pane or lit")
                                .arg(sides).arg(lost).arg(dark).arg(white).arg(cells).arg(filled)));
    }

    // Plasma is a round column with whole steps of its threads' bends round
    // a closed one, so that they meet; one with ends closes at both.
    void plasmaIsARoundColumn()
    {
        const auto plasma = [](const QJsonArray &points, bool closed) {
            return QJsonObject{{QStringLiteral("colour"), QStringLiteral("#2e8dff")},
                               {QStringLiteral("core"), QStringLiteral("#f2fbff")},
                               {QStringLiteral("lines"), QJsonArray{QJsonObject{{QStringLiteral("points"), points},
                                                                                {QStringLiteral("closed"), closed}}}}};
        };
        QJsonArray ring, line;
        for (int k = 0; k < 200; ++k)
            ring.append(QJsonArray{200 + 150 * std::cos(k * M_PI / 100), 200 + 150 * std::sin(k * M_PI / 100), 12});
        for (int k = 0; k <= 100; ++k) line.append(QJsonArray{100 + 4 * k, 60, 12});
        for (const bool closed : {true, false})
        {
            DecorationTubes tubes;
            addPlasma(tubes, plasma(closed ? ring : line, closed));
            const TubeMesh &mesh = tubes.plasma;
            QVERIFY(!mesh.indices.empty());
            const float radius = tubes.plasmaRadius;
            QVERIFY(radius > 12 && radius < 18);
            QVERIFY(std::abs(mesh.maximum.z() - radius) < 0.5f && std::abs(mesh.minimum.z() + radius) < 0.5f);
            float furthest = 0;
            for (std::size_t v = 0; v < mesh.vertices.size(); v += TubeMesh::stride)
            {
                const float *p = &mesh.vertices[v];
                furthest = std::max(furthest, p[6]);
                // The column's way there, in the panel's plane.
                QVERIFY(std::abs(std::hypot(p[8], p[9]) - 1) < 1e-3f);
            }
            QCOMPARE(tubes.plasmaRound > 0, closed);
            if (closed)
            {
                QCOMPARE(std::fmod(tubes.plasmaRound, 8.0f), 0.0f);
                QVERIFY(std::abs(furthest - tubes.plasmaRound) < 1e-2f);
            }
            else
            {
                QVERIFY(mesh.minimum.x() < 100 && mesh.maximum.x() > 500);
            }
            // Icons stand on it.
            QVERIFY(std::abs(tubeHeightAt(tubes, closed ? QPointF(350, 200) : QPointF(300, 60)) - radius) < 0.5f);
            // Every face faces out of it.
            for (std::size_t t = 0; t < mesh.indices.size(); t += 3)
            {
                QVector3D p[3], out;
                for (int k = 0; k < 3; ++k)
                {
                    const float *v = &mesh.vertices[std::size_t(mesh.indices[t + k]) * TubeMesh::stride];
                    p[k] = QVector3D(v[0], v[1], v[2]);
                    out += QVector3D(v[3], v[4], v[5]);
                }
                QVERIFY(QVector3D::dotProduct(QVector3D::crossProduct(p[1] - p[0], p[2] - p[0]), out) > 0);
            }
        }
        // Two blades with a hilt between them: nothing is drawn between, both
        // are closed there by half a ball, and the second one's threads run
        // on from the first one's.
        QJsonArray left, right;
        for (int k = 0; k <= 40; ++k) left.append(QJsonArray{100 + 4 * k, 60, 12});
        for (int k = 0; k <= 40; ++k) right.append(QJsonArray{360 + 4 * k, 60, 12});
        QJsonObject two = plasma(left, false);
        QJsonArray blades = two.value(QStringLiteral("lines")).toArray();
        blades.append(plasma(right, false).value(QStringLiteral("lines")).toArray().first());
        two.insert(QStringLiteral("lines"), blades);
        DecorationTubes twin;
        addPlasma(twin, two);
        const float reach = twin.plasmaRadius;
        QVERIFY(!twin.plasma.indices.empty() && twin.spines.size() == 2);
        QCOMPARE(twin.plasmaRound, 0.0f);
        float leftEnd = 0, rightStart = 1e9f, leftAlong = 0, rightAlong = 1e9f;
        for (std::size_t v = 0; v < twin.plasma.vertices.size(); v += TubeMesh::stride)
        {
            const float *p = &twin.plasma.vertices[v];
            if (p[0] < 310)
            {
                leftEnd = std::max(leftEnd, p[0]);
                leftAlong = std::max(leftAlong, p[6]);
            }
            else
            {
                rightStart = std::min(rightStart, p[0]);
                rightAlong = std::min(rightAlong, p[6]);
            }
        }
        QVERIFY(std::abs(leftEnd - 260 - reach) < 0.5f && std::abs(360 - rightStart - reach) < 0.5f);
        QVERIFY(std::abs(rightAlong - leftAlong) < 1e-2f);
        QCOMPARE(tubeHeightAt(twin, QPointF(310, 60)), 0.0f);
        DecorationTubes none;
        addPlasma(none, {});
        QVERIFY(none.plasma.indices.empty() && none.spines.empty());
    }

    void solidStandsOnItsOutline()
    {
        QJsonObject body = rectangle(60, 40, 200, 40);
        body.insert(QStringLiteral("profile"), QStringLiteral("bevel"));
        body.insert(QStringLiteral("height"), 0.5);
        DecorationSurface surface = decorationSurface(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1);
        fillSurfaceMargins(surface);
        const ReliefMesh solid = reliefMesh(surface, 6);
        QVERIFY(!solid.indices.empty());
        // It covers the rectangle (y turned up) and stands from its
        // underside to the bevel's top.
        QVERIFY(std::abs(solid.minimum.x() - 60) < 1.5f && std::abs(solid.maximum.x() - 260) < 1.5f);
        QVERIFY(std::abs(solid.minimum.y() + 80) < 1.5f && std::abs(solid.maximum.y() + 40) < 1.5f);
        QCOMPARE(solid.minimum.z(), -6.0f);
        QVERIFY(std::abs(solid.maximum.z() - 12) < 0.5f);
        // Every face faces out of it: the upper surface up, the underside
        // down, a wall away from the middle.
        const QVector3D middle(160, -60, 0);
        int upper = 0, walls = 0, under = 0;
        for (std::size_t t = 0; t < solid.indices.size(); t += 3)
        {
            QVector3D p[3];
            float top = 0;
            for (int k = 0; k < 3; ++k)
            {
                const float *v = &solid.vertices[std::size_t(solid.indices[t + k]) * ReliefMesh::stride];
                p[k] = QVector3D(v[0], v[1], v[2]);
                top += v[8];
                QVERIFY(v[9] >= 1.0f);
            }
            const QVector3D n = QVector3D::crossProduct(p[1] - p[0], p[2] - p[0]).normalized();
            if (top == 3)
            {
                QVERIFY2(n.z() > 0, "the upper surface faces up");
                ++upper;
            }
            else if (p[0].z() == -6.0f && p[1].z() == -6.0f && p[2].z() == -6.0f)
            {
                QVERIFY2(n.z() < -0.999f, "the underside faces down");
                ++under;
            }
            else
            {
                const QVector3D centre = (p[0] + p[1] + p[2]) / 3;
                QVERIFY2(std::abs(n.z()) < 1e-3f, "a wall stands upright");
                QVERIFY2(QVector3D::dotProduct(n, QVector3D(centre.x(), centre.y(), 0) - middle) > 0, "a wall faces out");
                ++walls;
            }
        }
        QVERIFY(upper > 100 && walls > 20 && under > 100);
    }

    void mapsRunOnDownTheWalls()
    {
        // How far in from the outline the maps are read along the long walls
        // of a bar (20 pixels high, away from its corners): at their head,
        // their middle and their foot, and the least of the maps they wear.
        struct Walls
        {
            float head = 0, middle = -1, foot = 0, share = 2;
            int points = 0;
        };
        const auto wallsOf = [](double width, bool turnBack) {
            DecorationSurface surface = decorationSurface(sceneOf({rectangle(60, 40, 200, width)}, QRect(0, 0, 320, 160)),
                                                          materials(), 1);
            fillSurfaceMargins(surface);
            const ReliefMesh solid = reliefMesh(surface, 20, 48000, turnBack);
            Walls walls;
            const float across = 40 + float(width) / 2;
            float head = 0, middle = 0, foot = 0;
            int heads = 0, middles = 0, feet = 0;
            for (std::size_t v = 0; v < solid.vertices.size(); v += ReliefMesh::stride)
            {
                const float *p = &solid.vertices[v];
                if (std::abs(p[4]) < 0.99f || p[0] < 100 || p[0] > 220) continue;
                const float inside = std::abs(-p[1] - across) - std::abs(p[7] * 160 - across);
                if (p[2] > -1) head += inside, ++heads;
                else if (p[2] < -19) foot += inside, ++feet;
                else middle += inside, ++middles;
                walls.share = std::min(walls.share, p[9] - 1);
            }
            walls.points = std::min(heads, feet);
            if (heads) walls.head = head / float(heads);
            if (feet) walls.foot = foot / float(feet);
            if (middles) walls.middle = middle / float(middles);
            return walls;
        };
        const auto near = [](float value, float wanted) { return std::abs(value - wanted) < 1.0f; };
        // As far in as the wall is high (and the pixel and a half it begins in).
        const Walls broad = wallsOf(60, false);
        QVERIFY(broad.points > 20);
        QVERIFY2(near(broad.head, 1.5f) && near(broad.foot, 21.5f), qPrintable(QString::number(broad.foot)));
        QVERIFY(broad.share > 0.99f);
        // Turned back halfway down.
        const Walls turned = wallsOf(60, true);
        QVERIFY2(near(turned.head, 1.5f) && near(turned.middle, 11.5f) && near(turned.foot, 1.5f),
                 qPrintable(QString::number(turned.middle)));
        // Too thin to go round: one colour down the wall.
        const Walls thin = wallsOf(5, false);
        QVERIFY(thin.points > 20);
        QVERIFY2(near(thin.head, 1.5f) && near(thin.foot, 1.5f), qPrintable(QString::number(thin.foot)));
        QVERIFY(thin.share < 0.01f);
    }

    void solidIsRoundAllRoundItsOutline()
    {
        QJsonObject body = rectangle(60, 40, 200, 40);
        body.insert(QStringLiteral("profile"), QStringLiteral("bevel"));
        body.insert(QStringLiteral("height"), 0.5);
        body.insert(QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#c03030")}});
        DecorationSurface surface = decorationSurface(sceneOf({body}, QRect(0, 0, 320, 120)), materials(), 1);
        fillSurfaceMargins(surface);
        roundSurfaceEdges(surface, 6);
        // On the outline the curve begins; it reaches right across, ending
        // in the middle, where the body is highest.
        const std::size_t middleOf = std::size_t(60) * 320 + 160, edge = std::size_t(60) * 320 + 60;
        QVERIFY2(surface.edgeAlong[middleOf] > 0.9f, qPrintable(QString::number(surface.edgeAlong[middleOf])));
        QVERIFY(surface.edgeAlong[std::size_t(50) * 320 + 160] < surface.edgeAlong[middleOf]);
        QVERIFY(std::abs(surface.edgeAlong[edge]) < 0.1f);
        // Past the outline the maps carry the colour inside it.
        const auto *albedo = reinterpret_cast<const uchar *>(surface.albedo.constData());
        QCOMPARE(int(albedo[(std::size_t(60) * 320 + 52) * 4]), 0xc0);
        const ReliefMesh solid = reliefMesh(surface, 6);
        QVERIFY(!solid.indices.empty());
        // It covers the rectangle (y turned up) and stands from its
        // underside to the bevel's top.
        QVERIFY(std::abs(solid.minimum.x() - 60) < 1.5f && std::abs(solid.maximum.x() - 260) < 1.5f);
        QVERIFY(std::abs(solid.minimum.y() + 80) < 1.5f && std::abs(solid.maximum.y() + 40) < 1.5f);
        QVERIFY(std::abs(solid.minimum.z() + 6) < 0.05f);
        QVERIFY(std::abs(solid.maximum.z() - 12) < 0.5f);
        // Every face faces out of it, the upper surface up (or out, where it
        // curves down to the outline) and the underside down; none joins the
        // two: there is no wall.
        int upper = 0, under = 0;
        for (std::size_t t = 0; t < solid.indices.size(); t += 3)
        {
            QVector3D p[3];
            float top = 0;
            for (int k = 0; k < 3; ++k)
            {
                const float *v = &solid.vertices[std::size_t(solid.indices[t + k]) * ReliefMesh::stride];
                p[k] = QVector3D(v[0], v[1], v[2]);
                top += v[8];
            }
            const QVector3D n = QVector3D::crossProduct(p[1] - p[0], p[2] - p[0]).normalized();
            QVERIFY2(top == 3 || top == 0, "a face lies on the top or the underside");
            QVERIFY2(top == 3 ? n.z() > -1e-4f : n.z() < 1e-4f, "it faces out of the solid");
            ++(top == 3 ? upper : under);
        }
        QVERIFY(upper > 100 && under > 100);
        // Round the outline the top and the underside meet halfway between
        // them, both facing straight out there.
        const QVector3D middle(160, -60, 0);
        int onTop = 0, onUnderside = 0;
        for (std::size_t v = 0; v < solid.vertices.size(); v += ReliefMesh::stride)
        {
            const float *p = &solid.vertices[v];
            if (p[9] > 0) continue;
            ++(p[8] > 0.5f ? onTop : onUnderside);
            QVERIFY2(p[2] > -6 && p[2] < 12, "between the underside and the top");
            QVERIFY2(std::abs(p[5]) < 1e-3f, "level");
            QVERIFY2(QVector3D::dotProduct(QVector3D(p[3], p[4], 0), QVector3D(p[0], p[1], 0) - middle) > 0, "facing out");
        }
        QVERIFY(onTop > 40);
        QCOMPARE(onTop, onUnderside);
    }

    void solidKeepsItsHoles()
    {
        // A ring: nothing is built in its hole.
        QJsonObject band{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("evenodd"), true},
                         {QStringLiteral("albedo"), QJsonObject{{QStringLiteral("colour"), QStringLiteral("#808080")}}}};
        QList<QPointF> outer, inner;
        for (int k = 0; k < 96; ++k)
        {
            const double a = k * 2 * M_PI / 96;
            outer.append(QPointF(160 + 100 * std::cos(a), 160 + 100 * std::sin(a)));
            inner.append(QPointF(160 + 60 * std::cos(a), 160 + 60 * std::sin(a)));
        }
        band.insert(QStringLiteral("rings"), QJsonArray{ring(outer), ring(inner)});
        DecorationSurface surface = decorationSurface(sceneOf({band}, QRect(0, 0, 320, 320)), materials(), 1);
        // Walled, and with its edge rounded.
        for (int round = 0; round < 2; ++round)
        {
            if (round) roundSurfaceEdges(surface, 4);
            const ReliefMesh solid = reliefMesh(surface, 4);
            QVERIFY(!solid.indices.empty());
            for (std::size_t t = 0; t < solid.indices.size(); ++t)
            {
                const float *v = &solid.vertices[std::size_t(solid.indices[t]) * ReliefMesh::stride];
                const float r = std::hypot(v[0] - 160, -v[1] - 160);
                QVERIFY2(r > 58 && r < 102, "every point lies on the band");
            }
        }
    }

    // A part turned on a lathe is as high over its middle line as it is
    // wide, falls off round to its sides, and lies either way.
    void latheTurnsAPartRound_data()
    {
        QTest::addColumn<bool>("standing");
        QTest::newRow("lying") << false;
        QTest::newRow("standing") << true;
    }
    void latheTurnsAPartRound()
    {
        QFETCH(bool, standing);
        QJsonObject part = standing ? rectangle(60, 40, 40, 200) : rectangle(40, 60, 200, 40);
        part.insert(QStringLiteral("role"), QStringLiteral("part"));
        part.insert(QStringLiteral("profile"), QStringLiteral("lathe"));
        part.insert(QStringLiteral("height"), 20.0 / 24);
        part.insert(QStringLiteral("bevel"), 0.1);
        part.insert(QStringLiteral("lift"), 0);
        part.insert(QStringLiteral("axis"), standing ? ring({{80, 40}, {80, 240}}) : ring({{40, 80}, {240, 80}}));
        const DecorationSurface surface = decorationSurface(
            sceneOf({part}, standing ? QRect(0, 0, 160, 280) : QRect(0, 0, 280, 160)), materials(), 1);
        const auto rise = [&](int along, int across) {
            const int x = standing ? across : along, y = standing ? along : across;
            return surface.rise.at(std::size_t(y) * surface.size.width() + x);
        };
        const float ground = rise(10, 10);
        for (const int away : {0, 5, 10, 15, 18})
        {
            const float expected = std::sqrt(400.0f - (away + 0.5f) * (away + 0.5f));
            for (const int side : {80 + away, 79 - away})
                QVERIFY2(std::abs(rise(140, side) - ground - expected) < 0.6f, qPrintable(QStringLiteral("%1 from its line: %2, not %3")
                    .arg(away).arg(rise(140, side) - ground).arg(expected)));
        }
        // As high near its ends, their edges alone rounded.
        QVERIFY(std::abs(rise(48, 80) - rise(140, 80)) < 0.6f);
        QVERIFY(rise(40, 80) < rise(140, 80));
    }

    void solidKeepsToItsTriangles()
    {
        QJsonObject body = rectangle(10, 10, 1500, 300);
        DecorationSurface surface = decorationSurface(sceneOf({body}, QRect(0, 0, 1520, 320)), materials(), 1);
        const ReliefMesh fine = reliefMesh(surface, 4, 200000);
        const ReliefMesh coarse = reliefMesh(surface, 4, 8000);
        QVERIFY(coarse.indices.size() / 3 <= 8000);
        QVERIFY(coarse.step > fine.step);
        QVERIFY(fine.step >= 1);
    }

    // Made lighter, a solid keeps its outline and its heights while most of
    // its triangles go.
    void lighterSolidLooksTheSame()
    {
        // A bevelled plate with a round hole and a sharp notch.
        QJsonObject body{{QStringLiteral("type"), QStringLiteral("fill")}, {QStringLiteral("evenodd"), true},
                         {QStringLiteral("profile"), QStringLiteral("bevel")}, {QStringLiteral("height"), 0.5}};
        QList<QPointF> hole;
        for (int k = 0; k < 64; ++k)
            hole.append(QPointF(120 + 25 * std::cos(k * 2 * M_PI / 64), 100 + 25 * std::sin(k * 2 * M_PI / 64)));
        body.insert(QStringLiteral("rings"), QJsonArray{
            ring({{40, 40}, {200, 40}, {215, 90}, {230, 40}, {340, 40}, {340, 160}, {40, 160}}), ring(hole)});
        DecorationSurface surface = decorationSurface(sceneOf({body}, QRect(0, 0, 380, 200)), materials(), 1);
        fillSurfaceMargins(surface);
        const ReliefMesh whole = reliefMesh(surface, 6);
        QVERIFY(!whole.outline.empty());
        ReliefMesh light = whole;
        constexpr std::size_t stride = ReliefMesh::stride;
        std::vector<float> normals;
        for (std::size_t at = 0; at < light.vertices.size(); at += stride)
            normals.insert(normals.end(), &light.vertices[at] + 3, &light.vertices[at] + 6);
        const float most = 1;
        lighten(light.vertices, light.indices, normals, {8, 8, 8}, most, light.outline);
        QVERIFY(!light.indices.empty());
        QVERIFY2(light.indices.size() * 4 < whole.indices.size(), qPrintable(QStringLiteral("%1 triangles left of %2")
            .arg(light.indices.size() / 3).arg(whole.indices.size() / 3)));
        for (const quint32 index : light.indices) QVERIFY(std::size_t(index) * stride < light.vertices.size());
        // How high the upper surface stands at a point, looked down on; none
        // where there is none.
        const auto heightAt = [](const ReliefMesh &mesh, float x, float y) -> std::optional<float> {
            for (std::size_t t = 0; t < mesh.indices.size(); t += 3)
            {
                const float *p[3];
                for (int k = 0; k < 3; ++k) p[k] = &mesh.vertices[std::size_t(mesh.indices[t + k]) * stride];
                if (p[0][8] + p[1][8] + p[2][8] < 2.5f) continue;
                const float area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
                if (std::abs(area) < 1e-6f) continue;
                const float b = ((x - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (y - p[0][1])) / area;
                const float c = ((p[1][0] - p[0][0]) * (y - p[0][1]) - (x - p[0][0]) * (p[1][1] - p[0][1])) / area;
                if (b >= -1e-4f && c >= -1e-4f && b + c <= 1.0001f)
                    return p[0][2] + (p[1][2] - p[0][2]) * b + (p[2][2] - p[0][2]) * c;
            }
            return std::nullopt;
        };
        int points = 0, edge = 0;
        for (float y = -164.3f; y < -36; y += 3.1f)
            for (float x = 36.7f; x < 344; x += 3.7f)
            {
                const std::optional<float> was = heightAt(whole, x, y), is = heightAt(light, x, y);
                ++points;
                if (was.has_value() != is.has_value())
                {
                    ++edge;
                    // Only right on the outline: it moved by a hair.
                    const auto other = [&](float dx, float dy) {
                        return heightAt(whole, x + dx, y + dy).has_value() != was.has_value(); };
                    const float hair = most / 4;
                    QVERIFY2(other(hair, 0) || other(-hair, 0) || other(0, hair) || other(0, -hair),
                             qPrintable(QStringLiteral("the outline moved at %1, %2").arg(x).arg(y)));
                    continue;
                }
                if (!was) continue;
                // As high as the whole one somewhere within reach of there: on
                // a steep bevel a little aside is much higher or lower.
                const float reach = 2 * most;
                float least = *was, greatest = *was;
                for (const QPointF aside : {QPointF(-reach, 0), QPointF(reach, 0), QPointF(0, -reach), QPointF(0, reach)})
                    if (const auto beside = heightAt(whole, x + float(aside.x()), y + float(aside.y())))
                    {
                        least = std::min(least, *beside);
                        greatest = std::max(greatest, *beside);
                    }
                QVERIFY2(*is > least - reach && *is < greatest + reach, qPrintable(QStringLiteral(
                    "%1 instead of %2 high at %3, %4").arg(*is).arg(*was).arg(x).arg(y)));
            }
        QVERIFY(points > 3000 && edge < 20);
    }

    // Panel Studio offers a bar's Relief depth and Body thickness on the
    // decorations where they are seen, and in the materials a body can be made
    // of (DecorationScene.depthControls): there the slider's ends change what is
    // drawn plainly.
    void depthIsOfferedWhereItShows()
    {
        struct Seen { QString id, material; double relief = 0, thickness = 0; bool offersRelief = false, offersThickness = false, hilt = false; };
        const QString scripts = QStringLiteral(ARCHDOCK_DECORATION_SCRIPTS);
        const auto script = [&](DecorationScripts &from, const char *name) {
            QString error;
            const QJSValue module = from.module(scripts + QLatin1Char('/') + QLatin1String(name), &error);
            if (module.isUndefined()) qWarning() << error;
            return module;
        };
        std::vector<Seen> all;
        {
            DecorationScripts from;
            const QJSValue catalogue = script(from, "DecorationCatalogue.js"), scene = script(from, "DecorationScene.js");
            const auto add = [&](const QJSValue &decoration, const QString &material) {
                const QJSValue offered = scene.property("depthControls").call({decoration, QJSValue(material)});
                all.push_back({decoration.property("id").toString(), material, 0, 0, offered.property("relief").toBool(), offered.property("thickness").toBool(),
                               decoration.hasProperty("hilt")});
            };
            const QJSValue decorations = catalogue.property("decorations"), made = catalogue.property("materials");
            for (int k = 0; k < decorations.property("length").toInt(); ++k) add(decorations.property(quint32(k)), {});
            const QJSValue plain = catalogue.property("decoration").call({QStringLiteral("mecha-plate")});
            for (int k = 0; k < made.property("length").toInt(); ++k) add(plain, made.property(quint32(k)).property("id").toString());
        }
        QVERIFY(all.size() > 200);
        const auto measure = [&](std::size_t from, std::size_t step) {
            DecorationScripts own;
            const QJSValue job = script(own, "DecorationJob.js");
            for (std::size_t k = from; k < all.size(); k += step)
            {
                Seen &one = all[k];
                // (Of a blade of light what is seen is that, most of its length,
                // not its hilt.)
                const int wide = one.hilt ? 400 : 200, high = 68, first = one.hilt ? 290 : 0;
                QJsonArray points;
                for (int n = 0; n <= 40; ++n) points.append(QJsonObject{{"x", 4 + (wide - 8) * n / 40.0}, {"y", high / 2.0}});
                const QJsonObject path{{"points", points}, {"closed", false}, {"within", true}, {"atEdge", true}, {"outward", QJsonObject{{"x", 0}, {"y", -1}}}};
                const auto drawn = [&](const char *name, double value) {
                    QJsonObject choices;
                    if (!one.material.isEmpty()) choices["material"] = one.material;
                    if (name) choices[QLatin1String(name)] = value;
                    const QString text = QString::fromUtf8(QJsonDocument(QJsonObject{{"decoration", one.id}, {"path", path}, {"halfWidth", 24},
                        {"slots", QJsonArray{70, 130}}, {"choices", choices}, {"ends", 0},
                        {"fit", QJsonObject{{"out", high / 2 - 4}, {"in", high / 2 - 4}}}}).toJson(QJsonDocument::Compact));
                    const QJsonObject told = QJsonDocument::fromJson(job.property("prepare").call({text}).toString().toUtf8()).object();
                    const QString scene = job.property("sceneText").call({text, -1.0, told.value("halfWidth").toDouble()}).toString();
                    return averaged(bakeDecoration(QJsonDocument::fromJson(scene.toUtf8()).object(), materials(), 2), 2).layers.value(QStringLiteral("base"));
                };
                const QImage usual = drawn(nullptr, 1);
                // How much what is drawn differs, of 255.
                const auto changed = [&](const QImage &other) {
                    if (other.size() != usual.size() || usual.isNull()) return -1.0;
                    int covered = 0;
                    double sum = 0;
                    for (int y = 0; y < usual.height(); ++y)
                        for (int x = first; x < usual.width(); ++x)
                        {
                            const QRgb a = usual.pixel(x, y), b = other.pixel(x, y);
                            if (qAlpha(a) < 128) continue;
                            ++covered;
                            sum += std::max({std::abs(qRed(a) - qRed(b)), std::abs(qGreen(a) - qGreen(b)), std::abs(qBlue(a) - qBlue(b))});
                        }
                    return covered ? sum / covered : 0;
                };
                one.relief = std::max(changed(drawn("relief", 0)), changed(drawn("relief", 2)));
                one.thickness = std::max(changed(drawn("thickness", 0.3)), changed(drawn("thickness", 2)));
            }
        };
        std::vector<std::thread> threads;
        for (std::size_t k = 0; k < 4; ++k) threads.emplace_back(measure, k, std::size_t(4));
        for (std::thread &thread : threads) thread.join();
        // (ARCHDOCK_DEPTH_LIST=1 tells how much each does.)
        const bool list = qEnvironmentVariableIsSet("ARCHDOCK_DEPTH_LIST");
        QStringList wrong;
        for (const Seen &one : all)
        {
            const QString told = QStringLiteral("%1 %2 relief %3 thickness %4").arg(one.id, one.material.isEmpty() ? QStringLiteral("-") : one.material)
                .arg(one.relief, 0, 'f', 1).arg(one.thickness, 0, 'f', 1);
            if (list) qInfo().noquote() << "DEPTH" << told;
            const auto right = [](bool offered, double shows) { return offered ? shows > 2.8 : shows < 3.2; };
            if (!right(one.offersRelief, one.relief) || (one.material.isEmpty() && !right(one.offersThickness, one.thickness)))
                wrong << told;
        }
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(QLatin1Char('\n'))));
    }
};

QTEST_MAIN(DecorationLightingTest)
#include "DecorationLightingTest.moc"
