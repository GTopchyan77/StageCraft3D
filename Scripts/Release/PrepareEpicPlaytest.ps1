# Prepares a StageCraft3D Win64 Shipping build for a closed Epic Games Store playtest (Docs/Release/EpicPlaytest.md).
# It packages (BuildAndRunStandalone.ps1 -Config Shipping -Clean), checks the package, and then rehearses what the Epic Games
# Launcher does with it: the engine's BuildPatchTool chunks the build into a local cloud directory, installs it again from that
# data into a fresh folder, and the installed copy is started with launcher-style arguments. Nothing leaves this computer; the
# upload is Scripts/Release/UploadEpicPlaytest.ps1, which reads the release.json this script writes so it uploads exactly what
# was rehearsed here.
#   powershell -ExecutionPolicy Bypass -File Scripts\Release\PrepareEpicPlaytest.ps1 [-SkipPackage] [-BuildVersion <text>]
#     -SkipPackage    Reuses the package already in -PackageDir (for re-running the checks).
#     -BuildVersion   Epic's BuildVersion, unique per artifact. Default: playtest-<yyyyMMdd-HHmm>-<commit>-Windows.
#     -PackageDir     Default Saved\EpicPlaytest\Package (Saved is ignored by git).
#     -LaunchSeconds  How long the installed copy must stay up (default 60).
#     -AllowDirty     Packages even when Source/Config/Content/Plugins/.uproject have uncommitted changes.
# Exit 0 = ready to upload; any failed check throws (exit 1).
param(
	[switch]$SkipPackage,
	[string]$BuildVersion = '',
	[string]$PackageDir = '',
	[int]$LaunchSeconds = 60,
	[switch]$AllowDirty,
	[string]$EngineDir = ''
)
$ErrorActionPreference = 'Stop'

$Project     = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$ProjectName = 'ModularSceneBuilder'
if (-not $PackageDir) { $PackageDir = Join-Path $Project 'Saved\EpicPlaytest\Package' }
$BuildRoot   = Join-Path $PackageDir 'Windows'
# Executables carry the game target's name (Source/StageCraft3D.Target.cs); the folder inside the build keeps the project name.
$TargetName  = 'StageCraft3D'
# The launcher starts the root stub; it starts the Shipping binary in Binaries\Win64 and passes the arguments on.
$AppLaunch   = "$TargetName.exe"
$ShippingRel = "$ProjectName\Binaries\Win64\$TargetName-Win64-Shipping.exe"
# UE 5.8's -prereqs stages the Visual C++ runtime installer (there is no UEPrereqSetup any more); the Shipping binary needs it.
$PrereqRel   = 'Engine\Extras\Redist\en-us\vc_redist.x64.exe'
$Checks      = New-Object System.Collections.Generic.List[string]

function Pass([string]$Text) { $Checks.Add($Text); Write-Output "  ok   $Text" }
function Fail([string]$Text) { throw "FAILED: $Text" }

function Resolve-EngineDir {
	if ($EngineDir) { return $EngineDir }
	if ($env:STAGECRAFT_ENGINE) { return $env:STAGECRAFT_ENGINE }
	$Association = (Get-Content -Raw (Join-Path $Project "$ProjectName.uproject") | ConvertFrom-Json).EngineAssociation
	foreach ($Key in @("HKLM:\SOFTWARE\EpicGames\Unreal Engine\$Association", "HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\$Association")) {
		$Entry = Get-ItemProperty -Path $Key -Name InstalledDirectory -ErrorAction SilentlyContinue
		if ($Entry -and (Test-Path $Entry.InstalledDirectory)) { return $Entry.InstalledDirectory }
	}
	return "C:\Program Files\Epic Games\UE_$Association"
}

