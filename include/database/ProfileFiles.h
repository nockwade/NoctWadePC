#pragma once
#include "Origin.hpp"
#include <QDir>
#include <QFileInfo>

namespace Configs {
// Never move a live SQLite database or separate it from its WAL and SHM files.
inline QString profileDatabase(const QDir &dir) {
    const auto name = dir.absoluteFilePath(QStringLiteral("noctwade.db"));
    const auto legacy = dir.absoluteFilePath(QLatin1String(Origin::database));
    return !QFileInfo::exists(name) && QFileInfo::exists(legacy) ? legacy : name;
}
inline QString statsDatabase(const QString &database) {
    const QFileInfo file(database);
    return file.dir().absoluteFilePath(file.fileName() == QLatin1String(Origin::database)
        ? QString::fromLatin1(Origin::stats) : QStringLiteral("noctwade_stats.db"));
}
}
