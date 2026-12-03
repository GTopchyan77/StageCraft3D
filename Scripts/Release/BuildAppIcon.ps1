# Builds the StageCraft3D application icon and store cover from the vector logo (STATE.md #139):
#   Build\Windows\Application.ico   UBT embeds it in every game binary and UAT puts it on the StageCraft3D.exe launcher stub
#                                   (UEBuildWindows.GetWindowsApplicationIcon, WinPlatform.Automation.cs); PublishItch.ps1
#                                   uses it for the installer.
#   Design\StageCraft3D_Cover.png   1260x1000, the itch.io cover ratio (630x500) at twice the size.
#   powershell -ExecutionPolicy Bypass -File Scripts\Release\BuildAppIcon.ps1 [-Svg Design\S3D_v3_isometric_light.svg]
# Headless Edge renders the SVG because it is on every Windows machine; no Inkscape or ImageMagick is needed. Every icon size
# is rasterised from the vector at that size rather than scaled down from 256 px, so the 16 and 32 px layers stay sharp.
param(
	[string]$Svg = '',
	[string]$EdgePath = ''
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$Project = Resolve-Path (Join-Path $PSScriptRoot '..\..')
if (-not $Svg) { $Svg = Join-Path $Project 'Design\S3D_v3_isometric_light.svg' }
$Svg = (Resolve-Path $Svg).Path
$IcoPath = Join-Path $Project 'Build\Windows\Application.ico'
$CoverPath = Join-Path $Project 'Design\StageCraft3D_Cover.png'
$Sizes = @(256, 128, 64, 48, 32, 16)

if (-not $EdgePath) {
	$EdgePath = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") |
		Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $EdgePath) { throw 'Microsoft Edge (msedge.exe) not found; pass -EdgePath.' }

$Work = Join-Path $Project 'Saved\AppIcon'
if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
New-Item -ItemType Directory -Force $Work | Out-Null
$SvgUrl = 'file:///' + $Svg.Replace('\', '/')

function Invoke-EdgeScreenshot([string]$Html, [int]$Width, [int]$Height, [string]$Name) {
	$Page = Join-Path $Work "$Name.html"
	$Shot = Join-Path $Work "$Name.png"
	Set-Content -Encoding ASCII $Page $Html
	# A throwaway profile keeps the user's Edge profile untouched; a transparent default background keeps the icon's corners clear.
	$EdgeArgs = @('--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1',
		'--default-background-color=00000000', "--user-data-dir=$(Join-Path $Work 'EdgeProfile')", "--window-size=$Width,$Height",
		"--screenshot=$Shot", ('file:///' + $Page.Replace('\', '/')))
	$Edge = Start-Process $EdgePath -ArgumentList $EdgeArgs -PassThru -Wait -WindowStyle Hidden
	if ($Edge.ExitCode -ne 0 -or -not (Test-Path $Shot)) { throw "Edge could not render $Name (exit $($Edge.ExitCode))" }
	$Bitmap = [Drawing.Bitmap]::FromFile($Shot)
	if ($Bitmap.Width -ne $Width -or $Bitmap.Height -ne $Height) { throw "$Name rendered at $($Bitmap.Width)x$($Bitmap.Height), expected ${Width}x$Height" }
	return $Bitmap
}

# One sheet holds every size side by side, 8 px apart.
$Left = 0; $Slots = @(); $Images = ''
foreach ($Size in $Sizes) {
	$Slots += @{ Size = $Size; X = $Left }
	$Images += "<img src='$SvgUrl' style='position:absolute;left:${Left}px;top:0;width:${Size}px;height:${Size}px'>"
	$Left += $Size + 8
}
$Sheet = Invoke-EdgeScreenshot "<!DOCTYPE html><html><body style='margin:0;background:transparent'>$Images</body></html>" $Left 256 'icons'
if ($Sheet.GetPixel(0, 0).A -ne 0) { throw 'the icon sheet has an opaque corner: Edge did not render a transparent background' }

function Get-Crop([Drawing.Bitmap]$From, [int]$X, [int]$Size) {
	$Crop = New-Object Drawing.Bitmap($Size, $Size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
	for ($Y = 0; $Y -lt $Size; $Y++) { for ($Px = 0; $Px -lt $Size; $Px++) { $Crop.SetPixel($Px, $Y, $From.GetPixel($X + $Px, $Y)) } }
	return $Crop
}

# 256 px is stored as PNG (Windows Vista and later), the smaller layers as 32-bit DIBs, which every Windows component and the
# resource compiler read.
function Get-IconImageBytes([Drawing.Bitmap]$Image) {
	$Size = $Image.Width
	if ($Size -ge 256) {
		$Png = New-Object IO.MemoryStream
		$Image.Save($Png, [Drawing.Imaging.ImageFormat]::Png)
		return ,$Png.ToArray()
	}
	$Dib = New-Object IO.MemoryStream
	$W = New-Object IO.BinaryWriter($Dib)
	$MaskStride = [int]([math]::Ceiling($Size / 32.0) * 4)
	# BITMAPINFOHEADER; the height covers the colour rows and the AND mask rows.
	$W.Write([int]40); $W.Write([int]$Size); $W.Write([int]($Size * 2)); $W.Write([int16]1); $W.Write([int16]32)
	$W.Write([int]0); $W.Write([int]($Size * $Size * 4 + $MaskStride * $Size)); $W.Write([int]0); $W.Write([int]0); $W.Write([int]0); $W.Write([int]0)
	for ($Y = $Size - 1; $Y -ge 0; $Y--) {
		for ($X = 0; $X -lt $Size; $X++) { $C = $Image.GetPixel($X, $Y); $W.Write([byte]$C.B); $W.Write([byte]$C.G); $W.Write([byte]$C.R); $W.Write([byte]$C.A) }
	}
	# The alpha channel decides transparency; the AND mask still marks fully transparent pixels for old readers.
	for ($Y = $Size - 1; $Y -ge 0; $Y--) {
		$Row = New-Object byte[] $MaskStride
		for ($X = 0; $X -lt $Size; $X++) { if ($Image.GetPixel($X, $Y).A -eq 0) { $Row[[int][math]::Floor($X / 8)] = $Row[[int][math]::Floor($X / 8)] -bor (0x80 -shr ($X % 8)) } }
		$W.Write($Row)
	}
	$W.Flush()
	return ,$Dib.ToArray()
}

$Entries = foreach ($Slot in $Slots) {
	$Crop = Get-Crop $Sheet $Slot.X $Slot.Size
	@{ Size = $Slot.Size; Bytes = (Get-IconImageBytes $Crop) }
	$Crop.Dispose()
}
$Sheet.Dispose()

New-Item -ItemType Directory -Force (Split-Path $IcoPath) | Out-Null
$Ico = New-Object IO.MemoryStream
$W = New-Object IO.BinaryWriter($Ico)
$W.Write([int16]0); $W.Write([int16]1); $W.Write([int16]$Entries.Count)
$Offset = 6 + 16 * $Entries.Count
foreach ($Entry in $Entries) {
	$Dim = if ($Entry.Size -ge 256) { 0 } else { $Entry.Size }   # 0 means 256 in an ICONDIRENTRY
	$W.Write([byte]$Dim); $W.Write([byte]$Dim); $W.Write([byte]0); $W.Write([byte]0)
	$W.Write([int16]1); $W.Write([int16]32); $W.Write([int]$Entry.Bytes.Length); $W.Write([int]$Offset)
	$Offset += $Entry.Bytes.Length
}
foreach ($Entry in $Entries) { $W.Write([byte[]]$Entry.Bytes) }
$W.Flush()
[IO.File]::WriteAllBytes($IcoPath, $Ico.ToArray())

# The cover keeps the logo's own gradient behind it so the tile's rounded corners blend into the page.
$CoverHtml = "<!DOCTYPE html><html><body style='margin:0;width:1260px;height:1000px;background:linear-gradient(#2b2f38,#14161b);" +
	"display:flex;align-items:center;justify-content:center'><img src='$SvgUrl' style='width:760px;height:760px'></body></html>"
$Cover = Invoke-EdgeScreenshot $CoverHtml 1260 1000 'cover'
$Cover.Save($CoverPath, [Drawing.Imaging.ImageFormat]::Png)
$Cover.Dispose()

Remove-Item -Recurse -Force $Work -ErrorAction SilentlyContinue
Write-Output "Icon:  $IcoPath ($((Get-Item $IcoPath).Length) bytes; layers $($Sizes -join ', '))"
Write-Output "Cover: $CoverPath (1260x1000)"
