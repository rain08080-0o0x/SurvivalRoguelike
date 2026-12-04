$ErrorActionPreference = 'Stop'

$repositoryRoot = Split-Path -Parent $PSScriptRoot
$sourcePieceDirectory = Join-Path $repositoryRoot 'Assets\Naraku\Pieces\Layer1\Completed'
$pieceDestinations = @(
    (Join-Path $repositoryRoot 'NarakuEditor\Assets\Naraku\Pieces\Layer1\Completed'),
    (Join-Path $repositoryRoot 'NarakuGame\Assets\Naraku\Pieces\Layer1\Completed')
)

$modelDefinitions = @{
    bridge = @{ Id = 'l1_castle_bridge'; Scale = 7.0; FootprintX = 4; FootprintZ = 4 }
    bridgePillar = @{ Id = 'l1_castle_bridge_pillar'; Scale = 7.0; FootprintX = 4; FootprintZ = 4 }
    flag = @{ Id = 'l1_castle_flag_long'; Scale = 2.0; FootprintX = 1; FootprintZ = 1 }
    metalGate = @{ Id = 'l1_castle_metal_gate'; Scale = 4.0; FootprintX = 1; FootprintZ = 2 }
    rocks = @{ Id = 'l1_castle_rocks'; Scale = 2.0; FootprintX = 2; FootprintZ = 2 }
    towerBase = @{ Id = 'l1_castle_tower_base'; Scale = 4.0; FootprintX = 2; FootprintZ = 2 }
    towerOpen = @{ Id = 'l1_castle_tower_open'; Scale = 4.0; FootprintX = 2; FootprintZ = 2 }
    fence = @{ Id = 'l1_castle_fence'; Scale = 2.0; FootprintX = 2; FootprintZ = 2 }
    pillar = @{ Id = 'l1_castle_pillar'; Scale = 3.0; FootprintX = 2; FootprintZ = 2 }
    stud = @{ Id = 'l1_castle_stud'; Scale = 3.0; FootprintX = 1; FootprintZ = 1 }
    bars = @{ Id = 'l1_dungeon_bars'; Scale = 0.75; FootprintX = 2; FootprintZ = 1 }
    corridor = @{ Id = 'l1_dungeon_corridor'; Scale = 0.65; FootprintX = 3; FootprintZ = 3 }
    stairs = @{ Id = 'l1_dungeon_stairs'; Scale = 0.5; FootprintX = 3; FootprintZ = 3 }
    corner = @{ Id = 'l1_dungeon_corner'; Scale = 0.4; FootprintX = 3; FootprintZ = 3 }
    banner = @{ Id = 'l1_mini_banner'; Scale = 3.0; FootprintX = 1; FootprintZ = 1 }
    column = @{ Id = 'l1_mini_column'; Scale = 3.0; FootprintX = 1; FootprintZ = 1 }
    miniRocks = @{ Id = 'l1_mini_rocks'; Scale = 2.0; FootprintX = 1; FootprintZ = 1 }
    woodStructure = @{ Id = 'l1_mini_wood_structure'; Scale = 3.0; FootprintX = 2; FootprintZ = 2 }
    woodSupport = @{ Id = 'l1_mini_wood_support'; Scale = 3.0; FootprintX = 2; FootprintZ = 1 }
    miniGate = @{ Id = 'l1_mini_gate'; Scale = 3.0; FootprintX = 2; FootprintZ = 1 }
}

$centerPatterns = @(
    @('bridgePillar', 'pillar', 'flag', 'stud', 'metalGate', 'rocks', 'column'),
    @('corridor', 'bars', 'towerOpen', 'flag', 'miniRocks', 'woodSupport'),
    @('bridge', 'stairs', 'pillar', 'flag', 'metalGate', 'rocks'),
    @('woodStructure', 'woodSupport', 'miniGate', 'banner', 'pillar', 'rocks', 'fence'),
    @('corner', 'bars', 'column', 'flag', 'rocks', 'stud'),
    @('bridgePillar', 'towerBase', 'flag', 'column', 'woodSupport', 'rocks')
)
$borderPattern = @('pillar', 'flag', 'rocks', 'fence', 'stud', 'column', 'woodSupport')
$candidateCells = @(
    @(1, 1), @(10, 1), @(1, 10), @(10, 10),
    @(6, 6), @(3, 6), @(9, 6), @(6, 3), @(6, 9),
    @(3, 3), @(9, 3), @(3, 9), @(9, 9)
)

