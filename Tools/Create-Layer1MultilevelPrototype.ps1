param(
    [string]$SourceAssets = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repositoryRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($SourceAssets)) {
    $SourceAssets = Join-Path $repositoryRoot 'NarakuEditor\Assets'
}
$pieceDirectory = Join-Path $SourceAssets 'Naraku\Pieces\Layer1\Completed'
$outputPath = Join-Path $pieceDirectory 'layer1_upper_multilevel_abyss_crossing.json'
$gridSize = 16
$cellWidth = $gridSize - 1

function New-GridPoint([int]$X, [int]$Z) {
    return [pscustomobject][ordered]@{ x = $X; z = $Z }
}

function New-Cell([bool]$Enabled, [bool]$Hole, [int]$TextureId) {
    return [pscustomobject][ordered]@{
        deleted = (-not $Enabled -and -not $Hole)
        walkable = ($Enabled -or $Hole)
        hole = $Hole
        ropeAllowed = ($Enabled -and -not $Hole)
        miningAllowed = ($Enabled -and -not $Hole)
        enemySpawnAllowed = ($Enabled -and -not $Hole)
        groundTextureId = $TextureId
        waterDepth = 'none'
    }
}

function New-EnvironmentObject(
    [string]$ModelId,
    [int]$X,
    [int]$Z,
    [double]$Scale,
    [int]$Rotation,
    [int]$FloorLayerId) {
    return [pscustomobject][ordered]@{
        modelId = $ModelId
        cell = New-GridPoint $X $Z
        scale = [pscustomobject][ordered]@{ x = $Scale; y = $Scale; z = $Scale }
        rotationQuarterTurns = $Rotation
        floorLayerId = $FloorLayerId
    }
}

function New-MiningPoint([string]$Id, [int]$X, [int]$Z, [int]$VisualType, [int]$FloorLayerId) {
    return [pscustomobject][ordered]@{
        id = $Id
        cell = New-GridPoint $X $Z
        visualType = $VisualType
        initiallyRecorded = $false
        floorLayerId = $FloorLayerId
    }
}

function New-FloorConnection(
    [int]$FromFloor,
    [int]$FromX,
    [int]$FromZ,
    [int]$ToFloor,
    [int]$ToX,
    [int]$ToZ,
    [string]$Type) {
    return [pscustomobject][ordered]@{
        fromFloorLayerId = $FromFloor
        fromCell = New-GridPoint $FromX $FromZ
        toFloorLayerId = $ToFloor
        toCell = New-GridPoint $ToX $ToZ
        type = $Type
    }
}

$mainHeights = [Collections.Generic.List[double]]::new()
for ($z = 0; $z -lt $gridSize; ++$z) {
    for ($x = 0; $x -lt $gridSize; ++$x) {
        $height = 0.0
        $zApproachHeight = [Math]::Max(0.0, [Math]::Min(4.0,
            [Math]::Min(($z - 2) * 0.8, (13 - $z) * 0.8)))
        if ($x -le 5) {
            $height = [Math]::Min($x * 0.8, $zApproachHeight)
        }
        elseif ($x -ge 10) {
            $height = [Math]::Min((15 - $x) * 0.8, $zApproachHeight)
        }
        $mainHeights.Add($height)
    }
}

$mainCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $isAbyss = $x -ge 5 -and $x -le 9 -and $z -ge 3 -and $z -le 11
        $mainCells.Add((New-Cell (-not $isAbyss) $isAbyss 0))
    }
}

$middleHeights = [Collections.Generic.List[double]]::new()
for ($z = 0; $z -lt $gridSize; ++$z) {
    for ($x = 0; $x -lt $gridSize; ++$x) {
        $height = 0.0
        if ($x -ge 5 -and $x -le 10 -and $z -ge 3 -and $z -le 7) {
            $height = [double](7 - $z)
        }
        $middleHeights.Add($height)
    }
}

$middleCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $horizontalBridge = $x -ge 5 -and $x -le 9 -and $z -ge 6 -and $z -le 8
        $southDeck = $x -ge 5 -and $x -le 9 -and $z -ge 8 -and $z -le 10
        $upperRamp = $x -ge 6 -and $x -le 8 -and $z -ge 3 -and $z -le 6
        $middleCells.Add((New-Cell ($horizontalBridge -or $southDeck -or $upperRamp) $false 2))
    }
}

$upperHeights = [Collections.Generic.List[double]]::new()
for ($i = 0; $i -lt $gridSize * $gridSize; ++$i) {
    $upperHeights.Add(0.0)
}
$upperCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $observationDeck = $x -ge 4 -and $x -le 10 -and $z -ge 0 -and $z -le 3
        $upperCells.Add((New-Cell $observationDeck $false 1))
    }
}

