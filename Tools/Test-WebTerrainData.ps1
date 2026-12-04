param(
    [Parameter(Mandatory = $true)][string]$SourcePath
)
$ErrorActionPreference = 'Stop'
$repository = Split-Path -Parent $PSScriptRoot
$source = (Resolve-Path -LiteralPath $SourcePath).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installation = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual C++ build tools not found.' }
$scratch = Join-Path $repository ('Temp/WebTerrainTests-' + [Guid]::NewGuid().ToString('N'))
$exporter = Join-Path $PSScriptRoot 'Export-WebTerrain.mjs'
& node $exporter --source $source --output $scratch
if ($LASTEXITCODE -ne 0) { throw 'Web terrain extraction failed.' }
& node $exporter --source $source --output (Join-Path $scratch 'UpperLayers') --region upper-layers
if ($LASTEXITCODE -ne 0) { throw 'Upper-layer terrain extraction failed.' }
$manifest = Get-Content -LiteralPath (Join-Path $scratch 'manifest.json') -Raw | ConvertFrom-Json
$collision = Get-Content -LiteralPath (Join-Path $scratch 'collision-triangles.json') -Raw | ConvertFrom-Json
foreach ($face in $collision.faces) {
    foreach ($point in $face.points) {
        for ($axis = 0; $axis -lt 3; ++$axis) {
            $minimum = ($manifest.sourceBounds.min[$axis] - $manifest.sourceOrigin[$axis]) * $manifest.scale
            $maximum = ($manifest.sourceBounds.max[$axis] - $manifest.sourceOrigin[$axis]) * $manifest.scale
            if ($point[$axis] -lt $minimum - 0.0001 -or $point[$axis] -gt $maximum + 0.0001) {
                throw 'A clipped collision vertex is outside the exported region.'
            }
        }
    }
}
if ($collision.faces.Count -ne $manifest.collisionTriangles) { throw 'Collision triangle count does not match.' }
if ($manifest.campEntrance[0] -ne 0 -or $manifest.campEntrance[1] -ne 0 -or $manifest.campEntrance[2] -ne 0) {
    throw 'Camp entrance was not transformed to the origin.'
}
$setup = Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
$test = Join-Path $PSScriptRoot 'Tests/WebTerrainDataTests.cpp'
$mapData = Join-Path $repository 'NarakuGame/Source/NarakuMapData.cpp'
$collisionSource = Join-Path $repository 'NarakuGame/Source/NarakuTerrainCollision.cpp'
$include = Join-Path $repository 'NarakuGame/Source'
$libraries = Join-Path $repository 'DX22_Project'
$exe = Join-Path $scratch 'WebTerrainDataTests.exe'
Copy-Item -LiteralPath (Join-Path $libraries 'assimp-vc143-mt.dll') -Destination $scratch
$command = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /EHsc /MD /std:c++14 /utf-8 /I"{1}" /I"{2}" "{3}" "{4}" "{6}" /Fe:"{5}" /link /LIBPATH:"{2}" assimp-vc143-mt.lib' -f $setup, $include, $libraries, $test, $mapData, $exe, $collisionSource
Push-Location $scratch
try {
    & cmd.exe /d /s /c $command
    if ($LASTEXITCODE -ne 0) { throw 'Web terrain data test compilation failed.' }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw 'Web terrain data tests failed.' }
    Write-Host "Test assets: $scratch"
}
finally { Pop-Location }
