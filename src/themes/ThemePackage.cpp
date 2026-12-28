// The theme package reader, validator and materializer.
#include "ThemePackage.h"

#include "ManagedDirectory.h"

#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <optional>

namespace
{

using namespace ArchDock;

const QString manifestFormat = QStringLiteral("org.archdock.theme");
const QString manifestFileName = QStringLiteral("archdock-theme.json");

// Baked 2.5D track bounds. A perspective platform shrinks distant icons; these
// keep a declared shrink, tilt and polygon within values a panel can still be
// used at, so a malformed manifest cannot produce an unusable dock.
constexpr qreal MaximumTrackScale = 4.0;
constexpr qreal MaximumTrackTiltDegrees = 45.0;
constexpr int MinimumTrackSides = 3;
constexpr int MaximumTrackSides = 12;

struct ParsedThemePackage
{
    ThemeDefinition definition;
    QString legacyFit = QStringLiteral("cover");
    QVariantMap sourceManifest;
    QHash<QString, QString> assetPaths;
    QVariantMap scene3DResources;
};

ThemeValidationDiagnostic diagnostic(const QString &code,
                                     const QString &pointer,
                                     const QString &message)
{
    return {code, pointer, QStringLiteral("error"), message};
}

bool hasErrors(const QVector<ThemeValidationDiagnostic> &diagnostics)
{
    return std::any_of(diagnostics.cbegin(), diagnostics.cend(),
                       [](const ThemeValidationDiagnostic &entry)
                       {
                           return entry.severity == QStringLiteral("error");
                       });
}

bool isContainedPath(const QString &root, const QString &candidate)
{
    return candidate == root || candidate.startsWith(root + QLatin1Char('/'));
}

bool isFiniteNumber(const QJsonValue &value)
{
    return value.isDouble() && std::isfinite(value.toDouble());
}

bool isInteger(const QJsonValue &value)
{
    return isFiniteNumber(value) && std::trunc(value.toDouble()) == value.toDouble();
}

QString normalizedLegacyId(const QString &value)
{
    QString result;
    for (const QChar character : value.trimmed().toLower())
    {
        if ((character >= QLatin1Char('a') && character <= QLatin1Char('z')) ||
            (character >= QLatin1Char('0') && character <= QLatin1Char('9')))
        {
            result.append(character);
        }
        else if (!result.isEmpty() && !result.endsWith(QLatin1Char('-')))
        {
            result.append(QLatin1Char('-'));
        }
    }
    while (result.endsWith(QLatin1Char('-')))
    {
        result.chop(1);
    }
    return result.isEmpty() ? QStringLiteral("theme") : result.left(64);
}

QString pointerChild(const QString &parent, const QString &child)
{
    return parent + QLatin1Char('/') + child;
}

class ManifestParser
{
public:
    // `pictureFile`: the file a version 1 manifest's one asset is, whatever
    // the manifest calls it.
    ManifestParser(QString packageRoot, QString manifestPath, QString pictureFile = {})
        : m_packageRoot(std::move(packageRoot))
        , m_manifestPath(std::move(manifestPath))
        , m_pictureFile(std::move(pictureFile))
    {
    }

    ParsedThemePackage parseVersion2(const QJsonObject &manifest)
    {
        ParsedThemePackage parsed;
        parsed.sourceManifest = manifest.toVariantMap();
        ThemeDefinition &definition = parsed.definition;
        definition.sourceVersion = 2;

        rejectUnknown(manifest, {
            QStringLiteral("format"), QStringLiteral("version"),
            QStringLiteral("id"), QStringLiteral("name"),
            QStringLiteral("packageRevision"), QStringLiteral("author"),
            QStringLiteral("description"), QStringLiteral("license"),
            QStringLiteral("capabilities"), QStringLiteral("assets"),
            QStringLiteral("states"), QStringLiteral("layers"),
            QStringLiteral("slices"), QStringLiteral("contentRegions"),
            QStringLiteral("tracks"), QStringLiteral("scene3D"),
            QStringLiteral("effectMargins"), QStringLiteral("inputMasks"),
            QStringLiteral("iconStyleRef"), QStringLiteral("animationProfileRefs"),
            QStringLiteral("contour")
        }, QString{});

        definition.id = identifier(manifest, QStringLiteral("id"), QString{}, true);
        definition.name = stringValue(manifest, QStringLiteral("name"), QString{}, true);
        definition.packageRevision = integerValue(
            manifest, QStringLiteral("packageRevision"), QString{}, false, 1, 1);
        definition.author = stringValue(
            manifest, QStringLiteral("author"), QString{}, false);
        definition.description = stringValue(
            manifest, QStringLiteral("description"), QString{}, false);

        parseLicense(manifest, &definition);
        parseCapabilities(manifest, &definition);
        parseAssets(manifest, &definition, &parsed.assetPaths);
        parseScene3D(manifest, &parsed);
        parseContour(manifest, &definition);
        parseStates(manifest, &definition);
        parseLayers(manifest, &definition);
        parseSlices(manifest, &definition);
        parseContentRegions(manifest, &definition);
        parseTracks(manifest, &definition);
        parseEffectMargins(manifest, &definition);
        parseInputMasks(manifest, &definition);
        parseResourceReferences(manifest, &definition);
        validateReferences(&definition);
        validateRendererAssets(definition);
        return parsed;
    }

    ParsedThemePackage parseVersion1(const QJsonObject &manifest)
    {
        ParsedThemePackage parsed;
        parsed.sourceManifest = manifest.toVariantMap();
        ThemeDefinition &definition = parsed.definition;
        definition.sourceVersion = 1;
        definition.adaptedFromVersion1 = true;

        QString legacySeed = stringValue(
            manifest, QStringLiteral("id"), QString{}, false);
        if (legacySeed.isEmpty())
        {
            legacySeed = QFileInfo(m_manifestPath).dir().dirName();
        }
        definition.id = normalizedLegacyId(legacySeed);
        definition.name = stringValue(
            manifest, QStringLiteral("name"), QString{}, false).trimmed();
        if (definition.name.isEmpty())
        {
            definition.name = definition.id;
        }
        definition.author = stringValue(
            manifest, QStringLiteral("author"), QString{}, false).trimmed();

        const QJsonValue surfaceValue = manifest.value(QStringLiteral("surface"));
        if (!surfaceValue.isObject())
        {
            add(QStringLiteral("missing-field"), QStringLiteral("/surface"),
                QStringLiteral("version 1 requires a surface object"));
            return parsed;
        }
        const QJsonObject surface = surfaceValue.toObject();
        const QString relativePath = stringValue(
            surface, QStringLiteral("asset"), QStringLiteral("/surface"), true);
        const QString resolvedPath = resolveAsset(relativePath,
                                                  QStringLiteral("/surface/asset"), m_pictureFile);
        if (!resolvedPath.isEmpty())
        {
            const QString suffix = QFileInfo(relativePath).suffix().toLower();
            ThemeAssetDefinition asset;
            asset.id = QStringLiteral("surface");
            asset.path = relativePath;
            asset.kind = suffix == QStringLiteral("svg") || suffix == QStringLiteral("svgz")
                ? QStringLiteral("vector") : QStringLiteral("raster");
            definition.assets.append(asset);
            parsed.assetPaths.insert(asset.id, resolvedPath);

            ThemeLayerDefinition layer;
            layer.id = QStringLiteral("surface");
            layer.asset = asset.id;
            layer.role = QStringLiteral("surface");
            definition.layers.append(layer);
        }

        QString fit = stringValue(surface, QStringLiteral("fit"),
                                  QStringLiteral("/surface"), false,
                                  QStringLiteral("cover")).toLower();
        if (!QSet<QString>{QStringLiteral("cover"), QStringLiteral("contain"),
                           QStringLiteral("stretch"), QStringLiteral("tile")}.contains(fit))
        {
            fit = QStringLiteral("cover");
        }
        parsed.legacyFit = fit;

        ThemeStateDefinition state;
        state.id = QStringLiteral("normal");
        if (!definition.layers.isEmpty())
        {
            state.layers.append(QStringLiteral("surface"));
        }
        definition.states.append(state);

        definition.capabilities.hosts = {
            QStringLiteral("native-edge"), QStringLiteral("free-desktop")};
        definition.capabilities.rendererTiers = {
            QStringLiteral("skinned2d"), QStringLiteral("procedural2d")};
        definition.capabilities.preferredRendererTier = QStringLiteral("skinned2d");
        definition.capabilities.fallbackRendererTiers = {QStringLiteral("procedural2d")};
        definition.capabilities.layouts = {
            QStringLiteral("adaptive"), QStringLiteral("horizontal"),
            QStringLiteral("vertical")};
        definition.capabilities.orientations = {
            QStringLiteral("horizontal"), QStringLiteral("vertical")};
        return parsed;
    }

    const QVector<ThemeValidationDiagnostic> &diagnostics() const
    {
        return m_diagnostics;
    }

private:
    void add(const QString &code, const QString &pointer, const QString &message)
    {
        m_diagnostics.append(diagnostic(code, pointer, message));
    }

    void rejectUnknown(const QJsonObject &object,
                       const QSet<QString> &allowed,
                       const QString &pointer)
    {
        for (auto it = object.constBegin(); it != object.constEnd(); ++it)
        {
            if (!allowed.contains(it.key()))
            {
                add(QStringLiteral("unknown-field"), pointerChild(pointer, it.key()),
                    QStringLiteral("unknown manifest member"));
            }
        }
    }

    QString stringValue(const QJsonObject &object,
                        const QString &key,
                        const QString &pointer,
                        bool required,
                        const QString &defaultValue = {})
    {
        if (!object.contains(key))
        {
            if (required)
            {
                add(QStringLiteral("missing-field"), pointerChild(pointer, key),
                    QStringLiteral("required string is missing"));
            }
            return defaultValue;
        }
        const QJsonValue value = object.value(key);
        if (!value.isString())
        {
            add(QStringLiteral("invalid-type"), pointerChild(pointer, key),
                QStringLiteral("value must be a string"));
            return defaultValue;
        }
        const QString result = value.toString();
        if (result.toUtf8().size() > ThemePackage::MaximumStringBytes)
        {
            add(QStringLiteral("limit-exceeded"), pointerChild(pointer, key),
                QStringLiteral("string exceeds the UTF-8 byte limit"));
            return defaultValue;
        }
        if (required && result.isEmpty())
        {
            add(QStringLiteral("invalid-value"), pointerChild(pointer, key),
                QStringLiteral("required string must not be empty"));
        }
        return result;
    }

    QString identifier(const QJsonObject &object,
                       const QString &key,
                       const QString &pointer,
                       bool required)
    {
        const QString value = stringValue(object, key, pointer, required);
        static const QRegularExpression pattern(
            QStringLiteral("^[a-z0-9][a-z0-9._-]{0,63}$"));
        if (!value.isEmpty() &&
            (value.toUtf8().size() > ThemePackage::MaximumIdentifierBytes ||
             !pattern.match(value).hasMatch()))
        {
            add(QStringLiteral("invalid-id"), pointerChild(pointer, key),
                QStringLiteral("identifier does not match the version 2 grammar"));
        }
        return value;
    }

    int integerValue(const QJsonObject &object,
                     const QString &key,
                     const QString &pointer,
                     bool required,
                     int defaultValue,
                     int minimum)
    {
        if (!object.contains(key))
        {
            if (required)
            {
                add(QStringLiteral("missing-field"), pointerChild(pointer, key),
                    QStringLiteral("required integer is missing"));
            }
            return defaultValue;
        }
        const QJsonValue value = object.value(key);
        if (!isInteger(value) || value.toDouble() < minimum ||
            value.toDouble() > std::numeric_limits<int>::max())
        {
            add(QStringLiteral("invalid-value"), pointerChild(pointer, key),
                QStringLiteral("value must be a finite integer in range"));
            return defaultValue;
        }
        return value.toInt(defaultValue);
    }

    qreal numberValue(const QJsonObject &object,
                      const QString &key,
                      const QString &pointer,
                      bool required,
                      qreal defaultValue)
    {
        if (!object.contains(key))
        {
            if (required)
            {
                add(QStringLiteral("missing-field"), pointerChild(pointer, key),
                    QStringLiteral("required number is missing"));
            }
            return defaultValue;
        }
        const QJsonValue value = object.value(key);
        if (!isFiniteNumber(value))
        {
            add(QStringLiteral("invalid-value"), pointerChild(pointer, key),
                QStringLiteral("value must be a finite number"));
            return defaultValue;
        }
        return value.toDouble(defaultValue);
    }

