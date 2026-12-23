#include "model/IconEntryIdentity.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using ArchDock::IconEntryIdentity;

class IconEntryIdentityTest final : public QObject
{
    Q_OBJECT

private slots:
    void pinnedAndRunningDesktopEntriesShareIdentity();
    void desktopIdentityWinsOverTransientApplicationIds();
    void identityChangesWhenTheDesktopEntryChanges();
    void freeEntriesUseCanonicalLocalUrlIdentity();
    void linkKeepsItsIdentityWhenItsTargetChanges();
    void unsafeAndEmptySourcesAreRejected();
};

void IconEntryIdentityTest::pinnedAndRunningDesktopEntriesShareIdentity()
{
    const QString pinned = IconEntryIdentity::forApplication(
        QStringLiteral("org.kde.dolphin.desktop"),
        QStringLiteral("/usr/share/applications/org.kde.dolphin.desktop"));
    const QString running = IconEntryIdentity::forApplication(
        QStringLiteral("org.kde.dolphin.desktop"),
        QStringLiteral("org.kde.dolphin.desktop"));

    QCOMPARE(pinned, QStringLiteral("desktop.org.kde.dolphin.desktop"));
    QCOMPARE(running, pinned);
    QVERIFY(IconEntryIdentity::isValid(pinned));
}

void IconEntryIdentityTest::desktopIdentityWinsOverTransientApplicationIds()
{
    const QString first = IconEntryIdentity::forApplication(
        QStringLiteral("wayland-transient-id"),
        QStringLiteral("org.example.Editor.desktop"));
    const QString second = IconEntryIdentity::forApplication(
        QStringLiteral("x11-transient-id"),
        QStringLiteral("/opt/share/applications/org.example.editor.desktop"));

    QCOMPARE(first, QStringLiteral("desktop.org.example.editor.desktop"));
    QCOMPARE(second, first);
}

void IconEntryIdentityTest::identityChangesWhenTheDesktopEntryChanges()
{
    const QString first = IconEntryIdentity::forApplication(
        QStringLiteral("same-runtime-id"),
        QStringLiteral("org.example.first.desktop"));
    const QString second = IconEntryIdentity::forApplication(
        QStringLiteral("same-runtime-id"),
        QStringLiteral("org.example.second.desktop"));

    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());
    QVERIFY(first != second);
}

void IconEntryIdentityTest::freeEntriesUseCanonicalLocalUrlIdentity()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("nested"))));
    QFile file(directory.filePath(QStringLiteral("nested/item.txt")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("identity\n");
    file.close();

    const QUrl direct = QUrl::fromLocalFile(file.fileName());
    const QUrl redundant = QUrl::fromLocalFile(
        directory.filePath(QStringLiteral("nested/../nested/item.txt")));
    const QString first = IconEntryIdentity::forFreeUrl(direct);
    const QString second = IconEntryIdentity::forFreeUrl(redundant);

    QVERIFY(first.startsWith(QStringLiteral("free.sha256-")));
    QCOMPARE(second, first);
    QCOMPARE(IconEntryIdentity::forApplication(
                 QStringLiteral("free-url:") +
                     QString::fromUtf8(direct.toEncoded())),
             first);
    QVERIFY(IconEntryIdentity::isValid(first));
}

// A Flatpak application's launcher is reached through a link that leads to
// another folder after every update.
void IconEntryIdentityTest::linkKeepsItsIdentityWhenItsTargetChanges()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString root = QFileInfo(directory.path()).canonicalFilePath();
    const auto launcherOf = [&root](const QString &version) {
        return root + QLatin1Char('/') + version + QStringLiteral("/app.desktop");
    };
    for (const QString &version : {QStringLiteral("one"), QStringLiteral("two")})
    {
        QVERIFY(QDir().mkpath(root + QLatin1Char('/') + version));
        QFile file(launcherOf(version));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Desktop Entry]\n");
    }
    const QString active = root + QStringLiteral("/active");
    QVERIFY(QFile::link(root + QStringLiteral("/one"), active));
    const QUrl link = QUrl::fromLocalFile(active + QStringLiteral("/app.desktop"));
    const QVariantMap entry{{QStringLiteral("appId"),
        QStringLiteral("free-url:") + QString::fromUtf8(link.toEncoded())}};

    const QString identity = IconEntryIdentity::forEntry(entry);
    QVERIFY(IconEntryIdentity::isValid(identity));
    QCOMPARE(IconEntryIdentity::formerForEntry(entry),
             IconEntryIdentity::forFreeUrl(QUrl::fromLocalFile(launcherOf(QStringLiteral("one")))));

    QVERIFY(QFile::remove(active));
    QVERIFY(QFile::link(root + QStringLiteral("/two"), active));
    QCOMPARE(IconEntryIdentity::forEntry(entry), identity);
    QCOMPARE(IconEntryIdentity::formerForEntry(entry),
             IconEntryIdentity::forFreeUrl(QUrl::fromLocalFile(launcherOf(QStringLiteral("two")))));

    // A file no link leads to has the one identity, and so has an application.
    const QUrl plain = QUrl::fromLocalFile(launcherOf(QStringLiteral("one")));
    QVERIFY(IconEntryIdentity::formerForEntry({{QStringLiteral("appId"),
        QStringLiteral("free-url:") + QString::fromUtf8(plain.toEncoded())}}).isEmpty());
    QVERIFY(IconEntryIdentity::formerForEntry({{QStringLiteral("appId"),
        QStringLiteral("org.kde.dolphin.desktop")}}).isEmpty());
}

void IconEntryIdentityTest::unsafeAndEmptySourcesAreRejected()
{
    QVERIFY(IconEntryIdentity::forApplication({}, {}).isEmpty());
    QVERIFY(IconEntryIdentity::forFreeUrl(
        QUrl(QStringLiteral("https://example.invalid/icon"))).isEmpty());
    QVERIFY(!IconEntryIdentity::isValid(QStringLiteral("free.file:///tmp/a")));
    QVERIFY(!IconEntryIdentity::isValid(QStringLiteral("desktop.bad key")));
}

QTEST_GUILESS_MAIN(IconEntryIdentityTest)

#include "IconEntryIdentityTest.moc"
