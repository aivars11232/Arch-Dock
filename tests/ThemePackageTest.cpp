#include "themes/ThemePackage.h"

#include <QJSEngine>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using ArchDock::ThemePackage;

namespace
{

QString fixturePath(const QString &name)
{
    return QFINDTESTDATA(QStringLiteral("fixtures/theme-v2/") + name);
}

// The procedural fixture with a contour of its own, as a package carries one.
QByteArray manifestWithContour(const QJsonObject &contour)
{
    QFile base(fixturePath(QStringLiteral("valid-procedural.json")));
    if (!base.open(QIODevice::ReadOnly))
        return {};
    QJsonObject manifest = QJsonDocument::fromJson(base.readAll()).object();
    manifest.insert(QStringLiteral("contour"), contour);
    return QJsonDocument(manifest).toJson(QJsonDocument::Compact);
}

QString diagnosticsText(const ArchDock::ThemePackageLoadResult &result)
{
    QStringList lines;
    for (const auto &diagnostic : result.diagnostics)
        lines << diagnostic.code + QLatin1Char(' ') + diagnostic.jsonPointer + QLatin1Char(' ') + diagnostic.message;
    return lines.join(QLatin1String("; "));
}

bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) &&
        file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray versionOneManifest(const QString &asset,
                              const QString &shaFit = QStringLiteral("contain"))
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("id"), QStringLiteral("Legacy Example")},
        {QStringLiteral("name"), QStringLiteral("Legacy example")},
        {QStringLiteral("author"), QStringLiteral("Fixture author")},
        {QStringLiteral("surface"), QJsonObject{
             {QStringLiteral("asset"), asset},
             {QStringLiteral("fit"), shaFit},
         }},
    }).toJson(QJsonDocument::Indented);
}

QByteArray versionTwoRasterManifest(const QString &path,
                                    const QString &sha256 = {})
{
    QJsonObject asset{
        {QStringLiteral("id"), QStringLiteral("surface")},
        {QStringLiteral("path"), path},
        {QStringLiteral("kind"), QStringLiteral("raster")},
        {QStringLiteral("naturalSize"), QJsonObject{
             {QStringLiteral("width"), 1},
             {QStringLiteral("height"), 1},
         }},
    };
    if (!sha256.isEmpty())
    {
        asset.insert(QStringLiteral("sha256"), sha256);
    }
    return QJsonDocument(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 2},
        {QStringLiteral("id"), QStringLiteral("test-raster")},
        {QStringLiteral("name"), QStringLiteral("Test raster")},
        {QStringLiteral("capabilities"), QJsonObject{
             {QStringLiteral("hosts"), QJsonArray{QStringLiteral("native-edge")}},
             {QStringLiteral("rendererTiers"),
              QJsonArray{QStringLiteral("skinned2d"), QStringLiteral("procedural2d")}},
             {QStringLiteral("preferredRendererTier"), QStringLiteral("skinned2d")},
             {QStringLiteral("fallbackRendererTiers"),
              QJsonArray{QStringLiteral("procedural2d")}},
             {QStringLiteral("layouts"), QJsonArray{QStringLiteral("horizontal")}},
             {QStringLiteral("orientations"), QJsonArray{QStringLiteral("horizontal")}},
             {QStringLiteral("features"), QJsonArray{}},
             {QStringLiteral("presentationMechanisms"), QJsonArray{}},
             {QStringLiteral("rotation"),
              QJsonObject{{QStringLiteral("mode"), QStringLiteral("none")}}},
         }},
        {QStringLiteral("assets"), QJsonArray{asset}},
    }).toJson(QJsonDocument::Compact);
}

QJsonObject sceneMeshFixture()
{
    return QJsonDocument::fromJson(R"({
        "format":"org.archdock.mesh", "version":1,
        "positions":[[0,0,0],[10,0,0],[0,10,0],[0,0,10]],
        "normals":[[0,0,1],[0,0,1],[0,0,1],[0,0,1]],
        "uv0s":[[0,0],[1,0],[0,1],[1,1]],
        "indexes":[0,2,1,0,1,3,1,2,3,2,0,3]
    })").object();
}

QJsonObject sceneMaterialFixture()
{
    return QJsonDocument::fromJson(R"({
        "format":"org.archdock.material", "version":1,
        "baseColor":"#6688aa", "emissiveColor":"#006688",
        "emissiveStrength":0.5, "metalness":0.6, "roughness":0.35
    })").object();
}

QJsonObject sceneManifestFixture()
{
    QJsonObject manifest = QJsonDocument::fromJson(
        versionTwoRasterManifest(QStringLiteral("texture.svg"))).object();
    QJsonObject capabilities = manifest[QStringLiteral("capabilities")].toObject();
    capabilities[QStringLiteral("hosts")] = QJsonArray{QStringLiteral("free-desktop")};
    capabilities[QStringLiteral("rendererTiers")] = QJsonArray{
        QStringLiteral("true3d"), QStringLiteral("procedural2d")};
    capabilities[QStringLiteral("preferredRendererTier")] = QStringLiteral("true3d");
    manifest[QStringLiteral("capabilities")] = capabilities;
    QJsonArray assets = manifest[QStringLiteral("assets")].toArray();
    assets.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("mesh")},
                              {QStringLiteral("path"), QStringLiteral("mesh.json")},
                              {QStringLiteral("kind"), QStringLiteral("mesh")}});
    assets.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("metal")},
                              {QStringLiteral("path"), QStringLiteral("material.json")},
                              {QStringLiteral("kind"), QStringLiteral("material")}});
    manifest[QStringLiteral("assets")] = assets;
    manifest[QStringLiteral("scene3D")] = QJsonObject{
        {QStringLiteral("mesh"), QStringLiteral("mesh")},
        {QStringLiteral("iconMesh"), QStringLiteral("mesh")},
        {QStringLiteral("material"), QStringLiteral("metal")},
        {QStringLiteral("texture"), QStringLiteral("surface")}};
    return manifest;
}