function Get-CellKey([int]$x, [int]$z) { return "$x,$z" }

function Test-Placement {
    param($piece, $definition, [int]$rotation, [int]$anchorX, [int]$anchorZ,
        [Collections.Generic.HashSet[string]]$occupied)

    $footprintX = [int]$definition.FootprintX
    $footprintZ = [int]$definition.FootprintZ
    if (($rotation -band 1) -ne 0) {
        $temporary = $footprintX
        $footprintX = $footprintZ
        $footprintZ = $temporary
    }
    for ($z = $anchorZ; $z -lt $anchorZ + $footprintZ; ++$z) {
        for ($x = $anchorX; $x -lt $anchorX + $footprintX; ++$x) {
            if ($x -lt 0 -or $z -lt 0 -or $x -ge ($piece.gridWidth - 1) -or $z -ge ($piece.gridDepth - 1)) {
                return $false
            }
            $key = Get-CellKey $x $z
            if ($occupied.Contains($key)) { return $false }
            $cellIndex = $z * ($piece.gridWidth - 1) + $x
            if ($piece.cells[$cellIndex].deleted) { return $false }
        }
    }
    return $true
}

function Reserve-Placement {
    param($definition, [int]$rotation, [int]$anchorX, [int]$anchorZ,
        [Collections.Generic.HashSet[string]]$occupied)

    $footprintX = [int]$definition.FootprintX
    $footprintZ = [int]$definition.FootprintZ
    if (($rotation -band 1) -ne 0) {
        $temporary = $footprintX
        $footprintX = $footprintZ
        $footprintZ = $temporary
    }
    for ($z = $anchorZ; $z -lt $anchorZ + $footprintZ; ++$z) {
        for ($x = $anchorX; $x -lt $anchorX + $footprintX; ++$x) {
            [void]$occupied.Add((Get-CellKey $x $z))
        }
    }
}

