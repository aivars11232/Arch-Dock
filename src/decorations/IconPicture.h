#pragma once

#include <QImage>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QTimer>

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
// Whether that is a theme's icon, by its name.
bool isThemeIcon(const QString &icon);
// The program's colours a theme's icon may be drawn in, by name.
QString themeIconColours();

// Says when the system's icon theme changed. A picture made of a theme's icon
// (one drawn into a decoration, a 3D object made of it) is made anew then; its
// name stays the same. And when the program's colours changed, which some icons
// of a theme are drawn in. Kept for whoever makes one, on the program's own
// thread.
class IconThemeWatch : public QObject
{
    Q_OBJECT

public:
    static IconThemeWatch &instance();
    // How often it has changed.
    int revision() const { return m_revision; }

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void changed();
    void coloursChanged();

public slots:
    void themeChanged();

private:
    IconThemeWatch();
    QTimer m_settled;
    int m_revision = 0;
};

// The part `area` of a picture (0 to 1 across and down it, clear where it
// reaches past the picture), `side` pixels a side.
QImage pictureArea(const QImage &picture, const QRectF &area, int side);

// The picture without the empty room round what it shows; a null one for a
// picture with nothing in it.
QImage withoutEmptyRoom(const QImage &picture);

// Whether what the picture shows holds together as one piece, a thing of its
// own; not a few loose ones, which need something to stand on. Specks (a
// trademark's sign) count for nothing.
bool isOnePiece(const QImage &picture);
// How light what it shows is on average, 0 to 1.
float lightnessOf(const QImage &picture);
// How much of its box it fills, 0 to 1, a picture without empty room round it.
float fillOf(const QImage &picture);
// Whether it is one grey throughout, black or white, as a symbol without
// colours of its own is.
bool isOneGrey(const QImage &picture);
// How one of a widget's buttons is made a round piece of a blade's hilt
// (DecorationScene.js, isPiece): a picture filling its box (a face, a
// photo) cut "round" and a solid icon in one piece "whole", each as the piece
// itself; any other on a plate: "symbol" for one grey throughout, drawn light
// on a dark one, else a "dark" or a "light" plate, whichever it shows on.
QString hiltPieceOf(const QImage &picture);
// The same for a bar's application launcher: an icon in one piece is the piece
// itself, "whole", a symbol without colours of its own its "shape" in the
// hilt's metal; one in loose pieces stands on a plate.
QString launcherPieceOf(const QImage &picture, bool symbolic);
// Whether it is a disc, as wide as high: a button of its own, whatever is
// drawn on it.
bool isDisc(const QImage &picture);

} // namespace ArchDock