bool writeSceneFixture(const QTemporaryDir &root)
{
    return writeBytes(root.filePath(QStringLiteral("mesh.json")),
                      QJsonDocument(sceneMeshFixture()).toJson()) &&
        writeBytes(root.filePath(QStringLiteral("material.json")),
                   QJsonDocument(sceneMaterialFixture()).toJson()) &&
        writeBytes(root.filePath(QStringLiteral("texture.svg")), QByteArrayLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'><path fill='white' d='M0 0h1v1H0z'/></svg>"));
}

}

class ThemePackageTest final : public QObject
{
    Q_OBJECT

private slots:
    void fixtures_data();
    void fixtures();
    void builtInDecorationsPassThePackageChecks();
    void contourMistakesAreRefused_data();
    void contourMistakesAreRefused();
    void versionOneAdaptsWithoutRewritingSource();
    void repeatedLoadsAreDeterministic();
    void symlinkEscapeIsRejectedBeforeUse();
    void suppliedHashMustMatch();
    void manifestLimitIsEnforcedBeforeParsing();
    void managedCopyIsAtomicAndReusable();
    void managedArtworkIsNotExecutable();
    void dynamicGlowCapabilityIsVersionedAndStrict();
    void scene3DResourcesAreValidatedAndMaterialized();
    void scene3DRejectsUnsafeData_data();
    void scene3DRejectsUnsafeData();
    void scene3DMissingAndOversizedResourcesFailClosed();
    void originalMeshThemeLoadsAndCopies();
    void scenePartsAreValidatedAndMaterialized();
    void scenePartsRejectUnsafeDeclarations_data();
    void scenePartsRejectUnsafeDeclarations();
    void scenePartsEnforceExpandedBudget();
};

void ThemePackageTest::originalMeshThemeLoadsAndCopies()
{
    const QString path = QFINDTESTDATA("../assets/themes/mesh-platform-cyan/archdock-theme.json");
    QVERIFY(!path.isEmpty());
    const auto result = ThemePackage::load(path);
    QVERIFY2(result.isValid(), qPrintable(result.primaryCode()));
    QVERIFY(result.package->definition().scene3D.has_value());
    const QVariantMap mesh = result.package->runtimeProjection()
        .value(QStringLiteral("scene3DResources")).toMap().value(QStringLiteral("mesh")).toMap();
    QCOMPARE(mesh.value(QStringLiteral("positions")).toList().size(), 192);
    QCOMPARE(mesh.value(QStringLiteral("indexes")).toList().size(), 288);
    QTemporaryDir managed;
    const auto copied = result.package->materialize(managed.path());
    QVERIFY2(copied.isValid(), qPrintable(copied.diagnostics.isEmpty()
        ? QString{} : copied.diagnostics.first().message));
    QCOMPARE(copied.package->runtimeProjection().value(QStringLiteral("scene3DResources")),
             result.package->runtimeProjection().value(QStringLiteral("scene3DResources")));
}

void ThemePackageTest::fixtures_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<bool>("expectValid");
    QTest::addColumn<QString>("expectedCode");

    const QString indexPath = fixturePath(QStringLiteral("fixture-index.json"));
    QVERIFY2(!indexPath.isEmpty(), "theme fixture index was not found");
    QFile file(indexPath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonArray fixtures = QJsonDocument::fromJson(file.readAll())
                                    .object()
                                    .value(QStringLiteral("fixtures"))
                                    .toArray();
    QCOMPARE(fixtures.size(), 11);
    for (const QJsonValue &value : fixtures)
    {
        const QJsonObject fixture = value.toObject();
        const QString fileName = fixture.value(QStringLiteral("path")).toString();
        QTest::newRow(qPrintable(fileName))
            << fileName
            << fixture.value(QStringLiteral("expectValid")).toBool()
            << fixture.value(QStringLiteral("expectedCode")).toString();
    }
}

void ThemePackageTest::fixtures()
{
    QFETCH(QString, fileName);
    QFETCH(bool, expectValid);
    QFETCH(QString, expectedCode);

    const QString path = fixturePath(fileName);
    QVERIFY2(!path.isEmpty(), qPrintable(fileName));
    const auto result = ThemePackage::load(path);
    QCOMPARE(result.isValid(), expectValid);
    QCOMPARE(result.primaryCode(), expectedCode);
    if (expectValid)
    {
        QVERIFY(result.package.has_value());
        QCOMPARE(result.package->sourceVersion(), 2);
        QCOMPARE(result.package->definition().version, 2);
        QCOMPARE(result.package->definition().id,
                 QFileInfo(path).completeBaseName() == QStringLiteral("valid-procedural")
                     ? QStringLiteral("fixture-procedural")
                     : result.package->definition().id);
        QVERIFY(!result.package->contentDigest().isEmpty());
        QVERIFY(result.package->runtimeProjection().value(
                    QStringLiteral("valid")).toBool());
    }
}

