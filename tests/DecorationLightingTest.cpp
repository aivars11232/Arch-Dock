// The decoration lighting by itself: what the pictures of a scene hold, and
// the decoration as a solid for a 3D scene: its maps and its mesh.
//
// Set ARCHDOCK_DECORATION_BAKE=<scene.json>:<picture.png> to light a scene
// file and save it over the design pictures' background, for comparing with
// them by eye.
#include "DecorationLighting.h"
#include "DecorationRelief.h"
#include "DecorationTubes.h"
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

#include <cmath>
#include <optional>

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
                      - bake.rects.value(layer).topLeft();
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
            if (it.key() != QLatin1String("base")) painter.drawImage(bake.rects.value(it.key()).topLeft(), it.value());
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
        const QRect whole = bake.rects.value(QStringLiteral("base"));
        const QRect stars = bake.rects.value(QStringLiteral("stars"));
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
};

QTEST_MAIN(DecorationLightingTest)
#include "DecorationLightingTest.moc"
