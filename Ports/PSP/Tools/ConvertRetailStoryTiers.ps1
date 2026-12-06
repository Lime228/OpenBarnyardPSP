[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateRange(2, 54)]
    [int[]] $Tiers,
    [string] $TMDLPath = '',
    [string] $PythonPath = 'python'
)

$ErrorActionPreference = 'Stop'
$repositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$install = Join-Path $repositoryRoot 'Game\BarnyardPC\Install'
$workspace = Join-Path $repositoryRoot 'Game\BarnyardPC\Workspace'
$mainGame = Join-Path $workspace 'EnvMain'
if (-not $TMDLPath) {
    $TMDLPath = & (Join-Path $PSScriptRoot 'ResolvePSPHostTool.ps1') -RepositoryRoot $repositoryRoot
}
$TMDLPath = (Resolve-Path -LiteralPath $TMDLPath).Path

foreach ($tier in ($Tiers | Sort-Object -Unique)) {
    & $PythonPath (Join-Path $PSScriptRoot 'package_retail_sim_animals.py') --tmdl $TMDLPath --tier $tier $install (Join-Path $mainGame "AnimalsTier$tier")
    if ($LASTEXITCODE -ne 0) { throw "Original story animals failed for tier $tier." }

    $arguments = @('--tmdl', $TMDLPath, '--install', $install,
        '--locators', (Join-Path $mainGame 'envmain-locators.json'),
        '--quests', (Join-Path $workspace 'Quests\story-quests.json'),
        '--introductions-tier', $tier, (Join-Path $mainGame 'interactions.json'),
        (Join-Path $workspace 'AudioBanks\Encoded'), (Join-Path $mainGame "Tier${tier}Introductions"))
    & $PythonPath (Join-Path $PSScriptRoot 'package_retail_miles_welcome.py') @arguments
    if ($LASTEXITCODE -ne 0) { throw "Original quest offers failed for tier $tier." }

    if ($tier -eq 3) {
        & $PythonPath (Join-Path $PSScriptRoot 'package_retail_milk_squirt.py') --tmdl $TMDLPath $install (Join-Path $mainGame 'MilkSquirt')
        if ($LASTEXITCODE -ne 0) { throw 'Original roaming milk launcher conversion failed.' }
    }
    if ($tier -eq 4) {
        & $PythonPath (Join-Path $PSScriptRoot 'package_retail_story_scenes.py') --tmdl $TMDLPath $install $workspace
        if ($LASTEXITCODE -ne 0) { throw 'Original story dialogue conversion failed.' }
        & $PythonPath (Join-Path $PSScriptRoot 'package_retail_otis_squirt.py') --tmdl $TMDLPath $install $workspace
        if ($LASTEXITCODE -ne 0) { throw 'Original Otis Pest Squirting conversion failed.' }
    }
}