void ThemePackageTest::versionOneAdaptsWithoutRewritingSource()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString assetPath = root.filePath(QStringLiteral("assets/surface.svg"));
    QVERIFY(writeBytes(assetPath, QByteArrayLiteral("<svg/>")));
    const QString manifestPath = root.filePath(QStringLiteral("archdock-theme.json"));
    const QByteArray original = versionOneManifest(QStringLiteral("assets/surface.svg"));
    QVERIFY(writeBytes(manifestPath, original));

    const auto result = ThemePackage::load(manifestPath);
    QVERIFY2(result.isValid(), qPrintable(result.primaryMessage()));
    QCOMPARE(result.package->sourceVersion(), 1);
    QCOMPARE(result.package->definition().sourceVersion, 1);
    QVERIFY(result.package->definition().adaptedFromVersion1);
    QCOMPARE(result.package->definition().id, QStringLiteral("legacy-example"));
    QCOMPARE(result.package->definition().states.size(), 1);
    QCOMPARE(result.package->definition().layers.size(), 1);
    QCOMPARE(result.package->definition().capabilities.preferredRendererTier,
             QStringLiteral("skinned2d"));
    QCOMPARE(result.package->definition().capabilities.fallbackRendererTiers,
             QStringList{QStringLiteral("procedural2d")});
    QCOMPARE(result.package->legacyFit(), QStringLiteral("contain"));

    QFile unchanged(manifestPath);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), original);
}

void ThemePackageTest::repeatedLoadsAreDeterministic()
{
    const QString validPath = fixturePath(QStringLiteral("valid-skinned2d-states.json"));
    const auto first = ThemePackage::load(validPath);
    const auto second = ThemePackage::load(validPath);
    QVERIFY(first.isValid());
    QVERIFY(second.isValid());
    QCOMPARE(first.package->definition(), second.package->definition());
    QCOMPARE(first.package->contentDigest(), second.package->contentDigest());
    QCOMPARE(first.package->runtimeProjection(), second.package->runtimeProjection());

    const QString invalidPath = fixturePath(QStringLiteral("invalid-bounds.json"));
    const auto invalidFirst = ThemePackage::load(invalidPath);
    const auto invalidSecond = ThemePackage::load(invalidPath);
    QVERIFY(!invalidFirst.isValid());
    QCOMPARE(invalidFirst.diagnostics, invalidSecond.diagnostics);
}

void ThemePackageTest::symlinkEscapeIsRejectedBeforeUse()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString packagePath = root.filePath(QStringLiteral("package"));
    QVERIFY(QDir().mkpath(packagePath));
    const QString outside = root.filePath(QStringLiteral("outside.png"));
    QVERIFY(writeBytes(outside, QByteArrayLiteral("outside")));
    const QString link = QDir(packagePath).filePath(QStringLiteral("surface.png"));
    if (!QFile::link(outside, link))
    {
        QSKIP("filesystem does not permit creating the symlink fixture");
    }
    const QString manifest = QDir(packagePath).filePath(
        QStringLiteral("archdock-theme.json"));
    QVERIFY(writeBytes(manifest, versionTwoRasterManifest(QStringLiteral("surface.png"))));

    const auto result = ThemePackage::load(manifest);
    QVERIFY(!result.isValid());
    QCOMPARE(result.primaryCode(), QStringLiteral("unsafe-path"));
}

void ThemePackageTest::suppliedHashMustMatch()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QVERIFY(writeBytes(root.filePath(QStringLiteral("surface.png")),
                       QByteArrayLiteral("synthetic")));
    const QString manifest = root.filePath(QStringLiteral("archdock-theme.json"));
    QVERIFY(writeBytes(manifest,
                       versionTwoRasterManifest(
                           QStringLiteral("surface.png"), QString(64, QLatin1Char('0')))));

    const auto result = ThemePackage::load(manifest);
    QVERIFY(!result.isValid());
    QCOMPARE(result.primaryCode(), QStringLiteral("asset-hash-mismatch"));
}

void ThemePackageTest::manifestLimitIsEnforcedBeforeParsing()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QByteArray oversized(ThemePackage::MaximumManifestBytes + 1, ' ');
    const auto result = ThemePackage::loadBytes(oversized, root.path());
    QVERIFY(!result.isValid());
    QCOMPARE(result.primaryCode(), QStringLiteral("manifest-too-large"));
}

