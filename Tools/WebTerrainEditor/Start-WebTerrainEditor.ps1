param(
    [Parameter(Mandatory = $true)]
    [string]$SourcePath
)
$ErrorActionPreference = 'Stop'
& node (Join-Path $PSScriptRoot 'server.mjs') (Resolve-Path -LiteralPath $SourcePath).Path
exit $LASTEXITCODE
