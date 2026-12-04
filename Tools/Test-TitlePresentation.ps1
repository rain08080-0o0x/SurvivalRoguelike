$ErrorActionPreference = 'Stop'
$repository = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installation = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual C++ tools not found.' }
$vcvars = Join-Path $installation 'VC/Auxiliary/Build/vcvars64.bat'
$objects = Join-Path $repository 'Intermediate/Release/Game'
$scratch = Join-Path $repository 'Temp/TitlePresentationTests'
New-Item -ItemType Directory -Path $scratch -Force | Out-Null
$compiledShaders = Join-Path $repository 'Output/Release/Game/Assets/Shaders'
$testShaders = Join-Path $scratch 'Assets/Shaders'
New-Item -ItemType Directory -Path $testShaders -Force | Out-Null
foreach ($name in 'Title.vs.cso', 'Title.ps.cso', 'TitleShadow.vs.cso') {
    Copy-Item -LiteralPath (Join-Path $compiledShaders $name) -Destination $testShaders -Force
}
$inputs = @('Texture', 'imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets') | ForEach-Object {
    $path = Join-Path $objects "${_}.obj"
    if (-not (Test-Path -LiteralPath $path)) { throw 'Build NarakuGame Release x64 before running this test.' }
    '"' + $path + '"'
}
$command = '"' + $vcvars + '" >nul && cl /nologo /EHsc /std:c++17 /utf-8 /MT /O2 ' +
    '/I"' + $repository + '\NarakuGame\Source" /I"' + $repository + '\DX22_Project" ' +
    '"' + $PSScriptRoot + '\Tests\TitlePresentationTests.cpp" ' + ($inputs -join ' ') +
    ' /Fe:"' + $scratch + '\TitlePresentationTests.exe" /Fo:"' + $scratch + '\TitlePresentationTests.obj" ' +
    '/link /LTCG /LIBPATH:"' + $repository + '\DX22_Project" windowscodecs.lib ole32.lib user32.lib imm32.lib'
& cmd.exe /d /s /c $command
if ($LASTEXITCODE -ne 0) { throw 'Title test compilation failed.' }
Push-Location $repository
try {
    & (Join-Path $scratch 'TitlePresentationTests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Title presentation test failed.' }
}
finally { Pop-Location }
