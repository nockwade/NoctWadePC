#pragma once
#include <QDir>
#include <QFileInfo>

namespace Configs {
// Never move a live SQLite database or separate it from its WAL and SHM files.
inline QString profileDatabase(const QDir &dir) {
    const auto name = dir.absoluteFilePath(QStringLiteral("noctwade.db"));
    const auto legacy = dir.absoluteFilePath(QStringLiteral("throne.db"));
    return !QFileInfo::exists(name) && QFileInfo::exists(legacy) ? legacy : name;
}
inline QString statsDatabase(const QString &database) {
    const QFileInfo file(database);
    return file.dir().absoluteFilePath(file.fileName() == QStringLiteral("throne.db")
        ? QStringLiteral("throne_stats.db") : QStringLiteral("noctwade_stats.db"));
}
}
