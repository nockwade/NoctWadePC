# Validate the selected local SDK without downloading or replacing toolchains.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$qt = if ($env:NOCTWADE_QT_ROOT) { $env:NOCTWADE_QT_ROOT } else { Join-Path $root 'qtsdk/Qt' }
$ssl = if ($env:OPENSSL_ROOT_DIR) { $env:OPENSSL_ROOT_DIR } else { Join-Path $root 'qtsdk/openssl' }
foreach ($path in @("$qt/lib/cmake/Qt6/Qt6Config.cmake", "$qt/lib/cmake/Qt6NetworkPrivate/Qt6NetworkPrivateConfig.cmake",
                    "$qt/bin/rcc.exe", "$qt/bin/lrelease.exe", "$ssl/include/openssl/ssl.h")) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing SDK file: $path. See docs/build-windows.md" }
}
Write-Output 'Qt, private Network headers package, OpenSSL headers and resource tools found.'
