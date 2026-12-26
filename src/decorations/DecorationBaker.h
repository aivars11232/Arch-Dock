#pragma once

#include "DecorationLighting.h"
#include "DecorationRelief.h"
#include "DecorationTubes.h"

#include <QImage>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <atomic>
#include <memory>

// Works out a panel decoration on a path and lights it, off the panel's own
// thread (ArchDock::DecorationWorker), and keeps the pictures: per frame of
// its motion a base and one picture per group of lights. A decoration that
// does not move has one frame. New settings replace a bake still running;
// its pictures are dropped. The first frame is shown as soon as it is lit,
// the rest of the loop follows. For a 3D scene (`relief`) it keeps the
// decoration as a solid with its surface maps instead, unlit, for the scene
// to light as it turns.
class DecorationBaker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // ArchDock.Rendering's folder: the decoration scripts and, in its
    // materials folder, the materials' pictures.
    Q_PROPERTY(QUrl directory READ directory WRITE setDirectory NOTIFY inputChanged)
    // The decoration: a catalogue id (DecorationCatalogue.js), or its data
    // (a decoration as the catalogue writes one; a material's swatch, a
    // package's decoration), which wins when it is set.
    Q_PROPERTY(QString decoration READ decoration WRITE setDecoration NOTIFY inputChanged)
    Q_PROPERTY(QVariant decorationData READ decorationData WRITE setDecorationData NOTIFY inputChanged)
    // The panel's path: { points: [{x, y}], closed, outward }.
    Q_PROPERTY(QVariant path READ path WRITE setPath NOTIFY inputChanged)
    // Half the band's width, in the path's pixels.
    Q_PROPERTY(qreal halfWidth READ halfWidth WRITE setHalfWidth NOTIFY inputChanged)
    // The icons' places along the path (pixels of its length).
    Q_PROPERTY(QVariant iconPlaces READ iconPlaces WRITE setIconPlaces NOTIFY inputChanged)
    // The viewer's colours (DecorationScene.scene's choices).
    Q_PROPERTY(QVariant choices READ choices WRITE setChoices NOTIFY inputChanged)
    // Draw the frames of the decoration's motion.
    Q_PROPERTY(bool animated READ animated WRITE setAnimated NOTIFY inputChanged)
    // How far (half-widths) an open band runs on past its first and last
    // icons.
    Q_PROPERTY(qreal ends READ ends WRITE setEnds NOTIFY inputChanged)
    // { out, in }: the room across the band an edge panel has; the band is
    // drawn narrower if the decoration would not fit. Unset: as asked.
    Q_PROPERTY(QVariant fit READ fit WRITE setFit NOTIFY inputChanged)
    // What stands along a bar, in its order: with other things on it, or in
    // another order, what the look's ends need is measured anew (keepRoom).
    // The pictures are the same.
    Q_PROPERTY(QString holds READ holds WRITE setHolds NOTIFY inputChanged)
    // { x, y, width, height, fade }: the window the panel is seen through;
    // the pictures fade out at its edge. Unset: no window.
    Q_PROPERTY(QVariant clip READ clip WRITE setClip NOTIFY inputChanged)
    // Rings of points ({x, y}, path pixels; one inside another makes a
    // hole): the flat pictures are cut to the shape they make, edges
    // smoothed, as a stand's top wears a piece of the decoration. Unset:
    // not cut. A solid's maps are never cut.
    Q_PROPERTY(QVariant outline READ outline WRITE setOutline NOTIFY inputChanged)
    // Device pixels per path pixel to make the pictures at.
    Q_PROPERTY(qreal scale READ scale WRITE setScale NOTIFY inputChanged)
    // Light the flat pictures at twice that and average them, so that glints
    // and outlines come out even. What takes a while that way is shown as it
    // is at first, and again when its finer pictures are made; a long loop's
    // would take too long. A screen with several pixels to the path's one
    // needs none.
    Q_PROPERTY(bool finer READ finer WRITE setFiner NOTIFY inputChanged)
    // Make the decoration a solid for a 3D scene: its surface maps and its
    // mesh (ReliefMesh), its underside `underside` path pixels below its
    // ground, with at most about `triangles` triangles. Its motion is not
    // drawn; its lights still have maps of their own.
    Q_PROPERTY(bool relief READ relief WRITE setRelief NOTIFY inputChanged)
    Q_PROPERTY(qreal underside READ underside WRITE setUnderside NOTIFY inputChanged)
    Q_PROPERTY(int triangles READ triangles WRITE setTriangles NOTIFY inputChanged)

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // Whether finer pictures than those shown are still being made.
    Q_PROPERTY(bool refining READ refining NOTIFY baked)
    // Counts what was lit, so a layer knows its pictures changed.
    Q_PROPERTY(int revision READ revision NOTIFY baked)
    // Where the pictures lie, in the path's pixels.
    Q_PROPERTY(QRectF bounds READ bounds NOTIFY baked)
    // The groups of lights that have pictures of their own.
    Q_PROPERTY(QStringList layers READ layers NOTIFY baked)
    // The frames lit so far, and how many the loop has (1 when still).
    Q_PROPERTY(int frames READ frames NOTIFY baked)
    Q_PROPERTY(int frameCount READ frameCount NOTIFY baked)
    // One loop of the motion, in seconds (0 when still).
    Q_PROPERTY(qreal loop READ loop NOTIFY baked)
    // The half-width the band was drawn at (smaller than asked when it had
    // to fit an edge panel).
    Q_PROPERTY(qreal drawnHalfWidth READ drawnHalfWidth NOTIFY baked)
    // How far the drawn band reaches from its line towards the screen's edge
    // and into the screen, on an edge panel, clear of its icons and its ends:
    // where a bar's widgets stand (a decoration may lean to one side of its
    // line); 0 on a free panel.
    Q_PROPERTY(qreal reachIn READ reachIn NOTIFY baked)
    Q_PROPERTY(qreal reachOut READ reachOut NOTIFY baked)
    // How far in from its line's ends that band is as wide as that: past its
    // pointed ends, and past what a bar's buttons take of it.
    Q_PROPERTY(qreal clearStart READ clearStart NOTIFY baked)
    Q_PROPERTY(qreal clearEnd READ clearEnd NOTIFY baked)
    // How far the whole decoration reaches, as designed, before the band was
    // drawn smaller to fit, in half-widths of the band.
    Q_PROPERTY(qreal designedIn READ designedIn NOTIFY baked)
    Q_PROPERTY(qreal designedOut READ designedOut NOTIFY baked)
    // Where the decoration's launcher seat is, in the path's pixels:
    // { x, y, size }, or null when it has none.
    Q_PROPERTY(QVariant launcher READ launcher NOTIFY baked)
    // Its round lights (lenses), which brighten under the pointer:
    // [{ x, y, radius, colour, group }] in the path's pixels.
    Q_PROPERTY(QVariantList lightSpots READ lightSpots NOTIFY baked)
    // The blades of light its hilt lets out on an edge panel, in the path's
    // pixels: [{ x, y, dx, dy, length }] (DecorationScene.blades).
    Q_PROPERTY(QVariantList blades READ blades NOTIFY baked)
    // Where a bar's application launcher and power button are drawn on it, in
    // the path's pixels (DecorationScene.buttonPlaces), or null.
    Q_PROPERTY(QVariant buttons READ buttons NOTIFY baked)
    // Those and the ones that come out of them, each with pictures of its own
    // (DecorationScene.buttonsApart): [{ picture, lights, moving, box, x,
    // y, signs }], the picture's name, the groups of lights that have one too
    // ("<picture>:<group>", and "<picture>:shine" to light it up by), whether
    // they are others from frame to frame, the box it fills and where the
    // middle of its symbol is, in the path's pixels, and whether a colour for
    // its symbol changes it.
    Q_PROPERTY(QVariantList buttonPictures READ buttonPictures NOTIFY baked)
    Q_PROPERTY(QString error READ error NOTIFY baked)
    // As a solid: how high the decoration stands under each icon (path
    // pixels above its ground), and how many triangles its mesh has.
    Q_PROPERTY(QVariantList iconHeights READ iconHeights NOTIFY baked)
    Q_PROPERTY(int triangleCount READ triangleCount NOTIFY baked)
    // As a solid: the height most of its top lies at (its plates' level)
    // and the highest it stands anywhere, in path pixels above its ground.
    Q_PROPERTY(qreal reliefBase READ reliefBase NOTIFY baked)
    Q_PROPERTY(qreal reliefTop READ reliefTop NOTIFY baked)
    // As a solid: the box all of it fills, its tubes too, as [least x, y, z,
    // greatest x, y, z] in the path's pixels, y up and z out of its ground;
    // empty when there is none.
    Q_PROPERTY(QVariantList solidBox READ solidBox NOTIFY baked)
    // The surface maps' size in their pixels, and the band's half width in
    // them (the maps may be made smaller than asked for a long panel).
    Q_PROPERTY(QSize mapSize READ mapSize NOTIFY baked)
    Q_PROPERTY(qreal mapHalfWidth READ mapHalfWidth NOTIFY baked)
    // Its tubes' bark: how deep its relief is (path pixels), how rough and
    // how metallic it is.
    Q_PROPERTY(qreal tubeReliefDepth READ tubeReliefDepth NOTIFY baked)
    Q_PROPERTY(qreal tubeRoughness READ tubeRoughness NOTIFY baked)
    Q_PROPERTY(qreal tubeMetalness READ tubeMetalness NOTIFY baked)
    // Its blades of plasma, round columns of glowing gas in a 3D scene:
    // { colour, core, finish, radius (path pixels), round (how many of its
    // radii long a closed one is, 0 with ends) }; empty when it has none.
    Q_PROPERTY(QVariantMap plasma READ plasma NOTIFY baked)

