# Run after `scoop install bucket/rpa7z.json`: 7-Zip must list and extract an .rpa through the installed plugin.
$ErrorActionPreference = 'Stop'

$manifest = Get-Content (Join-Path $PSScriptRoot '..\bucket\rpa7z.json') -Raw | ConvertFrom-Json
$repoRoot = Split-Path $PSScriptRoot -Parent

$plugin = Join-Path $env:USERPROFILE 'scoop\apps\7zip\current\Formats\Rpa7z.dll'
if (-not (Test-Path $plugin)) { throw "post_install did not put the plugin at $plugin" }

$work = Join-Path $env:RUNNER_TEMP 'rpa7z-smoke'
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory -Path $work | Out-Null

python (Join-Path $repoRoot 'tests\gen_fixtures.py') $work
if ($LASTEXITCODE -ne 0) { throw "gen_fixtures.py exited with $LASTEXITCODE" }

$archive = Join-Path $work 'sample_rpa3.rpa'
$listing = (7z l $archive *>&1 | Out-String)
$code = $LASTEXITCODE
Write-Host $listing
if ($code -ne 0) { throw "7z l exited with $code" }
foreach ($name in 'script.rpyc', 'room2.png', 'theme.ogg') {
    if ($listing -notmatch [regex]::Escape($name)) { throw "7z l did not list $name" }
}

$out = Join-Path $work 'out'
7z x $archive "-o$out" -y
if ($LASTEXITCODE -ne 0) { throw "7z x exited with $LASTEXITCODE" }
$big = Join-Path $out 'images\bg\room2.png'
if ((Get-Item $big).Length -ne 70000) { throw "$big has the wrong size" }

scoop uninstall rpa7z
if ($LASTEXITCODE -ne 0) { throw "scoop uninstall exited with $LASTEXITCODE" }
if (Test-Path $plugin) { throw "the uninstaller left $plugin behind" }
Write-Host "rpa7z $($manifest.version) listed, extracted and uninstalled"
