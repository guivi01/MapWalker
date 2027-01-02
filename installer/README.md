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
./installer/Build.ps1 -Version 1.9.26
```

Increase the three-part version in `version.h` for each release. Keep the UpgradeCode
unchanged so Windows Installer can replace older releases. Each build uses
a fresh staging directory under `build/installer`. Only distribute the MSI
in `build/dist`. The script does not sign it.

## Update publishing

Run Publish.ps1 under the Windows account that holds the CNG key
`MapWalker.UpdateSigning.v1`. The matching public key is embedded in
distribution.h. Keep access to that account and machine. Losing the key
requires a manual client upgrade to trust a replacement. The signature
covers the release manifest. Windows may still show an unknown publisher
for the MSI. Publish each version once and keep prior downloads available.

To save the SSH destination locally, put one line such as
`user@play.example.org` in `installer/secrets.ssh-target.txt`. Git ignores
this file. An explicit `-Target` overrides it. Keep the private key outside
the repository and continue passing its path with `-Key`.

## Publishing an independent fork

The saved server supplies both the lobby and the Windows update feed. A
server can mirror unchanged signed releases. To distribute your own code,
give players your first build manually through a trusted channel. Only
clients built with your public key accept your signed updates.

1. Deploy the [relay](../server/README.md#public-deployment) under
   `~/mapwalker` and set `MAPWALKER_DOMAIN=play.example.org` in its
   `.env`, replacing the example with your own hostname.
2. On your Windows signing machine, create a persistent key **once** in
   PowerShell 7. Choose a unique key name and keep using it for this fork.

```powershell
$name = 'MyFork.UpdateSigning.v1'
$key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, $name)
try {
    [Convert]::ToHexString($key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob))
} finally { $key.Dispose() }
```

3. In [distribution.h](../distribution.h), set `MAPWALKER_DEFAULT_SERVER`
   to your hostname without a scheme or path. Set `MAPWALKER_UPDATE_PUBLIC_KEY`
   to the printed public hex string. Keep the private key on the signing
   machine. For a separate Windows product, assign your own WiX UpgradeCode,
   shortcut component GUID, install folder, Start menu and registry names
   before the first release. Otherwise the MSI can replace MapWalker.
4. Set a three-part version in `version.h`. Build and publish from the
   repository root. The SSH identity and update signing key are separate.

```powershell
./installer/Build.ps1
$options = @{
    Target = 'ubuntu@play.example.org'
    Key = "$HOME/.ssh/my-server"
    SigningKeyName = 'MyFork.UpdateSigning.v1'
}
./installer/Publish.ps1 @options -CheckOnly
./installer/Publish.ps1 @options
```

5. With the built client, select your server or set `MAPWALKER_SERVER`
   for the test process. Run `build/Release/MapWalker.exe --test-update-feed`
   to verify the matching manifest and MSI without installing. To test
   locally with a signed MSI and its `.msi.txt` in `build/dist`, stop any
   relay on port 8787 and run `python -B installer/test_feed.py`.

Keep the same signing key and product identity for later releases. Increase
the version each time. A previously saved server or environment override
takes precedence over the compiled default. Use **L > Server > Use default**
and **Save & join** to reset a saved server.

## Test a package

Use Windows Installer's administrative extraction into an empty folder.
Run `MapWalker.exe --test` and `MapWalker.exe --smoke level` from the
extracted game directory. The second check needs a graphics-capable desktop
and produces `smoke.png`. To check shortcuts and uninstall behavior, use
a separate Windows test account or VM for a normal installation.
