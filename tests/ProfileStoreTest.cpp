#include "persistence/ProfileStore.h"
#include "persistence/ConfigurationBackup.h"
#include "themes/ThemePackage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace ArchDock;

namespace
{
ProfileDefinition example()
{
    auto native = PanelDefinition::defaults("bottom", "Bottom", "bottom", true);
    native.visibility.visible = true;
    native.content.applicationIds = {"org.kde.kate.desktop"};
    native.content.urls = {"file:///tmp/example-folder"};
    native.content.entryOrder = native.content.knownEntryIds();
    native.surface.panelThemeId = "sci-fi-chassis-blue";
    native.iconStyle.styleReference = native.iconStyle.themeId = "metallic-blue";
    native.motion.iconProfile = "bounce";
    native.host.nativePanelId = 9;
    native.host.nativeDockAppletId = 10;
    native.host.nativeOwnershipToken = "live-token";
    native.host.nativeRecoveryState = "ready";
    native.settingsRevision = 23;
    native.presetOrigin = PanelPresetOrigin{"old-panel-preset", 4, "old-icon-preset", 2, true, true};
    native.extensions = {{"futureDurable", QVariantMap{{"option", true}}}};
    auto free = PanelDefinition::defaults("free-example", "Free", "free", false);
    free.visibility.visible = true;
    free.layout.pathType = "ring";
    free.layout.radius = 240;
    free.host.screenId = "output:DP-2";
    free.host.screenIndex = 1;
    free.placement.x = 200;
    free.placement.y = 300;
    return ProfileDefinition::capture("Current arrangement", {native.normalized(), free.normalized()});
}
bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
}