    QStringList stringArray(const QJsonObject &object,
                            const QString &key,
                            const QString &pointer,
                            bool required,
                            bool allowEmpty,
                            const QSet<QString> &allowed = {})
    {
        const QString memberPointer = pointerChild(pointer, key);
        if (!object.contains(key))
        {
            if (required)
            {
                add(QStringLiteral("missing-field"), memberPointer,
                    QStringLiteral("required array is missing"));
            }
            return {};
        }
        const QJsonValue value = object.value(key);
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), memberPointer,
                QStringLiteral("value must be an array"));
            return {};
        }
        const QJsonArray array = value.toArray();
        if (!allowEmpty && array.isEmpty())
        {
            add(QStringLiteral("invalid-value"), memberPointer,
                QStringLiteral("array must not be empty"));
        }
        QStringList result;
        QSet<QString> seen;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString entryPointer = memberPointer + QLatin1Char('/') +
                QString::number(index);
            if (!array.at(index).isString())
            {
                add(QStringLiteral("invalid-type"), entryPointer,
                    QStringLiteral("array entry must be a string"));
                continue;
            }
            const QString entry = array.at(index).toString();
            if (entry.toUtf8().size() > ThemePackage::MaximumStringBytes)
            {
                add(QStringLiteral("limit-exceeded"), entryPointer,
                    QStringLiteral("string exceeds the UTF-8 byte limit"));
                continue;
            }
            if (seen.contains(entry))
            {
                add(QStringLiteral("duplicate-value"), entryPointer,
                    QStringLiteral("array values must be unique"));
                continue;
            }
            seen.insert(entry);
            if (!allowed.isEmpty() && !allowed.contains(entry))
            {
                add(QStringLiteral("invalid-enum"), entryPointer,
                    QStringLiteral("unsupported enumerated value"));
            }
            result.append(entry);
        }
        return result;
    }

    bool lexicallySafePath(const QString &path, const QString &pointer)
    {
        const QStringList parts = path.split(QLatin1Char('/'), Qt::KeepEmptyParts);
        static const QRegularExpression schemeOrDrive(
            QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*:"));
        if (path.isEmpty() || path.contains(QChar::Null) ||
            path.contains(QLatin1Char('\\')) || path.startsWith(QLatin1Char('/')) ||
            QDir::isAbsolutePath(path) || schemeOrDrive.match(path).hasMatch() ||
            QDir::cleanPath(path) != path ||
            std::any_of(parts.cbegin(), parts.cend(), [](const QString &part)
            {
                return part.isEmpty() || part == QStringLiteral(".") ||
                    part == QStringLiteral("..");
            }))
        {
            add(QStringLiteral("unsafe-path"), pointer,
                QStringLiteral("path must be a clean relative path inside the package"));
            return false;
        }
        return true;
    }

    QString resolveAsset(const QString &path, const QString &pointer, const QString &file = {})
    {
        if (!lexicallySafePath(path, pointer))
        {
            return {};
        }
        const QFileInfo info(file.isEmpty() ? QDir(m_packageRoot).filePath(path) : file);
        if (!info.exists())
        {
            add(QStringLiteral("missing-asset"), pointer,
                QStringLiteral("declared asset does not exist"));
            return {};
        }
        if (!info.isFile())
        {
            add(QStringLiteral("asset-not-regular"), pointer,
                QStringLiteral("declared asset is not a regular file"));
            return {};
        }
        const QString canonicalPath = info.canonicalFilePath();
        if (canonicalPath.isEmpty() || !isContainedPath(m_packageRoot, canonicalPath))
        {
            add(QStringLiteral("unsafe-path"), pointer,
                QStringLiteral("asset resolves outside the package directory"));
            return {};
        }
        if (info.size() > ThemePackage::MaximumAssetBytes)
        {
            add(QStringLiteral("asset-too-large"), pointer,
                QStringLiteral("asset exceeds the per-file byte limit"));
            return {};
        }
        m_totalAssetBytes += info.size();
        if (m_totalAssetBytes > ThemePackage::MaximumPackageAssetBytes)
        {
            add(QStringLiteral("asset-too-large"), pointer,
                QStringLiteral("declared assets exceed the package byte limit"));
            return {};
        }
        return canonicalPath;
    }

    void parseLicense(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("license")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("license"));
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/license"),
                QStringLiteral("license must be an object"));
            return;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {QStringLiteral("spdx"),
                               QStringLiteral("redistribution"),
                               QStringLiteral("evidence")},
                      QStringLiteral("/license"));
        definition->license.spdx = stringValue(
            object, QStringLiteral("spdx"), QStringLiteral("/license"), false);
        definition->license.redistribution = stringValue(
            object, QStringLiteral("redistribution"), QStringLiteral("/license"),
            false, QStringLiteral("unknown"));
        definition->license.evidence = stringValue(
            object, QStringLiteral("evidence"), QStringLiteral("/license"), false);
        if (!QSet<QString>{QStringLiteral("unknown"), QStringLiteral("allowed"),
                           QStringLiteral("forbidden")}
                 .contains(definition->license.redistribution))
        {
            add(QStringLiteral("invalid-enum"), QStringLiteral("/license/redistribution"),
                QStringLiteral("unsupported redistribution value"));
        }
    }

    void parseCapabilities(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        const QJsonValue value = manifest.value(QStringLiteral("capabilities"));
        if (!value.isObject())
        {
            add(manifest.contains(QStringLiteral("capabilities"))
                    ? QStringLiteral("invalid-type") : QStringLiteral("missing-field"),
                QStringLiteral("/capabilities"),
                QStringLiteral("version 2 requires a capabilities object"));
            return;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {
            QStringLiteral("hosts"), QStringLiteral("rendererTiers"),
            QStringLiteral("preferredRendererTier"),
            QStringLiteral("fallbackRendererTiers"), QStringLiteral("layouts"),
            QStringLiteral("orientations"), QStringLiteral("features"),
            QStringLiteral("presentationMechanisms"), QStringLiteral("rotation")
        }, QStringLiteral("/capabilities"));

        const QSet<QString> hosts{QStringLiteral("native-edge"),
                                  QStringLiteral("free-desktop")};
        const QSet<QString> tiers{QStringLiteral("procedural2d"),
                                  QStringLiteral("skinned2d"),
                                  QStringLiteral("baked2.5d"),
                                  QStringLiteral("true3d")};
        const QSet<QString> layouts{
            QStringLiteral("adaptive"), QStringLiteral("horizontal"),
            QStringLiteral("vertical"), QStringLiteral("diagonal"),
            QStringLiteral("circular"), QStringLiteral("ellipse"),
            QStringLiteral("ring"), QStringLiteral("radial"),
            QStringLiteral("arc"), QStringLiteral("semicircle"),
            QStringLiteral("fan"), QStringLiteral("spiral"),
            QStringLiteral("ribbon"), QStringLiteral("vertical-curve"),
            QStringLiteral("horizontal-curve"), QStringLiteral("polygon"),
            QStringLiteral("triangle"), QStringLiteral("square"),
            QStringLiteral("pentagon"), QStringLiteral("hexagon"),
            QStringLiteral("octagon"), QStringLiteral("star"),
            QStringLiteral("grid"), QStringLiteral("floating"), QStringLiteral("mobius")};
        const QSet<QString> orientations{QStringLiteral("horizontal"),
                                         QStringLiteral("vertical"),
                                         QStringLiteral("free")};
        const QSet<QString> features{
            QStringLiteral("native-edge-placement"),
            QStringLiteral("arbitrary-xy-placement"),
            QStringLiteral("whole-panel-rotation"),
            QStringLiteral("nonrectangular-input"),
            QStringLiteral("native-auto-hide"),
            QStringLiteral("standard-plasma-widgets"),
            QStringLiteral("thickness-mutation"),
            QStringLiteral("length-mutation"),
            QStringLiteral("dynamic-tint"),
            QStringLiteral("dynamic-glow"),
            QStringLiteral("icon-state-styling")};
        const QSet<QString> presentations{
            QStringLiteral("open"), QStringLiteral("collapse-horizontal"),
            QStringLiteral("collapse-vertical"), QStringLiteral("collapse-radial"),
            QStringLiteral("split"), QStringLiteral("shutter")};

        auto &capabilities = definition->capabilities;
        capabilities.hosts = stringArray(object, QStringLiteral("hosts"),
                                          QStringLiteral("/capabilities"), true,
                                          false, hosts);
        capabilities.rendererTiers = stringArray(
            object, QStringLiteral("rendererTiers"), QStringLiteral("/capabilities"),
            true, false, tiers);
        capabilities.preferredRendererTier = stringValue(
            object, QStringLiteral("preferredRendererTier"),
            QStringLiteral("/capabilities"), true);
        if (!tiers.contains(capabilities.preferredRendererTier))
        {
            add(QStringLiteral("invalid-enum"),
                QStringLiteral("/capabilities/preferredRendererTier"),
                QStringLiteral("unsupported renderer tier"));
        }
        else if (!capabilities.rendererTiers.contains(
                     capabilities.preferredRendererTier))
        {
            add(QStringLiteral("invalid-reference"),
                QStringLiteral("/capabilities/preferredRendererTier"),
                QStringLiteral("preferred renderer tier is not declared"));
        }
        capabilities.fallbackRendererTiers = stringArray(
            object, QStringLiteral("fallbackRendererTiers"),
            QStringLiteral("/capabilities"), true, true, tiers);
        for (qsizetype index = 0; index < capabilities.fallbackRendererTiers.size(); ++index)
        {
            if (!capabilities.rendererTiers.contains(
                    capabilities.fallbackRendererTiers.at(index)))
            {
                add(QStringLiteral("invalid-reference"),
                    QStringLiteral("/capabilities/fallbackRendererTiers/") +
                        QString::number(index),
                    QStringLiteral("fallback renderer tier is not declared"));
            }
        }
        capabilities.layouts = stringArray(object, QStringLiteral("layouts"),
                                            QStringLiteral("/capabilities"), true,
                                            false, layouts);
        capabilities.orientations = stringArray(
            object, QStringLiteral("orientations"), QStringLiteral("/capabilities"),
            true, false, orientations);
        capabilities.features = stringArray(object, QStringLiteral("features"),
                                             QStringLiteral("/capabilities"), true,
                                             true, features);
        capabilities.presentationMechanisms = stringArray(
            object, QStringLiteral("presentationMechanisms"),
            QStringLiteral("/capabilities"), true, true, presentations);

        const QJsonValue rotationValue = object.value(QStringLiteral("rotation"));
        if (!rotationValue.isObject())
        {
            add(object.contains(QStringLiteral("rotation"))
                    ? QStringLiteral("invalid-type") : QStringLiteral("missing-field"),
                QStringLiteral("/capabilities/rotation"),
                QStringLiteral("rotation must be an object"));
            return;
        }
        const QJsonObject rotation = rotationValue.toObject();
        rejectUnknown(rotation, {QStringLiteral("mode"),
                                 QStringLiteral("minimumDegrees"),
                                 QStringLiteral("maximumDegrees")},
                      QStringLiteral("/capabilities/rotation"));
        capabilities.rotation.mode = stringValue(
            rotation, QStringLiteral("mode"),
            QStringLiteral("/capabilities/rotation"), true);
        if (!QSet<QString>{QStringLiteral("none"), QStringLiteral("bounded"),
                           QStringLiteral("free")}.contains(capabilities.rotation.mode))
        {
            add(QStringLiteral("invalid-enum"),
                QStringLiteral("/capabilities/rotation/mode"),
                QStringLiteral("unsupported rotation mode"));
        }
        if (capabilities.rotation.mode == QStringLiteral("bounded"))
        {
            capabilities.rotation.minimumDegrees = numberValue(
                rotation, QStringLiteral("minimumDegrees"),
                QStringLiteral("/capabilities/rotation"), true, 0.0);
            capabilities.rotation.maximumDegrees = numberValue(
                rotation, QStringLiteral("maximumDegrees"),
                QStringLiteral("/capabilities/rotation"), true, 0.0);
            if (capabilities.rotation.minimumDegrees >
                capabilities.rotation.maximumDegrees)
            {
                add(QStringLiteral("invalid-value"),
                    QStringLiteral("/capabilities/rotation"),
                    QStringLiteral("minimum rotation must not exceed maximum"));
            }
        }
    }

    std::optional<ThemeSize> parseSize(const QJsonValue &value,
                                       const QString &pointer)
    {
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), pointer,
                QStringLiteral("size must be an object"));
            return std::nullopt;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {QStringLiteral("width"), QStringLiteral("height")},
                      pointer);
        ThemeSize size;
        size.width = integerValue(object, QStringLiteral("width"), pointer, true, 0, 1);
        size.height = integerValue(object, QStringLiteral("height"), pointer, true, 0, 1);
        if (size.width > ThemePackage::MaximumRasterDimension ||
            size.height > ThemePackage::MaximumRasterDimension ||
            qint64(size.width) * qint64(size.height) > ThemePackage::MaximumRasterPixels)
        {
            add(QStringLiteral("limit-exceeded"), pointer,
                QStringLiteral("declared raster dimensions exceed the decode limit"));
        }
        return size;
    }

    void parseAssets(const QJsonObject &manifest,
                     ThemeDefinition *definition,
                     QHash<QString, QString> *assetPaths)
    {
        if (!manifest.contains(QStringLiteral("assets")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("assets"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/assets"),
                QStringLiteral("assets must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumAssets)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/assets"),
                QStringLiteral("too many declared assets"));
        }
        const QSet<QString> kinds{
            QStringLiteral("raster"), QStringLiteral("vector"),
            QStringLiteral("mask"), QStringLiteral("mesh"),
            QStringLiteral("material"), QStringLiteral("animation-data")};
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/assets/") + QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("asset entry must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("path"),
                                   QStringLiteral("kind"), QStringLiteral("mimeType"),
                                   QStringLiteral("sha256"), QStringLiteral("naturalSize")},
                          pointer);
            ThemeAssetDefinition asset;
            asset.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!asset.id.isEmpty() && ids.contains(asset.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("asset identifier is duplicated"));
            }
            ids.insert(asset.id);
            asset.path = stringValue(object, QStringLiteral("path"), pointer, true);
            asset.kind = stringValue(object, QStringLiteral("kind"), pointer, true);
            if (!kinds.contains(asset.kind))
            {
                add(QStringLiteral("invalid-enum"), pointerChild(pointer, QStringLiteral("kind")),
                    QStringLiteral("unsupported asset kind"));
            }
            asset.mimeType = stringValue(
                object, QStringLiteral("mimeType"), pointer, false);
            asset.sha256 = stringValue(
                object, QStringLiteral("sha256"), pointer, false);
            if (!asset.sha256.isEmpty())
            {
                static const QRegularExpression digestPattern(
                    QStringLiteral("^[0-9a-f]{64}$"));
                if (!digestPattern.match(asset.sha256).hasMatch())
                {
                    add(QStringLiteral("invalid-value"),
                        pointerChild(pointer, QStringLiteral("sha256")),
                        QStringLiteral("sha256 must be lowercase hexadecimal"));
                }
            }
            if (object.contains(QStringLiteral("naturalSize")))
            {
                asset.naturalSize = parseSize(
                    object.value(QStringLiteral("naturalSize")),
                    pointerChild(pointer, QStringLiteral("naturalSize")));
            }

            const QString resolvedPath = resolveAsset(
                asset.path, pointerChild(pointer, QStringLiteral("path")));
            if (!resolvedPath.isEmpty())
            {
                assetPaths->insert(asset.id, resolvedPath);
                if (!asset.sha256.isEmpty())
                {
                    QFile file(resolvedPath);
                    QCryptographicHash hash(QCryptographicHash::Sha256);
                    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file) ||
                        QString::fromLatin1(hash.result().toHex()) != asset.sha256)
                    {
                        add(QStringLiteral("asset-hash-mismatch"),
                            pointerChild(pointer, QStringLiteral("sha256")),
                            QStringLiteral("asset bytes do not match the declared digest"));
                    }
                }
            }
            definition->assets.append(asset);
        }
    }

    QJsonObject sceneResource(const QString &id, const QString &kind,
                              const QString &pointer, const ParsedThemePackage &parsed,
                              qsizetype maximumBytes)
    {
        const auto *asset = parsed.definition.assetById(id);
        const QString path = parsed.assetPaths.value(id);
        if (!asset || asset->kind != kind || path.isEmpty() ||
            QFileInfo(path).suffix().toLower() != QStringLiteral("json"))
        {
            add(QStringLiteral("invalid-scene3d-resource"), pointer,
                QStringLiteral("scene resource must reference a validated JSON asset of the required kind"));
            return {};
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > maximumBytes)
        {
            add(QStringLiteral("scene3d-resource-limit"), pointer,
                QStringLiteral("scene resource is unreadable or exceeds its byte limit"));
            return {};
        }
        const QByteArray bytes = file.read(maximumBytes + 1);
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
        if (bytes.size() > maximumBytes || error.error != QJsonParseError::NoError ||
            !document.isObject())
        {
            add(QStringLiteral("invalid-scene3d-resource"), pointer,
                QStringLiteral("scene resource must be a bounded JSON object"));
            return {};
        }
        return document.object();
    }

    QVariantMap parseSceneMesh(const QString &id, const QString &pointer,
                               const ParsedThemePackage &parsed)
    {
        const QJsonObject object = sceneResource(id, QStringLiteral("mesh"), pointer,
                                                 parsed, ThemePackage::MaximumSceneMeshBytes);
        if (object.isEmpty())
            return {};
        rejectUnknown(object, {QStringLiteral("format"), QStringLiteral("version"),
                               QStringLiteral("positions"), QStringLiteral("normals"),
                               QStringLiteral("uv0s"), QStringLiteral("indexes")}, pointer);
        const QJsonArray positions = object.value(QStringLiteral("positions")).toArray();
        const QJsonArray normals = object.value(QStringLiteral("normals")).toArray();
        const QJsonArray uvs = object.value(QStringLiteral("uv0s")).toArray();
        const QJsonArray indexes = object.value(QStringLiteral("indexes")).toArray();
        bool valid = object.value(QStringLiteral("format")).toString() ==
                         QStringLiteral("org.archdock.mesh") &&
            object.value(QStringLiteral("version")) == QJsonValue(1) &&
            positions.size() >= 4 && positions.size() <= ThemePackage::MaximumSceneVertices &&
            normals.size() == positions.size() && uvs.size() == positions.size() &&
            !indexes.isEmpty() && indexes.size() <= ThemePackage::MaximumSceneIndices &&
            indexes.size() % 3 == 0;
        std::array<double, 3> minimum{1000, 1000, 1000};
        std::array<double, 3> maximum{-1000, -1000, -1000};
        const auto vectorIsValid = [](const QJsonValue &value, int size, double limit)
        {
            if (!value.isArray() || value.toArray().size() != size)
                return false;
            for (const QJsonValue &coordinate : value.toArray())
            {
                if (!isFiniteNumber(coordinate) || std::abs(coordinate.toDouble()) > limit)
                    return false;
            }
            return true;
        };
        if (valid)
        {
            for (qsizetype index = 0; index < positions.size(); ++index)
            {
                if (!vectorIsValid(positions[index], 3, 1000) ||
                    !vectorIsValid(normals[index], 3, 1) ||
                    !vectorIsValid(uvs[index], 2, 16))
                {
                    valid = false;
                    break;
                }
                const QJsonArray normal = normals[index].toArray();
                double normalLengthSquared = 0;
                for (int axis = 0; axis < 3; ++axis)
                {
                    normalLengthSquared += normal[axis].toDouble() * normal[axis].toDouble();
                }
                valid = valid && normalLengthSquared >= 0.99 && normalLengthSquared <= 1.01;
            }
            for (const QJsonValue &index : indexes)
            {
                valid = valid && isInteger(index) && index.toDouble() >= 0 &&
                    index.toDouble() < positions.size();
            }
        }
        if (valid)
        {
            for (qsizetype triangle = 0; triangle < indexes.size(); triangle += 3)
            {
                std::array<std::array<double, 3>, 3> vertices;
                for (int corner = 0; corner < 3; ++corner)
                {
                    const QJsonArray position = positions[indexes[triangle + corner].toInt()].toArray();
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        vertices[corner][axis] = position[axis].toDouble();
                        minimum[axis] = std::min(minimum[axis], vertices[corner][axis]);
                        maximum[axis] = std::max(maximum[axis], vertices[corner][axis]);
                    }
                }
                std::array<double, 3> first, second;
                for (int axis = 0; axis < 3; ++axis)
                {
                    first[axis] = vertices[1][axis] - vertices[0][axis];
                    second[axis] = vertices[2][axis] - vertices[0][axis];
                }
                double areaSquared = 0;
                for (int axis = 0; axis < 3; ++axis)
                {
                    const int next = (axis + 1) % 3;
                    const int last = (axis + 2) % 3;
                    const double cross = first[next] * second[last] - first[last] * second[next];
                    areaSquared += cross * cross;
                }
                valid = valid && areaSquared > 1e-12;
            }
            // Only indexed geometry can establish a visible mesh's three-dimensional extent.
            for (int axis = 0; axis < 3; ++axis)
                valid = valid && maximum[axis] - minimum[axis] > 0.000001;
        }
        if (!valid)
        {
            add(QStringLiteral("invalid-scene3d-mesh"), pointer,
                QStringLiteral("mesh requires bounded finite 3D vertices, unit normals, UVs and valid triangle indices"));
            return {};
        }
        return object.toVariantMap();
    }

    QVariantMap parseSceneMaterial(const QString &id, const QString &pointer,
                                   const ParsedThemePackage &parsed)
    {
        const QJsonObject object = sceneResource(id, QStringLiteral("material"), pointer,
                                                 parsed, 16384);
        if (object.isEmpty())
            return {};
        rejectUnknown(object, {QStringLiteral("format"), QStringLiteral("version"),
                               QStringLiteral("baseColor"), QStringLiteral("emissiveColor"),
                               QStringLiteral("emissiveStrength"), QStringLiteral("metalness"),
                               QStringLiteral("roughness")}, pointer);
        static const QRegularExpression color(QStringLiteral("^#[0-9a-fA-F]{6}$"));
        bool valid = object.value(QStringLiteral("format")).toString() ==
                         QStringLiteral("org.archdock.material") &&
            object.value(QStringLiteral("version")) == QJsonValue(1) &&
            color.match(object.value(QStringLiteral("baseColor")).toString()).hasMatch() &&
            color.match(object.value(QStringLiteral("emissiveColor")).toString()).hasMatch();
        for (const QString &key : {QStringLiteral("metalness"), QStringLiteral("roughness"),
                                   QStringLiteral("emissiveStrength")})
        {
            const QJsonValue value = object.value(key);
            const double upper = key == QStringLiteral("emissiveStrength") ? 2.0 : 1.0;
            valid = valid && isFiniteNumber(value) && value.toDouble() >= 0 && value.toDouble() <= upper;
        }
        if (!valid)
        {
            add(QStringLiteral("invalid-scene3d-material"), pointer,
                QStringLiteral("material requires RGB colors and bounded metalness, roughness and emission"));
            return {};
        }
        return object.toVariantMap();
    }

    // A panel decoration's contour (ContourFrames.js), with what a built-in
    // decoration carries beside it (DecorationCatalogue.js): its body's
    // material, its default animations, a paper's folds and the room its
    // ends need. Every member is checked for its type and its range and
    // nothing unknown is let through, so the renderers can take the section
    // as it is. Lengths are in half-widths of the panel's band.
    void parseContour(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("contour")))
            return;
        const QString pointer = QStringLiteral("/contour");
        if (!manifest.value(QStringLiteral("contour")).isObject())
        {
            add(QStringLiteral("invalid-type"), pointer, QStringLiteral("contour must be an object"));
            return;
        }
        const QJsonObject contour = manifest.value(QStringLiteral("contour")).toObject();
        rejectUnknown(contour, {QStringLiteral("outer"), QStringLiteral("inner"), QStringLiteral("ends"),
                                QStringLiteral("segments"), QStringLiteral("sway"), QStringLiteral("body"),
                                QStringLiteral("layers"), QStringLiteral("parts"), QStringLiteral("lines"),
                                QStringLiteral("launcher"), QStringLiteral("colours"), QStringLiteral("pattern"),
                                QStringLiteral("material"), QStringLiteral("animation"), QStringLiteral("folds"),
                                QStringLiteral("room")}, pointer);
        static const QRegularExpression hex(QStringLiteral("^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$"));
        static const QStringList colourNames{QStringLiteral("body"), QStringLiteral("edge"), QStringLiteral("light"),
                                             QStringLiteral("accent")};
        const auto bounded = [this](const QJsonObject &object, const QString &key, const QString &at,
                                    qreal minimum, qreal maximum)
        {
            if (!object.contains(key))
                return;
            const qreal number = numberValue(object, key, at, false, minimum);
            if (number < minimum || number > maximum)
                add(QStringLiteral("invalid-bounds"), pointerChild(at, key),
                    QStringLiteral("contour value is outside its supported range"));
        };
        const auto oneOf = [this](const QJsonObject &object, const QString &key, const QString &at,
                                  const QStringList &allowed)
        {
            if (!object.contains(key))
                return;
            if (!allowed.contains(stringValue(object, key, at, false)))
                add(QStringLiteral("invalid-enum"), pointerChild(at, key),
                    QStringLiteral("contour value is not one of the supported kinds"));
        };
        const auto boolean = [this](const QJsonObject &object, const QString &key, const QString &at)
        {
            if (object.contains(key) && !object.value(key).isBool())
                add(QStringLiteral("invalid-type"), pointerChild(at, key), QStringLiteral("value must be a boolean"));
        };
        // A colour, or (`named`) one of the decoration's own by its name.
        const auto colour = [this](const QJsonObject &object, const QString &key, const QString &at, bool named = false)
        {
            if (!object.contains(key))
                return;
            const QString value = stringValue(object, key, at, false);
            if (!hex.match(value).hasMatch() && !(named && colourNames.contains(value)))
                add(QStringLiteral("invalid-value"), pointerChild(at, key),
                    QStringLiteral("colour must be #rrggbb or #aarrggbb"));
        };
        const auto objectAt = [this](const QJsonObject &parent, const QString &key,
                                     const QString &at) -> std::optional<QJsonObject>
        {
            if (!parent.contains(key))
                return std::nullopt;
            if (!parent.value(key).isObject())
            {
                add(QStringLiteral("invalid-type"), pointerChild(at, key), QStringLiteral("value must be an object"));
                return std::nullopt;
            }
            return parent.value(key).toObject();
        };
        const auto arrayAt = [this](const QJsonObject &parent, const QString &key, const QString &at,
                                    qsizetype maximum) -> QJsonArray
        {
            if (!parent.contains(key))
                return {};
            if (!parent.value(key).isArray())
            {
                add(QStringLiteral("invalid-type"), pointerChild(at, key), QStringLiteral("value must be an array"));
                return {};
            }
            const QJsonArray array = parent.value(key).toArray();
            if (array.size() > maximum)
            {
                add(QStringLiteral("limit-exceeded"), pointerChild(at, key),
                    QStringLiteral("contour array has too many members"));
                return {};
            }
            return array;
        };
        // Numbers in a list, each within its range (`count` of them exactly,
        // or up to `maximum`).
        const auto numbers = [&](const QJsonObject &object, const QString &key, const QString &at, qsizetype count,
                                 qsizetype maximum, qreal minimum, qreal most)
        {
            if (!object.contains(key))
                return;
            const QJsonArray list = arrayAt(object, key, at, maximum);
            if (count > 0 && object.value(key).isArray() && list.size() != count)
            {
                add(QStringLiteral("invalid-value"), pointerChild(at, key), QStringLiteral("value has the wrong number of members"));
                return;
            }
            for (const QJsonValue &value : list)
                if (!isFiniteNumber(value) || value.toDouble() < minimum || value.toDouble() > most)
                {
                    add(QStringLiteral("invalid-bounds"), pointerChild(at, key),
                        QStringLiteral("contour value is outside its supported range"));
                    return;
                }
        };
        const auto colours = [&](const QJsonObject &object, const QString &key, const QString &at, qsizetype maximum)
        {
            const QJsonArray list = arrayAt(object, key, at, maximum);
            for (qsizetype index = 0; index < list.size(); ++index)
                if (!list[index].isString() || !(hex.match(list[index].toString()).hasMatch()
                                                 || colourNames.contains(list[index].toString())))
                    add(QStringLiteral("invalid-value"), pointerChild(at, key) + QLatin1Char('/') + QString::number(index),
                        QStringLiteral("colour must be #rrggbb or #aarrggbb"));
        };
        // A material: one of the named materials, with its tint, relief and
        // scale, or (where `body` is allowed) true for the body's own.
        const auto material = [&](const QJsonObject &object, const QString &key, const QString &at, bool body)
        {
            if (!object.contains(key))
                return;
            const QJsonValue value = object.value(key);
            if (value.isBool() && body)
                return;
            const auto spec = objectAt(object, key, at);
            if (!spec)
                return;
            const QString here = pointerChild(at, key);
            rejectUnknown(*spec, {QStringLiteral("id"), QStringLiteral("tint"), QStringLiteral("relief"),
                                  QStringLiteral("scale"), QStringLiteral("fit"), QStringLiteral("body")}, here);
            static const QRegularExpression name(QStringLiteral("^[a-z0-9][a-z0-9-]{0,47}$"));
            if (spec->contains(QStringLiteral("id")) && !name.match(stringValue(*spec, QStringLiteral("id"), here, false)).hasMatch())
                add(QStringLiteral("invalid-value"), pointerChild(here, QStringLiteral("id")), QStringLiteral("material id is not a name"));
            colour(*spec, QStringLiteral("tint"), here);
            bounded(*spec, QStringLiteral("relief"), here, 0, 1.5);
            bounded(*spec, QStringLiteral("scale"), here, 0.1, 10);
            boolean(*spec, QStringLiteral("fit"), here);
            boolean(*spec, QStringLiteral("body"), here);
        };
        // A list of [x, y] points, each within `reach` of the origin.
        const auto points = [&](const QJsonObject &object, const QString &key, const QString &at, qsizetype maximum, qreal reach)
        {
            const QJsonArray list = arrayAt(object, key, at, maximum);
            for (const QJsonValue &value : list)
            {
                const QJsonArray pair = value.toArray();
                if (!value.isArray() || pair.size() != 2 || !isFiniteNumber(pair[0]) || !isFiniteNumber(pair[1])
                    || std::abs(pair[0].toDouble()) > reach || std::abs(pair[1].toDouble()) > reach)
                {
                    add(QStringLiteral("invalid-value"), pointerChild(at, key), QStringLiteral("points must be [x, y] pairs in range"));
                    return;
                }
            }
        };
        // Each member of a list of objects, checked by `check`.
        const auto each = [&](const QJsonObject &parent, const QString &key, const QString &at, qsizetype maximum,
                              const std::function<void(const QJsonObject &, const QString &)> &check)
        {
            const QJsonArray list = arrayAt(parent, key, at, maximum);
            for (qsizetype index = 0; index < list.size(); ++index)
            {
                const QString here = pointerChild(at, key) + QLatin1Char('/') + QString::number(index);
                if (!list[index].isObject())
                {
                    add(QStringLiteral("invalid-type"), here, QStringLiteral("value must be an object"));
                    continue;
                }
                check(list[index].toObject(), here);
            }
        };

        for (const QString side : {QStringLiteral("outer"), QStringLiteral("inner")})
        {
            const auto object = objectAt(contour, side, pointer);
            if (!object.has_value())
                continue;
            const QString at = pointerChild(pointer, side);
            rejectUnknown(*object, {QStringLiteral("base"), QStringLiteral("taper"), QStringLiteral("features"),
                                    QStringLiteral("rough")}, at);
            bounded(*object, QStringLiteral("base"), at, 0.2, 3);
            numbers(*object, QStringLiteral("taper"), at, 2, 2, 0.1, 3);
            if (const auto rough = objectAt(*object, QStringLiteral("rough"), at))
            {
                const QString here = pointerChild(at, QStringLiteral("rough"));
                rejectUnknown(*rough, {QStringLiteral("amp"), QStringLiteral("scale"), QStringLiteral("seed")}, here);
                bounded(*rough, QStringLiteral("amp"), here, 0, 1);
                bounded(*rough, QStringLiteral("scale"), here, 0.2, 20);
                bounded(*rough, QStringLiteral("seed"), here, -100000, 100000);
            }
            each(*object, QStringLiteral("features"), at, 8, [&](const QJsonObject &feature, const QString &here) {
                rejectUnknown(feature, {QStringLiteral("kind"), QStringLiteral("length"), QStringLiteral("depth"),
                                        QStringLiteral("chamfer"), QStringLiteral("period"), QStringLiteral("phase"),
                                        QStringLiteral("anchor"), QStringLiteral("skew"), QStringLiteral("curve"),
                                        QStringLiteral("vary"), QStringLiteral("at")}, here);
                oneOf(feature, QStringLiteral("kind"), here, {QStringLiteral("step"), QStringLiteral("tooth"),
                      QStringLiteral("arch"), QStringLiteral("wave"), QStringLiteral("round")});
                bounded(feature, QStringLiteral("length"), here, 0.1, 40);
                bounded(feature, QStringLiteral("depth"), here, -0.9, 3);
                bounded(feature, QStringLiteral("chamfer"), here, 0, 10);
                bounded(feature, QStringLiteral("period"), here, 0.1, 80);
                bounded(feature, QStringLiteral("phase"), here, -1, 1);
                bounded(feature, QStringLiteral("skew"), here, -0.95, 0.95);
                bounded(feature, QStringLiteral("curve"), here, 0.25, 4);
                bounded(feature, QStringLiteral("vary"), here, 0, 1);
                numbers(feature, QStringLiteral("at"), here, 0, 16, 0, 1);
                oneOf(feature, QStringLiteral("anchor"), here, {QStringLiteral("period"), QStringLiteral("icons"),
                      QStringLiteral("between"), QStringLiteral("middle"), QStringLiteral("ends"), QStringLiteral("at")});
            });
        }
        const QSet<QString> endMembers{QStringLiteral("kind"), QStringLiteral("size"), QStringLiteral("depth"),
                                       QStringLiteral("outer"), QStringLiteral("inner"), QStringLiteral("runsOn")};
        const auto checkEnd = [&](const QJsonObject &end, const QString &at)
        {
            oneOf(end, QStringLiteral("kind"), at, {QStringLiteral("square"), QStringLiteral("chamfer"),
                  QStringLiteral("pill"), QStringLiteral("point"), QStringLiteral("block"), QStringLiteral("broken"),
                  QStringLiteral("limbs")});
            bounded(end, QStringLiteral("size"), at, 0, 20);
            bounded(end, QStringLiteral("depth"), at, 0, 4);
            boolean(end, QStringLiteral("outer"), at);
            boolean(end, QStringLiteral("inner"), at);
            boolean(end, QStringLiteral("runsOn"), at);
        };
        if (const auto ends = objectAt(contour, QStringLiteral("ends"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("ends"));
            rejectUnknown(*ends, endMembers + QSet<QString>{QStringLiteral("start"), QStringLiteral("end"),
                                                            QStringLiteral("cut")}, at);
            checkEnd(*ends, at);
            for (const QString which : {QStringLiteral("start"), QStringLiteral("end"), QStringLiteral("cut")})
            {
                if (const auto end = objectAt(*ends, which, at))
                {
                    rejectUnknown(*end, endMembers, pointerChild(at, which));
                    checkEnd(*end, pointerChild(at, which));
                }
            }
        }
        if (const auto segments = objectAt(contour, QStringLiteral("segments"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("segments"));
            rejectUnknown(*segments, {QStringLiteral("kind"), QStringLiteral("gap"), QStringLiteral("colours")}, at);
            oneOf(*segments, QStringLiteral("kind"), at, {QStringLiteral("none"), QStringLiteral("icons")});
            bounded(*segments, QStringLiteral("gap"), at, 0, 4);
            colours(*segments, QStringLiteral("colours"), at, 12);
        }
        if (const auto sway = objectAt(contour, QStringLiteral("sway"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("sway"));
            rejectUnknown(*sway, {QStringLiteral("amp"), QStringLiteral("period"), QStringLiteral("phase")}, at);
            bounded(*sway, QStringLiteral("amp"), at, 0, 2);
            bounded(*sway, QStringLiteral("period"), at, 0.5, 80);
            bounded(*sway, QStringLiteral("phase"), at, -1, 1);
        }
        if (const auto body = objectAt(contour, QStringLiteral("body"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("body"));
            rejectUnknown(*body, {QStringLiteral("feather"), QStringLiteral("round"), QStringLiteral("fill"),
                                  QStringLiteral("glow"), QStringLiteral("opacity"), QStringLiteral("bevel"),
                                  QStringLiteral("coat"), QStringLiteral("gleam")}, at);
            bounded(*body, QStringLiteral("feather"), at, 0, 1.5);
            if (body->contains(QStringLiteral("round")) && !body->value(QStringLiteral("round")).isBool())
                oneOf(*body, QStringLiteral("round"), at, {QStringLiteral("chrome")});
            oneOf(*body, QStringLiteral("fill"), at, {QStringLiteral("material"), QStringLiteral("none")});
            colour(*body, QStringLiteral("glow"), at);
            bounded(*body, QStringLiteral("opacity"), at, 0, 1);
            bounded(*body, QStringLiteral("bevel"), at, 0, 0.5);
            bounded(*body, QStringLiteral("coat"), at, 0, 1);
            bounded(*body, QStringLiteral("gleam"), at, 0.5, 3);
        }
        each(contour, QStringLiteral("layers"), pointer, 16, [&](const QJsonObject &layer, const QString &at) {
            rejectUnknown(layer, {QStringLiteral("side"), QStringLiteral("inset"), QStringLiteral("width"),
                                  QStringLiteral("offset"), QStringLiteral("fill"), QStringLiteral("material"),
                                  QStringLiteral("glow"), QStringLiteral("opacity"), QStringLiteral("dash"),
                                  QStringLiteral("avoid"), QStringLiteral("margin"), QStringLiteral("ink"),
                                  QStringLiteral("recess"), QStringLiteral("window"), QStringLiteral("gloss"),
                                  QStringLiteral("gleam"), QStringLiteral("free"), QStringLiteral("z"),
                                  QStringLiteral("depth"), QStringLiteral("plasma"), QStringLiteral("feather"),
                                  QStringLiteral("strand"), QStringLiteral("thins")}, at);
            oneOf(layer, QStringLiteral("side"), at, {QStringLiteral("outer"), QStringLiteral("inner"), QStringLiteral("middle")});
            bounded(layer, QStringLiteral("inset"), at, -2, 3);
            bounded(layer, QStringLiteral("width"), at, 0, 4);
            bounded(layer, QStringLiteral("offset"), at, -4, 4);
            bounded(layer, QStringLiteral("opacity"), at, 0, 1);
            bounded(layer, QStringLiteral("avoid"), at, 0, 10);
            bounded(layer, QStringLiteral("margin"), at, 0, 20);
            bounded(layer, QStringLiteral("depth"), at, 0, 2);
            bounded(layer, QStringLiteral("feather"), at, 0, 1.5);
            bounded(layer, QStringLiteral("thins"), at, 0, 10);
            bounded(layer, QStringLiteral("gleam"), at, 0.5, 3);
            colour(layer, QStringLiteral("fill"), at, true);
            colour(layer, QStringLiteral("glow"), at, true);
            material(layer, QStringLiteral("material"), at, true);
            numbers(layer, QStringLiteral("dash"), at, 2, 2, 0.01, 10);
            for (const QString flag : {QStringLiteral("ink"), QStringLiteral("recess"), QStringLiteral("window"),
                                       QStringLiteral("gloss"), QStringLiteral("free"), QStringLiteral("plasma"),
                                       QStringLiteral("strand")})
                boolean(layer, flag, at);
            oneOf(layer, QStringLiteral("z"), at, {QStringLiteral("under"), QStringLiteral("over")});
        });
        // A limb's forks (a branch's twigs), forked again at most twice.
        std::function<void(const QJsonObject &, const QString &, int)> forks =
            [&](const QJsonObject &owner, const QString &at, int depth) {
                each(owner, QStringLiteral("forks"), at, 8, [&](const QJsonObject &fork, const QString &here) {
                    rejectUnknown(fork, {QStringLiteral("at"), QStringLiteral("angle"), QStringLiteral("width"),
                                         QStringLiteral("length"), QStringLiteral("tip"), QStringLiteral("bend"),
                                         QStringLiteral("wobble"), QStringLiteral("seed"), QStringLiteral("forks")}, here);
                    bounded(fork, QStringLiteral("at"), here, 0, 1);
                    bounded(fork, QStringLiteral("angle"), here, -360, 360);
                    bounded(fork, QStringLiteral("width"), here, 0.005, 10);
                    bounded(fork, QStringLiteral("length"), here, 0.05, 40);
                    bounded(fork, QStringLiteral("tip"), here, 0, 10);
                    bounded(fork, QStringLiteral("bend"), here, -360, 360);
                    bounded(fork, QStringLiteral("wobble"), here, 0, 4);
                    bounded(fork, QStringLiteral("seed"), here, -100000, 100000);
                    if (depth < 2) forks(fork, here, depth + 1);
                    else if (fork.contains(QStringLiteral("forks")))
                        add(QStringLiteral("limit-exceeded"), pointerChild(here, QStringLiteral("forks")),
                            QStringLiteral("forks are nested too deep"));
                });
            };
        each(contour, QStringLiteral("parts"), pointer, 32, [&](const QJsonObject &part, const QString &at) {
            rejectUnknown(part, {QStringLiteral("kind"), QStringLiteral("at"), QStringLiteral("where"),
                                 QStringLiteral("period"), QStringLiteral("every"), QStringLiteral("skip"),
                                 QStringLiteral("alternate"), QStringLiteral("phase"), QStringLiteral("s"),
                                 QStringLiteral("t"), QStringLiteral("on"), QStringLiteral("align"), QStringLiteral("w"),
                                 QStringLiteral("h"), QStringLiteral("top"), QStringLiteral("r"), QStringLiteral("chamfer"),
                                 QStringLiteral("angle"), QStringLiteral("points"), QStringLiteral("from"), QStringLiteral("to"),
                                 QStringLiteral("width"), QStringLiteral("length"), QStringLiteral("tip"),
                                 QStringLiteral("bend"), QStringLiteral("forks"), QStringLiteral("wobble"),
                                 QStringLiteral("seed"), QStringLiteral("fill"), QStringLiteral("material"),
                                 QStringLiteral("glow"), QStringLiteral("stroke"), QStringLiteral("strokeWidth"),
                                 QStringLiteral("gradient"), QStringLiteral("opacity"), QStringLiteral("z"),
                                 QStringLiteral("shade"), QStringLiteral("depth"), QStringLiteral("bevel"),
                                 QStringLiteral("colour"), QStringLiteral("ink"), QStringLiteral("sheen"),
                                 QStringLiteral("hole"), QStringLiteral("lean"), QStringLiteral("cut"), QStringLiteral("halo"),
                                 QStringLiteral("gleam"), QStringLiteral("dim"), QStringLiteral("covers"),
                                 QStringLiteral("opens"), QStringLiteral("launcher"), QStringLiteral("margin"),
                                 QStringLiteral("joins"), QStringLiteral("lift"), QStringLiteral("ofBody"),
                                 QStringLiteral("seat"), QStringLiteral("slim"), QStringLiteral("knots"),
                                 QStringLiteral("hollow"), QStringLiteral("x"), QStringLiteral("y")}, at);
            oneOf(part, QStringLiteral("kind"), at, {QStringLiteral("ellipse"), QStringLiteral("dome"), QStringLiteral("box"),
                  QStringLiteral("trapezoid"), QStringLiteral("capsule"), QStringLiteral("polygon"), QStringLiteral("strut"),
                  QStringLiteral("branch"), QStringLiteral("crystal"), QStringLiteral("star"), QStringLiteral("ring"),
                  QStringLiteral("arc"), QStringLiteral("lens"), QStringLiteral("flame"), QStringLiteral("gem"),
                  QStringLiteral("icon")});
            oneOf(part, QStringLiteral("at"), at, {QStringLiteral("middle"), QStringLiteral("start"), QStringLiteral("end"),
                  QStringLiteral("both"), QStringLiteral("at"), QStringLiteral("icons"), QStringLiteral("between"),
                  QStringLiteral("period")});
            numbers(part, QStringLiteral("where"), at, 0, 16, 0, 1);
            bounded(part, QStringLiteral("period"), at, 0.1, 80);
            bounded(part, QStringLiteral("every"), at, 1, 32);
            bounded(part, QStringLiteral("skip"), at, 0, 32);
            bounded(part, QStringLiteral("phase"), at, -1, 1);
            for (const QString key : {QStringLiteral("s"), QStringLiteral("t"), QStringLiteral("x"), QStringLiteral("y")})
                bounded(part, key, at, -20, 20);
            for (const QString key : {QStringLiteral("w"), QStringLiteral("h")})
                bounded(part, key, at, 0.01, 20);
            bounded(part, QStringLiteral("top"), at, 0, 20);
            bounded(part, QStringLiteral("r"), at, 0, 10);
            bounded(part, QStringLiteral("chamfer"), at, 0, 10);
            bounded(part, QStringLiteral("angle"), at, -360, 360);
            bounded(part, QStringLiteral("width"), at, 0.005, 20);
            bounded(part, QStringLiteral("length"), at, 0.05, 40);
            bounded(part, QStringLiteral("tip"), at, 0, 10);
            bounded(part, QStringLiteral("bend"), at, -360, 360);
            bounded(part, QStringLiteral("wobble"), at, 0, 4);
            bounded(part, QStringLiteral("seed"), at, -100000, 100000);
            bounded(part, QStringLiteral("strokeWidth"), at, 0, 2);
            bounded(part, QStringLiteral("opacity"), at, 0, 1);
            bounded(part, QStringLiteral("depth"), at, 0, 4);
            bounded(part, QStringLiteral("bevel"), at, 0, 1);
            bounded(part, QStringLiteral("hole"), at, 0.05, 0.98);
            bounded(part, QStringLiteral("lean"), at, -1, 1);
            bounded(part, QStringLiteral("halo"), at, 0, 24);
            bounded(part, QStringLiteral("gleam"), at, 0.5, 3);
            bounded(part, QStringLiteral("dim"), at, 0, 1);
            bounded(part, QStringLiteral("margin"), at, 0, 20);
            bounded(part, QStringLiteral("lift"), at, 0, 4);
            bounded(part, QStringLiteral("seat"), at, 0, 4);
            bounded(part, QStringLiteral("slim"), at, 0.2, 3);
            bounded(part, QStringLiteral("knots"), at, 0, 1);
            for (const QString flag : {QStringLiteral("alternate"), QStringLiteral("ink"), QStringLiteral("sheen"),
                                       QStringLiteral("covers"), QStringLiteral("opens"), QStringLiteral("joins"),
                                       QStringLiteral("ofBody"), QStringLiteral("hollow")})
                boolean(part, flag, at);
            // Drawn with a bar's application launcher or without one, or with
            // one whose icon is whole or stands on a plate.
            if (!part.value(QStringLiteral("launcher")).isBool())
                oneOf(part, QStringLiteral("launcher"), at, {QStringLiteral("whole"), QStringLiteral("plate")});
            oneOf(part, QStringLiteral("on"), at, {QStringLiteral("outer"), QStringLiteral("inner")});
            oneOf(part, QStringLiteral("align"), at, {QStringLiteral("base"), QStringLiteral("centre")});
            oneOf(part, QStringLiteral("z"), at, {QStringLiteral("front"), QStringLiteral("back")});
            oneOf(part, QStringLiteral("shade"), at, {QStringLiteral("chrome"), QStringLiteral("cylinder"), QStringLiteral("dome")});
            oneOf(part, QStringLiteral("cut"), at, {QStringLiteral("brilliant"), QStringLiteral("princess"),
                  QStringLiteral("baguette"), QStringLiteral("cabochon")});
            for (const QString key : {QStringLiteral("fill"), QStringLiteral("glow"), QStringLiteral("stroke"),
                                      QStringLiteral("colour")})
                colour(part, key, at, true);
            colours(part, QStringLiteral("gradient"), at, 2);
            material(part, QStringLiteral("material"), at, true);
            // A star's points are a count, a polygon's its outline; an arc
            // runs between two angles, a strut between two points.
            if (part.value(QStringLiteral("points")).isArray()) points(part, QStringLiteral("points"), at, 64, 40);
            else bounded(part, QStringLiteral("points"), at, 3, 32);
            for (const QString key : {QStringLiteral("from"), QStringLiteral("to")})
            {
                if (part.value(key).isArray()) numbers(part, key, at, 2, 2, -40, 40);
                else bounded(part, key, at, -720, 720);
            }
            forks(part, at, 0);
        });
        each(contour, QStringLiteral("lines"), pointer, 24, [&](const QJsonObject &line, const QString &at) {
            rejectUnknown(line, {QStringLiteral("kind"), QStringLiteral("inset"), QStringLiteral("width"),
                                 QStringLiteral("dash"), QStringLiteral("offset"), QStringLiteral("margin"),
                                 QStringLiteral("long"), QStringLiteral("short"), QStringLiteral("turns"),
                                 QStringLiteral("size"), QStringLiteral("period"), QStringLiteral("amp"),
                                 QStringLiteral("phase"), QStringLiteral("side"), QStringLiteral("colour"),
                                 QStringLiteral("colours"), QStringLiteral("accent"), QStringLiteral("at"),
                                 QStringLiteral("avoid"), QStringLiteral("bolts"), QStringLiteral("bulge"),
                                 QStringLiteral("clamp"), QStringLiteral("clampMaterial"), QStringLiteral("clampWidth"),
                                 QStringLiteral("cord"), QStringLiteral("count"), QStringLiteral("detail"),
                                 QStringLiteral("dim"), QStringLiteral("engrave"), QStringLiteral("forks"),
                                 QStringLiteral("gap"), QStringLiteral("gather"), QStringLiteral("gleam"),
                                 QStringLiteral("glow"), QStringLiteral("grains"), QStringLiteral("height"),
                                 QStringLiteral("keep"), QStringLiteral("labels"), QStringLiteral("length"),
                                 QStringLiteral("lengths"), QStringLiteral("light"), QStringLiteral("lit"),
                                 QStringLiteral("louvre"), QStringLiteral("major"), QStringLiteral("material"),
                                 QStringLiteral("metal"), QStringLiteral("opacity"), QStringLiteral("outline"),
                                 QStringLiteral("outlineWidth"), QStringLiteral("pipe"), QStringLiteral("root"),
                                 QStringLiteral("rows"), QStringLiteral("seam"), QStringLiteral("seed"),
                                 QStringLiteral("shades"), QStringLiteral("share"), QStringLiteral("shine"),
                                 QStringLiteral("sizes"), QStringLiteral("span"), QStringLiteral("spread"),
                                 QStringLiteral("square"), QStringLiteral("strands"), QStringLiteral("tip"),
                                 QStringLiteral("cap"), QStringLiteral("plain"), QStringLiteral("under"),
                                 QStringLiteral("points"), QStringLiteral("weave"), QStringLiteral("rough"),
                                 QStringLiteral("halo")}, at);
            oneOf(line, QStringLiteral("kind"), at, {QStringLiteral("loop"), QStringLiteral("middle"),
                  QStringLiteral("edge"), QStringLiteral("brackets"), QStringLiteral("spiral"), QStringLiteral("wave"),
                  QStringLiteral("dots"), QStringLiteral("stars"), QStringLiteral("slats"), QStringLiteral("ends"),
                  QStringLiteral("windows"), QStringLiteral("chips"), QStringLiteral("streaks"), QStringLiteral("plait"),
                  QStringLiteral("tendrils"), QStringLiteral("bristles"), QStringLiteral("runes"),
                  QStringLiteral("lightning"), QStringLiteral("cracks"), QStringLiteral("hexgrid"), QStringLiteral("panels"),
                  QStringLiteral("twigs"), QStringLiteral("footprints"), QStringLiteral("fringe"), QStringLiteral("plan"),
                  QStringLiteral("greebles"), QStringLiteral("ticks"), QStringLiteral("dotgrid"), QStringLiteral("widgets"),
                  QStringLiteral("plates"), QStringLiteral("pipes"), QStringLiteral("grilles"), QStringLiteral("fins"),
                  QStringLiteral("scrolls")});
            oneOf(line, QStringLiteral("side"), at, {QStringLiteral("outer"), QStringLiteral("inner"),
                  QStringLiteral("middle"), QStringLiteral("both")});
            oneOf(line, QStringLiteral("at"), at, {QStringLiteral("start"), QStringLiteral("end")});
            oneOf(line, QStringLiteral("cap"), at, {QStringLiteral("round"), QStringLiteral("butt"), QStringLiteral("square")});
            for (const QString key : {QStringLiteral("inset"), QStringLiteral("offset"), QStringLiteral("amp")})
                bounded(line, key, at, -4, 4);
            bounded(line, QStringLiteral("width"), at, 0.005, 2);
            bounded(line, QStringLiteral("margin"), at, 0, 20);
            bounded(line, QStringLiteral("long"), at, 0, 40);
            bounded(line, QStringLiteral("short"), at, 0, 4);
            bounded(line, QStringLiteral("turns"), at, 0.25, 6);
            bounded(line, QStringLiteral("period"), at, 0.02, 40);
            bounded(line, QStringLiteral("phase"), at, -1, 1);
            for (const QString key : {QStringLiteral("avoid"), QStringLiteral("under"), QStringLiteral("gap"), QStringLiteral("gather"),
                                      QStringLiteral("bulge"), QStringLiteral("root"), QStringLiteral("spread"),
                                      QStringLiteral("tip"), QStringLiteral("height"), QStringLiteral("share"),
                                      QStringLiteral("clampWidth"), QStringLiteral("outlineWidth"), QStringLiteral("length"),
                                      QStringLiteral("major")})
                bounded(line, key, at, 0, 40);
            for (const QString key : {QStringLiteral("count"), QStringLiteral("rows"), QStringLiteral("strands"),
                                      QStringLiteral("labels"), QStringLiteral("bolts"), QStringLiteral("detail"),
                                      QStringLiteral("clamp"), QStringLiteral("keep")})
                if (!line.value(key).isBool()) bounded(line, key, at, 0, 400);
            bounded(line, QStringLiteral("seed"), at, -100000, 100000);
            bounded(line, QStringLiteral("opacity"), at, 0, 1);
            bounded(line, QStringLiteral("metal"), at, 0, 1);
            bounded(line, QStringLiteral("dim"), at, 0, 1);
            bounded(line, QStringLiteral("lit"), at, 0, 1);
            bounded(line, QStringLiteral("halo"), at, 0, 1);
            bounded(line, QStringLiteral("rough"), at, 0, 1);
            bounded(line, QStringLiteral("weave"), at, 0.5, 40);
            bounded(line, QStringLiteral("gleam"), at, 0.5, 3);
            // A line's size is one size, or its parts' least and largest.
            if (line.value(QStringLiteral("size")).isArray()) numbers(line, QStringLiteral("size"), at, 2, 2, 0, 20);
            else bounded(line, QStringLiteral("size"), at, 0, 20);
            numbers(line, QStringLiteral("span"), at, 2, 2, -4, 4);
            numbers(line, QStringLiteral("sizes"), at, 0, 64, 0, 20);
            numbers(line, QStringLiteral("lengths"), at, 0, 64, 0, 40);
            numbers(line, QStringLiteral("dash"), at, 2, 2, 0.001, 10);
            points(line, QStringLiteral("points"), at, 256, 40);
            if (line.value(QStringLiteral("points")).isArray() && line.value(QStringLiteral("points")).toArray().size() < 2)
                add(QStringLiteral("invalid-value"), pointerChild(at, QStringLiteral("points")), QStringLiteral("a line runs through two points or more"));
            for (const QString key : {QStringLiteral("colour"), QStringLiteral("accent"), QStringLiteral("cord"),
                                      QStringLiteral("glow"), QStringLiteral("light"), QStringLiteral("louvre"),
                                      QStringLiteral("outline"), QStringLiteral("seam")})
                if (!line.value(key).isBool()) colour(line, key, at, true);
            colours(line, QStringLiteral("colours"), at, 16);
            colours(line, QStringLiteral("shades"), at, 16);
            material(line, QStringLiteral("material"), at, false);
            material(line, QStringLiteral("clampMaterial"), at, false);
            for (const QString flag : {QStringLiteral("engrave"), QStringLiteral("pipe"), QStringLiteral("grains"),
                                       QStringLiteral("shine"), QStringLiteral("square"), QStringLiteral("plain"),
                                       QStringLiteral("forks")})
                if (line.contains(flag) && !line.value(flag).isBool() && !isFiniteNumber(line.value(flag)))
                    add(QStringLiteral("invalid-type"), pointerChild(at, flag), QStringLiteral("value must be a boolean"));
        });
        if (const auto launcher = objectAt(contour, QStringLiteral("launcher"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("launcher"));
            rejectUnknown(*launcher, {QStringLiteral("at"), QStringLiteral("where"), QStringLiteral("on"),
                                      QStringLiteral("s"), QStringLiteral("t"), QStringLiteral("size")}, at);
            oneOf(*launcher, QStringLiteral("at"), at, {QStringLiteral("middle"), QStringLiteral("start"), QStringLiteral("end"),
                  QStringLiteral("at"), QStringLiteral("icons"), QStringLiteral("between")});
            numbers(*launcher, QStringLiteral("where"), at, 0, 4, 0, 1);
            oneOf(*launcher, QStringLiteral("on"), at, {QStringLiteral("outer"), QStringLiteral("inner")});
            bounded(*launcher, QStringLiteral("s"), at, -20, 20);
            bounded(*launcher, QStringLiteral("t"), at, -20, 20);
            bounded(*launcher, QStringLiteral("size"), at, 0.2, 6);
        }
        if (const auto palette = objectAt(contour, QStringLiteral("colours"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("colours"));
            rejectUnknown(*palette, {QStringLiteral("body"), QStringLiteral("edge"), QStringLiteral("light"),
                                     QStringLiteral("accent")}, at);
            for (const QString key : {QStringLiteral("body"), QStringLiteral("edge"), QStringLiteral("light"),
                                      QStringLiteral("accent")})
                colour(*palette, key, at);
        }
        oneOf(contour, QStringLiteral("pattern"), pointer, {QStringLiteral("none"), QStringLiteral("honeycomb"),
              QStringLiteral("stripes"), QStringLiteral("scales"), QStringLiteral("grid")});
        material(contour, QStringLiteral("material"), pointer, false);
        each(contour, QStringLiteral("animation"), pointer, 8, [&](const QJsonObject &animation, const QString &at) {
            rejectUnknown(animation, {QStringLiteral("kind"), QStringLiteral("period"), QStringLiteral("amount"),
                                      QStringLiteral("speed"), QStringLiteral("mode")}, at);
            oneOf(animation, QStringLiteral("kind"), at, {QStringLiteral("pulse"), QStringLiteral("flicker"),
                  QStringLiteral("twinkle"), QStringLiteral("blink"), QStringLiteral("crackle"), QStringLiteral("cycle"),
                  QStringLiteral("waves"), QStringLiteral("drift"), QStringLiteral("flow"), QStringLiteral("sway"),
                  QStringLiteral("walk"), QStringLiteral("spin")});
            bounded(animation, QStringLiteral("period"), at, 0.03, 60);
            bounded(animation, QStringLiteral("amount"), at, 0, 1);
            bounded(animation, QStringLiteral("speed"), at, 0.01, 10);
            oneOf(animation, QStringLiteral("mode"), at, {QStringLiteral("swing"), QStringLiteral("float")});
        });
        if (const auto folds = objectAt(contour, QStringLiteral("folds"), pointer))
        {
            const QString at = pointerChild(pointer, QStringLiteral("folds"));
            rejectUnknown(*folds, {QStringLiteral("period"), QStringLiteral("height")}, at);
            bounded(*folds, QStringLiteral("period"), at, 0.5, 20);
            bounded(*folds, QStringLiteral("height"), at, 0, 1);
        }
        numbers(contour, QStringLiteral("room"), pointer, 2, 2, 0, 20);
        definition->contour = contour.toVariantMap();
    }

    void parseScene3D(const QJsonObject &manifest, ParsedThemePackage *parsed)
    {
        if (!manifest.contains(QStringLiteral("scene3D")))
            return; // Earlier v2 packages can declare optional assets without a scene.
        const QString pointer = QStringLiteral("/scene3D");
        if (!manifest.value(QStringLiteral("scene3D")).isObject())
        {
            add(QStringLiteral("invalid-type"), pointer, QStringLiteral("scene3D must be an object"));
            return;
        }
        const QJsonObject object = manifest.value(QStringLiteral("scene3D")).toObject();
        rejectUnknown(object, {QStringLiteral("mesh"), QStringLiteral("iconMesh"),
                               QStringLiteral("material"), QStringLiteral("texture"),
                               QStringLiteral("fieldOfView"), QStringLiteral("cameraPitch"),
                               QStringLiteral("cameraYaw"), QStringLiteral("keyLightBrightness"),
                               QStringLiteral("fillLightBrightness"), QStringLiteral("defaultQuality"),
                               QStringLiteral("parts")}, pointer);
        ThemeScene3DDefinition scene;
        scene.mesh = identifier(object, QStringLiteral("mesh"), pointer, true);
        scene.iconMesh = identifier(object, QStringLiteral("iconMesh"), pointer, true);
        scene.material = identifier(object, QStringLiteral("material"), pointer, true);
        scene.texture = identifier(object, QStringLiteral("texture"), pointer, false);
        const auto bounded = [this, &object, &pointer](const QString &key, qreal fallback,
                                                       qreal minimum, qreal maximum)
        {
            const qreal value = numberValue(object, key, pointer, false, fallback);
            if (value < minimum || value > maximum)
                add(QStringLiteral("invalid-bounds"), pointerChild(pointer, key),
                    QStringLiteral("scene parameter is outside its supported range"));
            return value;
        };
        scene.fieldOfView = bounded(QStringLiteral("fieldOfView"), 40, 20, 70);
        scene.cameraPitch = bounded(QStringLiteral("cameraPitch"), 25, -60, 60);
        scene.cameraYaw = bounded(QStringLiteral("cameraYaw"), 0, -180, 180);
        scene.keyLightBrightness = bounded(QStringLiteral("keyLightBrightness"), 1, 0, 4);
        scene.fillLightBrightness = bounded(QStringLiteral("fillLightBrightness"), 0.4, 0, 2);
        scene.defaultQuality = stringValue(object, QStringLiteral("defaultQuality"), pointer,
                                           false, QStringLiteral("medium"));
        if (!QStringList{QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high")}
                 .contains(scene.defaultQuality))
            add(QStringLiteral("invalid-enum"), pointerChild(pointer, QStringLiteral("defaultQuality")),
                QStringLiteral("quality must be low, medium or high"));
        if (!parsed->definition.capabilities.rendererTiers.contains(QStringLiteral("true3d")))
            add(QStringLiteral("invalid-scene3d"), pointer,
                QStringLiteral("scene requires the true3d renderer declaration"));
        if (!scene.texture.isEmpty())
        {
            const auto *asset = parsed->definition.assetById(scene.texture);
            if (!asset || !QStringList{QStringLiteral("raster"), QStringLiteral("vector")}.contains(asset->kind)
                || parsed->assetPaths.value(scene.texture).isEmpty())
                add(QStringLiteral("invalid-scene3d-resource"), pointerChild(pointer, QStringLiteral("texture")),
                    QStringLiteral("texture must reference a validated image asset"));
        }
        parsed->scene3DResources = {
            {QStringLiteral("mesh"), parseSceneMesh(scene.mesh, pointer + QStringLiteral("/mesh"), *parsed)},
            {QStringLiteral("iconMesh"), parseSceneMesh(scene.iconMesh, pointer + QStringLiteral("/iconMesh"), *parsed)},
            {QStringLiteral("material"), parseSceneMaterial(scene.material, pointer + QStringLiteral("/material"), *parsed)},
        };
        // Parse each referenced resource once. Parts may share a mesh/material,
        // but every rendered instance still counts against the scene budget.
        QHash<QString, QVariantMap> meshes{
            {scene.mesh, parsed->scene3DResources.value(QStringLiteral("mesh")).toMap()},
            {scene.iconMesh, parsed->scene3DResources.value(QStringLiteral("iconMesh")).toMap()}};
        QHash<QString, QVariantMap> materials{
            {scene.material, parsed->scene3DResources.value(QStringLiteral("material")).toMap()}};
        QVariantList resources;
        const QJsonValue partsValue = object.value(QStringLiteral("parts"));
        if (!partsValue.isUndefined() && !partsValue.isArray())
            add(QStringLiteral("invalid-type"), pointer + QStringLiteral("/parts"),
                QStringLiteral("parts must be an array"));
        const QJsonArray parts = partsValue.toArray();
        if (parts.size() > ThemePackage::MaximumSceneParts)
        {
            add(QStringLiteral("scene3d-resource-limit"), pointer + QStringLiteral("/parts"),
                QStringLiteral("too many scene parts"));
            return;
        }
        QSet<QString> ids;
        qsizetype expandedIndices = meshes.value(scene.mesh).value(QStringLiteral("indexes")).toList().size()
            + meshes.value(scene.iconMesh).value(QStringLiteral("indexes")).toList().size();
        for (qsizetype index = 0; index < parts.size(); ++index)
        {
            const QString partPointer = pointer + QStringLiteral("/parts/") + QString::number(index);
            if (!parts[index].isObject())
            {
                add(QStringLiteral("invalid-type"), partPointer, QStringLiteral("part must be an object"));
                continue;
            }
            const QJsonObject partObject = parts[index].toObject();
            rejectUnknown(partObject, {QStringLiteral("id"), QStringLiteral("mesh"),
                QStringLiteral("material"), QStringLiteral("kind"), QStringLiteral("scope"),
                QStringLiteral("mechanism"), QStringLiteral("pivot"), QStringLiteral("closedPosition"),
                QStringLiteral("openPosition"), QStringLiteral("closedRotation"),
                QStringLiteral("openRotation"), QStringLiteral("scale")}, partPointer);
            ThemeScenePart3DDefinition part;
            part.id = identifier(partObject, QStringLiteral("id"), partPointer, true);
            if (ids.contains(part.id))
                add(QStringLiteral("duplicate-id"), partPointer, QStringLiteral("part ID must be unique"));
            ids.insert(part.id);
            part.mesh = identifier(partObject, QStringLiteral("mesh"), partPointer, true);
            part.material = identifier(partObject, QStringLiteral("material"), partPointer, true);
            part.kind = stringValue(partObject, QStringLiteral("kind"), partPointer, true);
            part.scope = stringValue(partObject, QStringLiteral("scope"), partPointer, false, QStringLiteral("panel"));
            part.mechanism = stringValue(partObject, QStringLiteral("mechanism"), partPointer, true);
            if (!QStringList{QStringLiteral("lid"), QStringLiteral("shutter"),
                    QStringLiteral("ring-segment"), QStringLiteral("pedestal")}.contains(part.kind)
                || !QStringList{QStringLiteral("panel"), QStringLiteral("entry")}.contains(part.scope)
                || part.mechanism == QStringLiteral("open")
                || !parsed->definition.capabilities.presentationMechanisms.contains(part.mechanism))
                add(QStringLiteral("invalid-scene3d-part"), partPointer,
                    QStringLiteral("part kind, scope and declared presentation mechanism must be supported"));
            const auto vector = [this, &partObject, &partPointer](const QString &key,
                std::array<qreal, 3> fallback, qreal minimum, qreal maximum)
            {
                if (!partObject.contains(key)) return fallback;
                const QJsonValue value = partObject.value(key);
                const QJsonArray array = value.toArray();
                bool valid = value.isArray() && array.size() == 3;
                for (int axis = 0; valid && axis < 3; ++axis)
                {
                    valid = isFiniteNumber(array[axis]) && array[axis].toDouble() >= minimum
                        && array[axis].toDouble() <= maximum;
                    if (valid) fallback[axis] = array[axis].toDouble();
                }
                if (!valid)
                    add(QStringLiteral("invalid-bounds"), pointerChild(partPointer, key),
                        QStringLiteral("part transform must contain three bounded finite numbers"));
                return fallback;
            };
            part.pivot = vector(QStringLiteral("pivot"), part.pivot, -4, 4);
            part.closedPosition = vector(QStringLiteral("closedPosition"), part.closedPosition, -4, 4);
            part.openPosition = vector(QStringLiteral("openPosition"), part.openPosition, -4, 4);
            part.closedRotation = vector(QStringLiteral("closedRotation"), part.closedRotation, -360, 360);
            part.openRotation = vector(QStringLiteral("openRotation"), part.openRotation, -360, 360);
            part.scale = vector(QStringLiteral("scale"), part.scale, 0.001, 2);
            if (part.closedPosition == part.openPosition && part.closedRotation == part.openRotation)
                add(QStringLiteral("invalid-scene3d-part"), partPointer,
                    QStringLiteral("moving part must declare different open and closed transforms"));
            if (!meshes.contains(part.mesh))
                meshes.insert(part.mesh, parseSceneMesh(part.mesh, partPointer + QStringLiteral("/mesh"), *parsed));
            if (!materials.contains(part.material))
                materials.insert(part.material, parseSceneMaterial(part.material, partPointer + QStringLiteral("/material"), *parsed));
            expandedIndices += meshes.value(part.mesh).value(QStringLiteral("indexes")).toList().size();
            resources.append(QVariantMap{{QStringLiteral("mesh"), meshes.value(part.mesh)},
                                         {QStringLiteral("material"), materials.value(part.material)}});
            scene.parts.append(part);
        }
        if (expandedIndices > ThemePackage::MaximumSceneExpandedIndices)
            add(QStringLiteral("scene3d-resource-limit"), pointer + QStringLiteral("/parts"),
                QStringLiteral("expanded part geometry exceeds the scene index budget"));
        parsed->scene3DResources.insert(QStringLiteral("parts"), resources);
        parsed->scene3DResources.insert(QStringLiteral("indexBudget"), ThemePackage::MaximumSceneExpandedIndices);
        parsed->definition.scene3D = scene;
    }

    void parseStates(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("states")))
        {
            ThemeStateDefinition state;
            state.id = QStringLiteral("normal");
            definition->states.append(state);
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("states"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/states"),
                QStringLiteral("states must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumStates)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/states"),
                QStringLiteral("too many states"));
        }
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/states/") + QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("state entry must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("inherits"),
                                   QStringLiteral("layers")}, pointer);
            ThemeStateDefinition state;
            state.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!state.id.isEmpty() && ids.contains(state.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("state identifier is duplicated"));
            }
            state.inherits = stringValue(
                object, QStringLiteral("inherits"), pointer, false);
            if (!state.inherits.isEmpty() && !ids.contains(state.inherits))
            {
                add(QStringLiteral("invalid-reference"),
                    pointerChild(pointer, QStringLiteral("inherits")),
                    QStringLiteral("state may inherit only from an earlier state"));
            }
            state.layers = stringArray(object, QStringLiteral("layers"), pointer,
                                       true, true);
            ids.insert(state.id);
            definition->states.append(state);
        }
    }

    std::optional<ThemeRect> parseRect(const QJsonValue &value,
                                       const QString &pointer)
    {
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), pointer,
                QStringLiteral("rectangle must be an object"));
            return std::nullopt;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {QStringLiteral("x"), QStringLiteral("y"),
                               QStringLiteral("width"), QStringLiteral("height")},
                      pointer);
        ThemeRect rect;
        rect.x = numberValue(object, QStringLiteral("x"), pointer, true, 0.0);
        rect.y = numberValue(object, QStringLiteral("y"), pointer, true, 0.0);
        rect.width = numberValue(object, QStringLiteral("width"), pointer, true, 0.0);
        rect.height = numberValue(object, QStringLiteral("height"), pointer, true, 0.0);
        if (rect.x < 0.0 || rect.y < 0.0 || rect.width < 0.0 || rect.height < 0.0)
        {
            add(QStringLiteral("invalid-bounds"), pointer,
                QStringLiteral("rectangle values must be non-negative"));
        }
        return rect;
    }

    bool rectFitsAsset(const ThemeRect &rect, const ThemeAssetDefinition *asset) const
    {
        return !asset || !asset->naturalSize.has_value() ||
            (rect.x + rect.width <= asset->naturalSize->width &&
             rect.y + rect.height <= asset->naturalSize->height);
    }

    void parseLayers(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("layers")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("layers"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/layers"),
                QStringLiteral("layers must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumLayers)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/layers"),
                QStringLiteral("too many layers"));
        }
        const QSet<QString> roles{
            QStringLiteral("surface"), QStringLiteral("split-start"),
            QStringLiteral("split-center"), QStringLiteral("split-end"),
            QStringLiteral("rear"), QStringLiteral("foreground"),
            QStringLiteral("glow"), QStringLiteral("overlay"),
            QStringLiteral("shadow"), QStringLiteral("reflection"),
            QStringLiteral("mask"), QStringLiteral("mesh"),
            QStringLiteral("material")};
        const QSet<QString> blendModes{
            QStringLiteral("source-over"), QStringLiteral("multiply"),
            QStringLiteral("screen"), QStringLiteral("add")};
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/layers/") + QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("layer entry must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("asset"),
                                   QStringLiteral("role"), QStringLiteral("sourceRect"),
                                   QStringLiteral("opacity"), QStringLiteral("blendMode")},
                          pointer);
            ThemeLayerDefinition layer;
            layer.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!layer.id.isEmpty() && ids.contains(layer.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("layer identifier is duplicated"));
            }
            ids.insert(layer.id);
            layer.asset = stringValue(object, QStringLiteral("asset"), pointer, true);
            layer.role = stringValue(object, QStringLiteral("role"), pointer, true);
            if (!roles.contains(layer.role))
            {
                add(QStringLiteral("invalid-enum"), pointerChild(pointer, QStringLiteral("role")),
                    QStringLiteral("unsupported layer role"));
            }
            if (object.contains(QStringLiteral("sourceRect")))
            {
                layer.sourceRect = parseRect(
                    object.value(QStringLiteral("sourceRect")),
                    pointerChild(pointer, QStringLiteral("sourceRect")));
            }
            layer.opacity = numberValue(object, QStringLiteral("opacity"), pointer,
                                        false, 1.0);
            if (layer.opacity < 0.0 || layer.opacity > 1.0)
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("opacity")),
                    QStringLiteral("opacity must be between zero and one"));
            }
            layer.blendMode = stringValue(
                object, QStringLiteral("blendMode"), pointer, false,
                QStringLiteral("source-over"));
            if (!blendModes.contains(layer.blendMode))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("blendMode")),
                    QStringLiteral("unsupported blend mode"));
            }
            const ThemeAssetDefinition *asset = definition->assetById(layer.asset);
            if (!asset)
            {
                add(QStringLiteral("invalid-reference"),
                    pointerChild(pointer, QStringLiteral("asset")),
                    QStringLiteral("layer references an unknown asset"));
            }
            else
            {
                const bool compatible =
                    (layer.role == QStringLiteral("mesh") && asset->kind == QStringLiteral("mesh")) ||
                    (layer.role == QStringLiteral("material") && asset->kind == QStringLiteral("material")) ||
                    (layer.role == QStringLiteral("mask") && asset->kind == QStringLiteral("mask")) ||
                    (!QSet<QString>{QStringLiteral("mesh"), QStringLiteral("material"),
                                    QStringLiteral("mask")}.contains(layer.role) &&
                     QSet<QString>{QStringLiteral("raster"), QStringLiteral("vector"),
                                   QStringLiteral("mask")}.contains(asset->kind));
                if (!compatible)
                {
                    add(QStringLiteral("renderer-asset-mismatch"),
                        pointerChild(pointer, QStringLiteral("role")),
                        QStringLiteral("layer role is incompatible with its asset kind"));
                }
                if (layer.sourceRect.has_value() &&
                    !rectFitsAsset(*layer.sourceRect, asset))
                {
                    add(QStringLiteral("invalid-bounds"),
                        pointerChild(pointer, QStringLiteral("sourceRect")),
                        QStringLiteral("layer source rectangle exceeds the asset bounds"));
                }
            }
            definition->layers.append(layer);
        }
    }

    void parseSlices(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("slices")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("slices"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/slices"),
                QStringLiteral("slices must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumSlices)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/slices"),
                QStringLiteral("too many slices"));
        }
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/slices/") + QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("slice entry must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("asset"),
                                   QStringLiteral("state"), QStringLiteral("orientation"),
                                   QStringLiteral("sourceRect"), QStringLiteral("fixedStart"),
                                   QStringLiteral("fixedEnd"), QStringLiteral("centerMode")},
                          pointer);
            ThemeSliceDefinition slice;
            slice.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!slice.id.isEmpty() && ids.contains(slice.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("slice identifier is duplicated"));
            }
            ids.insert(slice.id);
            slice.asset = stringValue(object, QStringLiteral("asset"), pointer, true);
            slice.state = stringValue(object, QStringLiteral("state"), pointer, true);
            slice.orientation = stringValue(
                object, QStringLiteral("orientation"), pointer, true);
            if (!QSet<QString>{QStringLiteral("horizontal"), QStringLiteral("vertical")}
                     .contains(slice.orientation))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("orientation")),
                    QStringLiteral("slice orientation must be horizontal or vertical"));
            }
            const auto rect = parseRect(object.value(QStringLiteral("sourceRect")),
                                        pointerChild(pointer, QStringLiteral("sourceRect")));
            if (rect.has_value())
            {
                slice.sourceRect = *rect;
            }
            slice.fixedStart = numberValue(object, QStringLiteral("fixedStart"),
                                           pointer, false, 0.0);
            slice.fixedEnd = numberValue(object, QStringLiteral("fixedEnd"),
                                         pointer, false, 0.0);
            slice.centerMode = stringValue(
                object, QStringLiteral("centerMode"), pointer, false,
                QStringLiteral("stretch"));
            if (slice.fixedStart < 0.0 || slice.fixedEnd < 0.0)
            {
                add(QStringLiteral("invalid-bounds"), pointer,
                    QStringLiteral("slice fixed extents must be non-negative"));
            }
            if (!QSet<QString>{QStringLiteral("stretch"), QStringLiteral("tile")}
                     .contains(slice.centerMode))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("centerMode")),
                    QStringLiteral("unsupported slice center mode"));
            }
            const qreal extent = slice.orientation == QStringLiteral("vertical")
                ? slice.sourceRect.height : slice.sourceRect.width;
            if (slice.fixedStart + slice.fixedEnd > extent)
            {
                add(QStringLiteral("invalid-bounds"), pointer,
                    QStringLiteral("slice fixed extents exceed its source rectangle"));
            }
            const ThemeAssetDefinition *asset = definition->assetById(slice.asset);
            if (!asset)
            {
                add(QStringLiteral("invalid-reference"),
                    pointerChild(pointer, QStringLiteral("asset")),
                    QStringLiteral("slice references an unknown asset"));
            }
            else if (!rectFitsAsset(slice.sourceRect, asset))
            {
                add(QStringLiteral("invalid-bounds"),
                    pointerChild(pointer, QStringLiteral("sourceRect")),
                    QStringLiteral("slice source rectangle exceeds the asset bounds"));
            }
            definition->slices.append(slice);
        }
    }

    void parseContentRegions(const QJsonObject &manifest,
                             ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("contentRegions")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("contentRegions"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/contentRegions"),
                QStringLiteral("contentRegions must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumContentRegions)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/contentRegions"),
                QStringLiteral("too many content regions"));
        }
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/contentRegions/") +
                QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("content region must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("state"),
                                   QStringLiteral("orientation"), QStringLiteral("shape"),
                                   QStringLiteral("rect"), QStringLiteral("maskAsset"),
                                   QStringLiteral("baseline")}, pointer);
            ThemeContentRegionDefinition region;
            region.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!region.id.isEmpty() && ids.contains(region.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("content region identifier is duplicated"));
            }
            ids.insert(region.id);
            region.state = stringValue(object, QStringLiteral("state"), pointer, true);
            region.orientation = stringValue(
                object, QStringLiteral("orientation"), pointer, true);
            if (!QSet<QString>{QStringLiteral("horizontal"), QStringLiteral("vertical"),
                               QStringLiteral("free")}.contains(region.orientation))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("orientation")),
                    QStringLiteral("unsupported content orientation"));
            }
            region.shape = stringValue(object, QStringLiteral("shape"), pointer,
                                       false, QStringLiteral("rect"));
            if (!QSet<QString>{QStringLiteral("rect"), QStringLiteral("path")}
                     .contains(region.shape))
            {
                add(QStringLiteral("invalid-enum"), pointerChild(pointer, QStringLiteral("shape")),
                    QStringLiteral("unsupported content shape"));
            }
            if (object.contains(QStringLiteral("rect")))
            {
                region.rect = parseRect(object.value(QStringLiteral("rect")),
                                        pointerChild(pointer, QStringLiteral("rect")));
            }
            region.maskAsset = stringValue(
                object, QStringLiteral("maskAsset"), pointer, false);
            if (region.shape == QStringLiteral("rect") && !region.rect.has_value())
            {
                add(QStringLiteral("missing-field"), pointerChild(pointer, QStringLiteral("rect")),
                    QStringLiteral("rect content region requires rectangle geometry"));
            }
            if (region.shape == QStringLiteral("path") && region.maskAsset.isEmpty())
            {
                add(QStringLiteral("missing-field"),
                    pointerChild(pointer, QStringLiteral("maskAsset")),
                    QStringLiteral("path content region requires a mask asset"));
            }
            if (object.contains(QStringLiteral("baseline")))
            {
                region.baseline = numberValue(object, QStringLiteral("baseline"),
                                              pointer, true, 0.0);
                if (*region.baseline < 0.0 ||
                    (region.rect.has_value() && *region.baseline > region.rect->height))
                {
                    add(QStringLiteral("invalid-bounds"),
                        pointerChild(pointer, QStringLiteral("baseline")),
                        QStringLiteral("baseline must fit inside the region"));
                }
            }
            definition->contentRegions.append(region);
        }
    }

    std::optional<ThemePoint> parsePoint(const QJsonValue &value,
                                         const QString &pointer)
    {
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), pointer,
                QStringLiteral("point must be an object"));
            return std::nullopt;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {QStringLiteral("x"), QStringLiteral("y")}, pointer);
        ThemePoint point;
        point.x = numberValue(object, QStringLiteral("x"), pointer, true, 0.0);
        point.y = numberValue(object, QStringLiteral("y"), pointer, true, 0.0);
        if (point.x < 0.0 || point.y < 0.0)
        {
            add(QStringLiteral("invalid-bounds"), pointer,
                QStringLiteral("point values must be non-negative"));
        }
        return point;
    }

    void parseTrackDepth(const QJsonObject &object,
                         const QString &pointer,
                         ThemeTrackDefinition *track)
    {
        if (!object.contains(QStringLiteral("depth")))
        {
            add(QStringLiteral("missing-field"),
                pointerChild(pointer, QStringLiteral("depth")),
                QStringLiteral("track requires a depth object"));
            return;
        }
        const QString depthPointer = pointerChild(pointer, QStringLiteral("depth"));
        const QJsonValue value = object.value(QStringLiteral("depth"));
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), depthPointer,
                QStringLiteral("depth must be an object"));
            return;
        }
        const QJsonObject depth = value.toObject();
        rejectUnknown(depth, {QStringLiteral("farScale"), QStringLiteral("nearScale"),
                              QStringLiteral("occlusionDepth")},
                      depthPointer);
        track->depth.farScale = numberValue(
            depth, QStringLiteral("farScale"), depthPointer, true, 1.0);
        track->depth.nearScale = numberValue(
            depth, QStringLiteral("nearScale"), depthPointer, true, 1.0);
        track->depth.occlusionDepth = numberValue(
            depth, QStringLiteral("occlusionDepth"), depthPointer, true, 0.5);
        if (track->depth.farScale <= 0.0 || track->depth.nearScale <= 0.0 ||
            track->depth.farScale > MaximumTrackScale ||
            track->depth.nearScale > MaximumTrackScale ||
            track->depth.farScale > track->depth.nearScale)
        {
            add(QStringLiteral("invalid-value"), depthPointer,
                QStringLiteral("depth scales must be positive, bounded, and near "
                               "must not be smaller than far"));
        }
        if (track->depth.occlusionDepth < 0.0 || track->depth.occlusionDepth > 1.0)
        {
            add(QStringLiteral("invalid-value"),
                pointerChild(depthPointer, QStringLiteral("occlusionDepth")),
                QStringLiteral("occlusion depth must be between zero and one"));
        }
    }

    void parseTrackTilt(const QJsonObject &object,
                        const QString &pointer,
                        ThemeTrackDefinition *track)
    {
        if (!object.contains(QStringLiteral("tilt")))
        {
            return;
        }
        const QString tiltPointer = pointerChild(pointer, QStringLiteral("tilt"));
        const QJsonValue value = object.value(QStringLiteral("tilt"));
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), tiltPointer,
                QStringLiteral("tilt must be an object"));
            return;
        }
        const QJsonObject tiltObject = value.toObject();
        rejectUnknown(tiltObject, {QStringLiteral("minimumDegrees"),
                                   QStringLiteral("maximumDegrees"),
                                   QStringLiteral("defaultDegrees")},
                      tiltPointer);
        ThemeTrackTiltDefinition tilt;
        tilt.minimumDegrees = numberValue(
            tiltObject, QStringLiteral("minimumDegrees"), tiltPointer, true, 0.0);
        tilt.maximumDegrees = numberValue(
            tiltObject, QStringLiteral("maximumDegrees"), tiltPointer, true, 0.0);
        tilt.defaultDegrees = numberValue(
            tiltObject, QStringLiteral("defaultDegrees"), tiltPointer, false, 0.0);
        if (tilt.minimumDegrees < -MaximumTrackTiltDegrees ||
            tilt.maximumDegrees > MaximumTrackTiltDegrees ||
            tilt.minimumDegrees > tilt.maximumDegrees ||
            tilt.defaultDegrees < tilt.minimumDegrees ||
            tilt.defaultDegrees > tilt.maximumDegrees)
        {
            add(QStringLiteral("invalid-value"), tiltPointer,
                QStringLiteral("tilt must be a bounded range containing its default"));
        }
        track->tilt = tilt;
    }

    // Anchor paths for the baked 2.5D renderer. A track is metadata: it says
    // where real icons sit on the perspective artwork and how they shrink with
    // depth. Nothing here draws, and no track makes a renderer available.
    void parseTracks(const QJsonObject &manifest, ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("tracks")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("tracks"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/tracks"),
                QStringLiteral("tracks must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumTracks)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/tracks"),
                QStringLiteral("too many tracks"));
        }
        const QSet<QString> shapes{QStringLiteral("ellipse"),
                                   QStringLiteral("polygon"),
                                   QStringLiteral("arc")};
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/tracks/") +
                QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("track must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("state"),
                                   QStringLiteral("shape"), QStringLiteral("center"),
                                   QStringLiteral("radiusX"), QStringLiteral("radiusY"),
                                   QStringLiteral("startDegrees"),
                                   QStringLiteral("sweepDegrees"),
                                   QStringLiteral("sides"), QStringLiteral("depth"),
                                   QStringLiteral("tilt")},
                          pointer);
            ThemeTrackDefinition track;
            track.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!track.id.isEmpty() && ids.contains(track.id))
            {
                add(QStringLiteral("duplicate-id"),
                    pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("track identifier is duplicated"));
            }
            ids.insert(track.id);
            track.state = stringValue(object, QStringLiteral("state"), pointer, false);
            track.shape = stringValue(object, QStringLiteral("shape"), pointer, true);
            if (!shapes.contains(track.shape))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("shape")),
                    QStringLiteral("unsupported track shape"));
            }
            if (object.contains(QStringLiteral("center")))
            {
                const std::optional<ThemePoint> center = parsePoint(
                    object.value(QStringLiteral("center")),
                    pointerChild(pointer, QStringLiteral("center")));
                track.center = center.value_or(ThemePoint{});
            }
            else
            {
                add(QStringLiteral("missing-field"),
                    pointerChild(pointer, QStringLiteral("center")),
                    QStringLiteral("track requires a center point"));
            }
            track.radiusX = numberValue(
                object, QStringLiteral("radiusX"), pointer, true, 0.0);
            track.radiusY = numberValue(
                object, QStringLiteral("radiusY"), pointer, true, 0.0);
            if (track.radiusX <= 0.0 || track.radiusY <= 0.0)
            {
                add(QStringLiteral("invalid-bounds"), pointer,
                    QStringLiteral("track radii must be positive"));
            }
            track.startDegrees = numberValue(
                object, QStringLiteral("startDegrees"), pointer, false, 0.0);
            if (track.startDegrees < -360.0 || track.startDegrees > 360.0)
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("startDegrees")),
                    QStringLiteral("start must be within one turn"));
            }
            const bool closedShape = track.shape == QStringLiteral("ellipse") ||
                track.shape == QStringLiteral("polygon");
            track.sweepDegrees = numberValue(
                object, QStringLiteral("sweepDegrees"), pointer,
                !closedShape, 360.0);
            if (closedShape && object.contains(QStringLiteral("sweepDegrees")) &&
                !qFuzzyCompare(track.sweepDegrees, 360.0))
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("sweepDegrees")),
                    QStringLiteral("a closed track sweeps a full turn"));
            }
            if (qFuzzyIsNull(track.sweepDegrees) ||
                std::abs(track.sweepDegrees) > 360.0)
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("sweepDegrees")),
                    QStringLiteral("sweep must be non-zero and within one turn"));
            }
            track.sides = integerValue(
                object, QStringLiteral("sides"), pointer, false, 8, MinimumTrackSides);
            if (track.sides < MinimumTrackSides || track.sides > MaximumTrackSides)
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("sides")),
                    QStringLiteral("sides must be between three and twelve"));
            }
            parseTrackDepth(object, pointer, &track);
            parseTrackTilt(object, pointer, &track);
            definition->tracks.append(track);
        }
    }

    void parseEffectMargins(const QJsonObject &manifest,
                            ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("effectMargins")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("effectMargins"));
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/effectMargins"),
                QStringLiteral("effectMargins must be an object"));
            return;
        }
        const QJsonObject object = value.toObject();
        rejectUnknown(object, {QStringLiteral("left"), QStringLiteral("top"),
                               QStringLiteral("right"), QStringLiteral("bottom")},
                      QStringLiteral("/effectMargins"));
        auto &margins = definition->effectMargins;
        margins.left = numberValue(object, QStringLiteral("left"),
                                   QStringLiteral("/effectMargins"), false, 0.0);
        margins.top = numberValue(object, QStringLiteral("top"),
                                  QStringLiteral("/effectMargins"), false, 0.0);
        margins.right = numberValue(object, QStringLiteral("right"),
                                    QStringLiteral("/effectMargins"), false, 0.0);
        margins.bottom = numberValue(object, QStringLiteral("bottom"),
                                     QStringLiteral("/effectMargins"), false, 0.0);
        if (margins.left < 0.0 || margins.top < 0.0 || margins.right < 0.0 ||
            margins.bottom < 0.0)
        {
            add(QStringLiteral("invalid-bounds"), QStringLiteral("/effectMargins"),
                QStringLiteral("effect margins must be non-negative"));
        }
    }

    void parseInputMasks(const QJsonObject &manifest,
                         ThemeDefinition *definition)
    {
        if (!manifest.contains(QStringLiteral("inputMasks")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("inputMasks"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/inputMasks"),
                QStringLiteral("inputMasks must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        if (array.size() > ThemePackage::MaximumInputMasks)
        {
            add(QStringLiteral("limit-exceeded"), QStringLiteral("/inputMasks"),
                QStringLiteral("too many input masks"));
        }
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/inputMasks/") + QString::number(index);
            if (!array.at(index).isObject())
            {
                add(QStringLiteral("invalid-type"), pointer,
                    QStringLiteral("input mask must be an object"));
                continue;
            }
            const QJsonObject object = array.at(index).toObject();
            rejectUnknown(object, {QStringLiteral("id"), QStringLiteral("asset"),
                                   QStringLiteral("state"), QStringLiteral("orientation"),
                                   QStringLiteral("threshold")}, pointer);
            ThemeInputMaskDefinition mask;
            mask.id = identifier(object, QStringLiteral("id"), pointer, true);
            if (!mask.id.isEmpty() && ids.contains(mask.id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("input mask identifier is duplicated"));
            }
            ids.insert(mask.id);
            mask.asset = stringValue(object, QStringLiteral("asset"), pointer, true);
            mask.state = stringValue(object, QStringLiteral("state"), pointer, true);
            mask.orientation = stringValue(
                object, QStringLiteral("orientation"), pointer, true);
            if (!QSet<QString>{QStringLiteral("horizontal"), QStringLiteral("vertical"),
                               QStringLiteral("free")}.contains(mask.orientation))
            {
                add(QStringLiteral("invalid-enum"),
                    pointerChild(pointer, QStringLiteral("orientation")),
                    QStringLiteral("unsupported input-mask orientation"));
            }
            mask.threshold = numberValue(object, QStringLiteral("threshold"),
                                         pointer, false, 0.5);
            if (mask.threshold < 0.0 || mask.threshold > 1.0)
            {
                add(QStringLiteral("invalid-value"),
                    pointerChild(pointer, QStringLiteral("threshold")),
                    QStringLiteral("mask threshold must be between zero and one"));
            }
            definition->inputMasks.append(mask);
        }
    }

    std::optional<ThemeResourceReference> parseResourceReference(
        const QJsonValue &value,
        const QString &pointer,
        bool allowStates,
        const ThemeDefinition &definition)
    {
        if (!value.isObject())
        {
            add(QStringLiteral("invalid-type"), pointer,
                QStringLiteral("resource reference must be an object"));
            return std::nullopt;
        }
        const QJsonObject object = value.toObject();
        QSet<QString> allowed{QStringLiteral("id"), QStringLiteral("manifest")};
        if (allowStates)
        {
            allowed.insert(QStringLiteral("states"));
        }
        rejectUnknown(object, allowed, pointer);
        ThemeResourceReference reference;
        reference.id = identifier(object, QStringLiteral("id"), pointer, true);
        reference.manifest = stringValue(
            object, QStringLiteral("manifest"), pointer, false);
        if (!reference.manifest.isEmpty())
        {
            const QString manifestPointer = pointerChild(pointer, QStringLiteral("manifest"));
            if (lexicallySafePath(reference.manifest, manifestPointer) &&
                std::none_of(definition.assets.cbegin(), definition.assets.cend(),
                             [&reference](const ThemeAssetDefinition &asset)
                             {
                                 return asset.path == reference.manifest;
                             }))
            {
                add(QStringLiteral("invalid-reference"), manifestPointer,
                    QStringLiteral("resource manifest is not a declared asset"));
            }
        }
        if (allowStates)
        {
            reference.states = stringArray(object, QStringLiteral("states"), pointer,
                                           false, true);
        }
        return reference;
    }

    void parseResourceReferences(const QJsonObject &manifest,
                                 ThemeDefinition *definition)
    {
        if (manifest.contains(QStringLiteral("iconStyleRef")))
        {
            definition->iconStyleRef = parseResourceReference(
                manifest.value(QStringLiteral("iconStyleRef")),
                QStringLiteral("/iconStyleRef"), false, *definition);
        }
        if (!manifest.contains(QStringLiteral("animationProfileRefs")))
        {
            return;
        }
        const QJsonValue value = manifest.value(QStringLiteral("animationProfileRefs"));
        if (!value.isArray())
        {
            add(QStringLiteral("invalid-type"), QStringLiteral("/animationProfileRefs"),
                QStringLiteral("animationProfileRefs must be an array"));
            return;
        }
        const QJsonArray array = value.toArray();
        QSet<QString> ids;
        for (qsizetype index = 0; index < array.size(); ++index)
        {
            const QString pointer = QStringLiteral("/animationProfileRefs/") +
                QString::number(index);
            const auto reference = parseResourceReference(array.at(index), pointer,
                                                           true, *definition);
            if (!reference.has_value())
            {
                continue;
            }
            if (!reference->id.isEmpty() && ids.contains(reference->id))
            {
                add(QStringLiteral("duplicate-id"), pointerChild(pointer, QStringLiteral("id")),
                    QStringLiteral("animation profile reference is duplicated"));
            }
            ids.insert(reference->id);
            definition->animationProfileRefs.append(*reference);
        }
    }

    void validateReferences(const ThemeDefinition *definition)
    {
        QSet<QString> stateIds;
        QSet<QString> layerIds;
        for (const ThemeStateDefinition &state : definition->states)
        {
            stateIds.insert(state.id);
        }
        for (const ThemeLayerDefinition &layer : definition->layers)
        {
            layerIds.insert(layer.id);
        }
        for (qsizetype stateIndex = 0; stateIndex < definition->states.size(); ++stateIndex)
        {
            const ThemeStateDefinition &state = definition->states.at(stateIndex);
            for (qsizetype layerIndex = 0; layerIndex < state.layers.size(); ++layerIndex)
            {
                if (!layerIds.contains(state.layers.at(layerIndex)))
                {
                    add(QStringLiteral("invalid-reference"),
                        QStringLiteral("/states/") + QString::number(stateIndex) +
                            QStringLiteral("/layers/") + QString::number(layerIndex),
                        QStringLiteral("state references an unknown layer"));
                }
            }
        }
        for (qsizetype index = 0; index < definition->slices.size(); ++index)
        {
            if (!stateIds.contains(definition->slices.at(index).state))
            {
                add(QStringLiteral("invalid-reference"),
                    QStringLiteral("/slices/") + QString::number(index) +
                        QStringLiteral("/state"),
                    QStringLiteral("slice references an unknown state"));
            }
        }
        for (qsizetype index = 0; index < definition->contentRegions.size(); ++index)
        {
            const auto &region = definition->contentRegions.at(index);
            const QString pointer = QStringLiteral("/contentRegions/") +
                QString::number(index);
            if (!stateIds.contains(region.state))
            {
                add(QStringLiteral("invalid-reference"), pointer + QStringLiteral("/state"),
                    QStringLiteral("content region references an unknown state"));
            }
            if (!region.maskAsset.isEmpty() && !definition->assetById(region.maskAsset))
            {
                add(QStringLiteral("invalid-reference"), pointer + QStringLiteral("/maskAsset"),
                    QStringLiteral("content region references an unknown mask asset"));
            }
        }
        for (qsizetype index = 0; index < definition->tracks.size(); ++index)
        {
            const auto &track = definition->tracks.at(index);
            // A track without a state applies to every state; one that names a
            // state must name a declared one.
            if (!track.state.isEmpty() && !stateIds.contains(track.state))
            {
                add(QStringLiteral("invalid-reference"),
                    QStringLiteral("/tracks/") + QString::number(index) +
                        QStringLiteral("/state"),
                    QStringLiteral("track references an unknown state"));
            }
        }
        for (qsizetype index = 0; index < definition->inputMasks.size(); ++index)
        {
            const auto &mask = definition->inputMasks.at(index);
            const QString pointer = QStringLiteral("/inputMasks/") +
                QString::number(index);
            if (!stateIds.contains(mask.state))
            {
                add(QStringLiteral("invalid-reference"), pointer + QStringLiteral("/state"),
                    QStringLiteral("input mask references an unknown state"));
            }
            const ThemeAssetDefinition *asset = definition->assetById(mask.asset);
            if (!asset)
            {
                add(QStringLiteral("invalid-reference"), pointer + QStringLiteral("/asset"),
                    QStringLiteral("input mask references an unknown asset"));
            }
            else if (asset->kind != QStringLiteral("mask"))
            {
                add(QStringLiteral("renderer-asset-mismatch"),
                    pointer + QStringLiteral("/asset"),
                    QStringLiteral("input mask must reference a mask asset"));
            }
        }
        for (qsizetype referenceIndex = 0;
             referenceIndex < definition->animationProfileRefs.size(); ++referenceIndex)
        {
            const auto &reference = definition->animationProfileRefs.at(referenceIndex);
            for (qsizetype stateIndex = 0; stateIndex < reference.states.size(); ++stateIndex)
            {
                if (!stateIds.contains(reference.states.at(stateIndex)))
                {
                    add(QStringLiteral("invalid-reference"),
                        QStringLiteral("/animationProfileRefs/") +
                            QString::number(referenceIndex) + QStringLiteral("/states/") +
                            QString::number(stateIndex),
                        QStringLiteral("animation profile references an unknown state"));
                }
            }
        }
    }

    void validateRendererAssets(const ThemeDefinition &definition)
    {
        const bool hasSurface = std::any_of(
            definition.assets.cbegin(), definition.assets.cend(),
            [](const ThemeAssetDefinition &asset)
            {
                return asset.kind == QStringLiteral("raster") ||
                    asset.kind == QStringLiteral("vector");
            });
        const bool hasMesh = std::any_of(
            definition.assets.cbegin(), definition.assets.cend(),
            [](const ThemeAssetDefinition &asset)
            {
                return asset.kind == QStringLiteral("mesh");
            });
        const QStringList &tiers = definition.capabilities.rendererTiers;
        if ((tiers.contains(QStringLiteral("skinned2d")) ||
             tiers.contains(QStringLiteral("baked2.5d"))) && !hasSurface)
        {
            add(QStringLiteral("renderer-asset-mismatch"), QStringLiteral("/assets"),
                QStringLiteral("declared 2D renderer tier requires a surface asset"));
        }
        if (tiers.contains(QStringLiteral("true3d")) && !hasMesh)
        {
            add(QStringLiteral("renderer-asset-mismatch"), QStringLiteral("/assets"),
                QStringLiteral("true3d requires a declared mesh asset"));
        }
        // A baked 2.5D package must say where real icons sit on its
        // perspective artwork. Without a track it is a flat picture claiming a
        // depth renderer, which is exactly the mismatch this code rejects.
        if (tiers.contains(QStringLiteral("baked2.5d")) &&
            definition.tracks.isEmpty())
        {
            add(QStringLiteral("renderer-asset-mismatch"), QStringLiteral("/tracks"),
                QStringLiteral("baked2.5d requires a declared icon track"));
        }
    }

    QString m_packageRoot;
    QString m_manifestPath;
    QString m_pictureFile;
    qint64 m_totalAssetBytes = 0;
    QVector<ThemeValidationDiagnostic> m_diagnostics;
};

QByteArray packageDigest(const ParsedThemePackage &parsed)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const QByteArray manifestBytes = QJsonDocument(
        QJsonObject::fromVariantMap(parsed.sourceManifest)).toJson(QJsonDocument::Compact);
    hash.addData(manifestBytes);

    QVector<std::pair<QString, QString>> assets;
    assets.reserve(parsed.definition.assets.size());
    for (const ThemeAssetDefinition &asset : parsed.definition.assets)
    {
        const QString path = parsed.assetPaths.value(asset.id);
        if (!path.isEmpty())
        {
            assets.append({asset.path + QLatin1Char('|') + asset.id, path});
        }
    }
    std::sort(assets.begin(), assets.end());
    for (const auto &[identity, path] : assets)
    {
        hash.addData(QByteArrayView("\0", 1));
        hash.addData(identity.toUtf8());
        hash.addData(QByteArrayView("\0", 1));
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
        {
            hash.addData(&file);
        }
    }
    return hash.result();
}

QVector<ThemeValidationDiagnostic> materializationError(const QString &message)
{
    return {diagnostic(QStringLiteral("invalid-value"), QString{}, message)};
}

}

