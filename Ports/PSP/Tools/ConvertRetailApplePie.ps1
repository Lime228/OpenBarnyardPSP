[CmdletBinding()]
param(
    [string] $TMDLPath = '',
    [string] $PythonPath = 'python'
)

$ErrorActionPreference = 'Stop'
$PythonPath = (Get-Command $PythonPath -CommandType Application | Select-Object -First 1).Source
$repositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$install = Join-Path $repositoryRoot 'Game\BarnyardPC\Install'
$workspace = Join-Path $repositoryRoot 'Game\BarnyardPC\Workspace'
$mainGame = Join-Path $workspace 'EnvMain'
$quests = Join-Path $workspace 'Quests'
$kitchen = Join-Path $workspace 'Kitchen'
$locatorDump = Join-Path $mainGame 'envmain-locators.json'
$story = Join-Path $quests 'story-quests.json'
$interactions = Join-Path $mainGame 'interactions.json'
$audio = Join-Path $workspace 'AudioBanks\Encoded'
if (-not $TMDLPath) {
    $TMDLPath = & (Join-Path $PSScriptRoot 'ResolvePSPHostTool.ps1') -RepositoryRoot $repositoryRoot
}
$TMDLPath = (Resolve-Path -LiteralPath $TMDLPath).Path

function Invoke-Converter([string] $Name, [string[]] $Arguments) {
    & $PythonPath (Join-Path $PSScriptRoot $Name) @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Name failed with exit code $LASTEXITCODE." }
}

foreach ($inputPath in $locatorDump, $story, $interactions, (Join-Path $audio 'fsb.encode.json'),
                       (Join-Path $mainGame 'Player\sim_players.json')) {
    if (-not (Test-Path -LiteralPath $inputPath -PathType Leaf)) {
        throw "Missing prepared EnvMain or audio source $inputPath. See Docs/PSP_ASSET_INTAKE.md."
    }
}

Invoke-Converter 'inventory_retail_cooking.py' @('--tmdl', $TMDLPath, $install, (Join-Path $quests 'recipes.json'))
Invoke-Converter 'inventory_retail_regrowth.py' @('--tmdl', $TMDLPath, $install, $locatorDump, (Join-Path $quests 'regrowth.json'))
Invoke-Converter 'package_retail_miles_welcome.py' @('--tmdl', $TMDLPath, '--install', $install,
    '--locators', $locatorDump, '--quests', $story, '--followups-of', 'Pig Apple Pie',
    $interactions, $audio, (Join-Path $mainGame 'PigApplePie'))
Invoke-Converter 'package_retail_recipe_rocks.py' @('--tmdl', $TMDLPath, $install, $workspace)
Invoke-Converter 'package_retail_apple_pie_items.py' @('--tmdl', $TMDLPath, $install, $workspace)

$terrain = Join-Path $kitchen 'Terrain'
$terrainOptions = @{
    TMDLPath = $TMDLPath
    PythonPath = $PythonPath
    TerrainName = 'kitchen'
    VisibilityRow = 'all'
    TextureMaxWidth = 64
    OutputDirectory = $terrain
}
& (Join-Path $PSScriptRoot 'ConvertRetailSS01Terrain.ps1') @terrainOptions
Invoke-Converter 'package_sequence_terrain.py' @((Join-Path $terrain 'kitchen_terrain.json'), (Join-Path $kitchen 'TerrainPack'))
Invoke-Converter 'package_retail_apple_pie_gameplay.py' @('--tmdl', $TMDLPath, $install, $workspace)