void ThemePackageTest::managedCopyIsAtomicAndReusable()
{
    const QString sourceManifest = fixturePath(
        QStringLiteral("valid-skinned2d-states.json"));
    QFile sourceFile(sourceManifest);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const QByteArray sourceBytes = sourceFile.readAll();

    const auto source = ThemePackage::load(sourceManifest);
    QVERIFY(source.isValid());
    QTemporaryDir managed;
    QVERIFY(managed.isValid());

    const auto first = source.package->materialize(managed.path());
    QVERIFY2(first.isValid(), qPrintable(first.diagnostics.isEmpty()
                                             ? QString{}
                                             : first.diagnostics.first().message));
    QVERIFY(!first.reusedExisting);
    QVERIFY(first.package->manifestPath().startsWith(managed.path()));
    QCOMPARE(first.package->contentDigest(), source.package->contentDigest());
    QVERIFY(QFileInfo(first.package->assetPath(QStringLiteral("surface"))).isFile());
    QVERIFY(QFileInfo(first.package->assetPath(QStringLiteral("input-mask"))).isFile());
    QCOMPARE(first.package->assetPath(QStringLiteral("surface")),
             first.package->assetPath(QStringLiteral("input-mask")));

    const auto second = source.package->materialize(managed.path());
    QVERIFY(second.isValid());
    QVERIFY(second.reusedExisting);
    QCOMPARE(second.package->manifestPath(), first.package->manifestPath());

    // A copy that lost a file is made again in the same place, as one that
    // was there before.
    const QString surface = first.package->assetPath(QStringLiteral("surface"));
    QVERIFY(QFile::remove(surface));
    const auto repaired = source.package->materialize(managed.path());
    QVERIFY(repaired.isValid());
    QVERIFY(repaired.reusedExisting);
    QCOMPARE(repaired.package->manifestPath(), first.package->manifestPath());
    QCOMPARE(repaired.package->contentDigest(), source.package->contentDigest());
    QVERIFY(QFileInfo(surface).isFile());
    QCOMPARE(QDir(managed.path()).entryList(QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot).size(), 1);

    QFile sourceAfter(sourceManifest);
    QVERIFY(sourceAfter.open(QIODevice::ReadOnly));
    QCOMPARE(sourceAfter.readAll(), sourceBytes);
    const QStringList staging = QDir(managed.path()).entryList(
        QStringList{QStringLiteral(".archdock-theme-*")}, QDir::Dirs | QDir::Hidden);
    QVERIFY(staging.isEmpty());
}

// The mode of a drive that marks every file executable stays behind.
void ThemePackageTest::managedArtworkIsNotExecutable()
{
    QTemporaryDir source;
    QTemporaryDir managed;
    QVERIFY(source.isValid());
    QVERIFY(managed.isValid());
    const auto marks = QFileDevice::ExeOwner | QFileDevice::ExeUser | QFileDevice::ExeGroup | QFileDevice::ExeOther;
    QVERIFY(writeSceneFixture(source));
    const QString texture = source.filePath(QStringLiteral("texture.svg"));
    QVERIFY(QFile::setPermissions(texture, QFileDevice::ReadOwner | QFileDevice::WriteOwner | marks));
    const auto loaded = ThemePackage::loadBytes(QJsonDocument(sceneManifestFixture()).toJson(), source.path());
    QVERIFY2(loaded.isValid(), qPrintable(diagnosticsText(loaded)));
    const auto copy = loaded.package->materialize(managed.path());
    QVERIFY(copy.isValid());
    const QFileInfo copied(QFileInfo(copy.package->manifestPath()).dir().filePath(QStringLiteral("texture.svg")));
    QVERIFY(copied.isFile());
    QVERIFY(!(copied.permissions() & marks));
}

void ThemePackageTest::dynamicGlowCapabilityIsVersionedAndStrict()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QVERIFY(writeBytes(root.filePath(QStringLiteral("surface.png")),
                       QByteArrayLiteral("synthetic")));

    QJsonObject manifest = QJsonDocument::fromJson(
        versionTwoRasterManifest(QStringLiteral("surface.png"))).object();
    QJsonObject capabilities = manifest.value(
        QStringLiteral("capabilities")).toObject();
    capabilities.insert(QStringLiteral("features"),
                        QJsonArray{QStringLiteral("dynamic-glow")});
    manifest.insert(QStringLiteral("capabilities"), capabilities);

    const QString accepted = root.filePath(QStringLiteral("accepted.json"));
    QVERIFY(writeBytes(accepted, QJsonDocument(manifest).toJson()));
    const auto valid = ThemePackage::load(accepted);
    QVERIFY2(valid.isValid(), qPrintable(valid.primaryMessage()));
    QVERIFY(valid.package->definition().capabilities.features.contains(
        QStringLiteral("dynamic-glow")));

    capabilities.insert(QStringLiteral("features"),
                        QJsonArray{QStringLiteral("unapproved-runtime-shader")});
    manifest.insert(QStringLiteral("capabilities"), capabilities);
    const QString rejected = root.filePath(QStringLiteral("rejected.json"));
    QVERIFY(writeBytes(rejected, QJsonDocument(manifest).toJson()));
    const auto invalid = ThemePackage::load(rejected);
    QVERIFY(!invalid.isValid());
    QCOMPARE(invalid.primaryCode(), QStringLiteral("invalid-enum"));
}

