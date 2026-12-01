# Uploads a build that Scripts/Release/PrepareEpicPlaytest.ps1 rehearsed to the Epic Games Store artifact of the playtest
# (Docs/Release/EpicPlaytest.md). It uploads only; making the binary playable (labelling it in the Stage sandbox) and handing
# out keys are deliberate steps in the Developer Portal.
#   powershell -ExecutionPolicy Bypass -File Scripts\Release\UploadEpicPlaytest.ps1 -BuildVersion <version> [-DryRun]
#     -BuildVersion      The version PrepareEpicPlaytest.ps1 printed (Saved\EpicPlaytest\Releases\<version>\release.json).
#     -BuildPatchTool    The Developer Portal's BuildPatchTool.exe (default: EPIC_BPT_PATH). The engine's copy cannot upload.
#     -DryRun            Checks everything and prints the command without running it.
# Identifiers and the secret come from the environment so that they are never in the repository, a script or the command line:
#   EPIC_ORGANIZATION_ID, EPIC_PRODUCT_ID, EPIC_ARTIFACT_ID (the playtest artifact), EPIC_BPT_CLIENT_ID,
#   EPIC_BPT_CLIENT_SECRET (read by BuildPatchTool itself through -ClientSecretEnvVar).
param(
	[Parameter(Mandatory = $true)][string]$BuildVersion,
	[string]$BuildPatchTool = $env:EPIC_BPT_PATH,
	[switch]$DryRun
)
$ErrorActionPreference = 'Stop'
$Project = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$ReleaseDir = Join-Path $Project "Saved\EpicPlaytest\Releases\$BuildVersion"
$ReleaseFile = Join-Path $ReleaseDir 'release.json'
if (-not (Test-Path $ReleaseFile)) { throw "No release record at $ReleaseFile. Run Scripts\Release\PrepareEpicPlaytest.ps1 first." }
$Release = Get-Content -Raw $ReleaseFile | ConvertFrom-Json

# The package must still be the one that was rehearsed: a later package into the same folder would upload unchecked bytes.
$ShippingExe = Join-Path $Release.buildRoot 'ModularSceneBuilder\Binaries\Win64\ModularSceneBuilder-Win64-Shipping.exe'
if (-not (Test-Path $ShippingExe) -or (Get-FileHash $ShippingExe -Algorithm SHA256).Hash -ne $Release.shippingExeSha256) {
	throw "The package in $($Release.buildRoot) is not the one rehearsed for $BuildVersion. Run PrepareEpicPlaytest.ps1 again."
}
if ($Release.commit -like '*-dirty') { throw "$BuildVersion was packaged from uncommitted changes; testers' reports could not be traced. Commit and prepare again." }

$Missing = @('EPIC_ORGANIZATION_ID', 'EPIC_PRODUCT_ID', 'EPIC_ARTIFACT_ID', 'EPIC_BPT_CLIENT_ID', 'EPIC_BPT_CLIENT_SECRET') |
	Where-Object { -not [Environment]::GetEnvironmentVariable($_) }
if ($Missing) { throw "Set these environment variables first (Docs/Release/EpicPlaytest.md section 3): $($Missing -join ', ')" }
if (-not $BuildPatchTool -or -not (Test-Path $BuildPatchTool)) { throw 'Pass -BuildPatchTool or set EPIC_BPT_PATH to the BuildPatchTool.exe downloaded from the Developer Portal.' }
$Help = (& $BuildPatchTool -help 2>&1 | Out-String)
if ($Help -notmatch 'UploadBinary') { throw "$BuildPatchTool has no UploadBinary mode (the engine's copy only chunks locally). Use the Developer Portal download." }

# BuildPatchTool keeps upload state here; it is safe to delete after the upload.
$CloudDir = Join-Path $ReleaseDir 'UploadCloud'
$BptArgs = @(
	'-mode=UploadBinary',
	"-OrganizationId=`"$env:EPIC_ORGANIZATION_ID`"", "-ProductId=`"$env:EPIC_PRODUCT_ID`"", "-ArtifactId=`"$env:EPIC_ARTIFACT_ID`"",
	"-ClientId=`"$env:EPIC_BPT_CLIENT_ID`"", '-ClientSecretEnvVar="EPIC_BPT_CLIENT_SECRET"',
	"-BuildRoot=`"$($Release.buildRoot)`"", "-CloudDir=`"$CloudDir`"", "-BuildVersion=`"$BuildVersion`"",
	"-AppLaunch=`"$($Release.appLaunch)`"", "-AppArgs=`"$($Release.appArgs)`"", "-FileIgnoreList=`"$($Release.fileIgnoreList)`"",
	"-PrereqPath=`"$($Release.prereq.Path)`"", "-PrereqArgs=`"$($Release.prereq.Args)`"",
	"-PrereqName=`"$($Release.prereq.Name)`"", "-PrereqIds=`"$($Release.prereq.Ids)`""
)
Write-Output "Uploading $BuildVersion (commit $($Release.commit), cloud: $($Release.cloud)) to artifact $env:EPIC_ARTIFACT_ID"
Write-Output "  $BuildPatchTool $($BptArgs -join ' ')"
if ($DryRun) { Write-Output 'Dry run: nothing uploaded.'; return }

$Log = Join-Path $ReleaseDir 'BuildPatchTool-upload.log'
$ErrorActionPreference = 'Continue'
& $BuildPatchTool @BptArgs 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $Log
$ExitCode = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($ExitCode -ne 0) { throw "BuildPatchTool exit $ExitCode (log: $Log)" }
Write-Output "Uploaded $BuildVersion. Next, in the Developer Portal: label it in the Stage sandbox (Docs/Release/EpicPlaytest.md section 4)."
