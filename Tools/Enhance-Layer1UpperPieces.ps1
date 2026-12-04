param(
    [string]$SourceAssets = ""
)

$ErrorActionPreference = 'Stop'

$repositoryRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($SourceAssets)) {
    $SourceAssets = Join-Path $repositoryRoot 'NarakuEditor\Assets'
}
$pieceDirectory = Join-Path $SourceAssets 'Naraku\Pieces\Layer1\Completed'
$pieceFiles = @(Get-ChildItem -LiteralPath $pieceDirectory -Filter 'layer1_upper_*.json' | Sort-Object Name)
if ($pieceFiles.Count -ne 14) {
    throw "第一層上層の改修対象は14件必要です。実際: $($pieceFiles.Count)件"
}

$designs = @{
    'layer1_upper_center_01' = @{ Mode = 0; Bridge = 'horizontal'; Objects = 'gate' }
    'layer1_upper_center_02' = @{ Mode = 1; Bridge = 'vertical'; Objects = 'courtyard' }
    'layer1_upper_center_03' = @{ Mode = 2; Bridge = 'horizontal'; Objects = 'bridge' }
    'layer1_upper_center_04' = @{ Mode = 3; Bridge = 'vertical'; Objects = 'scaffold' }
    'layer1_upper_center_05' = @{ Mode = 4; Bridge = 'horizontal'; Objects = 'dungeon' }
    'layer1_upper_center_06' = @{ Mode = 5; Bridge = 'vertical'; Objects = 'tower' }
    'layer1_upper_corner_north_east' = @{ Mode = 6; Bridge = 'horizontal'; Objects = 'northEastWall' }
    'layer1_upper_corner_north_west' = @{ Mode = 7; Bridge = 'vertical'; Objects = 'northWestWall' }
    'layer1_upper_corner_south_east' = @{ Mode = 8; Bridge = 'vertical'; Objects = 'southEastWall' }
    'layer1_upper_corner_south_west' = @{ Mode = 9; Bridge = 'horizontal'; Objects = 'southWestWall' }
    'layer1_upper_edge_east' = @{ Mode = 10; Bridge = 'vertical'; Objects = 'eastWall' }
    'layer1_upper_edge_north' = @{ Mode = 11; Bridge = 'horizontal'; Objects = 'northWall' }
    'layer1_upper_edge_south' = @{ Mode = 12; Bridge = 'horizontal'; Objects = 'southWall' }
    'layer1_upper_edge_west' = @{ Mode = 13; Bridge = 'vertical'; Objects = 'westWall' }
}

$modelScale = @{
    l1_castle_bridge = 7.0
    l1_castle_bridge_pillar = 7.0
    l1_castle_flag_long = 2.0
    l1_castle_metal_gate = 4.0
    l1_castle_rocks = 2.0
    l1_castle_tower_base = 4.0
    l1_castle_tower_open = 4.0
    l1_castle_fence = 2.0
    l1_castle_pillar = 3.0
    l1_castle_stud = 3.0
    l1_dungeon_bars = 0.75
    l1_dungeon_corridor = 0.65
    l1_dungeon_stairs = 0.5
    l1_dungeon_corner = 0.4
    l1_mini_banner = 3.0
    l1_mini_column = 3.0
    l1_mini_rocks = 2.0
    l1_mini_wood_structure = 3.0
    l1_mini_wood_support = 3.0
    l1_mini_gate = 3.0
}

$modelFootprint = @{
    l1_castle_bridge = @(4, 4); l1_castle_bridge_pillar = @(4, 4)
    l1_castle_flag_long = @(1, 1); l1_castle_metal_gate = @(1, 2)
    l1_castle_rocks = @(2, 2); l1_castle_tower_base = @(2, 2)
    l1_castle_tower_open = @(2, 2); l1_castle_fence = @(2, 2)
    l1_castle_pillar = @(2, 2); l1_castle_stud = @(1, 1)
    l1_dungeon_bars = @(2, 1); l1_dungeon_corridor = @(3, 3)
    l1_dungeon_stairs = @(3, 3); l1_dungeon_corner = @(3, 3)
    l1_mini_banner = @(1, 1); l1_mini_column = @(1, 1)
    l1_mini_rocks = @(1, 1); l1_mini_wood_structure = @(2, 2)
    l1_mini_wood_support = @(2, 1); l1_mini_gate = @(2, 1)
}

