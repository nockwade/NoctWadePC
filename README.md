<div align="center">
<img src="res/noctwade/NoctWadePC.png" width="84" alt="">

# NoctWadePC

**Прокси- и VPN-клиент для Windows с правилами для сайтов и приложений**

[![Скачать ZIP](https://img.shields.io/badge/Скачать_для_Windows_x64-1.4.7-c7fa79?style=for-the-badge&labelColor=182321)](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7/NoctWadePC-1.4.7-win64.zip)
[![GPLv3](https://img.shields.io/badge/GPL-v3-9bc5ff?style=for-the-badge&labelColor=182321)](LICENSE)
[![Telegram-канал NOCTWADE](https://img.shields.io/badge/Telegram-NOCTWADE-26A5E4?style=for-the-badge&logo=telegram&logoColor=white&labelColor=182321)](https://t.me/NOCTWADE)

[Установка](#установка) · [Обновление](#обновление) · [Маршрутизация](#маршрутизация) · [Темы](#темы) · [Все выпуски](https://github.com/nockwade/NoctWadePC/releases) · [Сборка](docs/build-windows.md)

</div>

**NoctWadePC** помогает выбрать сервер, сравнить задержку и решить, какие приложения подключать через прокси, а какие — напрямую. Для подключения нужен свой профиль или подписка. Серверов в комплекте нет.

Это независимый форк [Throne](https://github.com/throneproj/Throne). От Throne клиент унаследовал управление профилями и подписками, поддержку системного прокси, TUN и работу с сетевыми ядрами sing-box и Xray. В NoctWadePC мы изменили интерфейс, добавили избранное и студию тем, переработали сборку и обновления для Windows.

![Главное окно NoctWadePC в теме Original](docs/noctwade/home-beta3.png)

*Снимки интерфейса в этой инструкции сделаны в предварительной сборке 1.4.7-beta.3.*

## Что нового в 1.4.7

В [стабильном выпуске 1.4.7](https://github.com/nockwade/NoctWadePC/releases/tag/1.4.7) появились восемь шаблонов маршрутизации и быстрые правила для сайтов, сетей и приложений. При переключении разделов содержимое окна больше не сдвигается по горизонтали. Для открытия ссылок из браузера клиент теперь регистрирует `noctwade://` вместо `throne://`.

[История версий](CHANGELOG.md) · [Изменения в коде с beta.2](https://github.com/nockwade/NoctWadePC/compare/1.4.7-beta.2...1.4.7)

## Установка

1. Скачайте [NoctWadePC-1.4.7-win64.zip](https://github.com/nockwade/NoctWadePC/releases/download/1.4.7/NoctWadePC-1.4.7-win64.zip) для **Windows x64**. Архивы `Source code` содержат исходники, а не готовую программу.
2. Распакуйте архив целиком в папку, куда у вас есть права на запись. Запустите `NoctWadePC.exe`.
3. Нажмите **+** и добавьте профиль или подписку. Если вы уже скопировали ссылку, нажмите `Ctrl+V` в главном окне.
4. Выберите сервер и нажмите **«Включить»**.

У сборки нет цифровой подписи издателя. Чтобы проверить целостность архива, сравните результат `Get-FileHash .\NoctWadePC-1.4.7-win64.zip -Algorithm SHA256` в PowerShell с [SHA-256 на странице выпуска](https://github.com/nockwade/NoctWadePC/releases/tag/1.4.7).

## Обновление

Перед обновлением полностью закройте клиент, в том числе в трее, и сохраните резервную копию папки `config`.

| Установленная версия | Как обновиться |
| --- | --- |
| **1.4.7** | Стабильная версия. Команда **☰ → Проверить обновления** предложит только новые стабильные выпуски. |
| **1.4.7-beta.2** | Снова запустите клиент, выберите **☰ → Проверить обновления** и подтвердите установку **1.4.7**. |
| **1.4.7-beta.1** или локальная **.15** | Обновитесь вручную по инструкции ниже. Устанавливать beta.2 перед 1.4.7 не нужно. |

**Ручной переход.** Распакуйте 1.4.7 в новую папку. До первого запуска скопируйте туда только папку `config` из старой версии, рядом с `NoctWadePC.exe`. Не переносите старые EXE и `updates.txt`.

В beta.1 проверка обновлений не работает, а .15 не распознаёт новые теги. [Как клиент выбирает и проверяет обновления](docs/updates.md).

## Серверы и подписки

- **Избранное.** Нажмите ★ рядом с задержкой сервера, затем ★ у строки поиска. В списке останутся избранные серверы текущей группы.
- **Задержка.** Нажмите «Пинг всех». Чтобы перейти к серверу с наименьшей задержкой, нажмите на него в сводке. Повторное нажатие «Пинг всех» остановит проверку.
- **Трафик и срок действия.** Карточка над группами показывает эти данные, если провайдер передаёт их вместе с подпиской.

### Форматы подписок

Клиент принимает списки ссылок в открытом виде и в Base64, в том числе в формате v2rayN, а также JSON-конфигурации sing-box и Xray. При импорте некоторых вариантов Shadowsocks и Clash YAML могут потеряться отдельные параметры.

Чтобы открывать ссылки `noctwade://` из браузера, включите их регистрацию в разделе **Настройки → Интеграция**. Старые ссылки `throne://` можно вставить вручную. Перед добавлением подписки проверьте адрес источника.

## Маршрутизация

Откройте **Маршрутизация → Шаблоны**. Например, выберите **«Только браузеры»** и нажмите **«Создать и выбрать копию»**. Такой профиль направляет через прокси трафик перечисленных в нём браузеров, а остальные подключения идут напрямую. Изменения в копии не затронут исходный шаблон. Для распознавания приложений используйте режим **TUN**.

![Галерея шаблонов маршрутизации](docs/noctwade/templates-beta3.png)

Для отдельного сайта, IP-адреса, сети или приложения нажмите **«＋ Правило»**. Новое правило попадает в начало списка. Клиент проверяет правила сверху вниз. Чтобы изменить приоритет, используйте кнопки **«Выше»** и **«Ниже»**.

[Выбор профиля](docs/noctwade/routes-beta3.png) · [Пример списка правил](docs/noctwade/rules-beta3.png)

## Темы

Откройте **«Студию тем»** на верхней панели или нажмите `Ctrl+Shift+T`. Выберите тему, посмотрите, как изменится окно, и нажмите **«Применить»**. Оформление можно экспортировать в файл `.nwtheme` и импортировать на другом компьютере.

Примеры тем: [Cosmos](docs/themes/Cosmos.nwtheme) и [Night Shift](docs/themes/Night-Shift.nwtheme).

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

## Поддержка

[Сообщите об ошибке или предложите улучшение](https://github.com/nockwade/NoctWadePC/issues/new/choose). Укажите версии NoctWadePC и Windows, шаги для воспроизведения ошибки и ожидаемый результат. **Не публикуйте** ссылки на подписки, QR-коды, ключи, HWID, базы данных и полные журналы.

NoctWadePC не является официальным выпуском Throne. За изменения в форке отвечает его автор. Код, интерфейс и документация форка создавались с помощью ИИ.

[Поддержать разработчиков Throne](https://github.com/throneproj/Throne/blob/dev/.github/donate/Donate.md) можно отдельно. Эта поддержка предназначена команде Throne, а не автору NoctWadePC.

## Авторы и лицензия

- [Разработчики Throne](https://github.com/throneproj/Throne/graphs/contributors), Nekoray и [Qv2ray](https://github.com/Qv2ray/Qv2ray) — основа клиента и компоненты интерфейса.
- [SagerNet/sing-box](https://github.com/SagerNet/sing-box) и [XTLS/Xray-core](https://github.com/XTLS/Xray-core) — сетевые ядра.
- [Qt](https://www.qt.io/), [simple-protobuf](3rdparty/simple-protobuf/), [fkYAML](3rdparty/fkYAML/), [quirc](3rdparty/quirc/) и [SQLiteCpp](https://github.com/SRombauts/SQLiteCpp) — библиотеки клиента.
- Значки сервисов в исходном проекте: [Simple Icons](https://simpleicons.org/), theSVG и [selfh.st/icons](https://selfh.st/icons/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)).

[GNU GPLv3](LICENSE) · [Уведомления и лицензии компонентов](NOTICE.txt) · [Исходники выпуска](https://github.com/nockwade/NoctWadePC/tree/1.4.7) · [Отличия от оригинала](https://github.com/nockwade/NoctWadePC/compare/1df394dec86d7c166abdd79baf39d14a1dc0c54a...1.4.7)
