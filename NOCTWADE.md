# NoctWadePC · сборка Windows x64

Изменения от 28 декабря 2026 г. относительно [Throne 1.4.7](https://github.com/throneproj/Throne/tree/1.4.7): оболочка, темы, таблица профилей, избранное, обновления, интеграция с Windows и имена процессов, включая проверку родительского процесса ядра. Разработка с помощью ИИ. История Throne — в CHANGELOG.md. Лицензия GPLv3, см. LICENSE и NOTICE.txt.

## Сборка из тега 1.4.7-beta.2

Windows x64, MSVC 14.44 x64 (VS Build Tools 18 или x64 Native Tools), Windows SDK, CMake, Ninja, Git Bash, 7-Zip, curl.exe, Go 1.27.5, protoc 36.2 в PATH. Необходим доступ к сети для скачивания зависимостей.

```powershell
git clone --branch 1.4.7-beta.2 https://github.com/nockwade/NoctWadePC.git
cd NoctWadePC
.\script\noctwade-deps.ps1
.\script\noctwade-build.cmd
# Из Git Bash в корне проекта:
bash script/noctwade-core.sh
# Затем в PowerShell:
$out = "dist/releases/1.4.7-beta.2"
.\script\noctwade-pack.ps1 -OutputDirectory $out
$env:NOCTWADE_TEST_ZIP = (Resolve-Path "$out/NoctWadePC-1.4.7-beta.2-win64.zip").Path
Push-Location tools/noctwade-update
go test -count=1 -v .
Pop-Location
```

Для проверки HTTPS в x64 Native Tools: `cmake --build build --target nw_tls_check`, затем `build\nw_tls_check.exe` (0 — HTTPS до GitHub через Schannel работает). Установка модифицированной сборки: распаковать ZIP из `dist` в пользовательскую папку и запустить `NoctWadePC.exe`. Ключей издателя для запуска не требуется.

## Зависимости и исходники

- Статический [Qt 6.12.1](https://download.qt.io/archive/qt/6.12/6.12.1/submodules/) под GPLv3, [сборка SDK](https://github.com/throneproj/buildqt). Используется точная версия SDK для приватных заголовков. Скрипт получает также OpenSSL для обнаружения зависимостей SDK, но плагин OpenSSL исключён из линковки. Вместо него подключён [Schannel из qtbase v6.12.1](https://github.com/qt/qtbase/tree/v6.12.1/src/plugins/tls) в `3rdparty/qt-tls`, с отдельной сборкой и изменённой проверкой конфигурации в `qtls_schannel_p.h`.
- Версии Go-модулей и замены: `core/go.mod`, хеши: `core/go.sum`. Для получения зависимостей запустите `go mod download` в `core`. Привязка и DLL [Cronet](https://github.com/SagerNet/cronet-go) берутся из закреплённых модулей. Скрипты генерации и флаги ядра — `script/noctwade-core.sh`, `script/build_go.sh`.
- Штатные `rule-sets` — из проверенного ZIP Throne 1.4.7. Список правил — [routeprofiles](https://github.com/throneproj/routeprofiles/tree/e741f5b3de438793ce379ab813c7a211f84fb34b). SHA-256 входных файлов приведены в `script/noctwade-deps.ps1`.
- Графика находится в `res/noctwade`, генераторы — `script/noctwade-*.py`. Флаги: [flag-icons 7.3.2](https://github.com/lipis/flag-icons/tree/v7.3.2), MIT. [Сторонние уведомления](NOTICE.txt).

### Локальные тестовые сборки

Запустите `script/noctwade-pack.ps1` без параметров. Упаковщик выбирает свободную папку `dist/local/<версия>/001/`, затем `002/` и т. д. Внутри — `NoctWadePC-<версия>/`, `NoctWadePC-<версия>-win64.zip` и его `.sha256`. Номер папки не меняет версию клиента. Для релиза используйте отдельную пустую папку `dist/releases/<версия>/`. Не упаковывайте уже запущенный клиент с пользовательскими данными.