# Reads one key of one section from an ini file; the last assignment wins, as in the engine's config layers.
function Read-IniValue([string]$Path, [string]$Section, [string]$Key) {
	if (-not (Test-Path $Path)) { return $null }
	$InSection = $false; $Value = $null
	foreach ($Line in Get-Content $Path) {
		$Trimmed = $Line.Trim()
		if ($Trimmed.StartsWith('[')) { $InSection = ($Trimmed -eq "[$Section]"); continue }
		if ($InSection -and $Trimmed -match "^$([regex]::Escape($Key))\s*=(.*)$") { $Value = $Matches[1].Trim() }
	}
	if ($null -eq $Value) { return $null }
	# The engine treats an unquoted // in a value as the start of a comment, so BaseUrl=https://host reaches the game as 'https:'.
	if ($Value.StartsWith('"') -and $Value.EndsWith('"') -and $Value.Length -ge 2) { return $Value.Substring(1, $Value.Length - 2) }
	if ($Value.Contains('//')) { Fail "$Key in $Path is '$Value' without quotes; the engine reads everything after // as a comment. Write $Key=`"$Value`"." }
	return $Value
}

# Counts occurrences of a string in a binary as ASCII and as UTF-16LE (TEXT() literals) at either byte alignment.
function Find-InBinary([byte[]]$Bytes, [string]$Text) {
	$Latin = [Text.Encoding]::GetEncoding(28591)
	$Haystack = $Latin.GetString($Bytes)
	$Ascii = $Text
	$Wide = $Latin.GetString([Text.Encoding]::Unicode.GetBytes($Text))
	return ([regex]::Matches($Haystack, [regex]::Escape($Ascii)).Count + [regex]::Matches($Haystack, [regex]::Escape($Wide)).Count)
}

$Engine = Resolve-EngineDir
$EngineBpt = Join-Path $Engine 'Engine\Binaries\Win64\BuildPatchTool.exe'
if (-not (Test-Path $EngineBpt)) { Fail "the engine's BuildPatchTool.exe is missing under $Engine (needed for the local rehearsal)" }

# --- 1. Source state: a tester's report must map to one commit ---
Push-Location $Project
try {
	$Commit = (git rev-parse --short=7 HEAD).Trim()
	# Build\Windows\Application.ico is compiled into the executables, so it counts as source too.
	$Dirty = @(git status --porcelain -- Source Config Content Plugins Build "$ProjectName.uproject")
} finally { Pop-Location }
if ($Dirty.Count -gt 0 -and -not $AllowDirty) {
	Fail "uncommitted changes in Source/Config/Content/Plugins/Build ($($Dirty.Count) paths, e.g. '$($Dirty[0].Trim())'). Commit them, or pass -AllowDirty for a build that is not for testers."
}
$DirtyTag = if ($Dirty.Count -gt 0) { '-dirty' } else { '' }
# A reused package is named after the source it was built from, not after whatever is checked out now.
$SourceStamp = Join-Path $PackageDir 'package-source.json'
if ($SkipPackage) {
	if (-not (Test-Path $SourceStamp)) { Fail "-SkipPackage: $PackageDir has no package-source.json (not packaged by this script). Package again." }
	$Stamp = Get-Content -Raw $SourceStamp | ConvertFrom-Json
	$Commit = $Stamp.commit; $DirtyTag = $Stamp.dirtyTag
}
if (-not $BuildVersion) { $BuildVersion = "playtest-$(Get-Date -Format 'yyyyMMdd-HHmm')-$Commit$DirtyTag-Windows" }
if ($BuildVersion -notmatch '^[A-Za-z0-9._+-]{1,100}$') { Fail "BuildVersion '$BuildVersion' must be letters, digits and . _ + - only" }
$ReleaseDir = Join-Path $Project "Saved\EpicPlaytest\Releases\$BuildVersion"
Write-Output "StageCraft3D playtest $BuildVersion (commit $Commit$DirtyTag)"

# --- 2. Cloud address baked into the package ---
# Shipping ignores -ini: overrides (ALLOW_INI_OVERRIDE_FROM_COMMANDLINE is off in Shipping), so the launcher's AppArgs cannot
# point testers at a server: whatever Config holds at package time is what testers get.
$CloudSection = '/Script/ModularSceneBuilder.StageCloudSubsystem'
$BaseUrl = Read-IniValue (Join-Path $Project 'Config\DefaultGame.ini') $CloudSection 'BaseUrl'
$PlatformUrl = Read-IniValue (Join-Path $Project 'Config\Windows\WindowsGame.ini') $CloudSection 'BaseUrl'
if ($null -ne $PlatformUrl) { $BaseUrl = $PlatformUrl }
$BaseUrl = "$BaseUrl".Trim()
if (-not $BaseUrl) {
	$CloudMode = 'offline'
	Pass 'Cloud BaseUrl is empty: an offline build (local marketplace folder, no accounts, no real-money sales)'
} elseif ($BaseUrl -match '^https://(?!127\.|localhost|\[::1\])[^/?#]+') {
	$CloudMode = "online $BaseUrl"
	try {
		$Health = Invoke-WebRequest -UseBasicParsing "$($BaseUrl.TrimEnd('/'))/healthz" -TimeoutSec 10
		Pass "Cloud BaseUrl $BaseUrl answers /healthz $($Health.StatusCode)"
	} catch { Fail "Cloud BaseUrl $BaseUrl does not answer /healthz ($($_.Exception.Message)); testers would get sign-in errors" }
} else {
	Fail "Cloud BaseUrl '$BaseUrl' in Config is not a public https address. A loopback or http address only works on the developer's own computer; clear it or use the production https address (Docs/Release/EpicPlaytest.md section 5)."
}

# --- 3. Package ---
if (-not $SkipPackage) {
	& (Join-Path $Project 'BuildAndRunStandalone.ps1') -Config Shipping -Clean -NoLaunch -OutputDir $PackageDir -EngineDir $Engine
	if (-not $?) { Fail 'packaging' }
	[ordered]@{ commit = $Commit; dirtyTag = $DirtyTag; packagedAt = (Get-Date).ToString('o') } | ConvertTo-Json | Set-Content -Encoding UTF8 $SourceStamp
	# UE stages any Config/*.ini that [Staging] does not list, with only a warning; an unlisted file could carry a developer secret.
	$StageLog = Join-Path $Project 'Saved\StandaloneBuild\Logs\BuildCookRun-Shipping.log'
	$Unlisted = @(Select-String -Path $StageLog -Pattern "will be staged, but is not explicitly allowed or denied" -ErrorAction SilentlyContinue)
	if ($Unlisted.Count -gt 0) { Fail "staging included a config file that [Staging] does not list: $($Unlisted[0].Line.Trim())" }
}

# --- 4. Package contents ---
$ShippingExe = Join-Path $BuildRoot $ShippingRel
foreach ($Rel in @($AppLaunch, $ShippingRel, $PrereqRel)) {
	if (-not (Test-Path (Join-Path $BuildRoot $Rel))) { Fail "the package has no $Rel under $BuildRoot" }
}
$Paks = @(Get-ChildItem (Join-Path $BuildRoot "$ProjectName\Content\Paks") -Filter *.pak -ErrorAction SilentlyContinue)
if ($Paks.Count -eq 0) { Fail 'the package has no .pak files' }
Pass "package has the launcher stub, the Shipping binary, $($Paks.Count) pak file(s) and the Visual C++ runtime installer"

# What testers really get is the project config inside the pak, so it is read back from there: no per-developer User*.ini
# (UserEngine.ini carries the editor MCP AuthToken), and the packaged Cloud address must be the one checked above.
$UnrealPak = Join-Path $Engine 'Engine\Binaries\Win64\UnrealPak.exe'
$PakConfigDir = Join-Path $ReleaseDir 'PakConfig'
if (Test-Path $PakConfigDir) { Remove-Item -Recurse -Force $PakConfigDir }
New-Item -ItemType Directory -Force $PakConfigDir | Out-Null
foreach ($Pak in $Paks) {
	$ErrorActionPreference = 'Continue'
	& $UnrealPak $Pak.FullName -Extract $PakConfigDir "-Filter=$ProjectName/Config/*" 2>&1 | Out-Null
	$ErrorActionPreference = 'Stop'
}
$PackedConfigs = @(Get-ChildItem (Join-Path $PakConfigDir "$ProjectName\Config") -Recurse -Filter *.ini -ErrorAction SilentlyContinue)
if ($PackedConfigs.Count -eq 0) { Fail "no $ProjectName/Config/*.ini could be read back from the pak (UnrealPak -Extract)" }
$UserConfigs = @($PackedConfigs | Where-Object { $_.Name -like 'User*.ini' })
if ($UserConfigs.Count -gt 0) { Fail "the pak contains per-developer config: $($UserConfigs.Name -join ', '). Deny it under [Staging] in Config/DefaultGame.ini." }
$PackedUrl = "$(Read-IniValue (Join-Path $PakConfigDir "$ProjectName\Config\DefaultGame.ini") $CloudSection 'BaseUrl')".Trim()
if ($PackedUrl -ne $BaseUrl) { Fail "the packaged Cloud BaseUrl is '$PackedUrl' but Config holds '$BaseUrl': the package is stale. Package again." }
Pass "pak config: $($PackedConfigs.Count) project ini files, no User*.ini, packaged BaseUrl '$PackedUrl'"
Remove-Item -Recurse -Force $PakConfigDir

$Bytes = [IO.File]::ReadAllBytes($ShippingExe)
# Rules.md economy rule 9 and every DevelopmentOnly command since: compiled out of Shipping. The control proves the scan reads
# the binary's wide strings at all. Dev UFUNCTIONs (DevGrantCurrency, DevResetProfile) keep their reflected names in Shipping;
# their bodies are compiled out instead, so their names are not scanned for.
$MustBeAbsent = @('StageCraft.Shop.TopUp', 'StageCraft.Profile.Grant', 'StageCraft.Profile.Reset', 'StageCraft.Licence.DevAssumePro', 'StageCraft.Cloud.LogBrowserUrls', 'StageCraft.Workspace.Press')
foreach ($Text in $MustBeAbsent) {
	if ((Find-InBinary $Bytes $Text) -gt 0) { Fail "the Shipping binary contains the dev-only '$Text'" }
}
if ((Find-InBinary $Bytes 'The StageCraft Cloud address in the settings is not valid.') -eq 0) { Fail 'scan control string not found: the dev-only scan proves nothing' }
Pass "Shipping binary ($([math]::Round($Bytes.Length / 1MB, 1)) MB) has none of the $($MustBeAbsent.Count) dev-only commands (control string found)"
$Bytes = $null

# Debug symbols and staging manifests stay here for crash symbolication and are not shipped to testers.
$Ignored = @(Get-ChildItem $BuildRoot -Recurse -File | Where-Object { $_.Extension -eq '.pdb' -or ($_.DirectoryName -eq $BuildRoot -and $_.Name -like 'Manifest_*.txt') })
New-Item -ItemType Directory -Force $ReleaseDir, (Join-Path $ReleaseDir 'Symbols') | Out-Null
$IgnoreList = Join-Path $ReleaseDir 'FileIgnoreList.txt'
$IgnoredRel = @($Ignored | ForEach-Object { $_.FullName.Substring($BuildRoot.Length + 1).Replace('\', '/') })
# BuildPatchTool wants \r\n-separated BuildRoot-relative paths.
[IO.File]::WriteAllText($IgnoreList, (($IgnoredRel -join "`r`n") + "`r`n"), (New-Object Text.UTF8Encoding($false)))
foreach ($File in $Ignored | Where-Object { $_.Extension -eq '.pdb' }) { Copy-Item $File.FullName (Join-Path $ReleaseDir 'Symbols') -Force }
$Shipped = @(Get-ChildItem $BuildRoot -Recurse -File | Where-Object { $IgnoredRel -notcontains $_.FullName.Substring($BuildRoot.Length + 1).Replace('\', '/') })
$ShippedBytes = ($Shipped | Measure-Object Length -Sum).Sum
Pass "$($Shipped.Count) files ($([math]::Round($ShippedBytes / 1GB, 2)) GB) to ship; $($Ignored.Count) symbol / manifest files kept back in $ReleaseDir"

# --- 5. Local rehearsal of the launcher install ---
$PrereqVersion = (Get-Item (Join-Path $BuildRoot $PrereqRel)).VersionInfo.FileVersion
$Prereq = @{
	Path = $PrereqRel.Replace('\', '/')
	Args = '/install /quiet /norestart'
	Name = 'Microsoft Visual C++ Redistributable (x64)'
	# A tester whose machine already ran this exact installer version skips it.
	Ids  = "vc_redist.x64-$PrereqVersion"
}
$LocalCloud = Join-Path $ReleaseDir 'LocalCloud'
$InstallDir = Join-Path $ReleaseDir 'InstallCheck'
foreach ($Dir in @($LocalCloud, $InstallDir)) { if (Test-Path $Dir) { Remove-Item -Recurse -Force $Dir } }
$Metadata = Join-Path $ReleaseDir 'manifest-metadata.json'
$ChunkArgs = @('-mode=ChunkBuildDirectory', '-FeatureLevel=Latest', "-BuildRoot=`"$BuildRoot`"", "-CloudDir=`"$LocalCloud`"",
	'-ArtifactId="LocalRehearsal"', "-BuildVersion=`"$BuildVersion`"", "-AppLaunch=`"$AppLaunch`"", '-AppArgs=""',
	"-FileIgnoreList=`"$IgnoreList`"", "-PrereqPath=`"$($Prereq.Path)`"", "-PrereqArgs=`"$($Prereq.Args)`"",
	"-PrereqName=`"$($Prereq.Name)`"", "-PrereqIds=`"$($Prereq.Ids)`"", "-OutputFilename=`"rehearsal`"", "-MetadataOutput=`"$Metadata`"")
# InstallManifest runs a manifest's prerequisite installer at the end, which needs elevation: on this computer it raised a UAC
# prompt and failed with PQE1223 when nobody approved it, and a rehearsal must never install system software anyway. The tool
# has no switch to skip it, so the manifest with prerequisites (exactly as uploaded) is checked through its metadata, and a
# second manifest of the same files without them, which reuses the same chunks, is the one installed.
$InstallArgs = @($ChunkArgs | Where-Object { $_ -notlike '-Prereq*' -and $_ -notlike '-OutputFilename=*' -and $_ -notlike '-MetadataOutput=*' }) + '-OutputFilename="rehearsal-install"'
$BptLog = Join-Path $ReleaseDir 'BuildPatchTool-rehearsal.log'
$ErrorActionPreference = 'Continue'
& $EngineBpt @ChunkArgs 2>&1 | ForEach-Object { "$_" } | Set-Content -Encoding UTF8 $BptLog
$ChunkExit = $LASTEXITCODE
& $EngineBpt @InstallArgs 2>&1 | ForEach-Object { "$_" } | Add-Content -Encoding UTF8 $BptLog
$ChunkInstallExit = $LASTEXITCODE
$Manifest = Join-Path $LocalCloud 'rehearsal.manifest'
$InstallManifest = Join-Path $LocalCloud 'rehearsal-install.manifest'
if (Test-Path $InstallManifest) {
	& $EngineBpt -mode=InstallManifest "-Manifest=`"$InstallManifest`"" "-OutputDir=`"$InstallDir`"" "-CloudDirs=`"$LocalCloud`"" 2>&1 | ForEach-Object { "$_" } | Add-Content -Encoding UTF8 $BptLog
}
$InstallExit = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($ChunkExit -ne 0 -or -not (Test-Path $Manifest)) { Fail "BuildPatchTool ChunkBuildDirectory exit $ChunkExit (see $BptLog)" }
if ($ChunkInstallExit -ne 0 -or -not (Test-Path $InstallManifest)) { Fail "BuildPatchTool ChunkBuildDirectory (install copy) exit $ChunkInstallExit (see $BptLog)" }
if ($InstallExit -ne 0) { Fail "BuildPatchTool InstallManifest exit $InstallExit (see $BptLog)" }

# Every shipped file must come back byte for byte, and nothing kept back may appear.
$Mismatch = 0
foreach ($File in $Shipped) {
	$Rel = $File.FullName.Substring($BuildRoot.Length + 1)
	$Copy = Join-Path $InstallDir $Rel
	if (-not (Test-Path $Copy) -or (Get-Item $Copy).Length -ne $File.Length) { $Mismatch++; continue }
	if ((Get-FileHash $File.FullName -Algorithm SHA256).Hash -ne (Get-FileHash $Copy -Algorithm SHA256).Hash) { $Mismatch++ }
}
$Extra = @(Get-ChildItem $InstallDir -Recurse -File | Where-Object { $_.Extension -eq '.pdb' -or $_.Name -like 'Manifest_*.txt' })
if ($Mismatch -gt 0) { Fail "$Mismatch shipped file(s) did not come back identical from the chunked install" }
if ($Extra.Count -gt 0) { Fail "the chunked install contains $($Extra.Count) file(s) that should have been kept back, e.g. $($Extra[0].Name)" }
if (-not (Select-String -Path $Metadata -SimpleMatch $AppLaunch -Quiet) -or -not (Select-String -Path $Metadata -SimpleMatch $Prereq.Ids -Quiet)) {
	Fail "the manifest metadata ($Metadata) does not name the launch executable and the prerequisite ids"
}
Pass "BuildPatchTool chunked and re-installed all $($Shipped.Count) files byte for byte (no symbols); manifest launches $AppLaunch with the prerequisites"

# --- 6. Start the installed copy as the launcher would ---
# The launcher appends its own arguments (auth exchange code, -epicapp, -epicenv, ...). A build without EOS must ignore them.
$SavedRoot = Join-Path $env:LOCALAPPDATA "$ProjectName\Saved"
$CrashDir = Join-Path $SavedRoot 'Crashes'
$CrashesBefore = @(Get-ChildItem $CrashDir -Directory -ErrorAction SilentlyContinue | ForEach-Object Name)
$LauncherArgs = @('-AUTH_LOGIN=unused', '-AUTH_PASSWORD=rehearsal-not-a-secret', '-AUTH_TYPE=exchangecode', '-epicapp=LocalRehearsal',
	'-epicenv=Prod', '-EpicPortal', '-epicusername="Rehearsal"', '-epicuserid=00000000000000000000000000000000', '-epiclocale=en-US',
	'-windowed', '-ResX=1280', '-ResY=720')
$Stub = Start-Process -FilePath (Join-Path $InstallDir $AppLaunch) -ArgumentList $LauncherArgs -WorkingDirectory $InstallDir -PassThru
$InstalledExe = Join-Path $InstallDir $ShippingRel
$Game = $null
$Started = Get-Date
# Stop early only when nothing is running any more: the game went away, or the stub ended without ever starting it.
while (((Get-Date) - $Started).TotalSeconds -lt $LaunchSeconds) {
	Start-Sleep -Seconds 2
	$Now = Get-CimInstance Win32_Process -Filter "Name = '$TargetName-Win64-Shipping.exe'" | Where-Object { $_.ExecutablePath -eq $InstalledExe } | Select-Object -First 1
	if ($Game -and -not $Now) { break }
	if ($Now) { $Game = $Now }
	if (-not $Game -and $Stub.HasExited -and ((Get-Date) - $Started).TotalSeconds -gt 15) { break }
}
$Alive = $Game -and (Get-Process -Id $Game.ProcessId -ErrorAction SilentlyContinue)
$WorkingSet = if ($Alive) { [math]::Round((Get-Process -Id $Game.ProcessId).WorkingSet64 / 1MB) } else { 0 }
if ($Game) { Stop-Process -Id $Game.ProcessId -Force -ErrorAction SilentlyContinue }
if (-not $Stub.HasExited) { Stop-Process -Id $Stub.Id -Force -ErrorAction SilentlyContinue }
$NewCrashes = @(Get-ChildItem $CrashDir -Directory -ErrorAction SilentlyContinue | Where-Object { $CrashesBefore -notcontains $_.Name })
if (-not $Alive) { Fail "the installed game was not running after $LaunchSeconds s (stub exit $(if ($Stub.HasExited) { $Stub.ExitCode } else { 'n/a' }))" }
if ($NewCrashes.Count -gt 0) { Fail "the installed game wrote a crash report: $($NewCrashes[0].FullName)" }
Pass "installed copy started through the stub with launcher arguments and ran $LaunchSeconds s ($WorkingSet MB working set, no crash report)"

# --- 7. Record what was rehearsed ---
$Release = [ordered]@{
	buildVersion     = $BuildVersion
	commit           = "$Commit$DirtyTag"
	createdAt        = (Get-Date).ToString('o')
	cloud            = $CloudMode
	buildRoot        = $BuildRoot
	appLaunch        = $AppLaunch
	appArgs          = ''
	fileIgnoreList   = $IgnoreList
	prereq           = $Prereq
	shippingExeSha256 = (Get-FileHash $ShippingExe -Algorithm SHA256).Hash
	shippedFiles     = $Shipped.Count
	shippedBytes     = $ShippedBytes
	checks           = $Checks
}
$Release | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $ReleaseDir 'release.json')
# The rehearsal copies are large and are not needed for the upload.
Remove-Item -Recurse -Force $LocalCloud, $InstallDir
Write-Output "READY $BuildVersion"
Write-Output "  release record: $(Join-Path $ReleaseDir 'release.json')"
Write-Output "  upload:         powershell -ExecutionPolicy Bypass -File Scripts\Release\UploadEpicPlaytest.ps1 -BuildVersion $BuildVersion"