void ThemePackageTest::scene3DResourcesAreValidatedAndMaterialized()
{
    QTemporaryDir root;
    QTemporaryDir managed;
    QVERIFY(root.isValid() && managed.isValid());
    QVERIFY(writeSceneFixture(root));
    const auto result = ThemePackage::loadBytes(
        QJsonDocument(sceneManifestFixture()).toJson(), root.path());
    QVERIFY2(result.isValid(), qPrintable(result.primaryMessage()));
    QVERIFY(result.package->definition().scene3D.has_value());
    QCOMPARE(result.package->definition().scene3D->fieldOfView, 40);
    QCOMPARE(result.package->definition().scene3D->defaultQuality, QStringLiteral("medium"));
    const QVariantMap resources = result.package->runtimeProjection()
        .value(QStringLiteral("scene3DResources")).toMap();
    QCOMPARE(resources.value(QStringLiteral("mesh")).toMap(), sceneMeshFixture().toVariantMap());
    QCOMPARE(resources.value(QStringLiteral("material")).toMap(), sceneMaterialFixture().toVariantMap());
    QVERIFY(!result.package->definition().toVariantMap().contains(QStringLiteral("scene3DResources")));
    const auto copy = result.package->materialize(managed.path());
    QVERIFY2(copy.isValid(), qPrintable(copy.diagnostics.isEmpty() ? QString{} : copy.diagnostics.first().message));
    QCOMPARE(copy.package->runtimeProjection().value(QStringLiteral("scene3DResources")).toMap(), resources);
    QVERIFY(copy.package->assetPath(QStringLiteral("mesh")).startsWith(managed.path()));
}

void ThemePackageTest::scene3DRejectsUnsafeData_data()
{
    QTest::addColumn<QString>("target");
    QTest::addColumn<QString>("key");
    QTest::addColumn<QVariant>("value");
    QTest::addColumn<QString>("code");
    const auto row = [](const char *name, const char *target, const char *key,
                        QVariant value, const char *code)
    {
        QTest::newRow(name) << QString::fromLatin1(target) << QString::fromLatin1(key)
                            << value << QString::fromLatin1(code);
    };
    row("wide-camera", "scene", "fieldOfView", 100, "invalid-bounds");
    row("camera-pitch", "scene", "cameraPitch", 61, "invalid-bounds");
    row("camera-yaw", "scene", "cameraYaw", -181, "invalid-bounds");
    row("key-light", "scene", "keyLightBrightness", 4.1, "invalid-bounds");
    row("fill-light", "scene", "fillLightBrightness", -1, "invalid-bounds");
    row("quality", "scene", "defaultQuality", "ultra", "invalid-enum");
    row("scene-script", "scene", "script", "run.qml", "unknown-field");
    row("wrong-mesh-kind", "scene", "mesh", "surface", "invalid-scene3d-resource");
    row("missing-texture-reference", "scene", "texture", "absent", "invalid-scene3d-resource");
    row("material-script", "material", "shader", "shader.frag", "unknown-field");
    row("unbounded-emission", "material", "emissiveStrength", 100, "invalid-scene3d-material");
    row("material-color", "material", "baseColor", "javascript:run()", "invalid-scene3d-material");
    row("material-metalness", "material", "metalness", -1, "invalid-scene3d-material");
    row("material-roughness", "material", "roughness", 1.1, "invalid-scene3d-material");
    row("out-of-range-index", "mesh", "indexes", QVariantList{0, 1, 4}, "invalid-scene3d-mesh");
    row("fractional-index", "mesh", "indexes", QVariantList{0, 1, 1.5}, "invalid-scene3d-mesh");
    row("missing-triangle", "mesh", "indexes", QVariantList{0, 1}, "invalid-scene3d-mesh");
    row("degenerate-triangle", "mesh", "indexes", QVariantList{0, 0, 0}, "invalid-scene3d-mesh");
    row("unused-depth-vertex", "mesh", "indexes", QVariantList{0, 2, 1}, "invalid-scene3d-mesh");
    row("missing-normals", "mesh", "normals", QVariantList{}, "invalid-scene3d-mesh");
    row("mesh-script", "mesh", "generator", "generate.js", "unknown-field");
    QJsonArray flat = sceneMeshFixture()[QStringLiteral("positions")].toArray();
    flat[3] = QJsonArray{1, 1, 0};
    row("flat-is-not-3d", "mesh", "positions", flat.toVariantList(), "invalid-scene3d-mesh");
    QJsonArray oversized = sceneMeshFixture()[QStringLiteral("positions")].toArray();
    oversized[3] = QJsonArray{0, 0, 1001};
    row("unbounded-coordinate", "mesh", "positions", oversized.toVariantList(), "invalid-scene3d-mesh");
    row("asset-escape", "asset", "path", "../outside.json", "unsafe-path");
}

