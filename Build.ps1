# Build the editor module without opening or editing a user's Unreal project.
[CmdletBinding()]
param(
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games\UE_5.9')
)
$ErrorActionPreference = 'Stop'
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if (!(Test-Path -LiteralPath $build -PathType Leaf)) {
    throw "Cannot find $build. Pass -EngineRoot with the directory containing Engine."
}
$lab = Join-Path $PSScriptRoot 'Intermediate\BuildHost'
$plugin = Join-Path $lab 'Plugins\MapReports'
$project = Join-Path $lab 'BuildHost.uproject'
$descriptor = Join-Path $plugin 'MapReports.uplugin'
New-Item -ItemType Directory -Force -Path $plugin, "$lab\Content", "$lab\Config" | Out-Null
'{"FileVersion":3,"Plugins":[{"Name":"MapReports","Enabled":true}]}' |
    Set-Content -LiteralPath $project -Encoding ASCII
Copy-Item -LiteralPath "$PSScriptRoot\MapReports.uplugin" -Destination $descriptor -Force
Copy-Item -LiteralPath "$PSScriptRoot\Source" -Destination $plugin -Recurse -Force
& $build UnrealEditor Win64 Development "-Project=$project" "-Plugin=$descriptor" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "UnrealBuildTool failed with code $LASTEXITCODE." }

$bin = Join-Path $PSScriptRoot 'Binaries\Win64'
New-Item -ItemType Directory -Path $bin -Force | Out-Null
foreach ($file in 'UnrealEditor-MapReports.dll', 'UnrealEditor.modules', 'UnrealEditor.uclasses') {
    Copy-Item -LiteralPath "$plugin\Binaries\Win64\$file" -Destination $bin -Force
}
Write-Host "Map Reports built in $bin"
Write-Host 'You can delete Intermediate\BuildHost to free the temporary compiler files.'
