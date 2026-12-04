param(
    [Parameter(Mandatory = $true)][string]$SdkBin,
    [Parameter(Mandatory = $true)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$SdkBin = $SdkBin.TrimEnd('.')
$fxc = Join-Path $SdkBin 'x64/fxc.exe'
if (!(Test-Path -LiteralPath $fxc -PathType Leaf)) {
    $sdkRoot = Split-Path -Parent $SdkBin
    $sdk = Get-ChildItem -LiteralPath $sdkRoot -Directory |
        Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' -and
            (Test-Path -LiteralPath (Join-Path $_.FullName 'x64/fxc.exe') -PathType Leaf) } |
        Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
    if (!$sdk) { throw 'The Windows SDK shader compiler (fxc.exe) is required.' }
    $fxc = Join-Path $sdk.FullName 'x64/fxc.exe'
}
$output = [IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Path $output -Force | Out-Null
$compilerTime = (Get-Item -LiteralPath $fxc).LastWriteTimeUtc
$scriptTime = (Get-Item -LiteralPath $PSCommandPath).LastWriteTimeUtc

function Build-Shader([string]$Source, [string]$Name, [string]$Profile, [string]$EntryPoint, [string[]]$Flags) {
    $destination = Join-Path $output ($Name + '.cso')
    $sourceTime = (Get-Item -LiteralPath $Source).LastWriteTimeUtc
    if (Test-Path -LiteralPath $destination -PathType Leaf) {
        $compiledTime = (Get-Item -LiteralPath $destination).LastWriteTimeUtc
        if ($compiledTime -ge $sourceTime -and $compiledTime -ge $compilerTime -and $compiledTime -ge $scriptTime) { return }
    }
    $temporary = $destination + '.tmp'
    & $fxc /nologo /T $Profile /E $EntryPoint /Fo $temporary @Flags $Source
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $temporary -PathType Leaf)) {
        throw "Shader compilation failed: $Name"
    }
    Move-Item -LiteralPath $temporary -Destination $destination -Force
}

Get-ChildItem -LiteralPath (Join-Path $repo 'NarakuGame/Shaders') -Filter '*.hlsl' -File | ForEach-Object {
    $stage = ($_.BaseName -split '\.')[-1]
    if ($stage -notin @('vs', 'ps')) { throw "Unrecognized shader stage: $($_.Name)" }
    Build-Shader $_.FullName $_.BaseName "${stage}_5_0" 'main' @('/Od', '/Zi')
}
$title = Join-Path $repo 'Assets/Title/terrain.hlsl'
Build-Shader $title 'Title.vs' 'vs_5_0' 'VSMain' @('/Ges')
Build-Shader $title 'Title.ps' 'ps_5_0' 'PSMain' @('/Ges')
Build-Shader $title 'TitleShadow.vs' 'vs_5_0' 'VSShadow' @('/Ges')
