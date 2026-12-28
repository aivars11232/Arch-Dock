#pragma once

#include "../model/PanelDefinition.h"

// What an interrupted preset audition left on the desktop, written before
// the desktop is touched so the next start can put it back.
namespace ArchDock
{
struct PresetPreviewRecord
{
    QString sessionId;
    QString kind;
    QString panelId;
    QString hostKind;
    QString phase = QStringLiteral("PREPARING");
    bool temporary = false;
    QString previewToken;
    QString managedToken;
    int containmentId = -1;
    int appletId = -1;
    PanelDefinition snapshot;
    QVariantMap hostState;

    [[nodiscard]] QVariantMap toVariantMap() const;
    [[nodiscard]] static std::optional<PresetPreviewRecord> fromVariantMap(
        const QVariantMap &value);
    bool operator==(const PresetPreviewRecord &) const = default;
};

// A write-ahead cleanup record, never a source of active preset values.
class PresetPreviewRecovery final
{
public:
    // As much as a whole profile may hold: a panel that can be saved in one
    // can be tried with a preset, however many icons and widgets it has.
    static constexpr int MaximumBytes = 4194304;
    [[nodiscard]] static QString defaultPath();
    explicit PresetPreviewRecovery(QString filePath = defaultPath());
    [[nodiscard]] QString filePath() const;
    // Missing file: no record and no error. Invalid file: error and retain it.
    [[nodiscard]] std::optional<PresetPreviewRecord> load(QString *errorCode = nullptr) const;
    [[nodiscard]] bool save(const PresetPreviewRecord &record, QString *errorCode = nullptr) const;
    [[nodiscard]] bool clear(QString *errorCode = nullptr) const;
private:
    QString m_filePath;
};
}
