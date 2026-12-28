# Always stage outside the user's portable directory: never pack existing databases or logs.
param([string]$OutputDirectory = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$zip = 'qtsdk/throne.zip'
if ((Get-FileHash $zip).Hash -ne '0d5934d6dcf7a380bcb7c27fdddc57203ef2617244396d6ff0ff2a790207d9d6') { throw 'Unexpected upstream SHA256' }
$stage = Join-Path 'build' ([Guid]::NewGuid().ToString('N'))
$out = Join-Path $stage 'NoctWadePC'
$version = (Get-Content -Raw script/noctwade-version.txt).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+(-beta\.\d+)?$' -or !(Select-String -Quiet -SimpleMatch "#define NKR_VERSION `"$version`"" build/NkrVersion.h)) { throw 'Rebuild client for this version' }
# Reserve a unique local build directory, even for simultaneous runs.
if (!$OutputDirectory) {
    $parent = Join-Path 'dist/local' $version
    New-Item -ItemType Directory -Force $parent | Out-Null
    for ($i = 1; $i -le 999; $i++) {
        $candidate = Join-Path $parent ('{0:D3}' -f $i)
        try {
            New-Item -ItemType Directory -Path $candidate -ErrorAction Stop | Out-Null
            $OutputDirectory = $candidate
            break
        } catch {
            if (!(Test-Path -LiteralPath $candidate -PathType Container)) { throw }
        }
    }
    if (!$OutputDirectory) { throw 'No free local build number for this version' }
}
$archive = Join-Path $OutputDirectory "NoctWadePC-$version-win64.zip"
$portable = Join-Path $OutputDirectory "NoctWadePC-$version"
if ((Test-Path $archive) -or (Test-Path "$archive.sha256") -or (Test-Path $portable)) {
    throw 'Output already exists. Choose a new directory to avoid mixing builds.'
}
# The official channel is built into the updater. Keep the OFL in the
# managed notice so upgrades also receive the full font license.
$notice = [IO.File]::ReadAllText((Resolve-Path 'NOTICE.txt').Path).Replace("`r", '')
$ofl = [IO.File]::ReadAllText((Resolve-Path 'res/noctwade/onest-OFL.txt').Path).Replace("`r", '').Trim()
if (!$ofl -or !$notice.Contains($ofl)) { throw 'Include the Onest copyright and OFL in NOTICE.txt' }
$go = if (Test-Path qtsdk/go/bin/go.exe) { (Resolve-Path qtsdk/go/bin/go.exe).Path } else { 'go' }
Push-Location tools/noctwade-update
try {
    & $go test .
    if ($LASTEXITCODE) { throw 'Updater tests failed' }
    & $go build -trimpath -ldflags '-s -w -H windowsgui' -o ../../build/NoctWadePCUpdate.exe .
    if ($LASTEXITCODE) { throw 'Updater build failed' }
} finally { Pop-Location }
New-Item -ItemType Directory -Force $out,$OutputDirectory | Out-Null
try {
    Expand-Archive $zip "$stage/base"
    Copy-Item "$stage/base/Throne/rule-sets" $out -Recurse
    Copy-Item build/nwcore/NoctWadePCCore.exe,build/nwcore/libcronet.dll $out
    Copy-Item build/NoctWadePC.exe,build/NoctWadePCUpdate.exe,LICENSE,NOTICE.txt $out
    Compress-Archive $out $archive
    $hash = (Get-FileHash $archive).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$((Resolve-Path $archive).Path).sha256", "$hash  $(Split-Path $archive -Leaf)`n", [Text.Encoding]::ASCII)
    Write-Output "$archive : $hash"
    Move-Item $out $portable
} finally { Remove-Item $stage -Recurse -Force }
