# Publishes a StageCraft3D Win64 Shipping build to itch.io with butler, and optionally builds a one-file Windows installer
# with Inno Setup (Docs/Release/ItchIo.md). There is no manual zip step: butler uploads a folder and itch.io patches players
# from the previous build.
#
# It publishes only a build that Scripts/Release/PrepareEpicPlaytest.ps1 has checked, so there is one release gate for every
# store: that script refuses uncommitted source and non-public Cloud addresses, reads the pak config back (no User*.ini, which
# can carry the editor MCP token), scans the Shipping binary for dev-only commands and starts the installed copy. Running
# those checks again here could drift from that script; publishing its exact, hash-checked bytes cannot.
#
#   powershell -ExecutionPolicy Bypass -File Scripts\Release\PublishItch.ps1 -BuildVersion <version> -ItchUser <name> [options]
#     -BuildVersion  The version PrepareEpicPlaytest.ps1 printed (Saved\EpicPlaytest\Releases\<version>\release.json).
#     -ItchUser      The itch.io account or team that owns the page (default: ITCH_USER).
#     -ItchGame      The page's URL name (default stagecraft3d, as in <user>.itch.io/stagecraft3d).
#     -Channel       butler channel (default windows; itch.io tags a channel with "windows" in its name as a Windows build).
#     -UserVersion   Version players see in the itch app (default: the BuildVersion).
#     -NoInstaller   Skips StageCraft3D-Setup.exe even when Inno Setup is installed.
#     -DryRun        Stages the folder and the installer and prints the butler command without uploading.
# The itch.io credentials never pass through this script: butler reads BUTLER_API_KEY from the environment, or the key that
# 'butler login' stored for this Windows user.
param(
	[Parameter(Mandatory = $true)][string]$BuildVersion,
	[string]$ItchUser = $env:ITCH_USER,
	[string]$ItchGame = 'stagecraft3d',
	[string]$Channel = 'windows',
	[string]$UserVersion = '',
	[switch]$NoInstaller,
	[switch]$DryRun
)
$ErrorActionPreference = 'Stop'

$Project     = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$ProductName = 'StageCraft3D'
$ReleaseDir  = Join-Path $Project "Saved\EpicPlaytest\Releases\$BuildVersion"
$ReleaseFile = Join-Path $ReleaseDir 'release.json'
$ItchDir     = Join-Path $Project "Saved\Itch\$BuildVersion"
$StageDir    = Join-Path $ItchDir $Channel
if (-not $UserVersion) { $UserVersion = $BuildVersion }

# --- 1. The build must be the one PrepareEpicPlaytest.ps1 checked ---
if (-not (Test-Path $ReleaseFile)) { throw "No release record at $ReleaseFile. Run Scripts\Release\PrepareEpicPlaytest.ps1 first." }
$Release = Get-Content -Raw $ReleaseFile | ConvertFrom-Json
$BuildRoot = $Release.buildRoot
$TargetName = [IO.Path]::GetFileNameWithoutExtension($Release.appLaunch)
if ($TargetName -ne $ProductName) {
	throw "$BuildVersion launches $($Release.appLaunch), not $ProductName.exe: it was packaged before the StageCraft3D target (STATE.md #137). Prepare a new build."
}
$ShippingExe = Join-Path $BuildRoot "ModularSceneBuilder\Binaries\Win64\$TargetName-Win64-Shipping.exe"
# A later package into the same folder would publish bytes that nothing checked.
if (-not (Test-Path $ShippingExe) -or (Get-FileHash $ShippingExe -Algorithm SHA256).Hash -ne $Release.shippingExeSha256) {
	throw "The package in $BuildRoot is not the one checked for $BuildVersion. Run PrepareEpicPlaytest.ps1 again."
}
# A player's bug report has to map to one commit.
if ($Release.commit -like '*-dirty') { throw "$BuildVersion was packaged from uncommitted changes. Commit and prepare again." }