void ThemePackageTest::scene3DRejectsUnsafeData()
{
    QFETCH(QString, target);
    QFETCH(QString, key);
    QFETCH(QVariant, value);
    QFETCH(QString, code);
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QVERIFY(writeSceneFixture(root));
    QJsonObject manifest = sceneManifestFixture();
    if (target == QStringLiteral("scene"))
    {
        QJsonObject scene = manifest[QStringLiteral("scene3D")].toObject();
        scene[key] = QJsonValue::fromVariant(value);
        manifest[QStringLiteral("scene3D")] = scene;
    }
    else if (target == QStringLiteral("asset"))
    {
        QJsonArray assets = manifest[QStringLiteral("assets")].toArray();
        QJsonObject asset = assets[1].toObject();
        asset[key] = QJsonValue::fromVariant(value);
        assets[1] = asset;
        manifest[QStringLiteral("assets")] = assets;
    }
    else
    {
        QJsonObject resource = target == QStringLiteral("mesh")
            ? sceneMeshFixture() : sceneMaterialFixture();
        resource[key] = QJsonValue::fromVariant(value);
        QVERIFY(writeBytes(root.filePath(target + QStringLiteral(".json")), QJsonDocument(resource).toJson()));
    }
    const auto result = ThemePackage::loadBytes(QJsonDocument(manifest).toJson(), root.path());
    QVERIFY(!result.isValid());
    QCOMPARE(result.primaryCode(), code);
}

void ThemePackageTest::scene3DMissingAndOversizedResourcesFailClosed()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    for (const QString &file : {QStringLiteral("mesh.json"), QStringLiteral("material.json"),
                                QStringLiteral("texture.svg")})
    {
        QVERIFY(writeSceneFixture(root));
        QVERIFY(QFile::remove(root.filePath(file)));
        const auto result = ThemePackage::loadBytes(QJsonDocument(sceneManifestFixture()).toJson(), root.path());
        QVERIFY(!result.isValid());
        QCOMPARE(result.primaryCode(), QStringLiteral("missing-asset"));
    }
    QVERIFY(writeSceneFixture(root));
    QVERIFY(writeBytes(root.filePath(QStringLiteral("mesh.json")),
                       QByteArray(ThemePackage::MaximumSceneMeshBytes + 1, ' ')));
    const auto oversized = ThemePackage::loadBytes(QJsonDocument(sceneManifestFixture()).toJson(), root.path());
    QVERIFY(!oversized.isValid());
    QCOMPARE(oversized.primaryCode(), QStringLiteral("scene3d-resource-limit"));
}

void ThemePackageTest::scenePartsAreValidatedAndMaterialized()
{
    QTemporaryDir root;
    QVERIFY(writeSceneFixture(root));
    QJsonObject manifest = sceneManifestFixture();
    auto capabilities = manifest[QStringLiteral("capabilities")].toObject();
    capabilities[QStringLiteral("presentationMechanisms")] = QJsonArray{"open", "shutter"};
    manifest[QStringLiteral("capabilities")] = capabilities;
    QJsonArray parts;
    for (const QString &kind : {QStringLiteral("lid"), QStringLiteral("shutter"),
                               QStringLiteral("ring-segment"), QStringLiteral("pedestal")})
        parts.append(QJsonObject{{"id", kind}, {"kind", kind}, {"mesh", "mesh"},
            {"material", "metal"}, {"mechanism", "shutter"},
            {"scope", kind == QStringLiteral("pedestal") ? "entry" : "panel"},
            {"openPosition", QJsonArray{0, 0.2, 0}}, {"openRotation", QJsonArray{0, 45, 0}}});
    auto scene = manifest[QStringLiteral("scene3D")].toObject();
    scene[QStringLiteral("parts")] = parts;
    manifest[QStringLiteral("scene3D")] = scene;
    const auto result = ThemePackage::loadBytes(QJsonDocument(manifest).toJson(), root.path());
    QVERIFY2(result.isValid(), qPrintable(result.primaryCode()));
    const auto definition = result.package->definition().scene3D.value();
    QCOMPARE(definition.parts.size(), 4);
    QCOMPARE(definition.parts.last().scope, QStringLiteral("entry"));
    QCOMPARE(definition.parts.first().openRotation[1], 45);
    const auto resources = result.package->runtimeProjection().value(QStringLiteral("scene3DResources")).toMap();
    QCOMPARE(resources.value(QStringLiteral("parts")).toList().size(), 4);
    QCOMPARE(resources.value(QStringLiteral("parts")).toList().first().toMap().value(QStringLiteral("mesh")),
             resources.value(QStringLiteral("mesh")));
    QVERIFY(!definition.toVariantMap().contains(QStringLiteral("resources")));
    QTemporaryDir managed;
    const auto copy = result.package->materialize(managed.path());
    QVERIFY(copy.isValid());
    QCOMPARE(copy.package->definition().scene3D, result.package->definition().scene3D);
    QCOMPARE(copy.package->runtimeProjection().value(QStringLiteral("scene3DResources")).toMap(), resources);
}

