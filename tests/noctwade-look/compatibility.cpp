#include "include/database/ProfileFiles.h"
#include <QFile>
#include <QTemporaryDir>

int main() {
    QTemporaryDir tmp;
    if (!tmp.isValid()) return 1;
    const QDir dir(tmp.path());
    const auto current = dir.filePath("noctwade.db");
    const auto old = dir.filePath(QLatin1String(Origin::database));
    if (current == old || Configs::profileDatabase(dir) != current) return 2;
    if (!QFile(old).open(QIODevice::WriteOnly) || Configs::profileDatabase(dir) != old) return 3;
    if (Configs::statsDatabase(old) != dir.filePath(QLatin1String(Origin::stats))) return 4;
    if (!QFile(current).open(QIODevice::WriteOnly) || Configs::profileDatabase(dir) != current) return 5;
    if (!QFile::exists(old) || Configs::statsDatabase(current) != dir.filePath("noctwade_stats.db")) return 6;
    if (!Origin::isLink(u"noctwade://route/xyz", u"route/") || !Origin::isLink(u"NOCTWADE://add/abc")) return 7;
    if (!Origin::isLink(QString::fromLatin1(Origin::profilePrefix) + "abc", u"add/")) return 8;
    if (Origin::isLink(u"noctwadex://add/abc") || Origin::isLink(u"https://noctwade://add/abc") ||
        Origin::isLink(u"noctwade://routeevil/xyz", u"route/") || Origin::isLink(u"noctwade:/route/xyz")) return 9;
    return 0;
}
