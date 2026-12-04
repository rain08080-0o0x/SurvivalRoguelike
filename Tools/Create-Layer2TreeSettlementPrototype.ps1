param(
    [string]$SourceAssets = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repositoryRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($SourceAssets)) {
    $SourceAssets = Join-Path $repositoryRoot 'NarakuEditor\Assets'
}
$pieceDirectory = Join-Path $SourceAssets 'Naraku\Pieces\Layer2\Completed'
$outputPath = Join-Path $pieceDirectory 'layer2_upper_multilevel_tree_settlement.json'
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
    [int]$FloorLayerId,
    [bool]$PointLight = $false,
    [double]$LightOffsetY = 1.0) {
    return [pscustomobject][ordered]@{
        modelId = $ModelId
        cell = New-GridPoint $X $Z
        scale = [pscustomobject][ordered]@{ x = $Scale; y = $Scale; z = $Scale }
        rotationQuarterTurns = $Rotation
        floorLayerId = $FloorLayerId
        pointLight = [pscustomobject][ordered]@{
            enabled = $PointLight
            offsetY = $LightOffsetY
            color = [pscustomobject][ordered]@{ r = 1.0; g = 0.55; b = 0.20 }
            intensity = 1.2
            range = 8.0
        }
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
        $edgeRise = [Math]::Min([Math]::Min($x, 15 - $x), [Math]::Min($z, 15 - $z)) * 0.18
        $rootRise = if (($x -le 4 -and $z -ge 8) -or ($x -ge 11 -and $z -le 6)) { 0.75 } else { 0.0 }
        $mainHeights.Add([Math]::Min(1.5, $edgeRise + $rootRise))
    }
}

$mainCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $centralDrop = $x -ge 5 -and $x -le 9 -and $z -ge 4 -and $z -le 10
        $mainCells.Add((New-Cell (-not $centralDrop) $centralDrop 2))
    }
}

$middleHeights = [Collections.Generic.List[double]]::new()
for ($i = 0; $i -lt $gridSize * $gridSize; ++$i) { $middleHeights.Add(0.0) }
$middleCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $westDeck = $x -ge 1 -and $x -le 5 -and $z -ge 5 -and $z -le 10
        $eastDeck = $x -ge 9 -and $x -le 13 -and $z -ge 4 -and $z -le 9
        $bridge = $x -ge 5 -and $x -le 9 -and $z -ge 6 -and $z -le 7
        $middleCells.Add((New-Cell ($westDeck -or $eastDeck -or $bridge) $false 1))
    }
}

$upperHeights = [Collections.Generic.List[double]]::new()
for ($i = 0; $i -lt $gridSize * $gridSize; ++$i) { $upperHeights.Add(0.0) }
$upperCells = [Collections.Generic.List[object]]::new()
for ($z = 0; $z -lt $cellWidth; ++$z) {
    for ($x = 0; $x -lt $cellWidth; ++$x) {
        $northDeck = $x -ge 4 -and $x -le 10 -and $z -ge 0 -and $z -le 3
        $hangingWalk = $x -ge 6 -and $x -le 8 -and $z -ge 3 -and $z -le 7
        $upperCells.Add((New-Cell ($northDeck -or $hangingWalk) $false 1))
    }
}

$piece = [pscustomobject][ordered]@{
    version = 4
    id = 'layer2_upper_multilevel_tree_settlement'
    displayName = '第二層上層・樹洞の灯火集落'
    lastModified = '2026/10/28 00:00:00'
    abyssLayer = 2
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
        (New-FloorConnection 0 2 7 1 2 8 'rope'),
        (New-FloorConnection 0 12 5 1 12 5 'rope'),
        (New-FloorConnection 1 7 6 2 7 6 'rope'),
        (New-FloorConnection 2 5 2 0 4 2 'rope')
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
        (New-MiningPoint 'root_cavern_mining' 2 12 0 0),
        (New-MiningPoint 'west_deck_mining' 3 6 1 1),
        (New-MiningPoint 'upper_roost_mining' 9 1 2 2)
    )
    fishingPoints = @()
    environmentObjects = @(
        (New-EnvironmentObject 'environment_model_1788975349_0' 1 1 1.8 0 0),
        (New-EnvironmentObject 'environment_model_1788975559_0' 12 11 1.8 1 0),
        (New-EnvironmentObject 'l1_castle_rocks' 1 10 1.2 0 0),
        (New-EnvironmentObject 'l1_mini_wood_support' 11 2 1.4 1 0),
        (New-EnvironmentObject 'l2_wood_barrel' 3 3 1.0 0 0),
        (New-EnvironmentObject 'l2_wood_box' 11 10 1.0 0 0),
        (New-EnvironmentObject 'l2_wall_lantern' 3 2 1.0 0 0 $true 1.8),
        (New-EnvironmentObject 'l2_wall_lantern' 11 9 1.0 2 0 $true 1.8),
        (New-EnvironmentObject 'l2_wood_bridge_long' 5 6 1.0 0 1),
        (New-EnvironmentObject 'l2_wood_planks' 2 9 1.0 1 1),
        (New-EnvironmentObject 'l2_wood_post_a' 4 5 1.0 0 1),
        (New-EnvironmentObject 'l2_wood_post_b' 10 4 1.0 0 1),
        (New-EnvironmentObject 'l2_wall_lantern' 4 9 1.0 0 1 $true 1.8),
        (New-EnvironmentObject 'l2_wall_lantern' 10 8 1.0 2 1 $true 1.8),
        (New-EnvironmentObject 'l2_wood_bridge_short' 6 3 1.0 1 2),
        (New-EnvironmentObject 'l2_wood_ladder' 5 1 1.0 0 2),
        (New-EnvironmentObject 'l2_wood_board' 9 2 1.0 1 2),
        (New-EnvironmentObject 'l2_wall_lantern' 4 1 1.0 0 2 $true 1.8),
        (New-EnvironmentObject 'l2_wall_lantern' 10 1 1.0 2 2 $true 1.8)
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
Write-Host "第二層の樹洞集落を作成しました: $outputPath"
