# Run against a configured Visual Studio x64 build.
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '',
    [string]$Build = (Join-Path $PSScriptRoot '../build'),
    [string]$Packages = (Join-Path $HOME '.nuget/packages')
)
$ErrorActionPreference = 'Stop'
$clientVersion = (Select-String -Path "$PSScriptRoot/../version.h" -Pattern '^#define MAPWALKER_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"').Matches[0].Groups[1].Value
if (!$Version) { $Version = $clientVersion }
if ($Version -ne $clientVersion) { throw 'Update version.h before building a new MSI version.' }
$Build = (Resolve-Path -LiteralPath $Build).Path
$release = Join-Path $Build 'Release'
$wix = Join-Path $Packages 'wixtoolset.sdk/6.0.1/tools/net472/x64/wix.exe'
$ui = Join-Path $Packages 'wixtoolset.ui.wixext/6.0.0/wixext6/WixToolset.UI.wixext.dll'
foreach ($tool in $wix,$ui) {
    if (!(Test-Path -LiteralPath $tool)) { throw "Missing WiX dependency $tool" }
}
cmake --build $Build --config Release --target MapWalker
if ($LASTEXITCODE) { throw 'Release build failed' }
$cache = @{}
foreach ($line in Get-Content -LiteralPath "$Build/CMakeCache.txt") {
    if ($line -match '^([^#:]+):\w+=(.*)$') { $cache[$Matches[1]] = $Matches[2] }
}
if ($cache.VCPKG_TARGET_TRIPLET -ne 'x64-windows' -or $cache.MAPWALKER_VISION -ne 'ON') {
    throw 'The installer requires x64-windows and MAPWALKER_VISION=ON.'
}
$vc = "$($cache.CMAKE_GENERATOR_INSTANCE)/VC"
$runtime = (Get-Content "$vc/Auxiliary/Build/Microsoft.VCRedistVersion.default.txt" -Raw).Trim()
$crt = @(Get-ChildItem "$vc/Redist/MSVC/$runtime/x64" -Directory -Filter 'Microsoft.VC*.CRT')
if ($crt.Count -ne 1) { throw 'Expected one Visual C++ x64 CRT directory' }

# Stage only game files. Never include saved searches, cached maps or development tools.
$stage = Join-Path $Build "installer/$([guid]::NewGuid())"
$payload = Join-Path $stage 'payload'
$dist = Join-Path $Build 'dist'
New-Item -ItemType Directory -Force -Path $dist,"$payload/zombies","$payload/licenses" | Out-Null
foreach ($file in 'MapWalker.exe','libcurl.dll','libpng16.dll','pugixml.dll','turbojpeg.dll',
                  'z.dll','onnxruntime.dll','vision.onnx','scenery.bin','tenerife.bin','santa-cruz-coast.osm') {
    Copy-Item -LiteralPath "$release/$file" -Destination $payload
}
foreach ($model in 'Shiver','Haze','Chime','Shroud','Murk','MunicipalPatrol','MetropolitanResponse','RuralGuard') {
    Copy-Item -LiteralPath "$release/zombies/$model.glb" -Destination "$payload/zombies"
}
foreach ($dll in 'msvcp140','msvcp140_1','vcruntime140','vcruntime140_1') {
    Copy-Item -LiteralPath "$($crt[0].FullName)/$dll.dll" -Destination $payload
}
foreach ($package in 'boost-property-tree','curl','libjpeg-turbo','libpng','pugixml','zlib') {
    Copy-Item -LiteralPath "$($cache.VCPKG_INSTALLED_DIR)/x64-windows/share/$package/copyright" -Destination "$payload/licenses/$package.txt"
}
$raylib = Split-Path (Split-Path $cache.RAYLIB_LIB)
Copy-Item -LiteralPath "$raylib/LICENSE" -Destination "$payload/licenses/raylib.txt"
Copy-Item -LiteralPath "$release/LICENSE" -Destination "$payload/licenses/ONNX-Runtime.txt"
Copy-Item -LiteralPath "$release/ThirdPartyNotices.txt","$release/CLIP-LICENSE" -Destination "$payload/licenses"
New-Item -ItemType Directory -Path "$payload/CharacterKit" | Out-Null
foreach ($file in 'Flux.blend','export_character.py','CharacterKit.txt','AGENT.md') {
    Copy-Item -LiteralPath "$release/CharacterKit/$file" -Destination "$payload/CharacterKit"
}
Copy-Item -LiteralPath "$PSScriptRoot/QuickStart.txt","$PSScriptRoot/../README.md","$PSScriptRoot/../README.es.md","$PSScriptRoot/../LICENSE" -Destination $payload
New-Item -ItemType Directory -Path "$payload/server" | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot/../server/README.md" -Destination "$payload/server"

$msi = Join-Path $dist "MapWalker-$Version-x64.msi"
& $wix build "$PSScriptRoot/MapWalker.wxs" -arch x64 -ext $ui -pdbtype none -o "$stage/setup.msi" -d "Version=$Version" -d "Payload=$payload" -d "Assets=$PSScriptRoot"
if ($LASTEXITCODE) { throw 'WiX failed' }
Copy-Item -LiteralPath "$stage/setup.msi" -Destination $msi
Get-FileHash -LiteralPath $msi