$piece = [pscustomobject][ordered]@{
    version = 4
    id = 'layer1_upper_multilevel_abyss_crossing'
    displayName = '第一層上層・奈落の三層回廊'
    lastModified = '2026/10/28 00:00:00'
    abyssLayer = 1
    sublayerTag = 'upper'
    isSurface = $false
    sizePreset = '16x16'
    gridWidth = $gridSize
    gridDepth = $gridSize
    cellSize = 2
    stageRole = 'normal'
    stageCategory = 'plain_low'
    mainFloorCategory = 'normal'
    baseType = 'none'
    baseModelOffset = [pscustomobject][ordered]@{ x = 0; y = 0; z = 0 }
    edgeCategories = [pscustomobject][ordered]@{
        north = 'plain_low'; south = 'plain_low'; east = 'plain_low'; west = 'plain_low'
    }
    lockedEdges = [pscustomobject][ordered]@{
        north = $true; south = $true; east = $true; west = $true
    }
    heights = @($mainHeights)
    cells = @($mainCells)
    additionalFloorLayers = @(
        [pscustomobject][ordered]@{
            id = 1
            category = 'bridge'
            baseHeight = 4.0
            heights = @($middleHeights)
            cells = @($middleCells)
        },
        [pscustomobject][ordered]@{
            id = 2
            category = 'platform'
            baseHeight = 8.0
            heights = @($upperHeights)
            cells = @($upperCells)
        }
    )
    floorConnections = @(
        (New-FloorConnection 0 4 7 1 5 7 'walk'),
        (New-FloorConnection 1 9 7 0 10 7 'walk'),
        (New-FloorConnection 1 7 3 2 7 2 'walk'),
        (New-FloorConnection 2 9 2 0 12 2 'rope'),
        (New-FloorConnection 2 5 2 1 5 9 'rope')
    )
    rope = [pscustomobject][ordered]@{
        enabled = $false
        top = New-GridPoint 0 0
        bottom = New-GridPoint 0 0
    }
    holeRope = [pscustomobject][ordered]@{
        enabled = $false
        supportCell = New-GridPoint 0 0
        holeCell = New-GridPoint 0 0
        floorLayerId = 0
    }
    layerTransition = [pscustomobject][ordered]@{
        role = 'none'
        ropePointEnabled = $false
        ropePoint = New-GridPoint 0 0
        loadPointEnabled = $false
        loadPoint = New-GridPoint 0 0
    }
    miningPoints = @(
        (New-MiningPoint 'lower_ruin_mining' 1 12 0 0),
        (New-MiningPoint 'middle_bridge_mining' 6 9 1 1),
        (New-MiningPoint 'upper_watch_mining' 7 1 2 2)
    )
    fishingPoints = @()
    environmentObjects = @(
        (New-EnvironmentObject 'l1_castle_pillar' 4 5 3.0 0 0),
        (New-EnvironmentObject 'l1_castle_pillar' 10 5 3.0 0 0),
        (New-EnvironmentObject 'l1_castle_pillar' 4 10 3.0 0 0),
        (New-EnvironmentObject 'l1_castle_pillar' 10 10 3.0 0 0),
        (New-EnvironmentObject 'l1_castle_rocks' 1 2 2.0 0 0),
        (New-EnvironmentObject 'l1_castle_rocks' 12 12 2.0 1 0),
        (New-EnvironmentObject 'l1_castle_bridge' 4 6 7.0 1 1),
        (New-EnvironmentObject 'l1_castle_stud' 5 6 3.0 0 1),
        (New-EnvironmentObject 'l1_castle_stud' 9 8 3.0 0 1),
        (New-EnvironmentObject 'l1_castle_flag_long' 6 8 2.0 0 1),
        (New-EnvironmentObject 'l1_castle_flag_long' 8 8 2.0 0 1),
        (New-EnvironmentObject 'l1_castle_tower_base' 4 0 4.0 0 2),
        (New-EnvironmentObject 'l1_castle_tower_open' 8 0 4.0 0 2),
        (New-EnvironmentObject 'l1_mini_banner' 5 3 3.0 0 2),
        (New-EnvironmentObject 'l1_mini_banner' 9 3 3.0 0 2)
    )
    startReturnCandidate = [pscustomobject][ordered]@{
        enabled = $false
        cell = New-GridPoint 0 0
        facing = 'south'
    }
    surfaceFacility = [pscustomobject][ordered]@{
        type = 'none'
        cell = New-GridPoint 0 0
        facing = 'south'
        modelPath = ''
        offset = [pscustomobject][ordered]@{ x = 0; y = 0; z = 0 }
        scale = [pscustomobject][ordered]@{ x = 1; y = 1; z = 1 }
        rotationQuarterTurns = 0
    }
}

New-Item -ItemType Directory -Path $pieceDirectory -Force | Out-Null
$json = $piece | ConvertTo-Json -Depth 20
[IO.File]::WriteAllText($outputPath, $json + "`n", [Text.UTF8Encoding]::new($false))
Write-Host "三層小ステージを作成しました: $outputPath"
