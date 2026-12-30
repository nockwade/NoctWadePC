<div align="center">
<img src="res/noctwade/Throne.png" width="84" alt="">

# NoctWadePC

**Клиент для Windows с избранными серверами, наглядным пингом и студией тем**

[![Скачать ZIP](https://img.shields.io/badge/Скачать_для_Windows_x64-1.4.7--beta.2-c7fa79?style=for-the-badge&labelColor=182321)](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7-beta.2/NoctWadePC-1.4.7-beta.2-win64.zip)
[![GPLv3](https://img.shields.io/badge/GPL-v3-9bc5ff?style=for-the-badge&labelColor=182321)](LICENSE)
[![Telegram-канал NOCTWADE](https://img.shields.io/badge/Telegram-NOCTWADE-26A5E4?style=for-the-badge&logo=telegram&logoColor=white&labelColor=182321)](https://t.me/NOCTWADE)

[Все выпуски](https://github.com/nockwade/NoctWadePC/releases) · [Beta.2 и SHA-256](https://github.com/nockwade/NoctWadePC/releases/tag/1.4.7-beta.2) · [Установка](#установка) · [Темы](#темы) · [Сборка](NOCTWADE.md) · [Сообщить об ошибке](https://github.com/nockwade/NoctWadePC/issues/new/choose)

</div>

NoctWadePC — независимый форк [Throne](https://github.com/throneproj/Throne) для Windows. Мы будем переносить в NoctWadePC новые функции и исправления из Throne после проверки совместимости.

Это не официальный выпуск Throne. Код, интерфейс и документация форка создавались с помощью ИИ. Сборка тестовая, без цифровой подписи издателя. Для подключения нужны собственные профили или подписка.

**Предпросмотр 1.4.7-beta.3** · На снимках — тестовая версия. Кнопка скачивания ведёт на beta.2.

![Главное окно NoctWadePC в теме Paper](docs/noctwade/home-beta3.png)

[Настройки маршрутизации](docs/noctwade/routes-beta3.png) · [Готовые шаблоны](docs/noctwade/templates-beta3.png) · [Правила для приложений, сетей и сайтов](docs/noctwade/rules-beta3.png)

## Новое в 1.4.7-beta.2

- **Настройки и подписки** открываются в главном окне. Активный раздел отмечен цветной полосой. Вернуться можно стрелкой или клавишей `Esc`.
- **Список серверов** можно фильтровать по столбцам. Поиск по названию теперь игнорирует лишние пробелы.
- **Разворачиванием окна** управляет Windows. Быстрое повторное нажатие возвращает прежний размер, а прокрутка не перескакивает на нескольких шагах колеса подряд.
- **Отправка HWID** по умолчанию выключена. При первом запуске клиент объясняет, какие сведения получит провайдер. Выбор можно изменить для отдельной подписки.

[Все изменения с beta.1](https://github.com/nockwade/NoctWadePC/compare/1.4.7-beta.1...1.4.7-beta.2)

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

> **С beta.1 обновитесь вручную.** В beta.1 проверка обновлений не работала. Мы исправили её в beta.2. Полностью закройте старый клиент, включая значок в трее, и сохраните резервную копию папки `config`. Распакуйте beta.2 в отдельную папку и до первого запуска скопируйте туда только `config` рядом с `NoctWadePC.exe`.

1. Скачайте **[NoctWadePC-1.4.7-beta.2-win64.zip](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7-beta.2/NoctWadePC-1.4.7-beta.2-win64.zip)**. Автоматические архивы GitHub `Source code` предназначены для сборки.
2. Распакуйте **всю папку** в доступный для записи каталог. Запустите `NoctWadePC.exe`.
3. Нажмите **+**, добавьте профиль или подписку, выберите сервер и нажмите **«Включить»**.

> **Переход с локальной .15:** закройте старый клиент, включая значок в трее. Сохраните резервную копию `config`. Распакуйте бету отдельно и до первого запуска скопируйте туда только папку `config`, рядом с новым EXE. Не переносите старые EXE и `updates.txt`. Обновлятор .15 не распознаёт новые теги.

### Темы

Откройте **«Студию тем»** в верхней панели или нажмите `Ctrl+Shift+T`. Выберите тему, посмотрите результат и нажмите **«Применить»**. Своё оформление можно экспортировать в файл `.nwtheme`.

![Тема Violet в настройках маршрутизации: выбор шаблона в beta.3](docs/noctwade/templates-beta3.png)

## Версии и поддержка

Начиная с beta.2, проверка обновлений в меню ☰ ищет новые беты и стабильные выпуски NoctWadePC. Стабильному клиенту предлагаются только стабильные версии. [Как устроены обновления](docs/noctwade/RELEASES.md).

[Сообщайте об ошибках здесь](https://github.com/nockwade/NoctWadePC/issues), а не в поддержку Throne. Укажите версию Windows и шаги воспроизведения. **Не публикуйте** подписки, QR-коды, ключи, HWID, базы или полные логи.

## Авторы и лицензия

Спасибо [разработчикам Throne](https://github.com/throneproj/Throne/graphs/contributors), Nekoray и авторам сторонних компонентов. Названия исходных проектов используются для указания происхождения. Разработчики Throne не отвечают за изменения форка.

[GNU GPLv3](LICENSE) · [Уведомления и лицензии компонентов](NOTICE.txt) · [Исходники беты](https://github.com/nockwade/NoctWadePC/tree/1.4.7-beta.2) · [Отличия от оригинала](https://github.com/nockwade/NoctWadePC/compare/1df394dec86d7c166abdd79baf39d14a1dc0c54a...1.4.7-beta.2)

## Поддерживаемые протоколы

| Тип подключения | Доступные варианты |
| --- | --- |
| Прокси | SOCKS4, SOCKS4a, SOCKS5, HTTP(S), Shadowsocks, Trojan, VMess, VLESS |
| Транспорты и туннели | TUIC, Hysteria, Hysteria2, AnyTLS, Mieru, Snell, NaïveProxy, TrustTunnel, ShadowTLS, SSH |
| VPN и частные сети | WireGuard, AmneziaWG, OpenVPN, OpenConnect, IKEv2, Tailscale |
| MASQUE | Cloudflare WARP, MASQUE IP (CONNECT-IP) |
| DNS-туннели | DNSTT, VayDNS, MasterDNS |
| Xray | VLESS с транспортами XHTTP и XDRIVE |

Для sing-box и Xray можно задать собственный исходящий узел (**Custom Outbound**) или полную конфигурацию (**Custom Config**). Также доступны цепочки подключений, автоматический выбор сервера и подключение внешнего ядра (**Extra Core**).

## Форматы подписок

Скопируйте ссылку на подписку или профиль и нажмите `Ctrl` + `V` в главном окне. Клиент также распознаёт списки ссылок в открытом виде и в Base64, в том числе в формате v2rayN, и JSON-конфигурации sing-box и Xray. Поддержка отдельных вариантов Shadowsocks и Clash YAML частичная: не все параметры переносятся при импорте.

Чтобы открывать ссылки из браузера, включите их регистрацию в разделе **Настройки → Интеграция**. В версии 1.4.7-beta.2 используется схема `throne://`, в 1.4.7-beta.3 — `noctwade://`. Перед добавлением подписки проверьте адрес её источника.

## Поддержать проект

**NoctWadePC** можно поддержать, [сообщив об ошибке или предложив улучшение](https://github.com/nockwade/NoctWadePC/issues).

**Throne** — исходный проект, на котором основан NoctWadePC. [Поддержать разработчиков Throne](https://github.com/throneproj/Throne/blob/dev/.github/donate/Donate.md) можно отдельно. Эта поддержка предназначена команде Throne, а не автору NoctWadePC.

## Благодарности

- [Throne](https://github.com/throneproj/Throne), Nekoray и [Qv2ray](https://github.com/Qv2ray/Qv2ray) — основа клиента и компоненты интерфейса.
- [SagerNet/sing-box](https://github.com/SagerNet/sing-box) и [XTLS/Xray-core](https://github.com/XTLS/Xray-core) — сетевые ядра.
- [Qt](https://www.qt.io/), [simple-protobuf](3rdparty/simple-protobuf/), [fkYAML](3rdparty/fkYAML/), [quirc](3rdparty/quirc/) и [SQLiteCpp](https://github.com/SRombauts/SQLiteCpp) — библиотеки клиента.
- Значки сервисов в исходном проекте: [Simple Icons](https://simpleicons.org/), theSVG и [selfh.st/icons](https://selfh.st/icons/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)).