class ProfileStoreTest final : public QObject
{
    Q_OBJECT
private slots:
    void completeConfigurationRoundTrips()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileStore store(directory.filePath("profiles"));
        const auto profile = example();
        QString error;
        const auto saved = store.save(profile, &error);
        QVERIFY2(saved.has_value(), qPrintable(error));
        const auto restored = store.load(profile.id, &error);
        QVERIFY2(restored.has_value(), qPrintable(error));
        QVERIFY(*restored == profile);
        QCOMPARE(restored->panels.first().content, profile.panels.first().content);
        QCOMPARE(restored->panels.first().presetOrigin, profile.panels.first().presetOrigin);
        QCOMPARE(restored->panels.first().extensions, profile.panels.first().extensions);
        QCOMPARE(restored->panels.last().layout.radius, 240);
        QCOMPARE(restored->panels.last().host.screenId, QString("output:DP-2"));
        QCOMPARE(restored->panels.first().host.nativePanelId, -1);
        QVERIFY(restored->panels.first().host.nativeOwnershipToken.isEmpty());
        QCOMPARE(restored->panels.first().settingsRevision, quint64(0));
    }
    void barsStayBarsInAProfile()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        ProfileStore store(directory.filePath("profiles"));
        auto bar = PanelDefinition::defaults("panel-1", "Bar", "bottom", false);
        bar.visibility.visible = true;
        bar.host.edgeHost = "bar";
        auto plasma = PanelDefinition::defaults("panel-2", "Plasma's", "top", false);
        plasma.visibility.visible = true;
        const auto profile = ProfileDefinition::capture("Bars", {bar.normalized(), plasma.normalized()});
        QCOMPARE(profile.panels.first().host.edgeHost, QString("bar"));
        QString error;
        QVERIFY2(store.save(profile, &error).has_value(), qPrintable(error));
        const auto restored = store.load(profile.id, &error);
        QVERIFY2(restored.has_value(), qPrintable(error));
        QCOMPARE(restored->panels.first().host.edgeHost, QString("bar"));
        QCOMPARE(restored->panels.last().host.edgeHost, QString("plasma"));
    }
    void loadingDoesNotCreateOrApplyAnything()
    {
        QTemporaryDir directory;
        const QString root = directory.filePath("absent");
        ProfileStore store(root);
        QVERIFY(store.profiles().isEmpty());
        QVERIFY(!store.load("missing"));
        QVERIFY(!QFileInfo::exists(root));
        auto value = example().toVariantMap();
        auto panel = value["panels"].toList().first().toMap();
        panel.insert("hovered", true);
        value["panels"] = QVariantList{panel};
        QString error;
        QVERIFY(!ProfileDefinition::fromVariantMap(value, &error));
        QCOMPARE(error, QString("profile-runtime-state"));
        panel.remove("hovered");
        panel["nativeOwnershipToken"] = "foreign-token";
        value["panels"] = QVariantList{panel};
        QVERIFY(!ProfileDefinition::fromVariantMap(value, &error));
        QCOMPARE(error, QString("profile-live-host-association"));
    }
    void resourcesFallBackWithoutLosingStoredRequests()
    {
        const auto profile = example();
        QStringList diagnostics;
        const auto effective = profile.resolved({{}, {"plain-original"}, {"none"}}, &diagnostics);
        QVERIFY(effective.first().surface.panelThemeId.isEmpty());
        QCOMPARE(effective.first().surface.rendererTier, QString("procedural2d"));
        QCOMPARE(effective.first().iconStyle.styleReference, QString("plain-original"));
        QCOMPARE(effective.first().motion.iconProfile, QString("none"));
        QCOMPARE(diagnostics.size(), 4); // Native theme/style/motion and free default scale.
        QCOMPARE(profile.panels.first().surface.panelThemeId, QString("sci-fi-chassis-blue"));
        QCOMPARE(profile.panels.first().iconStyle.styleReference, QString("metallic-blue"));
        QVERIFY(profile.panels.first().presetOrigin.has_value());
        const auto resolved = profile.resolved(
            {{"sci-fi-chassis-blue"}, {"plain-original", "metallic-blue"}, {"bounce", "scale"}});
        QVERIFY(resolved == profile.panels);
    }
    void revisionsRejectStaleSave()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.path());
        const auto source = example();
        auto first = store.save(source);
        QVERIFY(first.has_value());
        first->name = "Renamed";
        const auto second = store.save(*first);
        QVERIFY(second.has_value());
        QCOMPARE(second->revision, 2);
        QString error;
        QVERIFY(!store.save(source, &error));
        QCOMPARE(error, QString("stale-profile-revision"));
        QCOMPARE(store.load(source.id)->name, QString("Renamed"));
    }
    void malformedVersionsAndDuplicatePanelsAreRejected()
    {
        auto value = example().toVariantMap();
        QString error;
        value["schemaVersion"] = 2;
        QVERIFY(!ProfileDefinition::fromVariantMap(value, &error));
        QCOMPARE(error, QString("unsupported-profile-version"));
        value["schemaVersion"] = 1;
        auto records = value["panels"].toList();
        records.append(records.first());
        value["panels"] = records;
        QVERIFY(!ProfileDefinition::fromVariantMap(value, &error));
        QCOMPARE(error, QString("duplicate-or-invalid-panel-id"));
        value = example().toVariantMap();
        value["panels"] = QVariantList{};
        QVERIFY(!ProfileDefinition::fromVariantMap(value));
        value = example().toVariantMap();
        value["revision"] = 1.5;
        QVERIFY(!ProfileDefinition::fromVariantMap(value));
        value = example().toVariantMap();
        value["execute"] = "touch /tmp/forbidden";
        QVERIFY(!ProfileDefinition::fromVariantMap(value));
    }
    void nestedLegacyPanelsUseExistingMigration()
    {
        auto value = example().toVariantMap();
        QVariantMap legacy{{"id", "legacy"}, {"name", "Legacy"}, {"edge", "bottom"},
            {"iconSize", 48}, {"contentAppIds", QStringList{"org.kde.kate.desktop"}}};
        value["panels"] = QVariantList{legacy};
        QString error;
        const auto profile = ProfileDefinition::fromVariantMap(value, &error);
        QVERIFY2(profile.has_value(), qPrintable(error));
        QCOMPARE(profile->panels.first().schemaVersion, 2);
        QCOMPARE(profile->panels.first().iconStyle.size, 48);
        QCOMPARE(profile->panels.first().segments.size(), 1);
    }
    void legacyRewriteBacksUpAndCanRestoreExactSource()
    {
        QTemporaryDir directory;
        auto value = example().toVariantMap();
        value["panels"] = QVariantList{QVariantMap{{"id", "legacy"}, {"name", "Legacy"},
            {"edge", "bottom"}, {"iconSize", 48}}};
        const auto bytes = QJsonDocument::fromVariant(value).toJson();
        const auto path = directory.filePath(value["id"].toString() + ".json");
        QVERIFY(writeBytes(path, bytes));
        ProfileStore store(directory.path()); QString error;
        const auto loaded = store.load(value["id"].toString(), &error);
        QVERIFY2(loaded.has_value(), qPrintable(error));
        ConfigurationBackup backup(directory.filePath(".config-backups"),
            {{"profiles", {directory.path(), true}}});
        QVERIFY(backup.backups().isEmpty());
        QFile original(path); QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), bytes); original.close();
        const auto saved = store.save(*loaded, &error);
        QVERIFY2(saved.has_value(), qPrintable(error));
        QCOMPARE(saved->revision, loaded->revision + 1);
        QCOMPARE(backup.backups().size(), 1);
        QVERIFY2(backup.restore(backup.backups().first(), &error), qPrintable(error));
        QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(), bytes); original.close();
        QCOMPARE(store.load(loaded->id)->panels.first().iconStyle.size, 48);
        QVERIFY(QDir(directory.filePath(".config-backups")).removeRecursively());
        QVERIFY(writeBytes(directory.filePath(".config-backups"), "blocked"));
        QVERIFY(!store.save(*loaded, &error)); QCOMPARE(error, QString("backup-root-unwritable"));
        QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(), bytes);
    }
    // 0.1.1-53 and -54 saved 3D panels with the AI-made "Modelled" icons
    // and "high" quality, in the flat look they remember too: such saved
    // profiles go back to "auto" and "medium" after one backup; others, and
    // files that cannot be read, are left as they are.
    void lightensOld3DDefaultsWithOneBackup()
    {
        QTemporaryDir directory;
        QString error;
        ProfileStore missing(directory.filePath("none"));
        QVERIFY2(missing.lightenLegacy3DDefaults(nullptr, &error), qPrintable(error));
        QVERIFY2(!QFileInfo::exists(directory.filePath("none")), "no folder is made for nothing");

        ProfileStore store(directory.path());
        const QVariantMap flatLook{{"scene3DIconRelief", "modelled"}, {"scene3DQuality", "high"}};
        const auto heavyPanel = PanelDefinition::fromLegacyMap({{"id", "ring"}, {"name", "Ring"},
            {"edge", "free"}, {"type", "launcher"}, {"layout", "ring"}, {"scene3DIconRelief", "modelled"},
            {"scene3DQuality", "high"}, {"previousFlatLook", flatLook}});
        QVERIFY(heavyPanel.has_value());
        const auto heavy = store.create("Heavy", {*heavyPanel}, &error);
        QVERIFY2(heavy.has_value(), qPrintable(error));
        const auto light = store.save(example(), &error);
        QVERIFY2(light.has_value(), qPrintable(error));
        QVERIFY(writeBytes(directory.filePath("broken.json"), "{"));

        QStringList lightened;
        QVERIFY2(store.lightenLegacy3DDefaults(&lightened, &error), qPrintable(error));
        QCOMPARE(lightened, QStringList{heavy->id});
        const auto after = store.load(heavy->id, &error);
        QVERIFY2(after.has_value(), qPrintable(error));
        QCOMPARE(after->revision, heavy->revision + 1);
        const auto record = after->panels.first().toPersistedMap();
        QCOMPARE(record.value("scene3DIconRelief").toString(), QString("auto"));
        QCOMPARE(record.value("scene3DQuality").toString(), QString("medium"));
        QCOMPARE(record.value("previousFlatLook").toMap().value("scene3DIconRelief").toString(), QString("auto"));
        QCOMPARE(record.value("surface2D").toMap().value("previousFlatLook").toMap()
                     .value("scene3DQuality").toString(), QString("medium"));
        QCOMPARE(store.load(light->id)->revision, light->revision);
        QFile broken(directory.filePath("broken.json"));
        QVERIFY(broken.open(QIODevice::ReadOnly));
        QCOMPARE(broken.readAll(), QByteArray("{"));
        ConfigurationBackup backup(directory.filePath(".config-backups"),
            {{"profiles", {directory.path(), true}}});
        QCOMPARE(backup.backups().size(), 1);

        // Nothing more to do a second time.
        lightened.clear();
        QVERIFY2(store.lightenLegacy3DDefaults(&lightened, &error), qPrintable(error));
        QVERIFY(lightened.isEmpty());
        QCOMPARE(backup.backups().size(), 1);
    }
    void corruptFilesRemainAndDoNotHideValidProfiles()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.path());
        const auto profile = example();
        QVERIFY(store.save(profile).has_value());
        QVERIFY(writeBytes(directory.filePath("broken.json"), "{"));
        auto future = profile.toVariantMap();
        future["schemaVersion"] = 99;
        const auto bytes = QJsonDocument::fromVariant(future).toJson();
        QVERIFY(writeBytes(directory.filePath("future.json"), bytes));
        QStringList diagnostics;
        QCOMPARE(store.profiles(&diagnostics).size(), 1);
        QCOMPARE(diagnostics.size(), 2);
        QFile retained(directory.filePath("future.json"));
        QVERIFY(retained.open(QIODevice::ReadOnly));
        QCOMPARE(retained.readAll(), bytes);
    }
    void unsafePathsAndUnwritableStoresFailClosed()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.path());
        QVERIFY(!store.load("../outside"));
        QVERIFY(!ProfileDefinition::validId(QStringLiteral("profile-safe\n")));
        const auto profile = example();
        const QString outside = directory.filePath("outside");
        QVERIFY(QDir().mkpath(outside));
        QVERIFY(QFile::link(outside, directory.filePath("linked")));
        ProfileStore linked(directory.filePath("linked/profiles"));
        QString error;
        QVERIFY(!linked.save(profile, &error));
        QCOMPARE(error, QString("unsafe-profile-root"));
        const QString obstruction = directory.filePath("file");
        QVERIFY(writeBytes(obstruction, "preserved"));
        ProfileStore blocked(obstruction + "/profiles");
        QVERIFY(!blocked.save(profile));
        QVERIFY(!QFileInfo::exists(obstruction + "/profiles"));
        const QString path = directory.filePath(profile.id + ".json");
        QVERIFY(QFile::link(obstruction, path));
        QVERIFY(!store.save(profile));
    }
    // The profiles' usual folder, and one a profile is exported to or imported
    // from, may lie behind a link: a home folder on another drive often does.
    void aFolderThatIsALinkIsFollowed()
    {
        QTemporaryDir directory;
        QVERIFY(QDir(directory.path()).mkdir("drive"));
        QVERIFY(QFile::link(directory.filePath("drive"), directory.filePath("linked")));
        const auto before = qgetenv("XDG_DATA_HOME");
        const auto restore = qScopeGuard([&before] {
            before.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", before);
        });
        qputenv("XDG_DATA_HOME", QFile::encodeName(directory.filePath("linked")));
        ProfileStore store;
        QString error;
        QStringList diagnostics;
        const auto created = store.create("Created", example().panels, &error);
        QVERIFY2(created.has_value(), qPrintable(error));
        QCOMPARE(store.profiles(&diagnostics).size(), 1);
        QCOMPARE(diagnostics, QStringList{});

        // Its artwork lies behind the link as well.
        const QString artwork = directory.filePath("linked/panel.svg");
        const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' width='2' height='2'/>";
        QVERIFY(writeBytes(artwork, svg));
        auto panels = example().panels;
        panels.first().surface.themeAsset = QUrl::fromLocalFile(artwork).toString();
        const auto dressed = store.create("Dressed", panels, &error);
        QVERIFY2(dressed.has_value(), qPrintable(error));
        const QString path = directory.filePath("linked/export.json");
        QVERIFY2(store.exportProfile(dressed->id, dressed->revision, path, &error), qPrintable(error));
        QVERIFY(QFileInfo::exists(directory.filePath("drive/export.json")));
        const auto imported = store.importProfile(path, "Imported", &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        QFile copied(QUrl(imported->panels.first().surface.themeAsset).toLocalFile());
        QVERIFY(copied.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(), svg);
        // A file that is a link itself is still no profile.
        QVERIFY(QFile::link(path, directory.filePath("linked/other.json")));
        QVERIFY(!store.importProfile(directory.filePath("linked/other.json"), {}, &error));
        QCOMPARE(error, QString("profile-file-not-regular"));
    }
    void crudPersistsAndRejectsStaleActions()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.filePath("profiles"));
        const auto created = store.create("Created", example().panels);
        QVERIFY(created);
        const auto renamed = store.rename(created->id, 1, "Renamed");
        QVERIFY(renamed);
        QCOMPARE(renamed->revision, 2);
        QString error;
        QVERIFY(!store.rename(created->id, 1, "Stale", &error));
        QCOMPARE(error, QString("stale-profile-revision"));
        QVERIFY(!store.remove(created->id, 1, &error));
        const auto copy = store.duplicate(renamed->id, 2, "Duplicate", &error);
        QVERIFY2(copy.has_value(), qPrintable(error));
        QVERIFY(copy->id != renamed->id);
        QCOMPARE(copy->revision, 1);
        QVERIFY(copy->panels == renamed->panels);
        QVERIFY(store.remove(renamed->id, 2, &error));
        QVERIFY(!store.load(renamed->id));
        QCOMPARE(ProfileStore(store.rootDirectory()).profiles().size(), 1);
        QVERIFY(store.load(copy->id));
    }
    void interchangeIsDataOnlyAndImportsNewIdentities()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.filePath("profiles"));
        auto source = example();
        source.panels.first().content.urls = {"https://example.invalid/inert"};
        source.panels.first().content.entryOrder = source.panels.first().content.knownEntryIds();
        const auto saved = store.save(source);
        QVERIFY(saved);
        const QString path = directory.filePath("export.json");
        QString error;
        QVERIFY2(store.exportProfile(saved->id, 1, path, &error), qPrintable(error));
        QVERIFY(!store.exportProfile(saved->id, 1, path, &error)); // No implicit overwrite.
        const auto imported = store.importProfile(path, "Imported", &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        QVERIFY(imported->id != source.id);
        QCOMPARE(imported->name, QString("Imported"));
        QCOMPARE(imported->revision, 1);
        QCOMPARE(imported->panels.first().content.urls, source.panels.first().content.urls);
        QCOMPARE(imported->panels.first().presetOrigin, source.panels.first().presetOrigin);
        for (qsizetype index = 0; index < imported->panels.size(); ++index)
        {
            const auto &panel = imported->panels.at(index);
            QVERIFY(panel.identity.id != source.panels.at(index).identity.id);
            QVERIFY(!panel.identity.builtIn);
            QCOMPARE(panel.host.nativePanelId, -1);
            QCOMPARE(panel.host.freeDockAppletId, -1);
            QCOMPARE(panel.settingsRevision, quint64(0));
        }
        QVERIFY(imported->panels.last().identity.id.startsWith("free-"));
    }
    void validatedArtworkTravelsInsideTheManagedPackage_data()
    {
        QTest::addColumn<QString>("filename");
        QTest::newRow("unicode-and-spaces") << QString::fromUtf8("panel artwork ē.svg");
        // Names a reference inside the package may not have.
        QTest::newRow("percent") << QString("panel%20artwork.svg");
        QTest::newRow("colon") << QString("Photo 10:22.svg");
        QTest::newRow("date") << QString("drawn-2026-12-28T10:22:33.svg");
        QTest::newRow("backslash") << QString("panel\\artwork.svg");
    }
    void validatedArtworkTravelsInsideTheManagedPackage()
    {
        QFETCH(QString, filename);
        QTemporaryDir directory;
        ProfileStore sourceStore(directory.filePath("source"));
        auto profile = example();
        const QString originalFixture = QFINDTESTDATA("fixtures/theme-v2/assets/surface.svg");
        QVERIFY(!originalFixture.isEmpty());
        const QString fixture = directory.filePath(filename);
        QVERIFY(QFile::copy(originalFixture, fixture));
        profile.panels.first().surface.themeAsset = QUrl::fromLocalFile(fixture).toString();
        profile.panels.first().surface.themeSource = profile.panels.first().surface.themeAsset;
        const QString manifest = QFINDTESTDATA("fixtures/theme-v2/valid-skinned2d-states.json");
        QVERIFY(!manifest.isEmpty());
        profile.panels.first().surface.themePackageManifest = QUrl::fromLocalFile(manifest).toString();
        profile.panels.first().iconStyle.perEntryOverrides["desktop.org.kde.kate.desktop"].customGlyph =
            profile.panels.first().surface.themeAsset;
        const auto saved = sourceStore.save(profile);
        QVERIFY(saved);
        const QString path = directory.filePath("artwork.json");
        QString error;
        QVERIFY2(sourceStore.exportProfile(saved->id, 1, path, &error), qPrintable(error));
        ProfileStore destination(directory.filePath("destination"));
        const auto imported = destination.importProfile(path, {}, &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        const auto &surface = imported->panels.first().surface;
        const QString asset = QUrl(surface.themeAsset).toLocalFile();
        QVERIFY(asset.startsWith(destination.rootDirectory() + "/assets/"));
        QVERIFY(QFileInfo::exists(asset));
        QVERIFY(QFileInfo::exists(QUrl(surface.themePackageManifest).toLocalFile()));
        QFile original(fixture), copied(asset);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QVERIFY(copied.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(), original.readAll());
        const auto glyph = imported->panels.first().iconStyle.perEntryOverrides.value("desktop.org.kde.kate.desktop").customGlyph;
        QVERIFY(QUrl(glyph).toLocalFile().startsWith(destination.rootDirectory() + "/assets/"));
    }
    void packedArtworkIsRefusedByNameOfItsPanel()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.filePath("profiles"));
        const QString artwork = directory.filePath("frame.svgz");
        QVERIFY(writeBytes(artwork, QByteArray::fromBase64("H4sIAAAAAAAC/23MSQqAMAxA0asUXGTXFHUh0vQy2gnqQBuMx1f3rv/j23ZFdW9lbwSJ+ZwRRUTLoI8asTfG4CtASV45EUygks8xMcEIzla/8G9SIZdC0JkQAJ39Hu4BmGlVEGsAAAA=")));
        auto profile = example();
        profile.panels.last().surface.themeSource = QUrl::fromLocalFile(artwork).toString();
        const auto saved = store.save(profile);
        QVERIFY(saved);
        const QString path = directory.filePath("packed.json");
        QString error;
        QVERIFY(!store.exportProfile(saved->id, 1, path, &error));
        QCOMPARE(error, QString("profile-artwork-packed:Free"));
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(!QFileInfo::exists(path + ".assets"));
    }
    void aBarsWidgetMayKeepALongText()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.filePath("profiles"));
        auto profile = example();
        QString error;
        const auto notes = [](qsizetype length) {
            return QVariantMap{{"org.example.notes", QVariantMap{{"text", QString(length, 'x')}}}};
        };
        profile.panels.first().content.barWidgetSettings = notes(200000);
        const auto saved = store.save(profile, &error);
        QVERIFY2(saved.has_value(), qPrintable(error));
        QCOMPARE(store.load(saved->id)->panels.first().content.barWidgetSettings, notes(200000));
        auto longer = example();
        longer.panels.first().content.barWidgetSettings = notes(1048577);
        QVERIFY(!store.save(longer, &error));
        QCOMPARE(error, QString("invalid-profile-shape"));
        // Every other text of a profile is a short one.
        auto elsewhere = example();
        elsewhere.panels.first().extensions = {{"futureDurable", QString(20000, 'x')}};
        QVERIFY(!store.save(elsewhere, &error));
        QCOMPARE(error, QString("invalid-profile-shape"));
    }
    void picturesOfAPanelAndItsStandsTravelWithTheProfile()
    {
        QTemporaryDir directory;
        const auto picture = [&directory](int width) {
            const QString path = directory.filePath("picture-" + QString::number(width) + ".svg");
            return writeBytes(path, "<svg xmlns='http://www.w3.org/2000/svg' width='" +
                QByteArray::number(width) + "' height='2'/>") ? QUrl::fromLocalFile(path).toString() : QString{};
        };
        const auto pictures = [](const ProfileDefinition &profile) {
            const auto &surface = profile.panels.first().surface;
            const auto look = surface.parameters2D.value("previousFlatLook").toMap();
            return QStringList{surface.picture, surface.parameters3D.value("pedestalPicture").toString(),
                surface.parameters3D.value("folderPedestalPicture").toString(), look.value("panelPicture").toString(),
                look.value("pedestalPicture").toString(), look.value("folderPedestalPicture").toString()};
        };
        auto profile = example();
        auto &surface = profile.panels.first().surface;
        surface.picture = picture(1);
        surface.parameters3D["pedestalPicture"] = picture(2);
        surface.parameters3D["folderPedestalPicture"] = picture(3);
        surface.parameters2D["previousFlatLook"] = QVariantMap{{"panelPicture", picture(4)},
            {"pedestalPicture", picture(5)}, {"folderPedestalPicture", picture(6)}, {"opacity", 0.5}};
        const auto originals = pictures(profile);
        QVERIFY(!originals.contains(QString{}));
        ProfileStore source(directory.filePath("source"));
        const auto saved = source.save(profile);
        QVERIFY(saved);
        QCOMPARE(pictures(*saved), originals);

        const QString path = directory.filePath("pictures.json");
        QString error;
        QVERIFY2(source.exportProfile(saved->id, saved->revision, path, &error), qPrintable(error));
        QFile exported(path);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        QVERIFY(!exported.readAll().contains(directory.path().toUtf8()));
        ProfileStore destination(directory.filePath("destination"));
        const auto imported = destination.importProfile(path, {}, &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        const auto copies = pictures(*imported);
        for (qsizetype index = 0; index < copies.size(); ++index)
        {
            const QString copy = QUrl(copies.at(index)).toLocalFile();
            QVERIFY2(copy.startsWith(destination.rootDirectory() + "/assets/"), qPrintable(copies.at(index)));
            QFile original(QUrl(originals.at(index)).toLocalFile()), copied(copy);
            QVERIFY(original.open(QIODevice::ReadOnly));
            QVERIFY(copied.open(QIODevice::ReadOnly));
            QCOMPARE(copied.readAll(), original.readAll());
        }
        QCOMPARE(imported->panels.first().surface.parameters2D.value("previousFlatLook").toMap().value("opacity").toDouble(), 0.5);

        // A picture whose file is gone is exported as none.
        QVERIFY(QFile::remove(QUrl(originals.first()).toLocalFile()));
        QVERIFY(QFile::remove(QUrl(originals.last()).toLocalFile()));
        const QString partial = directory.filePath("partial.json");
        QVERIFY2(source.exportProfile(saved->id, saved->revision, partial, &error), qPrintable(error));
        const auto partialImport = destination.importProfile(partial, {}, &error);
        QVERIFY2(partialImport.has_value(), qPrintable(error));
        auto expected = copies;
        expected.first().clear();
        expected.last().clear();
        QCOMPARE(pictures(*partialImport), expected);

        // A file that names pictures by their place on a computer is imported
        // without them.
        const QString absolute = directory.filePath("absolute.json");
        QVERIFY(writeBytes(absolute, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
        const auto withoutPictures = destination.importProfile(absolute, {}, &error);
        QVERIFY2(withoutPictures.has_value(), qPrintable(error));
        QCOMPARE(pictures(*withoutPictures), QStringList(6, QString{}));

        // A picture outside the package is refused.
        profile.panels.first().surface.picture = "profile-asset:../picture-2.svg";
        const QString escaping = directory.filePath("escaping.json");
        QVERIFY(QDir().mkpath(escaping + ".assets"));
        QVERIFY(writeBytes(escaping, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
        QVERIFY(!destination.importProfile(escaping, {}, &error));
        QCOMPARE(error, QString("unsafe-profile-asset-reference"));
    }
    // An icon's own picture never stops an export: a link is followed, and one
    // that is gone or may not travel leaves the icon as its application has it.
    void iconPicturesThatCannotTravelAreLeftOut()
    {
        QTemporaryDir directory;
        const QString real = directory.filePath("real.svg");
        const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' width='2' height='2'/>";
        QVERIFY(writeBytes(real, svg));
        QVERIFY(QFile::link(real, directory.filePath("link.svg")));
        QVERIFY(writeBytes(directory.filePath("packed.svgz"), "compressed"));
        QVERIFY(writeBytes(directory.filePath("unsafe.svg"),
            "<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'><script>alert(1)</script></svg>"));
        const auto address = [&directory](const char *name) {
            return QUrl::fromLocalFile(directory.filePath(QString::fromLatin1(name))).toString();
        };
        auto profile = example();
        auto &overrides = profile.panels.first().iconStyle.perEntryOverrides;
        overrides["desktop.link.desktop"].customGlyph = address("link.svg");
        overrides["desktop.path.desktop"].customGlyph = real;
        overrides["desktop.named.desktop"].customGlyph = "utilities-terminal";
        overrides["desktop.gone.desktop"].customGlyph = address("gone.png");
        overrides["desktop.packed.desktop"].customGlyph = address("packed.svgz");
        // Twice: a picture that was refused once is refused again.
        overrides["desktop.unsafe-a.desktop"].customGlyph = address("unsafe.svg");
        overrides["desktop.unsafe-b.desktop"].customGlyph = address("unsafe.svg");
        overrides["desktop.remote.desktop"].customGlyph = "https://example.invalid/icon.png";
        overrides["desktop.labelled.desktop"].customGlyph = address("gone.png");
        overrides["desktop.labelled.desktop"].customLabel = "Mine";
        ProfileStore source(directory.filePath("source"));
        const auto saved = source.save(profile);
        QVERIFY(saved);
        QCOMPARE(saved->panels.first().iconStyle.perEntryOverrides.size(), qsizetype(9));

        const QString path = directory.filePath("icons.json");
        QString error;
        QVERIFY2(source.exportProfile(saved->id, saved->revision, path, &error), qPrintable(error));
        QCOMPARE(source.load(saved->id), saved);
        QFile exported(path);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        QVERIFY(!exported.readAll().contains(directory.path().toUtf8()));

        ProfileStore destination(directory.filePath("destination"));
        const auto imported = destination.importProfile(path, {}, &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        const auto &icons = imported->panels.first().iconStyle.perEntryOverrides;
        QCOMPARE(icons.keys(), QStringList({"desktop.labelled.desktop", "desktop.link.desktop",
                                            "desktop.named.desktop", "desktop.path.desktop"}));
        QVERIFY(icons["desktop.labelled.desktop"].customGlyph.isEmpty());
        QCOMPARE(icons["desktop.labelled.desktop"].customLabel, QString("Mine"));
        QCOMPARE(icons["desktop.named.desktop"].customGlyph, QString("utilities-terminal"));
        for (const char *key : {"desktop.link.desktop", "desktop.path.desktop"})
        {
            QFile copy(QUrl(icons[QString::fromLatin1(key)].customGlyph).toLocalFile());
            QVERIFY2(copy.fileName().startsWith(destination.rootDirectory() + "/assets/"), key);
            QVERIFY(copy.open(QIODevice::ReadOnly));
            QCOMPARE(copy.readAll(), svg);
        }
    }
    // Three large photos, 36 MiB together, travel with the profile.
    void largePhotosTravelWithTheProfile()
    {
        QTemporaryDir directory;
        constexpr qint64 photoBytes = 12 * 1024 * 1024;
        const auto photo = [&directory](const QByteArray &name) {
            const QString path = directory.filePath(QString::fromLatin1(name) + ".png");
            return writeBytes(path, name) && QFile::resize(path, photoBytes)
                ? QUrl::fromLocalFile(path).toString() : QString{};
        };
        auto profile = example();
        auto &surface = profile.panels.first().surface;
        surface.picture = photo("panel");
        surface.parameters3D["pedestalPicture"] = photo("stand");
        surface.parameters3D["folderPedestalPicture"] = photo("folder");
        ProfileStore source(directory.filePath("source"));
        const auto saved = source.save(profile);
        QVERIFY(saved);
        const QString path = directory.filePath("photos.json");
        QString error;
        QVERIFY2(source.exportProfile(saved->id, saved->revision, path, &error), qPrintable(error));
        ProfileStore destination(directory.filePath("destination"));
        const auto imported = destination.importProfile(path, {}, &error);
        QVERIFY2(imported.has_value(), qPrintable(error));
        const auto &copied = imported->panels.first().surface;
        for (const QString &picture : {copied.picture, copied.parameters3D.value("pedestalPicture").toString(),
                                       copied.parameters3D.value("folderPedestalPicture").toString()})
        {
            const QString file = QUrl(picture).toLocalFile();
            QVERIFY2(file.startsWith(destination.rootDirectory() + "/assets/"), qPrintable(picture));
            QCOMPARE(QFileInfo(file).size(), photoBytes);
        }
    }
    void importsRejectEscapingPathsAndLinks()
    {
        QTemporaryDir directory;
        ProfileStore store(directory.filePath("profiles"));
        const QString path = directory.filePath("import.json");
        const QString assets = path + ".assets";
        QVERIFY(QDir().mkpath(assets));
        auto profile = example();
        QString error;
        for (const QString &unsafe : {QString("file:///etc/passwd"), QString("https://example.invalid/a.svg"),
            QString("profile-asset:../outside.svg"), QString("profile-asset:/etc/passwd"),
            QString("profile-asset:%2e%2e/outside.svg")})
        {
            profile.panels.first().surface.themeAsset = unsafe;
            QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
            QVERIFY(!store.importProfile(path, {}, &error));
            QVERIFY(!error.isEmpty());
        }
        const QString outside = directory.filePath("outside.svg");
        QVERIFY(writeBytes(outside, "<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'/>"));
        QVERIFY(QFile::link(outside, assets + "/linked.svg"));
        profile.panels.first().surface.themeAsset = "profile-asset:linked.svg";
        QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
        QVERIFY(!store.importProfile(path, {}, &error));
        QVERIFY(store.profiles().isEmpty());
    }
    void rejectedImportsCleanOnlyNewArtwork_data()
    {
        QTest::addColumn<QString>("failure");
        QTest::newRow("full-store") << QString("limit");
        QTest::newRow("later-invalid-asset") << QString("asset");
        QTest::newRow("real-final-save-failure") << QString("save");
        QTest::newRow("shared-artwork-and-new-asset") << QString("shared");
    }
    void rejectedImportsCleanOnlyNewArtwork()
    {
        QFETCH(QString, failure);
        QTemporaryDir directory;
        const QString path = directory.filePath("import.json"), assets = path + ".assets";
        QVERIFY(QDir().mkpath(assets));
        QVERIFY(writeBytes(assets + "/first.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='2' height='2'/>") );
        QVERIFY(writeBytes(assets + "/second.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='3' height='3'/>") );
        ProfileStore store(directory.filePath("profiles"));
        const QString managed = store.rootDirectory() + "/assets";
        QVERIFY(QDir().mkpath(managed));
        auto profile = example();
        profile.panels.first().surface.themeAsset = "profile-asset:first.svg";
        std::optional<ProfileDefinition> shared;
        QByteArray sharedBytes;
        QString sharedAsset;
        if (failure == "shared")
        {
            QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
            shared = store.importProfile(path); QVERIFY(shared);
            sharedAsset = QUrl(shared->panels.first().surface.themeAsset).toLocalFile();
            QFile file(sharedAsset); QVERIFY(file.open(QIODevice::ReadOnly)); sharedBytes = file.readAll();
            profile.panels.first().surface.themeSource = "profile-asset:second.svg";
            profile.panels.first().surface.themePreview = "file:///untrusted.svg";
        }
        else if (failure == "asset") profile.panels.first().surface.themeSource = "file:///untrusted.svg";
        if (failure == "limit")
        {
            for (int index = 0; index < ProfileStore::MaximumProfiles; ++index)
            {
                auto existing = example(); existing.id = "profile-fixture-" + QString::number(index);
                QVERIFY(writeBytes(store.rootDirectory() + '/' + existing.id + ".json",
                    QJsonDocument::fromVariant(existing.toVariantMap()).toJson()));
            }
        }
        QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
        const auto before = QDir(managed).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        const auto permissions = QFile::permissions(store.rootDirectory());
        const auto restore = qScopeGuard([&] { QFile::setPermissions(store.rootDirectory(), permissions); });
        if (failure == "save")
            QVERIFY(QFile::setPermissions(store.rootDirectory(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QString code;
        QVERIFY(!store.importProfile(path, {}, &code));
        QVERIFY(!code.isEmpty());
        QCOMPARE(QDir(managed).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), before);
        if (failure == "limit") QCOMPARE(code, QString("profile-store-limit"));
        if (failure == "save") QCOMPARE(code, QString("profile-store-unwritable"));
        if (shared)
        {
            QCOMPARE(store.load(shared->id), shared);
            QFile file(sharedAsset); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), sharedBytes);
            const auto package = ThemePackage::load(QFileInfo(sharedAsset).absolutePath() + "/archdock-theme.json");
            QVERIFY(package.isValid()); QCOMPARE(package.package->primarySurfacePath(), sharedAsset);
        }
        QVERIFY(QFile::setPermissions(store.rootDirectory(), permissions));
        if (failure != "limit")
        {
            profile.panels.first().surface.themeSource.clear(); profile.panels.first().surface.themePreview.clear();
            QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
            const auto imported = store.importProfile(path, {}, &code);
            QVERIFY2(imported.has_value(), qPrintable(code));
            QCOMPARE(store.load(imported->id), imported);
            QVERIFY(QFileInfo(QUrl(imported->panels.first().surface.themeAsset).toLocalFile()).isFile());
        }
    }
    void importCleanupFailureAndAdoptedResourcesAreExplicit_data()
    {
        QTest::addColumn<QString>("boundary");
        QTest::newRow("cleanup-permission-failure") << QString("remove");
        QTest::newRow("another-durable-owner") << QString("adopt");
        QTest::newRow("another-durable-owner-of-a-picture") << QString("adopt-picture");
        QTest::newRow("uncertain-durable-owner") << QString("uncertain");
    }
    void importCleanupFailureAndAdoptedResourcesAreExplicit()
    {
        QFETCH(QString, boundary);
        QTemporaryDir directory;
        const QString path = directory.filePath("import.json");
        QVERIFY(QDir().mkpath(path + ".assets"));
        QVERIFY(writeBytes(path + ".assets/asset.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='2' height='2'/>") );
        auto profile = example(); profile.panels.first().surface.themeAsset = "profile-asset:asset.svg";
        QVERIFY(writeBytes(path, QJsonDocument::fromVariant(profile.toVariantMap()).toJson()));
        ProfileStore store(directory.filePath("profiles"));
        const QString assets = store.rootDirectory() + "/assets";
        QVERIFY(QDir().mkpath(assets));
        const auto rootPermissions = QFile::permissions(store.rootDirectory()), assetPermissions = QFile::permissions(assets);
        const auto restore = qScopeGuard([&] {
            QFile::setPermissions(store.rootDirectory(), rootPermissions); QFile::setPermissions(assets, assetPermissions);
        });
        bool controlled = false;
        QString published, ownerId;
        store.setImportCheckpoint([&] {
            const auto entries = QDir(assets).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (entries.size() != 1) return;
            published = assets + '/' + entries.first();
            if (boundary.startsWith("adopt"))
            {
                auto owner = example(); ownerId = owner.id;
                auto &surface = owner.panels.first().surface;
                (boundary == "adopt" ? surface.themeAsset : surface.picture) =
                    QUrl::fromLocalFile(published + "/asset.svg").toString();
                if (!store.save(owner)) return;
            }
            if (boundary == "uncertain" && !writeBytes(store.rootDirectory() + "/broken.json", "{")) return;
            if (boundary == "remove" && !QFile::setPermissions(assets, QFileDevice::ReadOwner | QFileDevice::ExeOwner)) return;
            controlled = QFile::setPermissions(store.rootDirectory(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        });
        QString code;
        QVERIFY(!store.importProfile(path, {}, &code)); QVERIFY(controlled);
        QVERIFY2(code.startsWith("profile-import-cleanup-failed:profile-store-unwritable:"), qPrintable(code));
        QVERIFY(code.contains(published)); QVERIFY(QFileInfo::exists(published));
        if (boundary.startsWith("adopt"))
        {
            const auto owner = store.load(ownerId); QVERIFY(owner);
            const auto &surface = owner->panels.first().surface;
            QVERIFY(QFileInfo(QUrl(boundary == "adopt" ? surface.themeAsset : surface.picture).toLocalFile()).isFile());
            QVERIFY(ThemePackage::load(published + "/archdock-theme.json").isValid());
            QCOMPARE(store.profiles().size(), 1);
        }
        if (boundary == "uncertain")
        {
            QFile file(store.rootDirectory() + "/broken.json");
            QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("{"));
            QVERIFY(ThemePackage::load(published + "/archdock-theme.json").isValid());
        }
    }
    void executableArtworkIsRejectedWithoutPartialExport()
    {
        QTemporaryDir directory;
        const QString source = directory.filePath("unsafe.svg");
        QVERIFY(writeBytes(source, "<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'><script>alert(1)</script></svg>"));
        auto profile = example();
        profile.panels.first().surface.themeAsset = QUrl::fromLocalFile(source).toString();
        ProfileStore store(directory.filePath("profiles"));
        QVERIFY(store.save(profile));
        const QString path = directory.filePath("export.json");
        QString error;
        QVERIFY(!store.exportProfile(profile.id, 1, path, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(!QFileInfo::exists(path + ".assets"));
        QVERIFY(store.load(profile.id));
    }
};
QTEST_GUILESS_MAIN(ProfileStoreTest)
#include "ProfileStoreTest.moc"
