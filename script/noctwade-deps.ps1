# Windows x64, PowerShell 5.1+. Run from a clean checkout before noctwade-build.cmd.
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
if (!(Test-Path $seven)) { $seven = (Get-Command 7z.exe).Source }
New-Item -ItemType Directory -Force qtsdk,build | Out-Null
function Get-Checked($file, $url, $digest) {
    if (!(Test-Path $file)) {
        & curl.exe -fLsS --retry 3 --proto '=https' $url -o "$file.part"
        if ($LASTEXITCODE) { throw "Download failed: $url" }
        if ((Get-FileHash "$file.part").Hash -ne $digest) { throw "Unexpected SHA256: $file.part" }
        Move-Item "$file.part" $file
    }
    if ((Get-FileHash $file).Hash -ne $digest) { throw "Unexpected SHA256: $file" }
}
Get-Checked qtsdk/qt.7z 'https://github.com/throneproj/buildqt/releases/download/Qt_6.12.1/Qt_6.12.1_x64.7z' '4db955f70d3df4b44b05ff5773791e443c7386d191c2f92ca91a4b2c908685c0'
Get-Checked qtsdk/openssl.7z 'https://github.com/throneproj/env_windows_legacy/releases/download/latest/openssl_x64.7z' '0cc10ca8bd88a08f1f4275edf8c3f285c5988803e693d4dc8a12a85a9e544412'
Get-Checked qtsdk/throne.zip 'https://github.com/throneproj/Throne/releases/download/1.4.7/Throne-1.4.7-windows64.zip' '0d5934d6dcf7a380bcb7c27fdddc57203ef2617244396d6ff0ff2a790207d9d6'
Get-Checked build/srslist.h 'https://raw.githubusercontent.com/throneproj/routeprofiles/e741f5b3de438793ce379ab813c7a211f84fb34b/srslist.h' '6e091d837a1b1c6e1e937944d3f121592ec93e8ed1275f35e6eb4b80c2cb5350'
foreach ($sdk in 'qt','openssl') {
    & $seven x -y "qtsdk/$sdk.7z" -oqtsdk | Out-Null
    if ($LASTEXITCODE) { throw "Failed to extract $sdk" }
}