void ThemePackageTest::scenePartsRejectUnsafeDeclarations_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QVariant>("value");
    QTest::addColumn<QString>("code");
    QTest::newRow("script") << QStringLiteral("script") << QVariant("run.qml") << QStringLiteral("unknown-field");
    QTest::newRow("missing-mesh") << QStringLiteral("mesh") << QVariant("absent") << QStringLiteral("invalid-scene3d-resource");
    QTest::newRow("wrong-material") << QStringLiteral("material") << QVariant("mesh") << QStringLiteral("invalid-scene3d-resource");
    QTest::newRow("kind") << QStringLiteral("kind") << QVariant("physics") << QStringLiteral("invalid-scene3d-part");
    QTest::newRow("scope") << QStringLiteral("scope") << QVariant("desktop") << QStringLiteral("invalid-scene3d-part");
    QTest::newRow("undeclared-mechanism") << QStringLiteral("mechanism") << QVariant("split") << QStringLiteral("invalid-scene3d-part");
    QTest::newRow("stationary") << QStringLiteral("openPosition") << QVariant(QVariantList{0, 0, 0}) << QStringLiteral("invalid-scene3d-part");
    for (const QString &key : {QStringLiteral("pivot"), QStringLiteral("closedPosition"),
                               QStringLiteral("openPosition"), QStringLiteral("closedRotation"),
                               QStringLiteral("openRotation"), QStringLiteral("scale")})
    {
        QTest::newRow(qPrintable(key + "-size")) << key << QVariant(QVariantList{0, 1}) << QStringLiteral("invalid-bounds");
        QTest::newRow(qPrintable(key + "-bound")) << key << QVariant(QVariantList{0, 1001, 0}) << QStringLiteral("invalid-bounds");
        QTest::newRow(qPrintable(key + "-type")) << key << QVariant(QVariantList{0, "NaN", 0}) << QStringLiteral("invalid-bounds");
    }
    QTest::newRow("zero-scale") << QStringLiteral("scale") << QVariant(QVariantList{1, 0, 1}) << QStringLiteral("invalid-bounds");
}

void ThemePackageTest::scenePartsRejectUnsafeDeclarations()
{
    QFETCH(QString, key);
    QFETCH(QVariant, value);
    QFETCH(QString, code);
    QTemporaryDir root;
    QVERIFY(writeSceneFixture(root));
    auto manifest = sceneManifestFixture();
    auto capabilities = manifest[QStringLiteral("capabilities")].toObject();
    capabilities[QStringLiteral("presentationMechanisms")] = QJsonArray{"open", "shutter"};
    manifest[QStringLiteral("capabilities")] = capabilities;
    QJsonObject part{{"id", "lid"}, {"kind", "lid"}, {"mesh", "mesh"}, {"material", "metal"},
                     {"mechanism", "shutter"}, {"openPosition", QJsonArray{0, 0.2, 0}}};
    part[key] = QJsonValue::fromVariant(value);
    auto scene = manifest[QStringLiteral("scene3D")].toObject();
    scene[QStringLiteral("parts")] = QJsonArray{part};
    manifest[QStringLiteral("scene3D")] = scene;
    const auto result = ThemePackage::loadBytes(QJsonDocument(manifest).toJson(), root.path());
    QVERIFY(!result.isValid());
    QCOMPARE(result.primaryCode(), code);
}

void ThemePackageTest::scenePartsEnforceExpandedBudget()
{
    QTemporaryDir root;
    QVERIFY(writeSceneFixture(root));
    auto manifest = sceneManifestFixture();
    auto capabilities = manifest[QStringLiteral("capabilities")].toObject();
    capabilities[QStringLiteral("presentationMechanisms")] = QJsonArray{"shutter"};
    manifest[QStringLiteral("capabilities")] = capabilities;
    auto scene = manifest[QStringLiteral("scene3D")].toObject();
    QJsonObject part{{"id", "lid"}, {"kind", "lid"}, {"mesh", "mesh"}, {"material", "metal"},
                     {"mechanism", "shutter"}, {"openRotation", QJsonArray{90, 0, 0}}};
    const auto resultFor = [&](const QJsonValue &parts) {
        scene[QStringLiteral("parts")] = parts;
        manifest[QStringLiteral("scene3D")] = scene;
        return ThemePackage::loadBytes(QJsonDocument(manifest).toJson(), root.path());
    };
    QCOMPARE(resultFor(QJsonArray{part, part}).primaryCode(), QStringLiteral("duplicate-id"));
    QCOMPARE(resultFor(QJsonObject{}).primaryCode(), QStringLiteral("invalid-type"));
    QJsonArray parts;
    for (int i = 0; i <= ThemePackage::MaximumSceneParts; ++i)
    {
        part[QStringLiteral("id")] = QStringLiteral("part-%1").arg(i);
        parts.append(part);
    }
    QCOMPARE(resultFor(parts).primaryCode(), QStringLiteral("scene3d-resource-limit"));
    parts.removeLast();
    QVERIFY(resultFor(parts).isValid());
    auto mesh = sceneMeshFixture();
    const auto triangle = mesh[QStringLiteral("indexes")].toArray();
    QJsonArray indices;
    while (indices.size() < ThemePackage::MaximumSceneIndices)
        for (const auto &index : triangle) indices.append(index);
    mesh[QStringLiteral("indexes")] = indices;
    QVERIFY(writeBytes(root.filePath(QStringLiteral("mesh.json")), QJsonDocument(mesh).toJson()));
    QCOMPARE(resultFor(parts).primaryCode(), QStringLiteral("scene3d-resource-limit"));
}