# --- 2. Tools ---
function Find-Butler {
	$OnPath = Get-Command butler -ErrorAction SilentlyContinue
	if ($OnPath) { return $OnPath.Source }
	if ($env:BUTLER_PATH -and (Test-Path $env:BUTLER_PATH)) { return $env:BUTLER_PATH }
	# The itch desktop app installs its own butler; the newest version folder is the one it uses.
	$Bundled = Get-ChildItem (Join-Path $env:APPDATA 'itch\broth\butler\versions') -Recurse -Filter butler.exe -ErrorAction SilentlyContinue |
		Sort-Object LastWriteTime -Descending | Select-Object -First 1
	if ($Bundled) { return $Bundled.FullName }
	return $null
}
function Find-Iscc {
	$OnPath = Get-Command ISCC -ErrorAction SilentlyContinue
	if ($OnPath) { return $OnPath.Source }
	$Keys = @('HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1',
		'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1',
		'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1')
	foreach ($Key in $Keys) {
		$Entry = Get-ItemProperty $Key -ErrorAction SilentlyContinue
		if ($Entry -and $Entry.InstallLocation -and (Test-Path (Join-Path $Entry.InstallLocation 'ISCC.exe'))) { return (Join-Path $Entry.InstallLocation 'ISCC.exe') }
	}
	foreach ($Dir in @("${env:ProgramFiles(x86)}\Inno Setup 6", "$env:ProgramFiles\Inno Setup 6", "$env:LOCALAPPDATA\Programs\Inno Setup 6")) {
		if (Test-Path (Join-Path $Dir 'ISCC.exe')) { return (Join-Path $Dir 'ISCC.exe') }
	}
	return $null
}

$Butler = Find-Butler
$Target = "$ItchUser/$($ItchGame):$Channel"
if (-not $DryRun) {
	if (-not $ItchUser) { throw 'Pass -ItchUser or set ITCH_USER to the itch.io account that owns the page.' }
	if (-not $Butler) { throw 'butler is not installed. See Docs/Release/ItchIo.md section 1, or set BUTLER_PATH.' }
	# Without a key butler starts an interactive browser login, which would hang an unattended run.
	$StoredKey = Join-Path $env:USERPROFILE '.config\itch\butler_creds'
	if (-not $env:BUTLER_API_KEY -and -not (Test-Path $StoredKey)) { throw "butler has no itch.io key: run '$Butler login' once, or set BUTLER_API_KEY." }
}