$objectLayouts = @{
    gate = @(
        @('l1_castle_pillar', 4, 5, 0, 0), @('l1_castle_pillar', 10, 5, 0, 0),
        @('l1_castle_metal_gate', 7, 5, 0, 0), @('l1_castle_flag_long', 4, 8, 0, 0),
        @('l1_castle_flag_long', 10, 8, 0, 0), @('l1_castle_bridge_pillar', 6, 7, 1, 1)
    )
    courtyard = @(
        @('l1_castle_tower_open', 3, 3, 0, 0), @('l1_castle_tower_base', 10, 10, 2, 0),
        @('l1_mini_column', 4, 10, 0, 0), @('l1_mini_column', 10, 4, 0, 0),
        @('l1_castle_flag_long', 6, 7, 1, 0), @('l1_castle_flag_long', 8, 7, 3, 0)
    )
    bridge = @(
        @('l1_castle_bridge', 6, 7, 1, 1), @('l1_castle_pillar', 3, 5, 0, 0),
        @('l1_castle_pillar', 11, 5, 0, 0), @('l1_castle_stud', 4, 8, 0, 1),
        @('l1_castle_stud', 10, 8, 0, 1), @('l1_castle_flag_long', 7, 6, 0, 1)
    )
    scaffold = @(
        @('l1_mini_wood_structure', 4, 4, 0, 0), @('l1_mini_wood_structure', 9, 9, 2, 0),
        @('l1_mini_wood_support', 4, 9, 1, 0), @('l1_mini_wood_support', 9, 4, 1, 0),
        @('l1_mini_gate', 7, 7, 0, 1), @('l1_mini_banner', 7, 10, 0, 0)
    )
    dungeon = @(
        @('l1_dungeon_corner', 3, 3, 0, 0), @('l1_dungeon_corner', 10, 10, 2, 0),
        @('l1_dungeon_bars', 4, 7, 1, 0), @('l1_dungeon_bars', 10, 7, 1, 0),
        @('l1_mini_column', 7, 5, 0, 0), @('l1_mini_column', 7, 9, 0, 0)
    )
    tower = @(
        @('l1_castle_tower_base', 6, 3, 0, 0), @('l1_castle_tower_open', 6, 9, 2, 0),
        @('l1_castle_pillar', 3, 7, 0, 0), @('l1_castle_pillar', 11, 7, 0, 0),
        @('l1_castle_flag_long', 6, 7, 0, 1), @('l1_castle_flag_long', 8, 7, 0, 1)
    )
    northEastWall = @(
        @('l1_castle_tower_base', 10, 2, 0, 0), @('l1_castle_pillar', 6, 2, 0, 0),
        @('l1_castle_fence', 8, 3, 0, 0), @('l1_castle_pillar', 11, 6, 0, 0),
        @('l1_castle_flag_long', 9, 5, 0, 0), @('l1_castle_rocks', 5, 5, 0, 0)
    )
    northWestWall = @(
        @('l1_castle_tower_base', 2, 2, 0, 0), @('l1_castle_pillar', 6, 2, 0, 0),
        @('l1_castle_fence', 4, 3, 0, 0), @('l1_castle_pillar', 2, 7, 0, 0),
        @('l1_castle_flag_long', 5, 5, 0, 0), @('l1_castle_rocks', 8, 5, 0, 0)
    )
    southEastWall = @(
        @('l1_castle_tower_base', 10, 10, 0, 0), @('l1_castle_pillar', 6, 11, 0, 0),
        @('l1_castle_fence', 8, 9, 0, 0), @('l1_castle_pillar', 11, 7, 0, 0),
        @('l1_castle_flag_long', 7, 8, 0, 0), @('l1_castle_rocks', 5, 8, 0, 0)
    )
    southWestWall = @(
        @('l1_castle_tower_base', 2, 10, 0, 0), @('l1_castle_pillar', 6, 11, 0, 0),
        @('l1_castle_fence', 4, 10, 0, 0), @('l1_castle_pillar', 2, 7, 0, 0),
        @('l1_castle_flag_long', 5, 9, 0, 0), @('l1_castle_rocks', 8, 8, 0, 0)
    )
    eastWall = @(
        @('l1_castle_pillar', 11, 3, 0, 0), @('l1_castle_pillar', 11, 10, 0, 0),
        @('l1_castle_fence', 10, 5, 1, 0), @('l1_castle_fence', 10, 8, 1, 0),
        @('l1_castle_flag_long', 9, 4, 0, 0), @('l1_castle_flag_long', 9, 10, 0, 0)
    )
    northWall = @(
        @('l1_castle_pillar', 3, 2, 0, 0), @('l1_castle_pillar', 10, 2, 0, 0),
        @('l1_castle_fence', 5, 3, 0, 0), @('l1_castle_fence', 8, 3, 0, 0),
        @('l1_castle_flag_long', 4, 4, 0, 0), @('l1_castle_flag_long', 10, 4, 0, 0)
    )
    southWall = @(
        @('l1_castle_pillar', 3, 11, 0, 0), @('l1_castle_pillar', 10, 11, 0, 0),
        @('l1_castle_fence', 5, 10, 0, 0), @('l1_castle_fence', 8, 10, 0, 0),
        @('l1_castle_flag_long', 4, 9, 0, 0), @('l1_castle_flag_long', 10, 9, 0, 0)
    )
    westWall = @(
        @('l1_castle_pillar', 2, 3, 0, 0), @('l1_castle_pillar', 2, 10, 0, 0),
        @('l1_castle_fence', 3, 5, 1, 0), @('l1_castle_fence', 3, 8, 1, 0),
        @('l1_castle_flag_long', 4, 4, 0, 0), @('l1_castle_flag_long', 4, 10, 0, 0)
    )
}

