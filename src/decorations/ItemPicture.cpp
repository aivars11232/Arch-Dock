#include "ItemPicture.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QPointer>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QTimer>

#include <chrono>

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

qreal ItemPicture::lightness(const QImage &picture, const QRectF &area) const
{
    const QRect inside = area.toAlignedRect().intersected(picture.rect());
    if (inside.isEmpty()) return -1;
    const QImage part = picture.copy(inside).scaled(32, 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    qreal sum = 0, weight = 0;
    for (int y = 0; y < part.height(); ++y)
        for (int x = 0; x < part.width(); ++x)
        {
            const QColor colour = part.pixelColor(x, y);
            if (colour.alphaF() < 0.3f) continue;
            sum += colour.alphaF() * (0.2126 * colour.redF() + 0.7152 * colour.greenF() + 0.0722 * colour.blueF());
            weight += colour.alphaF();
        }
    return weight > 0 ? sum / weight : -1;
}
