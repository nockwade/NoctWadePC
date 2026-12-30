#pragma once
#include <QString>
#include <QUrl>
#include <QRegularExpression>

namespace Noctwade {
// Strip paths and credentials before a value can reach a rule or its label.
// IP/CIDR validation belongs to RouteRule::check_value, as in the full editor.
inline QString quickRouteValue(const QString &attribute,QString input) {
    input=input.trimmed();
    if (attribute=="ip_cidr") return input;
    if (attribute=="process_name") {
        if (input.startsWith('"') && input.endsWith('"')) input=input.mid(1,input.size()-2);
        const auto exe=input.replace('\\','/').section('/',-1);
        static const QRegularExpression valid(R"rx(^[^<>:"/\\|?*\x00-\x1f]+\.exe$)rx",QRegularExpression::CaseInsensitiveOption);
        return valid.match(exe).hasMatch() ? exe : QString();
    }
    if (attribute!="domain_suffix") return {};
    if (input.startsWith("*.")) input.remove(0,2);
    const QUrl url(input.contains("://") ? input : "https://"+input,QUrl::StrictMode);
    if (!url.isValid() || !url.userInfo().isEmpty() || (url.scheme()!="http" && url.scheme()!="https")) return {};
    auto host=QString::fromLatin1(QUrl::toAce(url.host())).toLower();
    if (host.endsWith('.')) host.chop(1);
    static const QRegularExpression valid(R"(^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,62}$)");
    return host.size()<=253 && valid.match(host).hasMatch() ? host : QString();
}

struct RoutePreset {
    QString resource, title, detail;
};
inline const RoutePreset routePresets[] = {
    {"Bypass_Local", "Домашняя сеть", "Локальные адреса — напрямую. Остальной трафик — через прокси."},
    {"Proxy_Browsers", "Только браузеры", "Chrome, Edge, Firefox, Opera, Brave и Яндекс — через прокси. Остальное — напрямую. Для распознавания приложений используйте TUN."},
    {"Proxy_Chat", "Только мессенджеры", "Telegram, Discord, Signal и WhatsApp — через прокси. Остальное — напрямую. Для распознавания приложений используйте TUN."},
    {"Bypass_Russia", "Россия напрямую", "Российские ресурсы и локальная сеть — напрямую, заблокированные сайты и остальное — через прокси."},
    {"Proxy_Russia_Blocked", "Заблокированные сайты России", "Сайты из списков блокировок и голосовые серверы Discord — через прокси. Остальное — напрямую."},
    {"Bypass_China", "Китай напрямую", "Китайские ресурсы и локальная сеть — напрямую. Остальное — через прокси."},
    {"Proxy_China_Blocked", "Заблокированные сайты Китая", "Сайты из списка блокировок и серверы Telegram — через прокси. Остальное — напрямую."},
    {"Bypass_Iran", "Иран напрямую", "Иранские ресурсы и локальная сеть — напрямую. Остальное — через прокси."}
};
}
