#pragma once

#include <QImage>
#include <QString>

namespace ArchDock
{

// Where an icon's picture comes from: a file, read when it is wanted (on any
// thread), or a theme's icon, drawn at once, as a theme is read only on the
// program's own thread. Nothing for no icon.
struct IconPictureSource
{
    QString file;
    QImage themed;
    bool isEmpty() const { return file.isEmpty() && themed.isNull(); }
};

// The pictures are read this many pixels large.
constexpr int iconPictureSide = 512;

// An icon's name, its file's path or its URL.
IconPictureSource iconPictureSource(const QString &icon);
QImage iconPicture(const IconPictureSource &source);

// The picture without the empty room round what it shows; a null one for a
// picture with nothing in it.
QImage withoutEmptyRoom(const QImage &picture);

// Whether what the picture shows holds together as one piece, a thing of its
// own; not a few loose ones, which need something to stand on. Specks (a
// trademark's sign) count for nothing.
bool isOnePiece(const QImage &picture);
// How light what it shows is on average, 0 to 1.
float lightnessOf(const QImage &picture);

} // namespace ArchDock
