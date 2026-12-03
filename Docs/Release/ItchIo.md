# StageCraft3D on itch.io

How a Win64 Shipping build of StageCraft3D goes to the itch.io page (edit page: https://itch.io/game/edit/5500938) without
zipping anything by hand. Script: `Scripts/Release/PublishItch.ps1` (STATE.md #137).

The same checked build goes to every store. `Scripts/Release/PrepareEpicPlaytest.ps1` packages and checks it, and
`PublishItch.ps1` publishes those exact bytes after checking their SHA-256. The checks are: committed source, a public or empty
Cloud address, no `User*.ini` in the pak, no dev-only commands, and an install-and-launch rehearsal.

## 1. One-time setup on this computer

- **butler** (itch.io's upload tool):
  1. Download the Windows 64-bit build from https://itchio.itch.io/butler and unzip it to a folder outside the repository,
     for example `C:\Tools\butler`.
  2. Add that folder to `PATH`, or set `BUTLER_PATH` to `C:\Tools\butler\butler.exe`. The itch desktop app's own copy
     (`%APPDATA%\itch\broth\butler`) is found automatically.
  3. Run `butler login` once. It opens the browser and stores a key for this Windows user. For CI, set `BUTLER_API_KEY`
     instead (itch.io → Settings → API keys). Never write the key into the repository or a script.
- **Inno Setup 6.3 or later** (optional; it builds `StageCraft3D-Setup.exe`): `winget install --id JRSoftware.InnoSetup -e`,
  or the installer from https://jrsoftware.org/isdl.php. Without it, the script skips the installer and still pushes.
- `ITCH_USER`: the itch.io account or team that owns the page, e.g. `setx ITCH_USER <name>`. The page's URL name
  defaults to `stagecraft3d`; pass `-ItchGame` if the page URL is different.

## 2. Each release

```powershell
# 1. Package (clean Shipping build) and check it. Prints READY <version>.
powershell -ExecutionPolicy Bypass -File Scripts\Release\PrepareEpicPlaytest.ps1
# 2. Optional: stage and print the push without uploading.
powershell -ExecutionPolicy Bypass -File Scripts\Release\PublishItch.ps1 -BuildVersion <version> -DryRun
# 3. Push to <ITCH_USER>/stagecraft3d:windows (and build StageCraft3D-Setup.exe if Inno Setup is installed).
powershell -ExecutionPolicy Bypass -File Scripts\Release\PublishItch.ps1 -BuildVersion <version>
```

- **Staged folder:** `Saved\Itch\<version>\windows`. It holds the shipped files, without `.pdb` symbols or `Manifest_*.txt`
  staging lists. It also holds `.itch.toml`, which tells the itch app to start `StageCraft3D.exe`.
- **Symbols:** the symbols for crash dumps stay in `Saved\EpicPlaytest\Releases\<version>\Symbols`.
- **Installer:** `Saved\Itch\<version>\StageCraft3D-Setup.exe`, when Inno Setup is installed.
  - It installs to Program Files and runs the Visual C++ runtime installer.
  - It is not pushed. To offer it as a download, upload it on the edit page or push it to its own channel:
    `butler push Saved\Itch\<version>\StageCraft3D-Setup.exe <user>/stagecraft3d:windows-installer --userversion <version>`.
- **Version:** `--userversion` is the BuildVersion, which names the commit. Pass `-UserVersion` to show something else.

After the push, itch.io processes the build for a few minutes; `butler status <user>/stagecraft3d` shows it. The page's
visibility (draft, restricted, public) is not changed by a push.

## 3. Known limits

- **Visual C++ runtime.**
  - The itch app and a downloaded folder do not run `Engine\Extras\Redist\en-us\vc_redist.x64.exe` themselves.
  - Players without the runtime must run that file once, or use `StageCraft3D-Setup.exe`.
- **Not code-signed.** SmartScreen may warn about `StageCraft3D.exe` and the installer.
- **Development content in the build** is the same as in the Epic playtest (Docs/Release/EpicPlaytest.md, Known limits).