$pieceFiles = @(Get-ChildItem -LiteralPath $sourcePieceDirectory -Filter 'layer1_upper_*.json' | Sort-Object Name)
foreach ($pieceIndex in 0..($pieceFiles.Count - 1)) {
    $pieceFile = $pieceFiles[$pieceIndex]
    $piece = Get-Content -LiteralPath $pieceFile.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
    $occupied = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($miningPoint in @($piece.miningPoints)) {
        [void]$occupied.Add((Get-CellKey $miningPoint.cell.x $miningPoint.cell.z))
    }
    if ($piece.rope.enabled) {
        [void]$occupied.Add((Get-CellKey $piece.rope.top.x $piece.rope.top.z))
        [void]$occupied.Add((Get-CellKey $piece.rope.bottom.x $piece.rope.bottom.z))
    }
    if ($piece.layerTransition.loadPointEnabled) {
        [void]$occupied.Add((Get-CellKey $piece.layerTransition.loadPoint.x $piece.layerTransition.loadPoint.z))
    }
    if ($piece.layerTransition.ropePointEnabled) {
        [void]$occupied.Add((Get-CellKey $piece.layerTransition.ropePoint.x $piece.layerTransition.ropePoint.z))
    }
    if ($piece.startReturnCandidate.enabled) {
        [void]$occupied.Add((Get-CellKey $piece.startReturnCandidate.cell.x $piece.startReturnCandidate.cell.z))
    }

    $match = [regex]::Match($pieceFile.BaseName, 'center_(\d+)$')
    $pattern = if ($match.Success) {
        $centerPatterns[[int]$match.Groups[1].Value - 1]
    } else {
        $borderPattern
    }
    $objects = [Collections.Generic.List[object]]::new()
    for ($modelIndex = 0; $modelIndex -lt $pattern.Count; ++$modelIndex) {
        $definition = $modelDefinitions[$pattern[$modelIndex]]
        $rotation = ($pieceIndex + $modelIndex) % 4
        $placed = $false
        for ($candidateOffset = 0; $candidateOffset -lt $candidateCells.Count; ++$candidateOffset) {
            $candidate = $candidateCells[($candidateOffset + $pieceIndex) % $candidateCells.Count]
            if (-not (Test-Placement $piece $definition $rotation $candidate[0] $candidate[1] $occupied)) {
                continue
            }
            $objects.Add([ordered]@{
                modelId = $definition.Id
                cell = [ordered]@{ x = $candidate[0]; z = $candidate[1] }
                scale = [ordered]@{ x = $definition.Scale; y = $definition.Scale; z = $definition.Scale }
                rotationQuarterTurns = $rotation
            }) | Out-Null
            Reserve-Placement $definition $rotation $candidate[0] $candidate[1] $occupied
            $placed = $true
            break
        }
        if (-not $placed) {
            throw "環境モデルを配置できませんでした: $($pieceFile.Name) / $($definition.Id)"
        }
    }

    $content = Get-Content -LiteralPath $pieceFile.FullName -Raw -Encoding UTF8
    $content = $content.Replace('"groundTextureId": 0', '"groundTextureId": 2')
    $objectsJson = $objects | ConvertTo-Json -Depth 8
    $objectsLines = $objectsJson -split "`r?`n"
    $objectsBlock = '  "environmentObjects": ' + $objectsLines[0]
    if ($objectsLines.Count -gt 1) {
        $objectsBlock += "`n" + (($objectsLines[1..($objectsLines.Count - 1)] | ForEach-Object { '  ' + $_ }) -join "`n")
    }
    $emptyBlock = '  "environmentObjects": [],'
    if (-not $content.Contains($emptyBlock)) {
        throw "environmentObjectsが空ではありません: $($pieceFile.Name)"
    }
    $content = $content.Replace($emptyBlock, $objectsBlock + ',')
    $content = [regex]::Replace($content, '"lastModified": "[^"]*"', '"lastModified": "2026/10/21 00:00:00"', 1)
    [IO.File]::WriteAllText($pieceFile.FullName, $content, [Text.UTF8Encoding]::new($false))

    foreach ($destinationDirectory in $pieceDestinations) {
        New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
        Copy-Item -LiteralPath $pieceFile.FullName -Destination (Join-Path $destinationDirectory $pieceFile.Name) -Force
    }
}

$sourceCatalog = Join-Path $repositoryRoot 'Assets\Naraku\environment_models.cfg'
$catalogLines = Get-Content -LiteralPath $sourceCatalog -Encoding UTF8
$firstLayerIndex = [Array]::IndexOf($catalogLines, '# First-layer abyss scenery (Kenney CC0)')
if ($firstLayerIndex -lt 0) { throw '第一層モデル登録が見つかりません。' }
$firstLayerCatalog = $catalogLines[$firstLayerIndex..($catalogLines.Count - 1)]
foreach ($catalogPath in @(
    (Join-Path $repositoryRoot 'NarakuEditor\Assets\Naraku\environment_models.cfg'),
    (Join-Path $repositoryRoot 'NarakuGame\Assets\Naraku\environment_models.cfg'))) {
    $catalogContent = Get-Content -LiteralPath $catalogPath -Raw -Encoding UTF8
    if ($catalogContent -notmatch 'l1_castle_bridge') {
        [IO.File]::AppendAllText($catalogPath,
            "`n" + ($firstLayerCatalog -join "`n") + "`n",
            [Text.UTF8Encoding]::new($false))
    }
}

$noticeSource = Join-Path $repositoryRoot 'Assets\Models\AbyssLayer1\THIRD_PARTY_NOTICES.md'
foreach ($noticeDestination in @(
    (Join-Path $repositoryRoot 'NarakuEditor\Assets\Models\AbyssLayer1\THIRD_PARTY_NOTICES.md'),
    (Join-Path $repositoryRoot 'NarakuGame\Assets\Models\AbyssLayer1\THIRD_PARTY_NOTICES.md'))) {
    Copy-Item -LiteralPath $noticeSource -Destination $noticeDestination -Force
}

Write-Host "First-layer atmosphere applied to $($pieceFiles.Count) pieces."