function Add-OrSetProperty($Object, [string]$Name, $Value) {
    if ($null -eq $Object.PSObject.Properties[$Name]) {
        $Object | Add-Member -NotePropertyName $Name -NotePropertyValue $Value
    } else {
        $Object.$Name = $Value
    }
}

function Get-FeatureHeight([int]$Mode, [int]$X, [int]$Z) {
    $features = @(
        @(4.0, 4.0, 7.0, 13.0, 10.5, -5.5, 12.0),
        @(3.5, 10.5, 6.5, 10.5, 3.5, -5.5, 11.0),
        @(4.0, 7.5, 7.5, 11.0, 4.0, -5.0, 10.0),
        @(3.5, 4.0, 10.5, 11.0, 10.0, -5.5, 11.0),
        @(4.5, 7.5, 7.5, 11.0, 7.5, -6.0, 15.0),
        @(3.5, 7.5, 3.5, 13.0, 7.5, -5.0, 12.0),
        @(3.5, 11.0, 3.5, 12.0, 6.0, -4.5, 10.0),
        @(3.5, 3.5, 3.5, 12.0, 9.0, -4.5, 10.0),
        @(3.5, 11.0, 11.0, 12.0, 6.0, -4.5, 10.0),
        @(3.5, 3.5, 11.0, 12.0, 9.0, -4.5, 10.0),
        @(3.5, 11.0, 7.5, 12.0, 5.0, -5.0, 11.0),
        @(3.5, 7.5, 3.5, 12.0, 10.0, -5.0, 11.0),
        @(3.5, 7.5, 11.0, 12.0, 5.0, -5.0, 11.0),
        @(3.5, 3.5, 7.5, 12.0, 10.0, -5.0, 11.0)
    )
    $f = $features[$Mode]
    $highDistance = (($X - $f[1]) * ($X - $f[1])) + (($Z - $f[2]) * ($Z - $f[2]))
    $lowDistance = (($X - $f[4]) * ($X - $f[4])) + (($Z - $f[5]) * ($Z - $f[5]))
    $high = [double]$f[3] * [Math]::Exp(-$highDistance / (2.0 * $f[0] * $f[0]))
    $low = [double]$f[6] * [Math]::Exp(-$lowDistance / 18.0)
    $ridge = 1.4 * [Math]::Sin(($X + $Mode) * 0.62) * [Math]::Cos(($Z - $Mode) * 0.48)
    return $high - $low + $ridge
}

