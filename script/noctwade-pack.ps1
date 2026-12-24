# Always stage outside the user's portable directory: never pack existing databases or logs.
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$zip = 'qtsdk/throne.zip'
if ((Get-FileHash $zip).Hash -ne '0d5934d6dcf7a380bcb7c27fdddc57203ef2617244396d6ff0ff2a790207d9d6') { throw 'Unexpected upstream SHA256' }
$stage = Join-Path 'build' ([Guid]::NewGuid().ToString('N'))
$out = Join-Path $stage 'NoctWadePC'
$version = (Get-Content -Raw script/noctwade-version.txt).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+(-beta\.\d+)?$' -or !(Select-String -Quiet -SimpleMatch "#define NKR_VERSION `"$version`"" build/NkrVersion.h)) { throw 'Rebuild client for this version' }
$archive = "dist/NoctWadePC-$version-win64.zip"
$repo = ([string](Get-Content -Raw script/noctwade-repository.txt)).Trim()
if ($repo -and $repo -notmatch '^[a-zA-Z0-9][a-zA-Z0-9-]{0,38}/[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,99}$') { throw 'Expected OWNER/REPO' }
$go = if (Test-Path qtsdk/go/bin/go.exe) { (Resolve-Path qtsdk/go/bin/go.exe).Path } else { 'go' }
Push-Location tools/noctwade-update
try {
    & $go test .
    if ($LASTEXITCODE) { throw 'Updater tests failed' }
    & $go build -trimpath -ldflags '-s -w -H windowsgui' -o ../../build/NoctWadePCUpdate.exe .
    if ($LASTEXITCODE) { throw 'Updater build failed' }
} finally { Pop-Location }
New-Item -ItemType Directory -Force $out,dist | Out-Null
try {
    Expand-Archive $zip "$stage/base"
    Copy-Item "$stage/base/Throne/rule-sets" $out -Recurse
    Copy-Item build/nwcore/NoctWadePCCore.exe,build/nwcore/libcronet.dll $out
    Set-Content -Encoding ASCII -Path "$out/updates.txt" -Value $repo
    Copy-Item build/NoctWadePC.exe,build/NoctWadePCUpdate.exe,LICENSE,NOTICE.txt $out
    Compress-Archive $out $archive -Force
    $hash = (Get-FileHash $archive).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$((Resolve-Path $archive).Path).sha256", "$hash  $(Split-Path $archive -Leaf)`n", [Text.Encoding]::ASCII)
    Write-Output "$archive : $hash"
    if (!(Test-Path "dist/NoctWadePC-$version")) { Move-Item $out "dist/NoctWadePC-$version" }
} finally { Remove-Item $stage -Recurse -Force }
