# Deploys StageCraft Cloud staging on this computer with Docker (STATE.md #132, Services/StageCraftCloud/docs/RUNBOOK.md section 2.1):
# builds the image from the working tree (tagged with the commit), starts Postgres 16, runs the migrations once, starts the API on
# http://127.0.0.1:<Port> and checks /healthz and /readyz. Data (Postgres, packages) lives in Docker volumes and survives restarts and
# redeploys; -Reset wipes it first. -Down stops everything and keeps the data.
#
# Secrets are never in the repository: the first deploy writes deploy/staging/.env (git-ignored) with a random Postgres password and
# blob URL secret, and later deploys keep them.
#   powershell -ExecutionPolicy Bypass -File Scripts\Deploy\DeployCloudStaging.ps1 [-Port 8088] [-Reset] [-Down] [-SkipBuild]
param(
	[int]$Port = 8088,
	[switch]$Reset,
	[switch]$Down,
	[switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
$Root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$Service = Join-Path $Root 'Services\StageCraftCloud'
$Staging = Join-Path $Service 'deploy\staging'
$EnvFile = Join-Path $Staging '.env'
$Base = "http://127.0.0.1:$Port"

# docker writes progress to stderr; Windows PowerShell would turn that into errors, so native calls are checked by exit code instead.
function Invoke-Docker([string[]]$Arguments) {
	$Previous = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	& docker @Arguments 2>&1 | ForEach-Object { "  $_" }
	$Code = $LASTEXITCODE
	$ErrorActionPreference = $Previous
	if ($Code -ne 0) { throw "docker $($Arguments -join ' ') failed with exit code $Code" }
}
function Invoke-Compose([string[]]$Arguments) { Invoke-Docker (@('compose', '--project-directory', $Staging, '-f', (Join-Path $Staging 'compose.yaml')) + $Arguments) }
function New-Secret { -join ((1..24) | ForEach-Object { '{0:x2}' -f (Get-Random -Maximum 256) }) }

& docker info --format '{{.ServerVersion}}' *> $null
if ($LASTEXITCODE -ne 0) { throw 'Docker is not running. Start Docker Desktop and try again.' }

if ($Down) {
	Invoke-Compose @('down')
	Write-Output 'StageCraft Cloud staging stopped; its data is kept (deploy again to start it, -Reset to wipe it).'
	exit 0
}

# --- Configuration: keep the secrets of an earlier deploy, update the image and port ---
$Values = [ordered]@{}
if (Test-Path $EnvFile) {
	foreach ($Line in Get-Content $EnvFile) {
		if ($Line -match '^\s*([A-Z_]+)=(.*)$') { $Values[$Matches[1]] = $Matches[2] }
	}
}
if ($Reset -or -not $Values['POSTGRES_PASSWORD']) { $Values['POSTGRES_PASSWORD'] = New-Secret }
if ($Reset -or -not $Values['BLOB_URL_SECRET']) { $Values['BLOB_URL_SECRET'] = New-Secret }
$Commit = (& git -C $Root rev-parse --short HEAD).Trim()
$Dirty = [bool](& git -C $Root status --porcelain -- Services/StageCraftCloud)
$Tag = if ($Dirty) { "$Commit-dirty" } else { $Commit }
$Values['STAGECRAFT_CLOUD_IMAGE'] = "stagecraft-cloud:$Tag"
$Values['STAGECRAFT_CLOUD_PORT'] = "$Port"

if ($Reset) {
	Write-Output 'Removing the staging containers and their data...'
	Invoke-Compose @('down', '--volumes')
}
$Lines = @('# Written by Scripts/Deploy/DeployCloudStaging.ps1. Local secrets: never commit this file.')
foreach ($Key in $Values.Keys) { $Lines += "$Key=$($Values[$Key])" }
[System.IO.File]::WriteAllLines($EnvFile, $Lines)

# --- Image ---
if (-not $SkipBuild) {
	Write-Output "Building stagecraft-cloud:$Tag ..."
	Invoke-Docker @('build', '--quiet', '-t', "stagecraft-cloud:$Tag", '-t', 'stagecraft-cloud:staging', $Service)
}

# --- Deploy: Postgres, migrations, API (compose waits for the API's own /readyz health check) ---
Write-Output 'Starting Postgres, running the migrations, starting the API...'
Invoke-Compose @('up', '--detach', '--wait', '--wait-timeout', '120', '--remove-orphans')

# --- Health checks from outside the container, as the game sees the server ---
$Health = Invoke-RestMethod -UseBasicParsing "$Base/healthz" -TimeoutSec 5
$Ready = Invoke-WebRequest -UseBasicParsing "$Base/readyz" -TimeoutSec 5
if ($Health.status -ne 'ok' -or $Ready.StatusCode -ne 200) { throw "Health check failed: /healthz $($Health | ConvertTo-Json -Compress), /readyz $($Ready.StatusCode)" }
$Listings = Invoke-RestMethod -UseBasicParsing "$Base/v1/listings" -TimeoutSec 5

Write-Output ''
Write-Output "StageCraft Cloud staging is up: $Base (image stagecraft-cloud:$Tag)"
Write-Output "  /healthz ok, /readyz 200, $($Listings.totalMatches) approved listing(s)"
Write-Output "  Game:   add -ini:Game:[/Script/ModularSceneBuilder.StageCloudSubsystem]:BaseUrl=$Base to the command line,"
# Quoted because an unquoted // in an ini value starts a comment (the game would read 'http:'); the per-user engine layer is
# never packaged and the editor does not rewrite it, unlike Saved/Config (STATE.md #134).
Write-Output "          or set BaseUrl=`"$Base`" (quoted) under [/Script/ModularSceneBuilder.StageCloudSubsystem] in"
Write-Output "          %LOCALAPPDATA%\Unreal Engine\Engine\Config\UserGame.ini"
Write-Output '  Admin:  sign in once, then'
Write-Output "          docker compose --project-directory `"$Staging`" exec api node src/cli.ts grant-admin <accountId>"
Write-Output "  Logs:   docker compose --project-directory `"$Staging`" logs -f api"
Write-Output "  Verify: powershell -ExecutionPolicy Bypass -File Scripts\Tests\RunCloudEndToEnd.ps1 -BaseUrl $Base"
