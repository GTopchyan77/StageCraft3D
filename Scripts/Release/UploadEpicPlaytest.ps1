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
# release.json records the stub; the Shipping binary next to it carries the same target name (StageCraft3D.exe since STATE.md #137).
$TargetName = [IO.Path]::GetFileNameWithoutExtension($Release.appLaunch)
$ShippingExe = Join-Path $Release.buildRoot "ModularSceneBuilder\Binaries\Win64\$TargetName-Win64-Shipping.exe"
if (-not (Test-Path $ShippingExe) -or (Get-FileHash $ShippingExe -Algorithm SHA256).Hash -ne $Release.shippingExeSha256) {
	throw "The package in $($Release.buildRoot) is not the one rehearsed for $BuildVersion. Run PrepareEpicPlaytest.ps1 again."
}
if ($Release.commit -like '*-dirty') { throw "$BuildVersion was packaged from uncommitted changes; testers' reports could not be traced. Commit and prepare again." }

$Missing = @('EPIC_ORGANIZATION_ID', 'EPIC_PRODUCT_ID', 'EPIC_ARTIFACT_ID', 'EPIC_BPT_CLIENT_ID', 'EPIC_BPT_CLIENT_SECRET') |
	Where-Object { -not [Environment]::GetEnvironmentVariable($_) }
if ($Missing) { throw "Set these environment variables first (Docs/Release/EpicPlaytest.md section 3): $($Missing -join ', ')" }
# Product, artifact and sandbox ids are 32 hex digits in the portal; a pasted name or a stray space fails here, not inside the tool.
foreach ($Name in 'EPIC_PRODUCT_ID', 'EPIC_ARTIFACT_ID') {
	if ([Environment]::GetEnvironmentVariable($Name) -notmatch '^[0-9a-fA-F]{32}$') { throw "$Name is not a 32-digit hex id as the Developer Portal shows it." }
}
if ($env:EPIC_ARTIFACT_ID -eq $env:EPIC_PRODUCT_ID) { throw 'EPIC_ARTIFACT_ID is the product id; use the playtest artifact id from Artifacts and Binaries.' }
# A dry run checks everything above and prints the command before the portal tool is downloaded; a real upload needs the tool.
$ToolProblem = $null
if (-not $BuildPatchTool -or -not (Test-Path $BuildPatchTool)) {
	$ToolProblem = 'Pass -BuildPatchTool or set EPIC_BPT_PATH to the BuildPatchTool.exe downloaded from the Developer Portal.'
} elseif ((& $BuildPatchTool -help 2>&1 | Out-String) -notmatch 'UploadBinary') {
	$ToolProblem = "$BuildPatchTool has no UploadBinary mode (the engine's copy only chunks locally). Use the Developer Portal download."
}
if ($ToolProblem -and -not $DryRun) { throw $ToolProblem }
if (-not $BuildPatchTool) { $BuildPatchTool = '<BuildPatchTool.exe>' }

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
if ($DryRun) {
	if ($ToolProblem) { Write-Output "Dry run: nothing uploaded. Before the real upload: $ToolProblem" } else { Write-Output 'Dry run: nothing uploaded.' }
	return
}

$Log = Join-Path $ReleaseDir 'BuildPatchTool-upload.log'
$ErrorActionPreference = 'Continue'
& $BuildPatchTool @BptArgs 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $Log
$ExitCode = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($ExitCode -ne 0) { throw "BuildPatchTool exit $ExitCode (log: $Log)" }
Write-Output "Uploaded $BuildVersion. Next, in the Developer Portal: label it in the Stage sandbox (Docs/Release/EpicPlaytest.md section 4)."