namespace ArchDock
{

ThemePackageLoadResult ThemePackage::load(const QString &manifestPath)
{
    QFileInfo manifestInfo(manifestPath);
    if (!manifestInfo.exists())
    {
        return {{}, {diagnostic(QStringLiteral("missing-asset"), QString{},
                                QStringLiteral("theme manifest does not exist"))}};
    }
    if (!manifestInfo.isFile())
    {
        return {{}, {diagnostic(QStringLiteral("asset-not-regular"), QString{},
                                QStringLiteral("theme manifest is not a regular file"))}};
    }
    if (manifestInfo.size() > MaximumManifestBytes)
    {
        return {{}, {diagnostic(QStringLiteral("manifest-too-large"), QString{},
                                QStringLiteral("theme manifest exceeds the byte limit"))}};
    }
    QFile file(manifestInfo.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly))
    {
        return {{}, {diagnostic(QStringLiteral("missing-asset"), QString{},
                                QStringLiteral("theme manifest could not be read"))}};
    }
    const QByteArray bytes = file.read(MaximumManifestBytes + 1);
    return loadBytes(bytes, manifestInfo.absolutePath(),
                     manifestInfo.absoluteFilePath());
}

namespace
{
std::atomic<quint64> packageLoads{0};
}

quint64 ThemePackage::loadCount()
{
    return packageLoads.load();
}

