# End-to-end run of the UE client against a real StageCraft Cloud server (Docs/ADR/0032, STATE.md #77, #132).
#
# Server: without -BaseUrl, starts Services/StageCraftCloud in development mode (SQLite, dev sign-in, fake payment provider, local blob
# store) in a fresh temporary folder. With -BaseUrl, uses a running deployment instead, e.g. the Docker staging deployment
# (Scripts/Deploy/DeployCloudStaging.ps1, Postgres); its admin rights are granted inside the "api" container of -ComposeDirectory.
# Every run uses its own accounts and listing titles (a run tag), so it can run again and again against a long-lived server.
#
# 1. Over HTTP, as a seller: signs in, onboards, publishes a real-money package ($15.00); as an admin: approves it.
# 2. Starts StageCraft (-game, RunGameScripted.ps1) pointed at the server. The game signs in, saves a scene and publishes it free
#    (the script approves it as the admin), buys the paid listing, then unpublishes its own listing. This script plays the browser
#    from the game's log (StageCraft.Cloud.LogBrowserUrls): it approves the device code and presses Pay on the fake checkout, which
#    sends the server a signed webhook as Stripe would.
# 3. Checks the server and the game's log: signed in, published, paid, downloaded, owned, unpublished, the 15 % / 85 % split.
# 4. Over HTTP: an update (a new version is published and approved, the old one unpublished, a re-upload of the old package is
#    refused), downloads (the buyer keeps the unpublished version, byte for byte; a stranger cannot get it), only the author can
#    unpublish, and a payout of the seller's 85 %.
# No real money, no real Stripe, no browser. The game signs out at the end; the user's profile, scenes and marketplace folder are
# restored by RunGameScripted. The editor must be closed. Requires Node.js 22 (and Docker with -BaseUrl).
#   powershell -ExecutionPolicy Bypass -File Scripts\Tests\RunCloudEndToEnd.ps1 [-BaseUrl http://127.0.0.1:8088]
param(
	[int]$Port = 8787,
	[int]$PriceMinor = 1500,
	[string]$BaseUrl = '',
	[string]$ComposeDirectory = ''
)
$ErrorActionPreference = 'Stop'
$Root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$Service = Join-Path $Root 'Services\StageCraftCloud'
if (-not $ComposeDirectory) { $ComposeDirectory = Join-Path $Service 'deploy\staging' }
$Work = Join-Path $env:TEMP 'StageCraftCloudE2E'
$External = [bool]$BaseUrl
$Base = if ($External) { $BaseUrl.TrimEnd('/') } else { "http://127.0.0.1:$Port" }
$RunTag = 'r' + -join ((1..6) | ForEach-Object { '{0:x}' -f (Get-Random -Maximum 16) })
$SellerName = "Seller$RunTag"; $BuyerName = "Buyer$RunTag"; $OtherName = "Other$RunTag"
$PaidTitle = "PaidRig $RunTag"; $OwnScene = "OwnStage$RunTag"
$Share = [math]::Floor($PriceMinor * 0.85)
$RunName = 'CloudE2E'
$RunsDir = if ($env:STAGECRAFT_RUN_DIR) { $env:STAGECRAFT_RUN_DIR } else { Join-Path $env:TEMP 'StageCraftRuns' }
$GameLog = Join-Path (Join-Path $RunsDir $RunName) 'game.log'
$VaultFile = Join-Path $env:LOCALAPPDATA 'StageCraft\Credentials\StageCraftCloud.key'
$VaultExisted = Test-Path $VaultFile
$Failures = New-Object System.Collections.Generic.List[string]
function Check($Condition, $What) { if ($Condition) { Write-Output "  ok   $What" } else { Write-Output "  FAIL $What"; $Failures.Add($What) } }

if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
New-Item -ItemType Directory -Force $Work | Out-Null