public:
    // Where a decoration's own places are (the properties of these names).
    struct Places
    {
        QVariant launcher;
        QVariantList lightSpots, blades;
        QVariant buttons;
        QVariantList apart;
    };
    // How large the decoration was drawn, as DecorationJob.prepare has it (the
    // properties of these names).
    struct Fitted
    {
        qreal halfWidth = 0;
        qreal reachIn = 0, reachOut = 0;
        qreal clearStart = 0, clearEnd = 0;
        qreal designedIn = 0, designedOut = 0;
        // Along a bar: what it was measured for but the bar's length and the
        // colours, and that length.
        QString look;
        qreal length = 0;
    };

    explicit DecorationBaker(QObject *parent = nullptr);
    ~DecorationBaker() override;

    QUrl directory() const { return m_directory; }
    void setDirectory(const QUrl &directory);
    QString decoration() const { return m_decoration; }
    void setDecoration(const QString &decoration);
    QVariant decorationData() const { return m_decorationData; }
    void setDecorationData(const QVariant &data);
    QVariant path() const { return m_path; }
    void setPath(const QVariant &path);
    qreal halfWidth() const { return m_halfWidth; }
    void setHalfWidth(qreal halfWidth);
    QVariant iconPlaces() const { return m_iconPlaces; }
    void setIconPlaces(const QVariant &places);
    QVariant choices() const { return m_choices; }
    void setChoices(const QVariant &choices);
    bool animated() const { return m_animated; }
    void setAnimated(bool animated);
    qreal ends() const { return m_ends; }
    void setEnds(qreal ends);
    QVariant fit() const { return m_fit; }
    void setFit(const QVariant &fit);
    QString holds() const { return m_holds; }
    void setHolds(const QString &holds);
    QVariant clip() const { return m_clip; }
    void setClip(const QVariant &clip);
    QVariant outline() const { return m_outline; }
    void setOutline(const QVariant &outline);
    qreal scale() const { return m_scale; }
    void setScale(qreal scale);
    bool relief() const { return m_relief; }
    void setRelief(bool relief);
    qreal underside() const { return m_underside; }
    void setUnderside(qreal underside);
    int triangles() const { return m_triangles; }
    void setTriangles(int triangles);

    bool finer() const { return m_finer; }
    void setFiner(bool finer);

    bool busy() const { return m_busy; }
    bool refining() const { return m_refining; }
    int revision() const { return m_revision; }
    QRectF bounds() const { return m_bounds; }
    QStringList layers() const { return m_layers; }
    int frames() const { return m_solid ? 1 : int(m_frames.size()); }
    int frameCount() const { return m_frameCount; }
    qreal loop() const { return m_loop; }
    qreal drawnHalfWidth() const { return m_fitted.halfWidth; }
    qreal reachIn() const { return m_fitted.reachIn; }
    qreal reachOut() const { return m_fitted.reachOut; }
    qreal clearStart() const { return m_fitted.clearStart; }
    qreal clearEnd() const { return m_fitted.clearEnd; }
    qreal designedIn() const { return m_fitted.designedIn; }
    qreal designedOut() const { return m_fitted.designedOut; }
    QVariant launcher() const { return m_places.launcher; }
    QVariantList lightSpots() const { return m_places.lightSpots; }
    QVariantList blades() const { return m_places.blades; }
    QVariant buttons() const { return m_places.buttons; }
    QVariantList buttonPictures() const { return m_buttonPictures; }
    QString error() const { return m_error; }
    QVariantList iconHeights() const { return m_iconHeights; }
    qreal reliefBase() const { return m_reliefBase; }
    qreal reliefTop() const { return m_reliefTop; }
    QVariantList solidBox() const;
    int triangleCount() const
    {
        return (m_solid ? int(m_solid->indices.size() / 3) : 0)
            + (m_tubes ? int((m_tubes->mesh.indices.size() + m_tubes->plasma.indices.size()) / 3) : 0);
    }
    QSize mapSize() const { return m_surface ? m_surface->size : QSize(); }
    qreal mapHalfWidth() const { return m_surface ? qreal(m_surface->halfWidth) : 0; }
    qreal tubeReliefDepth() const { return m_tubes ? qreal(m_tubes->reliefDepth) : 0; }
    qreal tubeRoughness() const { return m_tubes ? qreal(m_tubes->roughness) : 0.7; }
    qreal tubeMetalness() const { return m_tubes ? qreal(m_tubes->metalness) : 0; }
    QVariantMap plasma() const;
    // As a solid: points of all of it - its relief, its tubes, its plasma -
    // about `most` of them spread evenly through the meshes, as one flat list
    // of x, y, z (y up): enough for the outline of the decoration as drawn,
    // which a folder's opening keeps clear of.
    Q_INVOKABLE QVariantList solidPoints(int most) const;

    // A layer's picture ("base", "lights", ...) in a frame, empty when the
    // frame has none; the frames past those lit so far show the last.
    QImage layerImage(const QString &name, int frame = 0) const;
    // Where that picture lies in the whole, in path pixels from the
    // bounds' corner.
    QRectF layerRect(const QString &name, int frame = 0) const;
    // The pictures a layer has over all frames, by their cache keys, so a
    // layer can drop what it no longer shows.
    QList<qint64> layerKeys(const QString &name) const;

    // As a solid: its surface maps and its mesh, shared with the scene's
    // geometry and textures (null until made, and when not a solid).
    std::shared_ptr<const ArchDock::DecorationSurface> surface() const { return m_surface; }
    std::shared_ptr<const ArchDock::ReliefMesh> solid() const { return m_solid; }
    // What is round all the way round (a trunk, its branches), as tubes, and
    // its plasma.
    std::shared_ptr<const ArchDock::DecorationTubes> tubes() const { return m_tubes; }
    // Where a group's light map lies on the surface maps, 0 to 1 across
    // them; empty when the group has none.
    Q_INVOKABLE QRectF lightRect(const QString &name) const;
    // The colour a surface of a scene ({ albedo, recolour, adjust }) has as a
    // whole, its material's grain evened out: "#rrggbb".
    Q_INVOKABLE QString colourOf(const QVariantMap &surface) const;

    // Which pictures of the settings a frame is one of: the only ones, or the
    // first, with finer ones to follow, or those.
    enum class Pass { Only, First, Finer };
    // A frame lit on the worker's thread.
    void acceptFrame(int generation, int index, int count, qreal loop, const Fitted &fitted, const Places &places,
                     const ArchDock::DecorationBake &bake, Pass pass);
    // A solid made on the worker's thread.
    void acceptSolid(int generation, qreal halfWidth, const Places &places,
                     const std::shared_ptr<const ArchDock::DecorationSurface> &surface,
                     const std::shared_ptr<const ArchDock::ReliefMesh> &solid,
                     const std::shared_ptr<const ArchDock::DecorationTubes> &tubes, const QVariantList &iconHeights);

