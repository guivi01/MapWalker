# Windows x64 installer

Share the single MSI in `build/dist`. The installer adds MapWalker and a quick
start guide to the current user's Start menu. The Offline district is playable
without a connection. No developer map cache is included.

## Rebuild

Use the Visual Studio x64 configuration from the project README, with dynamic
vcpkg libraries, the unpacked raylib distribution and scenery vision enabled.
The script reads their locations from CMakeCache.txt. Use PowerShell 7 with
the NuGet packages `WixToolset.Sdk` 6.0.1 and `WixToolset.UI.wixext` 6.0.0
in the local package cache. Pass `-Packages` for a non-default cache.

From the repository root, run the following for the next release.

```powershell
./installer/Build.ps1 -Version 1.8.0
```

Increase the three-part version in `version.h` for each release. Keep the UpgradeCode
unchanged so Windows Installer can replace older releases. Each build uses
a fresh staging directory under `build/installer`. Only distribute the MSI
in `build/dist`. The script does not sign it.

## Update publishing

Run Publish.ps1 under the Windows account that holds the CNG key
`MapWalker.UpdateSigning.v1`. The matching public key is embedded in
update.cpp. Keep access to that account and machine. Losing the key
requires a manual client upgrade to trust a replacement. The signature
covers the release manifest. Windows may still show an unknown publisher
for the MSI. Publish each version once and keep prior downloads available.

## Test a package

Use Windows Installer's administrative extraction into an empty folder.
Run `MapWalker.exe --test` and `MapWalker.exe --smoke level` from the
extracted game directory. The second check needs a graphics-capable desktop
and produces `smoke.png`. To check shortcuts and uninstall behavior, use
a separate Windows test account or VM for a normal installation.