# Native tools write to stderr; Windows PowerShell would stop on that, so they run with 'Continue' and are checked by their output.
function Invoke-Native([scriptblock]$Command) {
	$Previous = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try { & $Command } finally { $ErrorActionPreference = $Previous }
}

# --- Server ---
$Server = $null
$env:NODE_NO_WARNINGS = '1'
if (-not $External) {
	$env:NODE_ENV = 'development'; $env:PORT = "$Port"; $env:PUBLIC_BASE_URL = $Base; $env:AUTH_MODE = 'dev'; $env:PAYMENT_PROVIDER = 'fake'
	$env:BLOB_STORE = 'local'; $env:BLOB_LOCAL_DIR = (Join-Path $Work 'blobs'); $env:SQLITE_PATH = (Join-Path $Work 'cloud.sqlite'); $env:DATABASE_URL = ''
	# The payout step runs right after the purchase, so sales are not held.
	$env:PAYOUT_HOLD_DAYS = '0'
	$Server = Start-Process -FilePath 'node' -ArgumentList 'src/main.ts' -WorkingDirectory $Service -PassThru -WindowStyle Hidden `
		-RedirectStandardOutput (Join-Path $Work 'server.out') -RedirectStandardError (Join-Path $Work 'server.err')
}
try {
	$Ready = $false
	for ($i = 0; $i -lt 60 -and -not $Ready; $i++) {
		try { $Ready = (Invoke-WebRequest -UseBasicParsing "$Base/readyz" -TimeoutSec 2).StatusCode -eq 200 } catch { Start-Sleep -Milliseconds 500 }
	}
	if (-not $Ready) { throw "The server at $Base is not ready$(if (-not $External) { "; see $Work\server.err" })" }
	Write-Output "Server ready at $Base$(if ($External) { ' (running deployment)' }); run tag $RunTag."

	function Api($Method, $Path, $Body = $null, $Token = '', $ContentType = 'application/json') {
		$Headers = @{}
		if ($Token) { $Headers['Authorization'] = "Bearer $Token" }
		$Arguments = @{ Method = $Method; Uri = "$Base$Path"; Headers = $Headers; UseBasicParsing = $true }
		if ($null -ne $Body) { $Arguments['Body'] = $Body; $Arguments['ContentType'] = $ContentType }
		Invoke-RestMethod @Arguments
	}
	# For requests that must be refused: "<HTTP status> <error code>", or "Success".
	function ApiRefusal($Method, $Path, $Body = $null, $Token = '', $ContentType = 'application/json') {
		try { Api $Method $Path $Body $Token $ContentType | Out-Null; return 'Success' }
		catch {
			if (-not $_.Exception.Response) { throw }
			$Code = try { ($_.ErrorDetails.Message | ConvertFrom-Json).error.code } catch { '?' }
			return "$([int]$_.Exception.Response.StatusCode) $Code"
		}
	}
	function DevSignIn($Name) {
		$Device = Api 'POST' '/v1/auth/device'
		Invoke-WebRequest -UseBasicParsing "$Base/auth/verify/start?user_code=$($Device.userCode)&dev_user=$Name" | Out-Null
		(Api 'POST' '/v1/auth/device/token' (@{ deviceCode = $Device.deviceCode } | ConvertTo-Json)).sessionToken
	}
	function GrantAdmin($AccountId) {
		if ($External) {
			$Output = Invoke-Native { & docker compose --project-directory $ComposeDirectory exec -T api node src/cli.ts grant-admin $AccountId 2>&1 }
		} else {
			Push-Location $Service
			$Output = Invoke-Native { & node src/cli.ts grant-admin $AccountId 2>&1 }
			Pop-Location
		}
		if ($LASTEXITCODE -ne 0) { throw "grant-admin failed: $Output" }
	}
	function MakePackage($Path, $Title) {
		Push-Location $Service
		$Id = Invoke-Native { (& node scripts/make-dev-package.ts $Path $PriceMinor $Title | Select-Object -Last 1).Trim() }
		Pop-Location
		$Id
	}
	function UsdSummary($Token) {
		$Usd = (Api 'GET' '/v1/admin/summary' $null $Token).currencies | Where-Object { $_.currency -eq 'USD' }
		if ($Usd) { $Usd } else { [pscustomobject]@{ grossSales = 0; sellerEarnings = 0; platformRevenue = 0 } }
	}
	function Search($Text) { Api 'GET' "/v1/listings?searchText=$([uri]::EscapeDataString($Text))" }

	# --- Seller publishes, admin approves ---
	$Seller = DevSignIn $SellerName
	$Onboarding = Api 'POST' '/v1/me/seller/onboarding' (@{ country = 'US' } | ConvertTo-Json) $Seller
	if ($Onboarding.onboardingUrl) { Invoke-WebRequest -UseBasicParsing $Onboarding.onboardingUrl | Out-Null }
	Check ((Api 'GET' '/v1/me' $null $Seller).seller.payoutsEnabled) 'seller onboarded'
	$PackagePath = Join-Path $Work 'paid.stage'
	MakePackage $PackagePath $PaidTitle | Out-Null
	$Published = Api 'POST' '/v1/listings' ([System.IO.File]::ReadAllBytes($PackagePath)) $Seller 'application/octet-stream'
	Check ($Published.status -eq 'PendingReview') 'published listing waits for review'
	Check ((Search $PaidTitle).totalMatches -eq 0) 'a listing under review is not listed'
	$Admin = DevSignIn 'StagingAdmin'
	GrantAdmin (Api 'GET' '/v1/me' $null $Admin).accountId
	Api 'POST' "/v1/admin/moderation/$($Published.listingId)" (@{ decision = 'approve' } | ConvertTo-Json) $Admin | Out-Null
	Check ((Search $PaidTitle).totalMatches -eq 1) 'approved listing is listed'
	$Before = UsdSummary $Admin

	# --- The browser, played from the game's log; also the moderator of the stage the game publishes ---
	$Browser = Start-Job -ArgumentList $GameLog, $Base, $BuyerName, $Admin -ScriptBlock {
		param($Log, $Base, $BuyerName, $AdminToken)
		$Done = @{}
		$Deadline = (Get-Date).AddMinutes(4)
		while ((Get-Date) -lt $Deadline) {
			if (Test-Path $Log) {
				foreach ($Match in (Select-String -Path $Log -Pattern 'Cloud: browser (\S+)', 'Marketplace publish: EStageMarketplaceResult::Success .*\(listing ([0-9A-Fa-f]{32})\)')) {
					$Value = $Match.Matches[0].Groups[1].Value
					if ($Done.ContainsKey($Value)) { continue }
					$Done[$Value] = $true
					Start-Sleep -Seconds 2
					if ($Value -match '^[0-9A-Fa-f]{32}$') {
						$Id = $Value -replace '^(.{8})(.{4})(.{4})(.{4})(.{12})$', '$1-$2-$3-$4-$5'
						Invoke-RestMethod -UseBasicParsing -Method POST "$Base/v1/admin/moderation/$Id" -Headers @{ Authorization = "Bearer $AdminToken" } `
							-ContentType 'application/json' -Body '{"decision":"approve"}' | Out-Null
						"approved the game's listing $Id"
					} elseif ($Value -match 'user_code=([^&]+)') {
						Invoke-WebRequest -UseBasicParsing "$Base/auth/verify/start?user_code=$($Matches[1])&dev_user=$BuyerName" | Out-Null
						"approved sign-in $($Matches[1])"
					} elseif ($Value -match '/dev/fake-checkout/') {
						Invoke-WebRequest -UseBasicParsing -Method POST "$Value/pay" | Out-Null
						"paid $Value"
					}
				}
			}
			Start-Sleep -Milliseconds 500
		}
	}

	# --- The game: publish its own stage, buy the paid one, unpublish its own ---
	# Interpolated, never 'text ' + $Value inside the list: the comma binds first and splits the value into a step of its own.
	$Steps = @('2 StageCraft.Cloud.LogBrowserUrls 1', '3 StageCraft.Cloud.SignIn', "14 StageCraft.Scene.Save $OwnScene", '16 StageCraft.Cloud.Status',
		"17 StageCraft.Marketplace.Publish StageDesign 0 $OwnScene", "22 StageCraft.Marketplace.Query $PaidTitle", '25 StageCraft.Marketplace.Status',
		'26 StageCraft.Marketplace.Get 1', '55 StageCraft.Marketplace.Status', "56 StageCraft.Marketplace.Query $OwnScene", '59 StageCraft.Marketplace.Status',
		'60 StageCraft.Marketplace.Unpublish 1', '64 StageCraft.Cloud.Status', '65 StageCraft.Cloud.SignOut', '68 quit')
	& (Join-Path $PSScriptRoot 'RunGameScripted.ps1') -Name $RunName -Steps $Steps -TimeoutSeconds 200 -WithoutUserImports `
		-Extra "-ini:Game:[/Script/ModularSceneBuilder.StageCloudSubsystem]:BaseUrl=$Base -StageNoWelcome"
	$BrowserLog = Receive-Job $Browser -Wait -AutoRemoveJob
	$BrowserLog | ForEach-Object { Write-Output "  browser: $_" }

	# --- The game's part ---
	$Log = if (Test-Path $GameLog) { Get-Content $GameLog -Raw } else { '' }
	Check ($Log -match 'StageCraft\.Cloud\.Status: SignedIn') 'game signed in through the device flow'
	Check ($Log -match 'Marketplace publish: EStageMarketplaceResult::Success') 'game published its stage to the server'
	Check ($Log -match 'Cloud store: transaction \S+ paid') 'game saw the order paid (server webhook)'
	Check ($Log -match 'Marketplace acquire \S+: EStageMarketplaceResult::Success') 'game downloaded and imported the bought stage'
	Check ($Log -match 'Marketplace unpublish \S+: EStageMarketplaceResult::Success') 'game unpublished its own stage'
	Check ($Log -match 'StageCraft\.Cloud\.SignOut: SignedOut') 'game signed out at the end'
	Check (-not ($Log -match 'Bearer scs_|scs_[A-Za-z0-9_-]{20,}')) 'no session token in the game log'

	# --- Buy: the server's books ---
	$Buyer = DevSignIn $BuyerName
	$Orders = (Api 'GET' '/v1/me/orders' $null $Buyer).orders
	Check (@($Orders | Where-Object { $_.state -eq 'Paid' -and $_.amountMinor -eq $PriceMinor }).Count -eq 1) 'one paid order on the server'
	Check (@((Api 'GET' '/v1/me/entitlements' $null $Buyer).entitlements).Count -eq 1) 'buyer owns the listing on the server'
	$After = UsdSummary $Admin
	Check (([int64]$After.grossSales - [int64]$Before.grossSales) -eq $PriceMinor) "gross sales +$PriceMinor"
	Check (([int64]$After.sellerEarnings - [int64]$Before.sellerEarnings) -eq $Share) 'seller earns 85 %'
	Check (([int64]$After.platformRevenue - [int64]$Before.platformRevenue) -eq ($PriceMinor - $Share)) 'platform keeps 15 %'

	# --- Publish and unpublish from the game ---
	$Own = @((Api 'GET' '/v1/me/listings' $null $Buyer).listings | Where-Object { $_.title -eq $OwnScene })
	Check ($Own.Count -eq 1 -and $Own[0].status -eq 'Unpublished') "the game's listing is on the server, unpublished"
	Check ((Search $OwnScene).totalMatches -eq 0) "the game's unpublished listing is no longer listed"

	# --- Update: a new version replaces the old one ---
	$V2Path = Join-Path $Work 'paid-v2.stage'
	MakePackage $V2Path "$PaidTitle v2" | Out-Null
	$V2 = Api 'POST' '/v1/listings' ([System.IO.File]::ReadAllBytes($V2Path)) $Seller 'application/octet-stream'
	Api 'POST' "/v1/admin/moderation/$($V2.listingId)" (@{ decision = 'approve' } | ConvertTo-Json) $Admin | Out-Null
	Check ((ApiRefusal 'POST' '/v1/listings' ([System.IO.File]::ReadAllBytes($PackagePath)) $Seller 'application/octet-stream') -eq '409 AlreadyExists') 're-uploading the old package is refused (AlreadyExists)'
	$Other = DevSignIn $OtherName
	Check ((ApiRefusal 'DELETE' "/v1/listings/$($Published.listingId)" $null $Other) -eq '403 NotYours') 'only the author can unpublish'
	Check ((Api 'DELETE' "/v1/listings/$($Published.listingId)" $null $Seller).status -eq 'Unpublished') 'the author unpublishes the old version'
	$Listed = (Search $PaidTitle).listings
	Check (@($Listed).Count -eq 1 -and $Listed[0].listingId -eq $V2.listingId) 'only the new version is listed'

	# --- Downloads after unpublishing: the buyer keeps the stage, byte for byte; a stranger cannot get it ---
	$Download = Api 'GET' "/v1/listings/$($Published.listingId)/package?purpose=acquire&redirect=false" $null $Buyer
	$Copy = Join-Path $Work 'downloaded.stage'
	Invoke-WebRequest -UseBasicParsing $Download.url -OutFile $Copy
	Check ((Get-FileHash $Copy).Hash -eq (Get-FileHash $PackagePath).Hash) 'the buyer still downloads the unpublished version, byte for byte'
	Check ((ApiRefusal 'GET' "/v1/listings/$($Published.listingId)/package?purpose=acquire&redirect=false" $null $Other) -eq '404 NotFound') 'a stranger cannot download the unpublished version'
	Check ((ApiRefusal 'GET' "/v1/listings/$($V2.listingId)/package?purpose=acquire&redirect=false" $null $Other) -eq '403 NotOwned') 'a stranger must buy the new version first'

	# --- Sell: the seller's sale and payout ---
	Check (@((Api 'GET' '/v1/me/seller/sales' $null $Seller).sales).Count -eq 1) 'the seller sees one sale'
	$Payouts = @((Api 'POST' '/v1/admin/payouts/run' $null $Admin).payouts | Where-Object { $_.sellerId -eq (Api 'GET' '/v1/me' $null $Seller).accountId })
	Write-Output "  payout: $($Payouts | ConvertTo-Json -Compress)"
	Check ($Payouts.Count -eq 1 -and [int64]$Payouts[0].amountMinor -eq $Share) "the payout run pays the seller $Share"
	$Balance = (Api 'GET' '/v1/me/seller/balance' $null $Seller).balances | Where-Object { $_.currency -eq 'USD' }
	Write-Output "  seller balance: $($Balance | ConvertTo-Json -Compress)"
	Check ($Balance -and [int64]$Balance.available -eq 0 -and [int64]$Balance.pending -eq 0) 'nothing left to pay the seller'

	# Leave the long-lived marketplace as it was: the run's last listing is taken off sale.
	Api 'DELETE' "/v1/listings/$($V2.listingId)" $null $Seller | Out-Null
}
finally {
	if ($Server -and -not $Server.HasExited) { Stop-Process -Id $Server.Id -Force }
	Get-Job | Remove-Job -Force -ErrorAction SilentlyContinue
	if (-not $VaultExisted -and (Test-Path $VaultFile)) { Remove-Item -Force $VaultFile }
}
if ($Failures.Count -eq 0) { Write-Output 'PASS'; exit 0 } else { Write-Output "FAIL ($($Failures.Count))"; exit 1 }