QString ThemePackage::pictureAssetName(const QFileInfo &picture)
{
    const QString name = picture.fileName();
    const bool plain = std::none_of(name.cbegin(), name.cend(), [](QChar character)
    {
        return character == QLatin1Char('%') || character == QLatin1Char(':') || character == QLatin1Char('\\')
            || character.category() == QChar::Other_Control;
    });
    return plain ? name : QStringLiteral("surface.") + picture.suffix().toLower();
}

ThemePackageLoadResult ThemePackage::loadBytes(const QByteArray &manifestBytes,
                                               const QString &packageRoot,
                                               const QString &manifestPath,
                                               const QString &pictureFile)
{
    ++packageLoads;
    ThemePackageLoadResult result;
    if (manifestBytes.size() > MaximumManifestBytes)
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("manifest-too-large"), QString{},
            QStringLiteral("theme manifest exceeds the byte limit")));
        return result;
    }

    const QFileInfo rootInfo(packageRoot);
    const QString canonicalRoot = rootInfo.canonicalFilePath();
    if (!rootInfo.isDir() || canonicalRoot.isEmpty())
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("unsafe-package-root"), QString{},
            QStringLiteral("theme package root must be an existing directory")));
        return result;
    }
    const QString resolvedManifestPath = manifestPath.isEmpty()
        ? QDir(canonicalRoot).filePath(manifestFileName)
        : QFileInfo(manifestPath).absoluteFilePath();
    const QFileInfo manifestInfo(resolvedManifestPath);
    const QString manifestCanonical = manifestInfo.exists()
        ? manifestInfo.canonicalFilePath() : resolvedManifestPath;
    if (!isContainedPath(canonicalRoot, manifestCanonical))
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("unsafe-path"), QString{},
            QStringLiteral("theme manifest is outside the package root")));
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(manifestBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("invalid-json"), QString{},
            QStringLiteral("theme manifest is not a JSON object")));
        return result;
    }
    const QJsonObject manifest = document.object();
    if (!manifest.value(QStringLiteral("format")).isString() ||
        manifest.value(QStringLiteral("format")).toString() != manifestFormat)
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("unsupported-format"), QStringLiteral("/format"),
            QStringLiteral("theme manifest format is unsupported")));
        return result;
    }
    const QJsonValue versionValue = manifest.value(QStringLiteral("version"));
    if (!isInteger(versionValue))
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("unsupported-version"), QStringLiteral("/version"),
            QStringLiteral("theme manifest version is unsupported")));
        return result;
    }
    const int version = versionValue.toInt(-1);
    if (version != 1 && version != ThemeDefinition::CurrentVersion)
    {
        result.diagnostics.append(diagnostic(
            QStringLiteral("unsupported-version"), QStringLiteral("/version"),
            QStringLiteral("theme manifest version is unsupported")));
        return result;
    }

    ManifestParser parser(canonicalRoot, resolvedManifestPath, pictureFile);
    ParsedThemePackage parsed = version == 1
        ? parser.parseVersion1(manifest) : parser.parseVersion2(manifest);
    result.diagnostics = parser.diagnostics();
    if (hasErrors(result.diagnostics))
    {
        return result;
    }

    ThemePackage package;
    package.m_definition = parsed.definition;
    package.m_sourceVersion = version;
    package.m_sourceRoot = canonicalRoot;
    package.m_manifestPath = resolvedManifestPath;
    package.m_legacyFit = parsed.legacyFit;
    package.m_sourceManifest = parsed.sourceManifest;
    package.m_assetPaths = parsed.assetPaths;
    package.m_scene3DResources = parsed.scene3DResources;
    package.m_contentDigest = packageDigest(parsed);
    result.package = std::move(package);
    return result;
}

