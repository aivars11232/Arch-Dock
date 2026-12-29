#pragma once

#include "IconSolidSource.h"

#include <QImage>
#include <QRectF>
#include <QUrl>
#include <QVariantList>

#include <atomic>
#include <memory>

namespace ArchDock
{
// A solid cut from a picture, and what the scenes ask of it.
struct CutSolid
{
    IconObjectMesh mesh;
    QString kind;
    float reach = 0;
};
} // namespace ArchDock

// A solid cut from an icon's own picture (IconSolid.js): what IconModel
// tells of an icon made into an object, under the same names, so what reads
// one reads the other. It wears the picture, and never changes but for where
// it is laid (IconCutter::frame); another cut gives another.
class IconCutSolid : public IconSolidSource
{
    Q_OBJECT
    QML_ANONYMOUS
    // "block" or "rounded": the relief it was cut as.
    Q_PROPERTY(QString kind READ kind CONSTANT)
    // How far its front lies before its middle, and how far any of it
    // reaches (its rings), in the scene's units (its square 100 across).
    Q_PROPERTY(qreal depth READ depth NOTIFY modelled)
    Q_PROPERTY(qreal reach READ reach NOTIFY modelled)
    // Made for no Icon depth of its own: the scene scales it.
    Q_PROPERTY(qreal builtDepth READ builtDepth CONSTANT)
    // The picture's mean colour, [red, green, blue, 1].
    Q_PROPERTY(QVariantList colour READ colour CONSTANT)
    Q_PROPERTY(int triangles READ triangles CONSTANT)

public:
    IconCutSolid(std::shared_ptr<const ArchDock::CutSolid> solid, QObject *parent);

    // Lays it in the frame, a rectangle of the scene's square.
    void lay(const QRectF &frame, bool onPicture);

    std::shared_ptr<const ArchDock::IconObjectMesh> mesh() const override { return m_mesh; }
    bool coloured() const override { return false; }
    QString kind() const { return m_solid->kind; }
    qreal depth() const { return m_mesh->depth; }
    qreal reach() const { return m_reach; }
    qreal builtDepth() const { return 0; }
    QVariantList colour() const;
    int triangles() const { return int(m_solid->mesh.indices.size() / 3); }

private:
    // As it was cut, and as the scene draws it.
    std::shared_ptr<const ArchDock::CutSolid> m_solid;
    std::shared_ptr<const ArchDock::IconObjectMesh> m_mesh;
    qreal m_reach = 0;
};

// Cuts icons' pictures into solids on the decorations' thread, so a panel
// never waits for one, and keeps the last ones: the same picture asked for
// again is given at once.
class IconCutter : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // The folder IconSolid.js lies in.
    Q_PROPERTY(QUrl directory READ directory WRITE setDirectory NOTIFY directoryChanged)
    // Where in the square the scene draws an icon in (0 to 1 across and down)
    // the solids lie: the square of the picture they were cut from. Moved, the
    // solid given moves along.
    Q_PROPERTY(QRectF frame READ frame WRITE setFrame NOTIFY frameChanged)
    // Whether the solid wears a picture of that square alone, not one of the
    // scene's whole square.
    Q_PROPERTY(bool ownPicture READ ownPicture WRITE setOwnPicture NOTIFY ownPictureChanged)
    // How often the system's icon theme has changed: a theme's icon then has
    // another picture by the same name, to be cut anew.
    Q_PROPERTY(int iconThemes READ iconThemes NOTIFY iconThemesChanged)

public:
    explicit IconCutter(QObject *parent = nullptr);
    ~IconCutter() override;

    QUrl directory() const { return m_directory; }
    void setDirectory(const QUrl &directory);
    QRectF frame() const { return m_frame; }
    void setFrame(const QRectF &frame);
    bool ownPicture() const { return m_ownPicture; }
    void setOwnPicture(bool own);
    int iconThemes() const;

    // Asks for the solid of the part `area` of `picture` (0 to 1 across and
    // down it) as `relief` ("auto", "rounded" or "block"), a round picture as
    // a ball only with `globe`. The one asked for before is no longer wanted.
    Q_INVOKABLE void ask(const QImage &picture, const QString &relief, bool globe,
                         const QRectF &area = QRectF(0, 0, 1, 1));
    Q_INVOKABLE void cancel();

signals:
    void directoryChanged();
    void frameChanged();
    void ownPictureChanged();
    void iconThemesChanged();
    // The solid asked for, or null when the picture holds nothing to cut.
    // It lasts until the next one is given.
    void cut(QObject *solid);

private:
    void give(std::shared_ptr<const ArchDock::CutSolid> solid);

    QUrl m_directory;
    QRectF m_frame = QRectF(0, 0, 1, 1);
    bool m_ownPicture = false;
    IconCutSolid *m_given = nullptr;
    std::shared_ptr<std::atomic<int>> m_wanted = std::make_shared<std::atomic<int>>(0);
};