// Every built-in decoration, as a package would carry it - its contour with
// its body's material, animations, folds and end room - passes the package
// checks: the checks know the whole vocabulary the renderers draw.
void ThemePackageTest::builtInDecorationsPassThePackageChecks()
{
    QFile catalogue(QFINDTESTDATA(QStringLiteral("../qml/ArchDock/Rendering/DecorationCatalogue.js")));
    QVERIFY(catalogue.open(QIODevice::ReadOnly));
    QString source = QString::fromUtf8(catalogue.readAll());
    source.replace(QStringLiteral(".pragma library"), QString());
    QJSEngine engine;
    const QJSValue text = engine.evaluate(QStringLiteral("(function() {\n") + source
                                          + QStringLiteral("\nreturn JSON.stringify(decorations)\n})()"));
    QVERIFY2(!text.isError(), qPrintable(text.toString()));
    const QJsonArray decorations = QJsonDocument::fromJson(text.toString().toUtf8()).array();
    QVERIFY(decorations.size() >= 160);
    const QString root = QFileInfo(fixturePath(QStringLiteral("valid-procedural.json"))).absolutePath();
    QStringList refused;
    for (const QJsonValue &value : decorations)
    {
        const QJsonObject decoration = value.toObject();
        QJsonObject contour = decoration.value(QStringLiteral("contour")).toObject();
        for (const QString key : {QStringLiteral("material"), QStringLiteral("animation"), QStringLiteral("folds"),
                                  QStringLiteral("room")})
            if (decoration.contains(key))
                contour.insert(key, decoration.value(key));
        const auto result = ThemePackage::loadBytes(manifestWithContour(contour), root);
        if (!result.isValid())
            refused << decoration.value(QStringLiteral("id")).toString() + QStringLiteral(": ") + diagnosticsText(result);
    }
    QVERIFY2(refused.isEmpty(), qPrintable(refused.join(QLatin1Char('\n'))));
}

void ThemePackageTest::contourMistakesAreRefused_data()
{
    QTest::addColumn<QByteArray>("contour");
    QTest::addColumn<QString>("pointer");
    QTest::newRow("unknown part member") << QByteArray(R"({"parts":[{"kind":"gem","sparkle":3}]})")
                                         << QStringLiteral("/contour/parts/0/sparkle");
    QTest::newRow("covers not yes or no") << QByteArray(R"({"parts":[{"kind":"box","covers":"all"}]})")
                                          << QStringLiteral("/contour/parts/0/covers");
    QTest::newRow("plasma not yes or no") << QByteArray(R"({"layers":[{"side":"middle","glow":"#2e8dff","plasma":2}]})")
                                          << QStringLiteral("/contour/layers/0/plasma");
    QTest::newRow("unknown launcher part") << QByteArray(R"({"parts":[{"kind":"icon","launcher":"menu"}]})")
                                           << QStringLiteral("/contour/parts/0/launcher");
    QTest::newRow("unknown gem cut") << QByteArray(R"({"parts":[{"kind":"gem","cut":"rose"}]})")
                                     << QStringLiteral("/contour/parts/0/cut");
    QTest::newRow("gleam out of range") << QByteArray(R"({"body":{"gleam":9}})") << QStringLiteral("/contour/body/gleam");
    QTest::newRow("unknown line kind") << QByteArray(R"({"lines":[{"kind":"laser"}]})")
                                       << QStringLiteral("/contour/lines/0/kind");
    QTest::newRow("material not a name") << QByteArray(R"({"material":{"id":"../etc/passwd"}})")
                                         << QStringLiteral("/contour/material/id");
    QTest::newRow("bad strip side") << QByteArray(R"({"layers":[{"side":"left"}]})")
                                    << QStringLiteral("/contour/layers/0/side");
    QTest::newRow("too many parts") << QByteArray(QByteArray(R"({"parts":[)") + QByteArray(R"({"kind":"box"},)").repeated(32)
                                                  + QByteArray(R"({"kind":"box"}]})")) << QStringLiteral("/contour/parts");
    QTest::newRow("strand not yes or no") << QByteArray(R"({"layers":[{"side":"middle","strand":"moss"}]})")
                                          << QStringLiteral("/contour/layers/0/strand");
    QTest::newRow("knots out of range") << QByteArray(R"({"parts":[{"kind":"branch","knots":7}]})")
                                        << QStringLiteral("/contour/parts/0/knots");
    QTest::newRow("a line of one point") << QByteArray(R"({"lines":[{"kind":"spiral","points":[[0,1]]}]})")
                                         << QStringLiteral("/contour/lines/0/points");
    QTest::newRow("unknown end") << QByteArray(R"({"ends":{"end":{"kind":"rooted"}}})") << QStringLiteral("/contour/ends/end/kind");
    QTest::newRow("unknown animation") << QByteArray(R"({"animation":[{"kind":"explode"}]})")
                                       << QStringLiteral("/contour/animation/0/kind");
}

void ThemePackageTest::contourMistakesAreRefused()
{
    QFETCH(QByteArray, contour);
    QFETCH(QString, pointer);
    const QString root = QFileInfo(fixturePath(QStringLiteral("valid-procedural.json"))).absolutePath();
    const auto result = ThemePackage::loadBytes(manifestWithContour(QJsonDocument::fromJson(contour).object()), root);
    QVERIFY(!result.isValid());
    bool found = false;
    for (const auto &diagnostic : result.diagnostics)
        found = found || diagnostic.jsonPointer == pointer;
    QVERIFY2(found, qPrintable(diagnosticsText(result)));
}

QTEST_GUILESS_MAIN(ThemePackageTest)

#include "ThemePackageTest.moc"
