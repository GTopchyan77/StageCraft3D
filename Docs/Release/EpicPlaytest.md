# StageCraft3D closed playtest on the Epic Games Store

How a Win64 Shipping build of StageCraft3D goes to **invited testers only**: package and rehearse locally, upload with
BuildPatchTool, make it playable in the private **Stage** sandbox, and give keys only to accounts in the playtest Player Group.
Nothing here makes the game public. Scripts: `Scripts/Release/PrepareEpicPlaytest.ps1`, `Scripts/Release/UploadEpicPlaytest.ps1`
(STATE.md #133).

Secrets never go into the repository. The BuildPatchTool Client Secret lives only in a session environment variable (section 3),
and access keys are exported from the portal and sent to each tester privately (section 6). The portal identifiers below are not
secrets: they only name things, and every call still needs the client secret.

### Confirmed identifiers

| What | Value | Use |
|---|---|---|
| Organization `StageCraft3D` (Armenia) | `o-bu8sealnalquc97xgk6rn6clmy5r6v` | `EPIC_ORGANIZATION_ID` |
| Product `StageCraft3D` | `92098439c5ed49c2b62bc33b68d10c88` | `EPIC_PRODUCT_ID` |
| Sandbox **Live** | `c38d330e6be243ceba19f614903e62f3` | the **public** sandbox. **Never label a playtest build here.** |
| Sandbox **Stage** | not recorded yet | the only sandbox the playtest is labelled for (section 4) |
| Playtest artifact | not created yet | `EPIC_ARTIFACT_ID` (section 1, step 2) |
| First playtest build | `playtest-20261201-1851-f66bccd-Windows` | `-BuildVersion` (STATE.md #134) |

> Portal menu names below come from Epic's documentation and forum answers as of 2026-12. The Developer Portal changes; where a
> name differs, follow the portal and correct this file.

## 1. One-time portal setup (Gevor, in the Epic Developer Portal)

1. **Organization and product.** The product for StageCraft3D in your organization (an Epic Games Store publishing agreement is
   required for Store artifacts and keys).
2. **Artifact.** Product → Epic Games Store → *Artifacts and Binaries*: create one artifact for the playtest client, for
   example `StageCraft3D Playtest`. Note its **Artifact ID**. An artifact holds one active binary per platform.
3. **Launch settings** (asked for by BuildPatchTool, set by the scripts; listed here so the portal values can be checked):
   - App launch: `StageCraft3D.exe` (the stub at the build root; it starts
     `ModularSceneBuilder/Binaries/Win64/StageCraft3D-Win64-Shipping.exe` and passes the launcher's arguments on). Builds
     prepared before STATE.md #137 launch `ModularSceneBuilder.exe` instead; the scripts read the name from `release.json`.
   - App arguments: none.
   - Prerequisites: `Engine/Extras/Redist/en-us/vc_redist.x64.exe`, arguments `/install /quiet /norestart`, name
     "Microsoft Visual C++ Redistributable (x64)", id `vc_redist.x64-<file version>` (14.50.35719.0 with UE 5.8), so testers
     who already ran this version skip it. UE 5.8's `-prereqs` stages this instead of the old `UEPrereqSetup_x64.exe`.
4. **BuildPatchTool credentials.** On *Artifacts and Binaries*, create BuildPatchTool client credentials (confirm in the portal) and
   note the **Client ID** and **Client Secret**. Store the secret in a password manager; it is shown once.
5. **Download BuildPatchTool** from the same page. The `BuildPatchTool.exe` in the engine (`Engine/Binaries/Win64`, v1.9.0) only
   chunks and installs locally; it has no `UploadBinary` mode. Keep the portal one outside the repository, e.g.
   `C:\Tools\BuildPatchTool\Engine\Binaries\Win64\BuildPatchTool.exe`.
6. **Player Group.** Product → *Player Groups*: create `StageCraft3D Playtest` and grant it access to the **Stage** sandbox (and
   its deployment). Private Dev and Stage sandboxes are reachable only by organization members and Player Group members.
   Product Settings → *Sandboxes* lists Dev, Stage and Live. Note the Stage sandbox id in the table above. The Live id
   (`c38d330e…`) is the public store, so do not grant the group anything there.

## 2. Build and rehearse (this computer)

Close the StageCraft editor first. Another project's build (KMidden) holds the engine-wide UnrealBuildTool lock while it runs;
wait for it.

```powershell
powershell -ExecutionPolicy Bypass -File Scripts\Release\PrepareEpicPlaytest.ps1
```

What it does, in order, and what stops it:

| Step | Refuses when |
|---|---|
| Source state | `Source`, `Config`, `Content`, `Plugins` or the `.uproject` have uncommitted changes (`-AllowDirty` builds anyway, and the upload script then refuses that build). |
| Cloud address | `[/Script/ModularSceneBuilder.StageCloudSubsystem] BaseUrl` in `Config/DefaultGame.ini` is set but not a public `https://` address, or that address does not answer `/healthz` (section 5). |
| Package | `BuildAndRunStandalone.ps1 -Config Shipping -Clean -NoLaunch` into `Saved\EpicPlaytest\Package` fails, or staging logs a config file that `[Staging]` neither allows nor denies (UE stages those with only a warning). It writes `package-source.json` (commit) next to the package. |
| Contents | the stub, the Shipping binary, the `.pak` files or the Visual C++ runtime installer are missing. |
| Pak config | the project `Config/*.ini` read back from the pak with UnrealPak include a `User*.ini` (per-developer files; `UserEngine.ini` carries the editor MCP AuthToken), or the packaged `BaseUrl` differs from `Config/DefaultGame.ini` (a stale package). An unquoted `//` in `BaseUrl` is refused before packaging (section 5). |
| Shipping scan | the Shipping binary contains a dev-only command (`StageCraft.Shop.TopUp`, `StageCraft.Profile.Grant`, `StageCraft.Profile.Reset`, `StageCraft.Licence.DevAssumePro`, `StageCraft.Cloud.LogBrowserUrls`, `StageCraft.Workspace.Press`; dev `UFUNCTION`s such as `DevGrantCurrency` keep their reflected name but their Shipping body does nothing), or the control string is missing. |
| Symbols | none: `.pdb` files and `Manifest_*.txt` go into `FileIgnoreList.txt` and are not shipped; the `.pdb` files are copied to `Releases\<version>\Symbols` for crash symbolication. Keep that folder for as long as the build is in testers' hands. |
| Launcher rehearsal | the engine's BuildPatchTool `ChunkBuildDirectory` (same launch and prerequisite settings as the upload; the metadata must name both) or `InstallManifest` fails, a shipped file does not come back byte for byte, or a kept-back file comes back. The installed copy comes from a second manifest of the same chunks **without** prerequisites, because `InstallManifest` would otherwise run `vc_redist.x64.exe` and raise a UAC prompt on this computer. |
| First start | the installed copy, started through the stub with launcher-style arguments (`-AUTH_TYPE=exchangecode -epicapp ... -epicenv=Prod -EpicPortal ...`), is not running after 60 s, or writes a crash report. |

It ends with `READY <BuildVersion>` and writes `Saved\EpicPlaytest\Releases\<BuildVersion>\release.json` (commit, cloud mode,
the Shipping binary's SHA-256, launch and prerequisite settings, every check). `BuildVersion` defaults to
`playtest-<yyyyMMdd-HHmm>-<commit>-Windows`. Epic requires it to be unique per artifact.

`-SkipPackage` re-runs the checks on the existing package. The version then names the commit in `package-source.json`, not the
current checkout, and a package without that file is refused.

The rehearsal starts the game once as this Windows user. Shipping keeps its user data in
`%LOCALAPPDATA%\ModularSceneBuilder\Saved`, which earlier Shipping packages share.

## 3. Upload

Set the identifiers for the session (never in a file in the repository):

```powershell
$env:EPIC_ORGANIZATION_ID   = 'o-bu8sealnalquc97xgk6rn6clmy5r6v'
$env:EPIC_PRODUCT_ID        = '92098439c5ed49c2b62bc33b68d10c88'
$env:EPIC_ARTIFACT_ID       = '<playtest Artifact ID>'
$env:EPIC_BPT_CLIENT_ID     = '<BuildPatchTool Client ID>'
$env:EPIC_BPT_CLIENT_SECRET = '<BuildPatchTool Client Secret>'   # paste from the password manager
$env:EPIC_BPT_PATH          = 'C:\Tools\BuildPatchTool\Engine\Binaries\Win64\BuildPatchTool.exe'
powershell -ExecutionPolicy Bypass -File Scripts\Release\UploadEpicPlaytest.ps1 -BuildVersion <BuildVersion> -DryRun
powershell -ExecutionPolicy Bypass -File Scripts\Release\UploadEpicPlaytest.ps1 -BuildVersion <BuildVersion>
```

The upload script refuses when:
- the package is no longer the one rehearsed (Shipping binary hash);
- the build came from uncommitted changes;
- a variable is missing;
- the product or artifact id is not 32 hex digits, or the artifact id equals the product id;
- the BuildPatchTool is missing or has no `UploadBinary` mode. `-DryRun` only reports this, so the IDs and the release can be
  checked before the tool is downloaded.

It passes the secret by name (`-ClientSecretEnvVar=EPIC_BPT_CLIENT_SECRET`), so it never appears on a command line or in the
log (`Releases\<version>\BuildPatchTool-upload.log`). Later uploads send only the changed chunks. Close the PowerShell window
afterwards, or `Remove-Item Env:EPIC_BPT_CLIENT_SECRET`.

## 4. Make it playable for the playtest only (portal)

1. *Artifacts and Binaries* → the playtest artifact → the uploaded `BuildVersion` → set it **active** for Windows and label it
   for the **Stage** sandbox (labels are added after the binary is active). Never label it for the Live (public) sandbox; the
   scripts cannot, because labelling stays a manual portal step (BuildPatchTool labelling is not available to self-service
   organizations).
2. Check the store page or offer is **not** published. Nothing in this flow needs a public store page.
3. Install it yourself first, as a tester would (section 6), on a computer without the engine.

**Rollback:** label the previous `BuildVersion` for Stage again. Testers get it on the next launcher update.

## 5. StageCraft Cloud for testers

The client reads `[/Script/ModularSceneBuilder.StageCloudSubsystem] BaseUrl` once at start.

**Shipping cannot be redirected at launch.**
- Shipping ignores `-ini:` command-line overrides: the engine defines `ALLOW_INI_OVERRIDE_FROM_COMMANDLINE` as
  `UE_SERVER || !UE_BUILD_SHIPPING`.
- So the portal's App arguments cannot point testers at a server. The address in `Config/DefaultGame.ini` at packaging time is
  the address testers get.
- **Quote the address.** In an ini file an unquoted `//` starts a comment: `BaseUrl=https://host` reaches the game as
  `https:`, and the client stays offline ("not a usable https address"). Write `BaseUrl="https://host"`. The prepare
  script refuses an unquoted one. (`-ini:` on the command line does not go through the file parser, which is why it worked.)
- **Local development address:** `%LOCALAPPDATA%\Unreal Engine\Engine\Config\UserGame.ini` with
  `[/Script/ModularSceneBuilder.StageCloudSubsystem]` and `BaseUrl="http://127.0.0.1:8088"`. This per-Windows-user engine layer
  is read by the editor and `-game` runs, is never packaged, and the editor does not rewrite it.
  - Not `Saved/Config/WindowsEditor/Game.ini`: the editor's config flush removed the entry there during a cook (#134).
  - Not `Config/UserGame.ini`: UE packages every `Config/User*.ini` that `[Staging]` does not deny.

**Offline playtest (today's default, `BaseUrl=` empty).** No accounts and nothing is sent. The marketplace is the local community
folder and the shop uses local credits. Licences are not verified online, so testers have the free tier.

**Online playtest (remote Marketplace, accounts, purchases)** needs a StageCraft Cloud that testers can reach. The local staging
(`http://127.0.0.1:8088`, `Scripts/Deploy/DeployCloudStaging.ps1`) is **not** usable:
- the client accepts `http` only for `127.0.0.1` / `localhost`;
- staging runs dev sign-in, where anyone can sign in as anyone.

What it takes:
1. Gevor's decisions D1-D7 in `Services/StageCraftCloud/docs/RUNBOOK.md`: company and Stripe account, OIDC provider, AWS
   account / region / domain / certificate.
2. A deployment in production mode (`NODE_ENV=production`; RUNBOOK §4). Its configuration check refuses dev sign-in, fake
   payments, local blobs, SQLite and `http`. Use Stripe **test mode** (RUNBOOK §3) for the playtest, so no tester pays real money.
3. `/healthz` and `/readyz` answering on the public `https://` host.
4. `Config/DefaultGame.ini`: `BaseUrl="https://<cloud host>"`, quoted (an address, not a secret). Commit it, then run section 2 again.
   The prepare script refuses an `http` or loopback address and an address that does not answer `/healthz`.
5. Check the payment terms of the Epic Games Store agreement before real-money listings leave Stripe test mode.

## 6. Invite testers

1. Collect each tester's **Epic Account ID** (Epic account settings) and add them to the `StageCraft3D Playtest` Player Group.
   Keys do nothing for an account without sandbox access.
2. Portal → Epic Games Store → *Access Keys*: generate testing keys for the Stage sandbox, one per tester (over 5,000 needs
   Epic's approval). Export them to a file **outside the repository**, and send each key to one tester through a private
   channel. Keep a sheet of key → tester, so a leaked key can be traced and revoked.
3. Tester: restart the Epic Games Launcher (access applies after a restart), then profile → *Redeem Code*, then install
   StageCraft3D from the Library. The launcher installs the Visual C++ runtime the first time.
4. To remove a tester, take them out of the Player Group. Their key stops working for the Stage sandbox.

## 7. Each new playtest build

1. Commit, and update STATE.md.
2. `PrepareEpicPlaytest.ps1` must end with `READY`.
3. `UploadEpicPlaytest.ps1 -BuildVersion ... -DryRun`, then without `-DryRun`.
4. Label the build for Stage, and install it once yourself through the launcher.
5. Tell testers the BuildVersion and commit (shown in `release.json`), so their reports map to source.

## 8. Not covered yet

- **EOS.** No Epic Online Services SDK is integrated: no Epic sign-in, ownership check, achievements or overlay. The launcher's
  `-AUTH_*` / `-epic*` arguments are ignored (the rehearsal checks the game still starts with them). The Store does not require
  EOS for distribution; add it only with an ADR.
- **No logs from testers.** Shipping writes no log by design (STATE.md #85). A crash leaves a dump under
  `%LOCALAPPDATA%\ModularSceneBuilder\Saved\Crashes`; ask testers for that folder, and symbolicate with
  `Releases\<version>\Symbols`. No crash reporter is staged.
- **Executable name.** Since STATE.md #137 the executables are `StageCraft3D.exe` and `StageCraft3D-Win64-Shipping.exe` (the
  game target is `Source/StageCraft3D.Target.cs`). The folder inside the build and the players' save folder keep the project
  name `ModularSceneBuilder`. The store and launcher show the product name set in the portal.
- **Code signing.** The executables are not code-signed, so SmartScreen may warn when the game is started outside the launcher.
- **Development content in the build** (seen in the 2026-12-01 Shipping screenshot):
  - The game starts on `L_StageTest` (`GameDefaultMap` in `Config/DefaultEngine.ini`).
  - The Library lists test items ("Test Line Array Element", "Test Light", "Test Box Truss", "Test Crate"), because
    `/Game/StageCraft/Items` is always cooked.
  - The window title was "ModularSceneBuilder"; since STATE.md #137 it is "StageCraft3D" (`ProjectDisplayedTitle`).
  - Hiding these from testers is a content decision for Gevor; the scripts do not change content.
