<div align="center">
<img src="res/noctwade/NoctWadePC.png" width="84" alt="">

# NoctWadePC

**Клиент для Windows с избранными серверами, наглядным пингом и студией тем**

[![Скачать ZIP](https://img.shields.io/badge/Скачать_для_Windows_x64-1.4.7-c7fa79?style=for-the-badge&labelColor=182321)](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7/NoctWadePC-1.4.7-win64.zip)
[![GPLv3](https://img.shields.io/badge/GPL-v3-9bc5ff?style=for-the-badge&labelColor=182321)](LICENSE)
[![Telegram-канал NOCTWADE](https://img.shields.io/badge/Telegram-NOCTWADE-26A5E4?style=for-the-badge&logo=telegram&logoColor=white&labelColor=182321)](https://t.me/NOCTWADE)

[Все выпуски](https://github.com/nockwade/NoctWadePC/releases) · [1.4.7 и SHA-256](https://github.com/nockwade/NoctWadePC/releases/tag/1.4.7) · [Установка](#установка) · [Темы](#темы) · [Сборка](docs/build-windows.md) · [Сообщить об ошибке](https://github.com/nockwade/NoctWadePC/issues/new/choose)

</div>

NoctWadePC — независимый форк [Throne](https://github.com/throneproj/Throne) для Windows. Текущая рабочая версия собирает ядро из локальных исходников модифицированных библиотек. Происхождение и благодарности — в разделе «О программе». Ссылки на релиз выше ведут на ранее выпущенную версию, не на предварительный выпуск.

Это не официальный выпуск Throne. Код, интерфейс и документация форка создавались с помощью ИИ. Сборка тестовая, без цифровой подписи издателя. Для подключения нужны собственные профили или подписка.

**NoctWadePC 1.5.0-beta.1 · Windows x64 · [предварительный выпуск](https://github.com/nockwade/NoctWadePC/releases/tag/1.5.0-beta.1)** · Снимки интерфейса сделаны в предварительной версии beta.3.

![Главное окно NoctWadePC в теме Original](docs/screenshots/home-beta3.png)

[Настройки маршрутизации](docs/screenshots/routes-beta3.png) · [Готовые шаблоны](docs/screenshots/templates-beta3.png) · [Правила для приложений, сетей и сайтов](docs/screenshots/rules-beta3.png)

## Новое в 1.5.0

NetBird, SSTP, Sudoku, проверка зависания при загрузке, экспорт WireGuard, отмена и множественный выбор правил в сетевых настройках, история соединений и ограничения журналов. [Подробности и переход с 1.4.7](CHANGELOG.md).

## Опубликованный выпуск 1.4.7

- Готовые маршруты добавляются по одному из меню. Можно задать правила для отдельных приложений, сетей и сайтов.
- Обновлены меню, переходы между разделами и окно «О программе».
- Для открытия ссылок из браузера используется `noctwade://`. Старые ссылки можно вставить вручную.

[Все изменения с beta.2](https://github.com/nockwade/NoctWadePC/compare/1.4.7-beta.2...1.4.7)

## Что изменилось по сравнению с Throne

Управление профилями и подписками, маршрутизация, TUN, системный прокси и сетевое ядро основаны на работе команды **Throne**. В форке изменены интерфейс и Windows-сборка.

| Задача | Как это работает в NoctWadePC |
| --- | --- |
| Найти знакомый сервер | ★ рядом с пингом закрепляет сервер. ★ у поиска оставляет избранные текущей группы. Флаги работают офлайн. |
| Проверить задержку | «Пинг всех» показывает прогресс. Повторное нажатие останавливает проверку. Нажмите на самый быстрый сервер в сводке, чтобы перейти к нему. |
| Проверить подписку | Карточка над группами показывает расход трафика и оставшийся срок, если их передаёт провайдер. |
| Настроить окно | Студия тем с предпросмотром, импортом и экспортом. Можно отключить анимации. |
| Обновить клиент | Начиная с beta.2, ☰ → «Проверить обновления» обращается к релизам этого форка. Установка только после подтверждения и сверки SHA-256. |

## Установка

> **Предварительная версия 1.5.0-beta.1:** закройте клиент, включая значок в трее, и сохраните резервную копию `config`. Распакуйте полный ZIP в отдельную папку. При необходимости скопируйте туда `config` до первого запуска. Не запускайте две версии на одной базе. Для TUN нужна `wintun.dll` из комплекта рядом с ядром. Обновлятор 1.4.7 её не устанавливает. Ниже — инструкция для опубликованной 1.4.7.

> **С beta.1 обновитесь вручную.** В beta.1 проверка обновлений не работала. Мы исправили её в beta.2. Полностью закройте старый клиент, включая значок в трее, и сохраните резервную копию папки `config`. Распакуйте 1.4.7 в отдельную папку и до первого запуска скопируйте туда только `config` рядом с `NoctWadePC.exe`.

1. Скачайте **[NoctWadePC-1.4.7-win64.zip](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7/NoctWadePC-1.4.7-win64.zip)**. Автоматические архивы GitHub `Source code` предназначены для сборки.
2. Распакуйте **всю папку** в доступный для записи каталог. Запустите `NoctWadePC.exe`.
3. Нажмите **+**, добавьте профиль или подписку, выберите сервер и нажмите **«Включить»**.

> **Переход с локальной .15:** закройте старый клиент, включая значок в трее. Сохраните резервную копию `config`. Распакуйте 1.4.7 отдельно и до первого запуска скопируйте туда только папку `config`, рядом с новым EXE. Не переносите старые EXE и `updates.txt`. Обновлятор .15 не распознаёт новые теги.

### Темы

Откройте **«Студию тем»** в верхней панели или нажмите `Ctrl+Shift+T`. Выберите тему, посмотрите результат и нажмите **«Применить»**. Своё оформление можно экспортировать в файл `.nwtheme`. Примеры: [Cosmos](docs/themes/Cosmos.nwtheme) и [Night Shift](docs/themes/Night-Shift.nwtheme).

![Выбор шаблона маршрутизации в теме Original, beta.3](docs/screenshots/templates-beta3.png)

## Версии и поддержка

Начиная с beta.2, проверка обновлений в меню ☰ ищет новые беты и стабильные выпуски NoctWadePC. Стабильному клиенту предлагаются только стабильные версии. [Как устроены обновления](docs/updates.md).

[Сообщайте об ошибках здесь](https://github.com/nockwade/NoctWadePC/issues), а не в поддержку Throne. Укажите версию Windows и шаги воспроизведения. **Не публикуйте** подписки, QR-коды, ключи, HWID, базы или полные логи.

## Авторы и лицензия

Спасибо [разработчикам Throne](https://github.com/throneproj/Throne/graphs/contributors), Nekoray и авторам сторонних компонентов. Названия исходных проектов используются для указания происхождения. Разработчики Throne не отвечают за изменения форка.

[GNU GPLv3](LICENSE) · [Уведомления и лицензии компонентов](NOTICE.txt) · [Исходники 1.5.0-beta.1](https://github.com/nockwade/NoctWadePC/tree/1.5.0-beta.1) · [Исходники 1.4.7](https://github.com/nockwade/NoctWadePC/tree/1.4.7) · [Отличия 1.4.7 от оригинала](https://github.com/nockwade/NoctWadePC/compare/1df394dec86d7c166abdd79baf39d14a1dc0c54a...1.4.7)

## Поддерживаемые протоколы

| Тип подключения | Доступные варианты |
| --- | --- |
| Прокси | SOCKS4, SOCKS4a, SOCKS5, HTTP(S), Shadowsocks, Trojan, VMess, VLESS |
| Транспорты и туннели | TUIC, Hysteria, Hysteria2, AnyTLS, Mieru, Snell, NaïveProxy, TrustTunnel, ShadowTLS, SSH, Sudoku |
| VPN и частные сети | WireGuard, AmneziaWG, OpenVPN, OpenConnect, IKEv2, Tailscale, NetBird, SSTP |
| MASQUE | Cloudflare WARP, MASQUE IP (CONNECT-IP) |
| DNS-туннели | DNSTT, VayDNS, MasterDNS |
| Xray | VLESS с транспортами XHTTP и XDRIVE |

Для sing-box и Xray можно задать собственный исходящий узел (**Custom Outbound**) или полную конфигурацию (**Custom Config**). Также доступны цепочки подключений, автоматический выбор сервера и подключение внешнего ядра (**Extra Core**).

## Форматы подписок

Скопируйте ссылку на подписку или профиль и нажмите `Ctrl` + `V` в главном окне. Клиент также распознаёт списки ссылок в открытом виде и в Base64, в том числе в формате v2rayN, и JSON-конфигурации sing-box и Xray. Поддержка отдельных вариантов Shadowsocks и Clash YAML частичная: не все параметры переносятся при импорте.

Чтобы открывать ссылки из браузера, включите их регистрацию в разделе **Настройки → Интеграция**. В версии 1.4.7-beta.2 используется схема `throne://`, в 1.4.7 — `noctwade://`. Перед добавлением подписки проверьте адрес её источника.

## Поддержать проект

**NoctWadePC** можно поддержать, [сообщив об ошибке или предложив улучшение](https://github.com/nockwade/NoctWadePC/issues).

**Throne** — исходный проект, на котором основан NoctWadePC. [Поддержать разработчиков Throne](https://github.com/throneproj/Throne/blob/dev/.github/donate/Donate.md) можно отдельно. Эта поддержка предназначена команде Throne, а не автору NoctWadePC.

## Благодарности

- [Throne](https://github.com/throneproj/Throne), Nekoray и [Qv2ray](https://github.com/Qv2ray/Qv2ray) — основа клиента и компоненты интерфейса.
- [SagerNet/sing-box](https://github.com/SagerNet/sing-box) и [XTLS/Xray-core](https://github.com/XTLS/Xray-core) — сетевые ядра.
- [Qt](https://www.qt.io/), [simple-protobuf](3rdparty/simple-protobuf/), [fkYAML](3rdparty/fkYAML/), [quirc](3rdparty/quirc/) и [SQLiteCpp](https://github.com/SRombauts/SQLiteCpp) — библиотеки клиента.
- Значки сервисов в исходном проекте: [Simple Icons](https://simpleicons.org/), theSVG и [selfh.st/icons](https://selfh.st/icons/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)).