ThemePackageMaterializeResult ThemePackage::materialize(
    const QString &managedPackagesRoot) const
{
    ThemePackageMaterializeResult result;
    if (m_contentDigest.isEmpty() || m_definition.id.isEmpty())
    {
        result.diagnostics = materializationError(
            QStringLiteral("invalid theme package cannot be materialized"));
        return result;
    }
    if (!QDir().mkpath(managedPackagesRoot))
    {
        result.diagnostics = materializationError(
            QStringLiteral("managed theme directory could not be created"));
        return result;
    }
    const QString canonicalManagedRoot = QFileInfo(managedPackagesRoot).canonicalFilePath();
    if (canonicalManagedRoot.isEmpty() || !QFileInfo(canonicalManagedRoot).isDir())
    {
        result.diagnostics = {diagnostic(
            QStringLiteral("unsafe-package-root"), QString{},
            QStringLiteral("managed theme root is not a canonical directory"))};
        return result;
    }

    const QString token = QString::fromLatin1(m_contentDigest.toHex().left(16));
    const QString finalPath = QDir(canonicalManagedRoot).filePath(
        m_definition.id + QLatin1Char('-') + token);
    // A kept copy that is damaged gives way to the one made here.
    const bool damaged = QFileInfo::exists(finalPath);
    if (damaged)
    {
        ThemePackageLoadResult existing = ThemePackage::load(
            QDir(finalPath).filePath(manifestFileName));
        if (existing.isValid() &&
            existing.package->contentDigest() == m_contentDigest)
        {
            result.package = std::move(existing.package);
            result.reusedExisting = true;
            return result;
        }
        if (!isReplaceableDirectory(finalPath))
        {
            result.diagnostics = materializationError(
                QStringLiteral("managed theme destination conflicts with different content"));
            return result;
        }
    }

    QTemporaryDir staging(QDir(canonicalManagedRoot).filePath(
        QStringLiteral(".archdock-theme-XXXXXX")));
    if (!staging.isValid())
    {
        result.diagnostics = materializationError(
            QStringLiteral("managed theme staging directory could not be created"));
        return result;
    }
    QSet<QString> copiedRelativePaths;
    for (const ThemeAssetDefinition &asset : m_definition.assets)
    {
        if (copiedRelativePaths.contains(asset.path))
        {
            continue;
        }
        const QString sourcePath = m_assetPaths.value(asset.id);
        if (sourcePath.isEmpty())
        {
            result.diagnostics = materializationError(
                QStringLiteral("declared asset has no validated source path"));
            return result;
        }
        const QString destinationPath = QDir(staging.path()).filePath(asset.path);
        if (!QDir().mkpath(QFileInfo(destinationPath).absolutePath()) ||
            !QFile::copy(sourcePath, destinationPath) ||
            // The copy carries the source's mode, which on some drives says executable.
            !QFile::setPermissions(destinationPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        {
            result.diagnostics = materializationError(
                QStringLiteral("declared asset could not be copied"));
            return result;
        }
        copiedRelativePaths.insert(asset.path);
    }

    const QString stagedManifest = QDir(staging.path()).filePath(manifestFileName);
    QSaveFile manifestFile(stagedManifest);
    const QByteArray normalizedManifest = QJsonDocument(
        QJsonObject::fromVariantMap(m_sourceManifest)).toJson(QJsonDocument::Indented);
    if (!manifestFile.open(QIODevice::WriteOnly) ||
        manifestFile.write(normalizedManifest) != normalizedManifest.size() ||
        !manifestFile.commit())
    {
        result.diagnostics = materializationError(
            QStringLiteral("managed theme manifest could not be written"));
        return result;
    }

    ThemePackageLoadResult staged = ThemePackage::load(stagedManifest);
    if (!staged.isValid() || staged.package->contentDigest() != m_contentDigest)
    {
        result.diagnostics = staged.diagnostics;
        if (result.diagnostics.isEmpty())
        {
            result.diagnostics = materializationError(
                QStringLiteral("managed theme validation changed its content digest"));
        }
        return result;
    }
    if (!publishDirectory(staging.path(), finalPath, damaged))
    {
        ThemePackageLoadResult concurrent = ThemePackage::load(
            QDir(finalPath).filePath(manifestFileName));
        if (concurrent.isValid() &&
            concurrent.package->contentDigest() == m_contentDigest)
        {
            result.package = std::move(concurrent.package);
            result.reusedExisting = true;
            return result;
        }
        result.diagnostics = materializationError(
            QStringLiteral("managed theme package could not be published atomically"));
        return result;
    }
    staging.setAutoRemove(false);

    ThemePackageLoadResult published = ThemePackage::load(
        QDir(finalPath).filePath(manifestFileName));
    if (!published.isValid() || published.package->contentDigest() != m_contentDigest)
    {
        result.diagnostics = published.diagnostics;
        if (result.diagnostics.isEmpty())
        {
            result.diagnostics = materializationError(
                QStringLiteral("published managed theme failed validation"));
        }
        return result;
    }
    result.package = std::move(published.package);
    result.reusedExisting = damaged;
    return result;
}

const ThemeDefinition &ThemePackage::definition() const
{
    return m_definition;
}

int ThemePackage::sourceVersion() const
{
    return m_sourceVersion;
}

QString ThemePackage::sourceRoot() const
{
    return m_sourceRoot;
}

QString ThemePackage::manifestPath() const
{
    return m_manifestPath;
}

QString ThemePackage::assetPath(const QString &assetId) const
{
    return m_assetPaths.value(assetId);
}

QString ThemePackage::primarySurfacePath() const
{
    for (const ThemeLayerDefinition &layer : m_definition.layers)
    {
        if (QSet<QString>{QStringLiteral("surface"), QStringLiteral("split-center"),
                          QStringLiteral("split-start"), QStringLiteral("split-end")}
                .contains(layer.role))
        {
            const QString path = assetPath(layer.asset);
            if (!path.isEmpty())
            {
                return path;
            }
        }
    }
    for (const ThemeAssetDefinition &asset : m_definition.assets)
    {
        if (asset.kind == QStringLiteral("raster") ||
            asset.kind == QStringLiteral("vector"))
        {
            return assetPath(asset.id);
        }
    }
    return {};
}

QString ThemePackage::legacyFit() const
{
    return m_legacyFit;
}

QByteArray ThemePackage::contentDigest() const
{
    return m_contentDigest;
}

QVariantMap ThemePackage::runtimeProjection() const
{
    QVariantMap projection = m_definition.toRuntimeProjection();
    QVariantMap paths;
    QStringList assetIds = m_assetPaths.keys();
    std::sort(assetIds.begin(), assetIds.end());
    for (const QString &assetId : assetIds)
    {
        paths.insert(assetId, m_assetPaths.value(assetId));
    }
    projection.insert(QStringLiteral("assetPaths"), paths);
    projection.insert(QStringLiteral("contentDigest"),
                      QString::fromLatin1(m_contentDigest.toHex()));
    projection.insert(QStringLiteral("legacyFit"), m_legacyFit);
    projection.insert(QStringLiteral("manifestPath"), m_manifestPath);
    projection.insert(QStringLiteral("primarySurfacePath"), primarySurfacePath());
    projection.insert(QStringLiteral("sourceRoot"), m_sourceRoot);
    if (m_definition.scene3D.has_value())
        projection.insert(QStringLiteral("scene3DResources"), m_scene3DResources);
    return projection;
}

bool ThemePackageLoadResult::isValid() const
{
    return package.has_value() && !hasErrors(diagnostics);
}

QString ThemePackageLoadResult::primaryCode() const
{
    return diagnostics.isEmpty() ? QString{} : diagnostics.first().code;
}

QString ThemePackageLoadResult::primaryMessage() const
{
    return diagnostics.isEmpty() ? QString{} : diagnostics.first().message;
}

QVariantMap ThemePackageLoadResult::toVariantMap() const
{
    QVariantMap result{
        {QStringLiteral("diagnostics"), themeDiagnosticsToVariantList(diagnostics)},
        {QStringLiteral("status"), isValid() ? QStringLiteral("valid")
                                              : QStringLiteral("invalid")},
        {QStringLiteral("valid"), isValid()},
    };
    if (package.has_value())
    {
        result.insert(QStringLiteral("theme"), package->runtimeProjection());
    }
    return result;
}

bool ThemePackageMaterializeResult::isValid() const
{
    return package.has_value() && !hasErrors(diagnostics);
}

QVariantMap ThemePackageMaterializeResult::toVariantMap() const
{
    QVariantMap result{
        {QStringLiteral("diagnostics"), themeDiagnosticsToVariantList(diagnostics)},
        {QStringLiteral("reusedExisting"), reusedExisting},
        {QStringLiteral("status"), isValid() ? QStringLiteral("valid")
                                              : QStringLiteral("invalid")},
        {QStringLiteral("valid"), isValid()},
    };
    if (package.has_value())
    {
        result.insert(QStringLiteral("theme"), package->runtimeProjection());
    }
    return result;
}

}
