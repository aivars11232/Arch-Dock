#include "persistence/PanelNumberStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <optional>

namespace ArchDock
{
namespace
{
constexpr auto kFileName = "panel-numbers.json";

QString key(PanelNumberStore::Kind kind)
{
    return kind == PanelNumberStore::Kind::Free ? QStringLiteral("free") : QStringLiteral("panel");
}

void fail(QString *message, const QString &text)
{
    if (message) *message = text;
}

// "free-12" or "panel-12": one to nine digits, the first not 0, with no
// letter, digit, "-" or "_" glued on either side. Trial panels (free-x…),
// imported ones (free-p…), owner tokens (archdock-free-…) and the built-in
// names never match.
const QRegularExpression &pattern(PanelNumberStore::Kind kind)
{
    static const QRegularExpression free(
        QStringLiteral("(?<![A-Za-z0-9_-])free-([1-9][0-9]{0,8})(?![A-Za-z0-9_-])"));
    static const QRegularExpression panel(
        QStringLiteral("(?<![A-Za-z0-9_-])panel-([1-9][0-9]{0,8})(?![A-Za-z0-9_-])"));
    return kind == PanelNumberStore::Kind::Free ? free : panel;
}

// The saved numbers, or nothing when the file is there but cannot be
// trusted (then `problem` says why). A missing file reads as no numbers.
std::optional<QJsonObject> readNumbers(const QString &path, QString *problem)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) return QJsonObject{};
    if (info.isSymLink() || !info.isFile() || info.size() > PanelNumberStore::MaximumFileBytes)
    {
        fail(problem, QStringLiteral("panel-numbers-file-unsafe"));
        return std::nullopt;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        fail(problem, QStringLiteral("panel-numbers-file-unreadable"));
        return std::nullopt;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
    {
        fail(problem, QStringLiteral("panel-numbers-file-invalid"));
        return std::nullopt;
    }
    return document.object();
}

// A whole number from 0 to Highest, or nothing.
std::optional<qint64> wholeNumber(const QJsonValue &value)
{
    if (!value.isDouble()) return std::nullopt;
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < 0 || number > double(PanelNumberStore::Highest) ||
        std::floor(number) != number)
    {
        return std::nullopt;
    }
    return qint64(number);
}
}

QString PanelNumberStore::defaultFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

PanelNumberStore::PanelNumberStore(QString folder)
    : m_folder(QFileInfo(folder).absoluteFilePath())
{
}

QString PanelNumberStore::path() const
{
    return QDir(m_folder).filePath(QString::fromLatin1(kFileName));
}

qint64 PanelNumberStore::numberOf(const QString &id, Kind kind)
{
    const QRegularExpressionMatch match = pattern(kind).match(id);
    if (!match.hasMatch() || match.capturedStart() != 0 || match.capturedEnd() != id.size()) return 0;
    return match.captured(1).toLongLong();
}

qint64 PanelNumberStore::highestIn(const QByteArray &text, Kind kind)
{
    qint64 highest = 0;
    QRegularExpressionMatchIterator matches = pattern(kind).globalMatch(QString::fromUtf8(text));
    while (matches.hasNext())
        highest = std::max(highest, matches.next().captured(1).toLongLong());
    return highest;
}

qint64 PanelNumberStore::saved(Kind kind, QString *problem) const
{
    const std::optional<QJsonObject> numbers = readNumbers(path(), problem);
    if (!numbers) return 0;
    const QJsonValue value = numbers->value(key(kind));
    if (value.isUndefined()) return 0;
    const std::optional<qint64> number = wholeNumber(value);
    if (!number)
    {
        fail(problem, QStringLiteral("panel-numbers-file-invalid"));
        return 0;
    }
    return *number;
}

qint64 PanelNumberStore::found(Kind kind, QStringList *skipped) const
{
    qint64 highest = 0;
    int read = 0;
    const auto skip = [skipped](const QString &file, const char *why)
    {
        if (skipped) skipped->append(file + QStringLiteral(" (") + QLatin1String(why) + QLatin1Char(')'));
    };
    const auto search = [&](const QString &file)
    {
        const QFileInfo info(file);
        if (info.isSymLink()) return skip(file, "a link");
        if (!info.isFile()) return;
        if (info.size() > MaximumFileBytes) return skip(file, "too big");
        if (read >= MaximumFilesSearched) return skip(file, "past the file limit");
        QFile opened(file);
        if (!opened.open(QIODevice::ReadOnly)) return skip(file, "unreadable");
        ++read;
        highest = std::max(highest, highestIn(opened.readAll(), kind));
    };
    const auto jsonFiles = [](const QString &folder)
    {
        return QDir(folder).entryInfoList({QStringLiteral("*.json")}, QDir::Files | QDir::Hidden | QDir::System,
                                          QDir::Name);
    };
    const QDir data(m_folder);
    // The data folder's own files: the removed panels, the journals and the
    // copy a profile apply keeps of its journal.
    for (const QFileInfo &info : jsonFiles(data.path()))
        if (info.fileName() != QLatin1String(kFileName)) search(info.filePath());
    for (const QFileInfo &info : jsonFiles(data.filePath(QStringLiteral("profiles"))))
        search(info.filePath());
    // Configuration backups keep the settings file and the profiles; their
    // presets and themes hold no panel's record.
    const QDir backups(data.filePath(QStringLiteral("config-backups")));
    for (const QFileInfo &backup : backups.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name))
    {
        if (backup.isSymLink())
        {
            skip(backup.filePath(), "a link");
            continue;
        }
        const QDir files(QDir(backup.filePath()).filePath(QStringLiteral("files")));
        search(files.filePath(QStringLiteral("settings/settings.conf")));
        for (const QFileInfo &info : jsonFiles(files.filePath(QStringLiteral("profiles"))))
            search(info.filePath());
    }
    // A panel's imported themes and drawn looks are kept under its id.
    const QDir themes(data.filePath(QStringLiteral("themes")));
    for (const QString &name : themes.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden))
        highest = std::max(highest, numberOf(name, kind));
    return highest;
}

bool PanelNumberStore::raise(Kind kind, qint64 number, QString *error) const
{
    if (number < 0 || number > Highest)
    {
        fail(error, QStringLiteral("panel-number-out-of-range"));
        return false;
    }
    QString problem;
    const std::optional<QJsonObject> read = readNumbers(path(), &problem);
    // Only numbers that can be trusted are kept; a broken file is written anew.
    QJsonObject numbers;
    for (const Kind each : {Kind::Free, Kind::Panel})
    {
        if (!read) break;
        if (const std::optional<qint64> value = wholeNumber(read->value(key(each))))
            numbers.insert(key(each), QJsonValue(*value));
    }
    const qint64 current = wholeNumber(numbers.value(key(kind))).value_or(0);
    if (read && number <= current && numbers == *read) return true;
    numbers.insert(key(kind), QJsonValue(std::max(current, number)));
    if (!QDir().mkpath(m_folder))
    {
        fail(error, QStringLiteral("panel-numbers-folder-unwritable"));
        return false;
    }
    // The file is written in place of a link, never through it.
    if (QFileInfo(path()).isSymLink() && !QFile::remove(path()))
    {
        fail(error, QStringLiteral("panel-numbers-file-unsafe"));
        return false;
    }
    QSaveFile file(path());
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(QJsonDocument(numbers).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
    {
        fail(error, QStringLiteral("panel-numbers-file-unwritable"));
        return false;
    }
    return true;
}
}
