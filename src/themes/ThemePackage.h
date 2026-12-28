#pragma once

#include "../model/ThemeDefinition.h"

#include <QByteArray>
#include <QFileInfo>
#include <QHash>
#include <QString>
#include <QVariantMap>
#include <QVector>

#include <optional>

// One theme package read from disk (Theme Package v2 or a legacy package):
// its manifest parsed into a ThemeDefinition, every asset's size and hash
// verified, its 3D meshes and materials validated, and the runtime
// projection the renderers draw from. Nothing in a package is executed.
namespace ArchDock
{

struct ThemePackageLoadResult;
struct ThemePackageMaterializeResult;

class ThemePackage
{
public:
    static constexpr qsizetype MaximumManifestBytes = 262144;
    static constexpr qsizetype MaximumStringBytes = 4096;
    static constexpr qsizetype MaximumIdentifierBytes = 64;
    static constexpr qsizetype MaximumAssets = 128;
    static constexpr qsizetype MaximumStates = 32;
    static constexpr qsizetype MaximumLayers = 128;
    static constexpr qsizetype MaximumSlices = 64;
    static constexpr qsizetype MaximumContentRegions = 64;
    static constexpr qsizetype MaximumTracks = 32;
    static constexpr qsizetype MaximumInputMasks = 64;
    static constexpr qint64 MaximumAssetBytes = 67108864;
    static constexpr qint64 MaximumPackageAssetBytes = 268435456;
    static constexpr int MaximumRasterDimension = 16384;
    static constexpr qint64 MaximumRasterPixels = 16777216;
    static constexpr qsizetype MaximumSceneMeshBytes = 2097152;
    static constexpr qsizetype MaximumSceneVertices = 4096;
    static constexpr qsizetype MaximumSceneIndices = 24576;
    static constexpr qsizetype MaximumSceneParts = 32;
    static constexpr qsizetype MaximumSceneExpandedIndices = 262144;

    [[nodiscard]] static ThemePackageLoadResult load(
        const QString &manifestPath);
    [[nodiscard]] static ThemePackageLoadResult loadBytes(
        const QByteArray &manifestBytes,
        const QString &packageRoot,
        const QString &manifestPath = {},
        const QString &pictureFile = {});
    // What a picture of its own is called inside a package (`pictureFile` above
    // is then the file itself): by its own name, or by a plain one where that
    // holds what no path inside a package may ("50% blue.png", "10:22.png").
    [[nodiscard]] static QString pictureAssetName(const QFileInfo &picture);
    // How many packages this process has parsed and verified: each one reads
    // and hashes every asset, so tests use it to keep repeated work out of
    // the settings path.
    [[nodiscard]] static quint64 loadCount();

    [[nodiscard]] ThemePackageMaterializeResult materialize(
        const QString &managedPackagesRoot) const;

    [[nodiscard]] const ThemeDefinition &definition() const;
    [[nodiscard]] int sourceVersion() const;
    [[nodiscard]] QString sourceRoot() const;
    [[nodiscard]] QString manifestPath() const;
    [[nodiscard]] QString assetPath(const QString &assetId) const;
    [[nodiscard]] QString primarySurfacePath() const;
    [[nodiscard]] QString legacyFit() const;
    [[nodiscard]] QByteArray contentDigest() const;
    [[nodiscard]] QVariantMap runtimeProjection() const;

private:
    ThemeDefinition m_definition;
    int m_sourceVersion = ThemeDefinition::CurrentVersion;
    QString m_sourceRoot;
    QString m_manifestPath;
    QString m_legacyFit = QStringLiteral("cover");
    QByteArray m_contentDigest;
    QVariantMap m_sourceManifest;
    QHash<QString, QString> m_assetPaths;
    QVariantMap m_scene3DResources;

    friend struct ThemePackageLoadResult;
};

struct ThemePackageLoadResult
{
    std::optional<ThemePackage> package;
    QVector<ThemeValidationDiagnostic> diagnostics;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QString primaryCode() const;
    [[nodiscard]] QString primaryMessage() const;
    [[nodiscard]] QVariantMap toVariantMap() const;
};

struct ThemePackageMaterializeResult
{
    std::optional<ThemePackage> package;
    QVector<ThemeValidationDiagnostic> diagnostics;
    // The folder stood there before, whole or repaired just now: other panels
    // may use it, so an import that fails later must not delete it.
    bool reusedExisting = false;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QVariantMap toVariantMap() const;
};

}
