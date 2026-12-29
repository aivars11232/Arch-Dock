#include "ItemPicture.h"

#include "IconPicture.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QPointer>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QSaveFile>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace
{

// One picture being taken, and its answer until no frame can be using it.
class TakenPicture : public QObject
{
public:
    TakenPicture(QSharedPointer<QQuickItemGrabResult> result, QQuickWindow *window, ItemPicture *asker, QJSValue done)
        : QObject(QCoreApplication::instance())
        , m_result(std::move(result))
        , m_window(window)
        , m_asker(asker)
        , m_done(std::move(done))
    {
        connect(m_result.data(), &QQuickItemGrabResult::ready, this, &TakenPicture::answer);
        connect(window, &QObject::destroyed, this, &TakenPicture::letGo);
        connect(asker, &QObject::destroyed, this, [this]() { m_done = QJSValue(); });
    }

private:
    void answer()
    {
        QJSEngine *engine = m_asker ? qjsEngine(m_asker) : nullptr;
        if (engine && m_done.isCallable())
        {
            QJSEngine::setObjectOwnership(m_result.data(), QJSEngine::CppOwnership);
            const QJSValue outcome = m_done.call({engine->newQObject(m_result.data())});
            if (outcome.isError()) qWarning("Arch Dock: a picture taken cannot be used: %s", qPrintable(outcome.toString()));
        }
        letGo();
    }
    void letGo()
    {
        m_done = QJSValue();
        // From the next frame on the window's drawing does not come to it;
        // the present one is long over by the time it is freed.
        if (m_window) m_window->disconnect(m_result.data());
        QTimer::singleShot(std::chrono::seconds(2), this, &QObject::deleteLater);
    }

    QSharedPointer<QQuickItemGrabResult> m_result;
    QPointer<QQuickWindow> m_window;
    QPointer<ItemPicture> m_asker;
    QJSValue m_done;
};

} // namespace

bool ItemPicture::take(QQuickItem *item, const QSize &size, const QJSValue &done)
{
    QQuickWindow *window = item ? item->window() : nullptr;
    if (!window || !window->isVisible()) return false;
    auto result = item->grabToImage(size);
    if (!result) return false;
    new TakenPicture(std::move(result), window, this, done);
    return true;
}

bool ItemPicture::save(const QImage &picture, const QRectF &area, int side, const QString &path) const
{
    const QImage part = ArchDock::pictureArea(picture, area, side);
    QSaveFile file(path);
    return !part.isNull() && file.open(QIODevice::WriteOnly) && part.save(&file, "PNG") && file.commit();
}

qreal ItemPicture::lightness(const QImage &picture, const QRectF &area) const
{
    return tones(picture, {area}).value(QStringLiteral("mean"), -1.0).toReal();
}

QVariantMap ItemPicture::tones(const QImage &picture, const QVariantList &areas) const
{
    // Each point's light and how much of it shows.
    std::vector<std::pair<qreal, qreal>> points;
    qreal sum = 0, red = 0, green = 0, blue = 0, weight = 0;
    for (const QVariant &area : areas)
    {
        const QRectF asked = area.toRectF();
        const QRect inside = QRectF(asked.x() * picture.width(), asked.y() * picture.height(),
                                    asked.width() * picture.width(), asked.height() * picture.height())
                                 .toAlignedRect().intersected(picture.rect());
        if (inside.isEmpty()) continue;
        const QImage part = picture.copy(inside).scaled(32, 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        for (int y = 0; y < part.height(); ++y)
            for (int x = 0; x < part.width(); ++x)
            {
                const QColor colour = part.pixelColor(x, y);
                const qreal shows = colour.alphaF();
                if (shows < 0.3) continue;
                const qreal light = 0.2126 * colour.redF() + 0.7152 * colour.greenF() + 0.0722 * colour.blueF();
                points.emplace_back(light, shows);
                sum += shows * light;
                red += shows * colour.redF();
                green += shows * colour.greenF();
                blue += shows * colour.blueF();
                weight += shows;
            }
    }
    if (points.empty()) return {};
    std::sort(points.begin(), points.end());
    const auto at = [&](double part) { return points[std::size_t(part * double(points.size() - 1))].first; };
    return {{QStringLiteral("mean"), sum / weight},
            {QStringLiteral("low"), at(0.1)},
            {QStringLiteral("high"), at(0.9)},
            {QStringLiteral("colour"), QColor::fromRgbF(float(red / weight), float(green / weight), float(blue / weight))}};
}
