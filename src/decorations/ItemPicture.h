#pragma once

#include <QImage>
#include <QJSValue>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QQuickItem;

// Takes the picture of an item as it is drawn, as QQuickItem.grabToImage does
// for QML. That one frees its answer as soon as it is given: when the item
// goes in the moment between the asking and the next frame, the answer comes
// while the drawing thread is still on its way to look at it, and the program
// crashes. Here the answer outlives that frame.
class ItemPicture : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    using QObject::QObject;

    // Asks for `item`'s picture, `size` large. `done` gets the answer
    // (`image`, `saveToFile`), for a moment, unless this object is gone by
    // then. False when no picture can be taken.
    Q_INVOKABLE bool take(QQuickItem *item, const QSize &size, const QJSValue &done);

    // Saves the part `area` of a picture (0 to 1 across and down it), `side`
    // pixels a side, whole or not at all: whoever reads the file meanwhile
    // reads the one before to its end.
    Q_INVOKABLE bool save(const QImage &picture, const QRectF &area, int side, const QString &path) const;

    // How light the part `area` of a picture is, from 0 to 1, as the eye
    // sees it; -1 where it shows next to nothing. An area is given in parts of
    // the picture (0 to 1 across it and down it): a picture taken on a screen
    // shown larger has more pixels than were asked for.
    Q_INVOKABLE qreal lightness(const QImage &picture, const QRectF &area) const;

    // What the parts `areas` of a picture (as above) are like together: how
    // light they are on the whole (`mean`), at their darkest and brightest but
    // for a tenth of them (`low`, `high`), and their `colour` on the whole.
    // Empty where they show next to nothing.
    Q_INVOKABLE QVariantMap tones(const QImage &picture, const QVariantList &areas) const;
};