# --- 3. Stage exactly the files the Epic rehearsal shipped ---
# The ignore list holds the .pdb symbols and Manifest_*.txt staging lists; symbols stay in the release folder for crash dumps.
$Ignored = @(Get-Content $Release.fileIgnoreList | Where-Object { $_.Trim() } | ForEach-Object { $_.Trim().Replace('\', '/') })
if (Test-Path $ItchDir) { Remove-Item -Recurse -Force $ItchDir }
New-Item -ItemType Directory -Force $StageDir | Out-Null
$Copied = 0; $CopiedBytes = 0
foreach ($File in Get-ChildItem $BuildRoot -Recurse -File) {
	$Rel = $File.FullName.Substring($BuildRoot.Length + 1)
	if ($Ignored -contains $Rel.Replace('\', '/')) { continue }
	$Dest = Join-Path $StageDir $Rel
	New-Item -ItemType Directory -Force (Split-Path $Dest) | Out-Null
	Copy-Item $File.FullName $Dest
	$Copied++; $CopiedBytes += $File.Length
}
if ($Copied -ne $Release.shippedFiles) { throw "staged $Copied files but $BuildVersion shipped $($Release.shippedFiles): the package folder changed." }
$Leaked = @(Get-ChildItem $StageDir -Recurse -File | Where-Object { $_.Extension -eq '.pdb' -or $_.Name -like 'Manifest_*.txt' })
if ($Leaked.Count -gt 0) { throw "the staged folder still contains $($Leaked[0].Name); symbols and staging lists must not reach players." }
# Without a manifest the itch app guesses which .exe to start and may pick the Shipping binary or the VC++ installer.
$ItchToml = "[[actions]]`nname = `"play`"`npath = `"$ProductName.exe`"`n"
[IO.File]::WriteAllText((Join-Path $StageDir '.itch.toml'), $ItchToml, (New-Object Text.UTF8Encoding($false)))
Write-Output "Staged $Copied files ($([math]::Round($CopiedBytes / 1GB, 2)) GB) and .itch.toml in $StageDir"

# --- 4. Optional one-file installer ---
$Iscc = Find-Iscc
$SetupExe = $null
if ($NoInstaller) {
	Write-Output 'Installer: skipped (-NoInstaller).'
} elseif (-not $Iscc) {
	Write-Output 'Installer: skipped, Inno Setup 6 (ISCC.exe) is not installed (Docs/Release/ItchIo.md section 1).'
} else {
	$Iss = Join-Path $ItchDir "$ProductName.iss"
	$PrereqRel = $Release.prereq.Path.Replace('/', '\')
	# The same icon UBT embeds in the executables (Scripts/Release/BuildAppIcon.ps1), so Setup.exe looks like the game it installs.
	$AppIcon = Join-Path $Project 'Build\Windows\Application.ico'
	if (-not (Test-Path $AppIcon)) { throw "No application icon at $AppIcon. Run Scripts\Release\BuildAppIcon.ps1." }
	# AppId must never change: Windows recognises an update of an installed StageCraft3D by it.
	$IssText = @"
#define SourceDir "$StageDir"
[Setup]
AppId={{6F1C2B7E-3D4A-4E8B-9C51-2A7D8E4F0B63}
AppName=$ProductName
AppVersion=$UserVersion
AppPublisher=$ProductName
DefaultDirName={autopf}\$ProductName
DefaultGroupName=$ProductName
DisableProgramGroupPage=yes
; Program Files and the Visual C++ runtime installer both need administrator rights.
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=$ItchDir
OutputBaseFilename=$ProductName-Setup
SetupIconFile=$AppIcon
UninstallDisplayIcon={app}\$ProductName.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: ".itch.toml"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
; Shortcuts take the icon embedded in the launcher stub, which UAT copies from Build\Windows\Application.ico.
Name: "{autoprograms}\$ProductName"; Filename: "{app}\$ProductName.exe"; IconFilename: "{app}\$ProductName.exe"
Name: "{autodesktop}\$ProductName"; Filename: "{app}\$ProductName.exe"; IconFilename: "{app}\$ProductName.exe"; Tasks: desktopicon

[Run]
; The Shipping binary does not start without the Visual C++ runtime; the itch app and the Epic launcher install it themselves.
Filename: "{app}\$PrereqRel"; Parameters: "$($Release.prereq.Args)"; StatusMsg: "Installing the Microsoft Visual C++ runtime..."; Flags: waituntilterminated
Filename: "{app}\$ProductName.exe"; Description: "{cm:LaunchProgram,$ProductName}"; Flags: nowait postinstall skipifsilent
"@
	[IO.File]::WriteAllText($Iss, $IssText, (New-Object Text.UTF8Encoding($true)))
	$IsccLog = Join-Path $ItchDir 'ISCC.log'
	$ErrorActionPreference = 'Continue'
	& $Iscc /Q $Iss 2>&1 | ForEach-Object { "$_" } | Set-Content -Encoding UTF8 $IsccLog
	$IsccExit = $LASTEXITCODE
	$ErrorActionPreference = 'Stop'
	$SetupExe = Join-Path $ItchDir "$ProductName-Setup.exe"
	if ($IsccExit -ne 0 -or -not (Test-Path $SetupExe)) { throw "Inno Setup failed (exit $IsccExit, log $IsccLog)" }
	Write-Output "Installer: $SetupExe ($([math]::Round((Get-Item $SetupExe).Length / 1MB)) MB)"
}

# --- 5. Push ---
$ButlerArgs = @('push', $StageDir, $Target, '--userversion', $UserVersion)
$ButlerShown = if ($Butler) { $Butler } else { 'butler' }
Write-Output "Pushing $BuildVersion (commit $($Release.commit), cloud: $($Release.cloud)) to $Target"
Write-Output "  $ButlerShown $($ButlerArgs -join ' ')"
if ($DryRun) {
	$Missing = @()
	if (-not $ItchUser) { $Missing += 'ITCH_USER / -ItchUser' }
	if (-not $Butler) { $Missing += 'butler' }
	if ($Missing) { Write-Output "Dry run: nothing pushed. Before the real push: $($Missing -join ', ')." } else { Write-Output 'Dry run: nothing pushed.' }
	return
}
$PushLog = Join-Path $ItchDir 'butler-push.log'
$ErrorActionPreference = 'Continue'
& $Butler @ButlerArgs 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $PushLog
$PushExit = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($PushExit -ne 0) { throw "butler push exit $PushExit (log: $PushLog)" }
Write-Output "Pushed. itch.io processes the build for a few minutes: '$Butler status $ItchUser/$ItchGame' shows when it is live."
Write-Output 'The page stays as visible as it is now (draft or public); publishing it is a step on the itch.io edit page.'
