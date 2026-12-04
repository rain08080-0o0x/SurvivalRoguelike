param(
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [string]$Executable = '奈落塔.exe',
    [string]$TerrainExport
)
$ErrorActionPreference = 'Stop'
$repository = Split-Path -Parent $PSScriptRoot
$output = Join-Path $repository "Output/$Configuration/Game"
$scratch = Join-Path $repository ('Temp/WebTerrainGame-' + [Guid]::NewGuid().ToString('N'))
if (-not (Test-Path -LiteralPath (Join-Path $output $Executable) -PathType Leaf)) { throw 'Build Game first.' }
New-Item -ItemType Directory -Path (Join-Path $scratch 'Assets') -Force | Out-Null
Get-ChildItem -LiteralPath $output -File | Where-Object { $_.Extension -in @('.exe','.dll','.ini') } |
    ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $scratch }
Get-ChildItem -LiteralPath (Join-Path $output 'Assets') | Where-Object {
    $_.Name -notin @('Save','Logs','Temp','Tmp','Backup')
} | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $scratch 'Assets') -Recurse }
if ($TerrainExport) {
    $exportModels = Join-Path $TerrainExport 'Assets/Models/WebTerrain'
    $testModels = Join-Path $scratch 'Assets/Models/WebTerrain'
    foreach ($layer in @('UpperLayers', 'Layer3', 'Layer4', 'Layer5')) {
        $sourceLayer = Join-Path $exportModels $layer
        $targetLayer = Join-Path $testModels $layer
        if (-not (Test-Path -LiteralPath $sourceLayer -PathType Container)) { throw "Export layer missing: $layer" }
        New-Item -ItemType Directory -Path $targetLayer -Force | Out-Null
        Get-ChildItem -LiteralPath $sourceLayer -File | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $targetLayer -Force
        }
    }
    & node (Join-Path $PSScriptRoot 'Pack-WebTerrain.mjs') $testModels --force
    if ($LASTEXITCODE -ne 0) { throw 'Could not pack the test terrain export' }
}
$modelCatalog = Join-Path $scratch 'Assets/Naraku/environment_models.cfg'
$fixtureDirectory = Join-Path $scratch 'Assets/Models/WebTerrainTest'
New-Item -ItemType Directory -Path $fixtureDirectory -Force | Out-Null
[IO.File]::WriteAllLines((Join-Path $fixtureDirectory 'shared.obj'), [string[]]@(
    'v 0 0 0',
    'v 1 0 0',
    'v 0 1 0',
    'vn 0 0 1',
    'f 1//1 2//1 3//1'
))
[IO.File]::AppendAllLines($modelCatalog, [string[]]@(
    '',
    '"__web_test_birch" "Shared Test Model" "Assets/Models/WebTerrainTest/shared.obj" 1 1 1',
    '"__web_test_birch_alias" "Shared Test Model Alias" "Assets/Models/WebTerrainTest/./shared.obj" 2 2 2'
))
New-Item -ItemType Directory -Path (Join-Path $scratch 'Assets/Save') -Force | Out-Null
$sentinel = Join-Path $scratch 'Assets/Save/naraku_save.dat'
[IO.File]::WriteAllText($sentinel, 'WEB_TERRAIN_SAVE_ISOLATION_CHECK')
$before = (Get-FileHash -LiteralPath $sentinel).Hash
$process = Start-Process -FilePath (Join-Path $scratch $Executable) -ArgumentList '--verify-web-terrain' `
    -WorkingDirectory $scratch -WindowStyle Hidden -PassThru
while (-not $process.WaitForExit(1000)) { }
if ($process.ExitCode -ne 0) { throw "Game Web terrain verification failed ($($process.ExitCode)): $scratch" }
$result = Join-Path $scratch 'Assets/Temp/web_terrain_result.txt'
if (-not (Test-Path -LiteralPath $result) -or (Get-Content -LiteralPath $result -Raw).Trim() -ne 'OK') {
    throw "Game Web terrain result was not OK: $scratch"
}
if ((Get-FileHash -LiteralPath $sentinel).Hash -ne $before) { throw 'Trial modified the existing save.' }
Write-Host "Game $Configuration Web terrain streaming, pause/resume, loading indicator, frustum, floor GPU draw/color, DDS, model sharing, return and save isolation succeeded: $scratch"
