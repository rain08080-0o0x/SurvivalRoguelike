param(
    [Parameter(Mandatory = $true)][string]$SourcePath,
    [ValidateSet('seeker-camp','upper-layers')][string]$Region = 'upper-layers'
)
$ErrorActionPreference = 'Stop'
$repository = Split-Path -Parent $PSScriptRoot
$folder = if ($Region -eq 'upper-layers') { 'UpperLayers' } else { 'SeekerCamp' }
$gameModels = Join-Path $repository "NarakuGame/Assets/Models/WebTerrain/$folder"
$editorModels = Join-Path $repository "NarakuEditor/Assets/Models/WebTerrain/$folder"
$sourceModels = Join-Path $repository "Assets/Models/WebTerrain/$folder"
& node (Join-Path $PSScriptRoot 'Export-WebTerrain.mjs') --source $SourcePath --output $gameModels --region $Region
if ($LASTEXITCODE -ne 0) { throw 'Web terrain export failed.' }
New-Item -ItemType Directory -Path $editorModels -Force | Out-Null
New-Item -ItemType Directory -Path $sourceModels -Force | Out-Null
Get-ChildItem -LiteralPath $gameModels -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $editorModels -Force
    Copy-Item -LiteralPath $_.FullName -Destination $sourceModels -Force
}
Write-Host 'Web terrain trial assets generated for Game and Editor.'
