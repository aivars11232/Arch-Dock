#pragma once

#include "IconSolidSource.h"

#include <QImage>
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
// one reads the other. It wears the picture and never changes; another cut
// gives another.
class IconCutSolid : public IconSolidSource
{
    Q_OBJECT
    QML_ANONYMOUS
    // "block" or "rounded": the relief it was cut as.
    Q_PROPERTY(QString kind READ kind CONSTANT)
    // How far its front lies before its middle, and how far any of it
    // reaches (its rings), in the scene's units (its square 100 across).
    Q_PROPERTY(qreal depth READ depth CONSTANT)
    Q_PROPERTY(qreal reach READ reach CONSTANT)
    // Made for no Icon depth of its own: the scene scales it.
    Q_PROPERTY(qreal builtDepth READ builtDepth CONSTANT)
    // The picture's mean colour, [red, green, blue, 1].
    Q_PROPERTY(QVariantList colour READ colour CONSTANT)
    Q_PROPERTY(int triangles READ triangles CONSTANT)

public:
    IconCutSolid(std::shared_ptr<const ArchDock::CutSolid> solid, QObject *parent);

    std::shared_ptr<const ArchDock::IconObjectMesh> mesh() const override;
    bool coloured() const override { return false; }
    QString kind() const { return m_solid->kind; }
    qreal depth() const { return m_solid->mesh.depth; }
    qreal reach() const { return m_solid->reach; }
    qreal builtDepth() const { return 0; }
    QVariantList colour() const;
    int triangles() const { return int(m_solid->mesh.indices.size() / 3); }

private:
    std::shared_ptr<const ArchDock::CutSolid> m_solid;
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
    // How often the system's icon theme has changed: a theme's icon then has
    // another picture by the same name, to be cut anew.
    Q_PROPERTY(int iconThemes READ iconThemes NOTIFY iconThemesChanged)

public:
    explicit IconCutter(QObject *parent = nullptr);
    ~IconCutter() override;

    QUrl directory() const { return m_directory; }
    void setDirectory(const QUrl &directory);
    int iconThemes() const;

    // Asks for the solid of `picture` as `relief` ("auto", "rounded" or
    // "block"), a round picture as a ball only with `globe`. The one asked
    // for before is no longer wanted.
    Q_INVOKABLE void ask(const QImage &picture, const QString &relief, bool globe);
    Q_INVOKABLE void cancel();

signals:
    void directoryChanged();
    void iconThemesChanged();
    // The solid asked for, or null when the picture holds nothing to cut.
    // It lasts until the next one is given.
    void cut(QObject *solid);

private:
    void give(std::shared_ptr<const ArchDock::CutSolid> solid);

    QUrl m_directory;
    IconCutSolid *m_given = nullptr;
    std::shared_ptr<std::atomic<int>> m_wanted = std::make_shared<std::atomic<int>>(0);
};
