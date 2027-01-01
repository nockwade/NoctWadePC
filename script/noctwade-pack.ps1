# Always stage outside the user's portable directory: never pack existing databases or logs.
param([string]$OutputDirectory = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$rules = Get-Content -LiteralPath 'res/rule-sets.sha256'
if ($rules.Count -ne 14) { throw 'Unexpected rule-set count' }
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
    $ruleDir = New-Item -ItemType Directory -Path "$out/rule-sets"
    foreach ($entry in $rules) {
        if ($entry -cnotmatch '^([0-9a-f]{64})  ([a-z0-9-]+[.]srs)$') { throw 'Invalid rule-set manifest' }
        $digest, $name = $Matches[1], $Matches[2]
        $target = Join-Path $ruleDir.FullName $name
        if (Test-Path -LiteralPath $target) { throw "Duplicate rule set: $name" }
        Copy-Item -LiteralPath "res/rule-sets/$name" -Destination $target
        if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $digest) { throw "Invalid rule set: $name" }
    }
    Copy-Item build/nwcore/NoctWadePCCore.exe,build/nwcore/libcronet.dll,build/nwcore/wintun.dll $out
    Copy-Item build/NoctWadePC.exe,build/NoctWadePCUpdate.exe,LICENSE,NOTICE.txt $out
    Compress-Archive $out $archive
    $hash = (Get-FileHash $archive).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$((Resolve-Path $archive).Path).sha256", "$hash  $(Split-Path $archive -Leaf)`n", [Text.Encoding]::ASCII)
    Write-Output "$archive : $hash"
    Move-Item $out $portable
} finally { Remove-Item $stage -Recurse -Force }