signals:
    void inputChanged();
    void busyChanged();
    void baked();

private:
    void schedule();
    void start();
    // Settings changed but not started on yet are started on now: a bake
    // arriving meanwhile is told apart from theirs. The same settings set
    // again keep it.
    void takeNewSettings();
    void setBusy(bool busy);
    void clearPictures(const QString &error);
    // A bar as long as what it holds starts that where its look's ends let it,
    // and at another length they lie otherwise: it would go to and fro between
    // two lengths for ever. What once needed more room keeps it while the bar
    // is about as long as it was then and holds the same.
    void keepRoom(Fitted &fitted, Places &places);

    QUrl m_directory;
    QString m_decoration, m_holds;
    QVariant m_decorationData, m_path, m_iconPlaces, m_choices, m_fit, m_clip, m_outline;
    qreal m_halfWidth = 24;
    bool m_animated = true;
    qreal m_ends = 0;
    qreal m_scale = 1;
    bool m_finer = false;
    bool m_relief = false;
    qreal m_underside = 0;
    int m_triangles = 60000;

    QString m_input;
    bool m_busy = false;
    bool m_refining = false;
    bool m_followsIconTheme = false;
    int m_revision = 0;
    int m_generation = 0;
    // The generation still wanted, shared with the jobs on the worker.
    std::shared_ptr<std::atomic<int>> m_wanted = std::make_shared<std::atomic<int>>(0);
    QRectF m_bounds;
    qreal m_pictureScale = 1;
    QStringList m_layers;
    int m_frameCount = 0;
    qreal m_loop = 0;
    Fitted m_fitted;
    Places m_places;
    // The room given at the ends, across the band and to the buttons (keepRoom;
    // more of it is a larger number), and how long the bar was when it last had
    // to be more (0: never yet).
    struct Room
    {
        qreal given = 0, length = 0;
    };
    struct Rooms
    {
        QString of;
        qreal length = 0;
        std::array<Room, 6> room;
    };
    // Those of the last few looks and orders, the latest first: while a bar is
    // laid out anew its order may be another for a moment.
    QList<Rooms> m_rooms;
    QVariantList m_buttonPictures;
    QString m_error;
    QList<ArchDock::DecorationBake> m_frames;
    // The finer ones, until all of them are there.
    QList<ArchDock::DecorationBake> m_finerFrames;
    std::shared_ptr<const ArchDock::DecorationSurface> m_surface;
    std::shared_ptr<const ArchDock::ReliefMesh> m_solid;
    std::shared_ptr<const ArchDock::DecorationTubes> m_tubes;
    QVariantList m_iconHeights;
    qreal m_reliefBase = 0;
    qreal m_reliefTop = 0;
    QTimer m_delay;
};