function New-Cell([bool]$Deleted, [int]$TextureId) {
    return [pscustomobject][ordered]@{
        deleted = $Deleted
        walkable = (-not $Deleted)
        hole = $false
        ropeAllowed = (-not $Deleted)
        miningAllowed = (-not $Deleted)
        enemySpawnAllowed = (-not $Deleted)
        groundTextureId = $TextureId
        waterDepth = 'none'
    }
}

function New-EnvironmentObject([object[]]$Entry) {
    $id = [string]$Entry[0]
    $scale = [double]$modelScale[$id]
    return [pscustomobject][ordered]@{
        modelId = $id
        cell = [pscustomobject][ordered]@{ x = [int]$Entry[1]; z = [int]$Entry[2] }
        scale = [pscustomobject][ordered]@{ x = $scale; y = $scale; z = $scale }
        rotationQuarterTurns = [int]$Entry[3]
        floorLayerId = [int]$Entry[4]
    }
}

foreach ($pieceFile in $pieceFiles) {
    $piece = Get-Content -LiteralPath $pieceFile.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
    $design = $designs[$piece.id]
    if ($null -eq $design) { throw "設計がありません: $($piece.id)" }

    $width = [int]$piece.gridWidth
    $depth = [int]$piece.gridDepth
    $newHeights = [Collections.Generic.List[double]]::new()
    for ($z = 0; $z -lt $depth; ++$z) {
        for ($x = 0; $x -lt $width; ++$x) {
            $oldHeight = [double]$piece.heights[$z * $width + $x]
            $edgeDistance = [Math]::Min([Math]::Min($x, $width - 1 - $x), [Math]::Min($z, $depth - 1 - $z))
            if ($edgeDistance -le 1) {
                $newHeight = $oldHeight
            } else {
                $blend = [Math]::Min(1.0, ($edgeDistance - 1.0) / 3.0)
                $feature = Get-FeatureHeight ([int]$design.Mode) $x $z
                $newHeight = ($oldHeight * (1.0 - 0.45 * $blend)) + ($feature * 0.72 * $blend)
                $newHeight = [Math]::Round($newHeight * 2.0) / 2.0
                $newHeight = [Math]::Max(-7.5, [Math]::Min(10.5, $newHeight))
            }
            $newHeights.Add($newHeight)
        }
    }

    $bridgeHeight = 4.5
    $floorCells = [Collections.Generic.List[object]]::new()
    $floorHeights = [Collections.Generic.List[double]]::new()
    for ($i = 0; $i -lt $width * $depth; ++$i) { $floorHeights.Add(0.0) }
    for ($z = 0; $z -lt $depth - 1; ++$z) {
        for ($x = 0; $x -lt $width - 1; ++$x) {
            $isBridge = if ($design.Bridge -eq 'horizontal') {
                $x -ge 3 -and $x -le 11 -and $z -ge 6 -and $z -le 8
            } else {
                $z -ge 3 -and $z -le 11 -and $x -ge 6 -and $x -le 8
            }
            $floorCells.Add((New-Cell (-not $isBridge) 2))
        }
    }

    if ($design.Bridge -eq 'horizontal') {
        foreach ($x in @(2, 3)) {
            $startHeight = [double]$newHeights[$x]
            foreach ($z in 0..7) {
                $t = $z / 7.0
                $newHeights[$z * $width + $x] = $startHeight + ($bridgeHeight - $startHeight) * $t
            }
            $newHeights[8 * $width + $x] = $bridgeHeight
        }
        foreach ($x in @(12, 13)) {
            $endHeight = [double]$newHeights[15 * $width + $x]
            $newHeights[7 * $width + $x] = $bridgeHeight
            foreach ($z in 8..15) {
                $t = ($z - 8) / 7.0
                $newHeights[$z * $width + $x] = $bridgeHeight + ($endHeight - $bridgeHeight) * $t
            }
        }
    } else {
        foreach ($z in @(2, 3)) {
            $startHeight = [double]$newHeights[$z * $width]
            foreach ($x in 0..7) {
                $t = $x / 7.0
                $newHeights[$z * $width + $x] = $startHeight + ($bridgeHeight - $startHeight) * $t
            }
            $newHeights[$z * $width + 8] = $bridgeHeight
        }
        foreach ($z in @(12, 13)) {
            $endHeight = [double]$newHeights[$z * $width + 15]
            $newHeights[$z * $width + 7] = $bridgeHeight
            foreach ($x in 8..15) {
                $t = ($x - 8) / 7.0
                $newHeights[$z * $width + $x] = $bridgeHeight + ($endHeight - $bridgeHeight) * $t
            }
        }
    }

    $piece.heights = @($newHeights)
    foreach ($cell in @($piece.cells)) {
        Add-OrSetProperty $cell 'hole' $false
    }
    $approachCells = if ($design.Bridge -eq 'horizontal') {
        @((0..7 | ForEach-Object { [pscustomobject]@{ X = 2; Z = $_ } })) +
            @((7..14 | ForEach-Object { [pscustomobject]@{ X = 12; Z = $_ } }))
    } else {
        @((0..7 | ForEach-Object { [pscustomobject]@{ X = $_; Z = 2 } })) +
            @((7..14 | ForEach-Object { [pscustomobject]@{ X = $_; Z = 12 } }))
    }
    foreach ($cellPosition in $approachCells) {
        $cell = $piece.cells[[int]$cellPosition.Z * ($width - 1) + [int]$cellPosition.X]
        Add-OrSetProperty $cell 'deleted' $false
        Add-OrSetProperty $cell 'walkable' $true
        Add-OrSetProperty $cell 'hole' $false
        Add-OrSetProperty $cell 'waterDepth' 'none'
    }
    Add-OrSetProperty $piece 'additionalFloorLayers' @(
        [pscustomobject][ordered]@{
            id = 1
            category = 'bridge'
            baseHeight = $bridgeHeight
            heights = @($floorHeights)
            cells = @($floorCells)
        }
    )
    Add-OrSetProperty $piece 'mainFloorCategory' 'normal'
    Add-OrSetProperty $piece 'holeRope' ([pscustomobject][ordered]@{
        enabled = $false
        supportCell = [pscustomobject][ordered]@{ x = 0; z = 0 }
        holeCell = [pscustomobject][ordered]@{ x = 0; z = 0 }
        floorLayerId = 0
    })
    if ($null -eq $piece.PSObject.Properties['fishingPoints']) {
        Add-OrSetProperty $piece 'fishingPoints' @()
    }

    $reserved = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($entry in $objectLayouts[$design.Objects]) {
        $footprint = $modelFootprint[[string]$entry[0]]
        $footprintX = [int]$footprint[0]
        $footprintZ = [int]$footprint[1]
        if (([int]$entry[3] -band 1) -ne 0) {
            $temporary = $footprintX; $footprintX = $footprintZ; $footprintZ = $temporary
        }
        for ($z = [int]$entry[2]; $z -lt [int]$entry[2] + $footprintZ; ++$z) {
            for ($x = [int]$entry[1]; $x -lt [int]$entry[1] + $footprintX; ++$x) {
                $key = "$x,$z,$($entry[4])"
                if (-not $reserved.Add($key)) { throw "環境物の占有セルが重複しています: $($piece.id) $key" }
            }
        }
    }
    $piece.environmentObjects = @($objectLayouts[$design.Objects] | ForEach-Object { New-EnvironmentObject $_ })

    $miningCandidates = if ($design.Bridge -eq 'horizontal') {
        @(@(2, 11), @(7, 3), @(12, 11), @(2, 5), @(12, 5), @(7, 11), @(1, 7), @(13, 7))
    } else {
        @(@(3, 2), @(11, 7), @(3, 12), @(11, 2), @(7, 11), @(7, 1), @(3, 7), @(11, 12))
    }
    $miningCells = @($miningCandidates | Where-Object {
        -not $reserved.Contains("$($_[0]),$($_[1]),0")
    } | Select-Object -First 3)
    if ($miningCells.Count -ne 3) { throw "採掘地点の空きセルが不足しています: $($piece.id)" }
    $newMining = [Collections.Generic.List[object]]::new()
    for ($i = 0; $i -lt $miningCells.Count; ++$i) {
        $newMining.Add([pscustomobject][ordered]@{
            id = "mining_$($i + 1)"
            cell = [pscustomobject][ordered]@{ x = $miningCells[$i][0]; z = $miningCells[$i][1] }
            visualType = $i % 3
            initiallyRecorded = $false
            floorLayerId = 0
        })
    }
    $piece.miningPoints = @($newMining)

    $connections = [Collections.Generic.List[object]]::new()
    if ($design.Bridge -eq 'horizontal') {
        $connections.Add([pscustomobject][ordered]@{
            fromFloorLayerId = 0; fromCell = [pscustomobject][ordered]@{ x = 2; z = 7 }
            toFloorLayerId = 1; toCell = [pscustomobject][ordered]@{ x = 3; z = 7 }; type = 'walk'
        })
        $connections.Add([pscustomobject][ordered]@{
            fromFloorLayerId = 1; fromCell = [pscustomobject][ordered]@{ x = 11; z = 7 }
            toFloorLayerId = 0; toCell = [pscustomobject][ordered]@{ x = 12; z = 7 }; type = 'walk'
        })
    } else {
        $connections.Add([pscustomobject][ordered]@{
            fromFloorLayerId = 0; fromCell = [pscustomobject][ordered]@{ x = 7; z = 2 }
            toFloorLayerId = 1; toCell = [pscustomobject][ordered]@{ x = 7; z = 3 }; type = 'walk'
        })
        $connections.Add([pscustomobject][ordered]@{
            fromFloorLayerId = 1; fromCell = [pscustomobject][ordered]@{ x = 7; z = 11 }
            toFloorLayerId = 0; toCell = [pscustomobject][ordered]@{ x = 7; z = 12 }; type = 'walk'
        })
    }

    $walkableCells = [Collections.Generic.List[object]]::new()
    for ($z = 0; $z -lt $depth - 1; ++$z) {
        for ($x = 0; $x -lt $width - 1; ++$x) {
            $cell = $piece.cells[$z * ($width - 1) + $x]
            if ($cell.deleted -or -not $cell.walkable -or $cell.hole -or $cell.waterDepth -eq 'lake') { continue }
            $height = ([double]$newHeights[$z * $width + $x] +
                [double]$newHeights[$z * $width + $x + 1] +
                [double]$newHeights[($z + 1) * $width + $x] +
                [double]$newHeights[($z + 1) * $width + $x + 1]) / 4.0
            $walkableCells.Add([pscustomobject]@{ X = $x; Z = $z; Height = $height })
        }
    }
    $bestRope = $null
    $bestDifference = 0.0
    foreach ($from in $walkableCells) {
        foreach ($to in $walkableCells) {
            $distance = [Math]::Abs($from.X - $to.X) + [Math]::Abs($from.Z - $to.Z)
            $difference = [Math]::Abs($from.Height - $to.Height)
            if ($distance -lt 2 -or $distance -gt 5 -or $difference -lt 2.0 -or $difference -le $bestDifference) { continue }
            $bestDifference = $difference
            $bestRope = @($from, $to)
        }
    }
    if ($null -ne $bestRope) {
        $high = if ($bestRope[0].Height -ge $bestRope[1].Height) { $bestRope[0] } else { $bestRope[1] }
        $low = if ($bestRope[0].Height -lt $bestRope[1].Height) { $bestRope[0] } else { $bestRope[1] }
        $connections.Add([pscustomobject][ordered]@{
            fromFloorLayerId = 0; fromCell = [pscustomobject][ordered]@{ x = $high.X; z = $high.Z }
            toFloorLayerId = 0; toCell = [pscustomobject][ordered]@{ x = $low.X; z = $low.Z }; type = 'rope'
        })
    }
    Add-OrSetProperty $piece 'floorConnections' @($connections)
    $piece.rope = [pscustomobject][ordered]@{
        enabled = $false
        top = [pscustomobject][ordered]@{ x = 0; z = 0 }
        bottom = [pscustomobject][ordered]@{ x = 0; z = 0 }
    }

    $piece.version = 4
    $piece.lastModified = '2026/10/23 13:00:00'
    $json = $piece | ConvertTo-Json -Depth 20
    [IO.File]::WriteAllText($pieceFile.FullName, $json + "`n", [Text.UTF8Encoding]::new($false))
}

Write-Host "第一層上層の14小ステージを立体化しました: $pieceDirectory"
