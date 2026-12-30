# Run under the release signing account on the Windows build machine.
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '',
    [Parameter(Mandatory)][string]$Key,
    [ValidateNotNullOrEmpty()][string]$Target,
    [string]$SigningKeyName = 'MapWalker.UpdateSigning.v1',
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
if (!$PSBoundParameters.ContainsKey('Target')) {
    $targetFile = Join-Path $PSScriptRoot 'secrets.ssh-target.txt'
    if (!(Test-Path -LiteralPath $targetFile -PathType Leaf)) {
        throw 'Specify -Target user@host or save it in installer/secrets.ssh-target.txt.'
    }
    $Target = ([string](Get-Content -LiteralPath $targetFile -Raw)).Trim()
    if ($Target -notmatch '^[a-z0-9_][a-z0-9_.-]*@[a-z0-9][a-z0-9.-]*$') {
        throw 'Expected one user@hostname or user@IPv4 address in installer/secrets.ssh-target.txt.'
    }
}
$domain = (Select-String -Path "$PSScriptRoot/../distribution.h" -Pattern '^#define MAPWALKER_DEFAULT_SERVER "([A-Za-z0-9.-]+)"$').Matches[0].Groups[1].Value
if (!$domain) { throw 'Set MAPWALKER_DEFAULT_SERVER to a hostname in distribution.h.' }
if (!$Version) {
    $Version = (Select-String -Path "$PSScriptRoot/../version.h" -Pattern '^#define MAPWALKER_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"').Matches[0].Groups[1].Value
}
$name = "MapWalker-$Version-x64.msi"
$file = (Resolve-Path -LiteralPath "$PSScriptRoot/../build/dist/$name").Path
$hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
$manifest = "$file.txt"
$payload = "$Version $((Get-Item -LiteralPath $file).Length) $hash"
$keyHandle = [Security.Cryptography.CngKey]::Open($SigningKeyName)
try {
    $signer = [Security.Cryptography.ECDsaCng]::new($keyHandle)
    $signature = $signer.SignData([Text.Encoding]::ASCII.GetBytes($payload), [Security.Cryptography.HashAlgorithmName]::SHA256)
    [IO.File]::WriteAllText($manifest, "$payload $([Convert]::ToHexString($signature))`n", [Text.Encoding]::ASCII)
} finally {
    if ($signer) { $signer.Dispose() }
    $keyHandle.Dispose()
}
& "$PSScriptRoot/../build/Release/MapWalker.exe" --verify-update $manifest $file
if ($LASTEXITCODE) { throw 'Client rejected the signed release. Nothing uploaded.' }
$options = @('-i', $Key, '-o', 'IdentitiesOnly=yes', '-o', 'StrictHostKeyChecking=yes')
$preflight = @'
set -eu
cd ~/mapwalker
test -f compose.yaml && test -f Caddyfile || exit 1
grep -Fxiq 'MAPWALKER_DOMAIN=__DOMAIN__' .env || { echo "Server domain does not match distribution.h"; exit 1; }
sudo -n docker compose config --quiet
if ! grep -Fq '# MapWalker MSI downloads' Caddyfile; then
    test ! -e compose.override.yaml || { echo "Existing override needs manual review"; exit 1; }
    test "$(grep -c '^    handle {$' Caddyfile)" = 1 || exit 1
fi
'@
$preflight.Replace('__DOMAIN__',$domain).Replace("`r","") | ssh.exe @options $Target "tr -d '\r' | bash -s"
if ($LASTEXITCODE) { throw 'Server check failed. No upload attempted.' }
if ($CheckOnly) { Write-Output "Ready to publish $name ($hash)"; return }

scp.exe @options $file "${Target}:mapwalker/.$name.part"
if ($LASTEXITCODE) { throw 'Upload failed' }
$publish = @'
set -eu
cd ~/mapwalker
name=__NAME__
echo "__HASH__  .$name.part" | sha256sum -c -
mkdir -p downloads
chmod 644 ".$name.part"
if ! grep -Fq '# MapWalker MSI downloads' Caddyfile; then
    test ! -e compose.override.yaml
    cp Caddyfile Caddyfile.before-downloads
    cat > compose.override.yaml <<'YAML'
services:
  https:
    volumes:
      - ./downloads:/srv/downloads:ro
YAML
    sed '/^    handle {$/i\    # MapWalker MSI downloads\n    handle /downloads/MapWalker-*-x64.msi {\n        root * /srv\n        header Content-Disposition attachment\n        file_server\n    }' Caddyfile.before-downloads > Caddyfile
    if ! sudo docker compose config --quiet || ! sudo docker compose exec -T https caddy validate --config /etc/caddy/Caddyfile </dev/null; then
        cat Caddyfile.before-downloads > Caddyfile
        mv compose.override.yaml compose.override.failed
        exit 1
    fi
fi
if ! grep -Fq 'handle /downloads/latest.txt {' Caddyfile; then
    cp Caddyfile Caddyfile.before-updates
    sed '/# MapWalker MSI downloads/a\    handle /downloads/latest.txt {\n        root * /srv\n        header Cache-Control "no-store"\n        file_server\n    }' Caddyfile.before-updates > Caddyfile
    if ! sudo -n docker compose exec -T https caddy validate --config /etc/caddy/Caddyfile </dev/null; then
        cat Caddyfile.before-updates > Caddyfile
        exit 1
    fi
fi
sudo docker compose up -d --no-deps https </dev/null
sudo -n docker compose exec -T https caddy reload --config /etc/caddy/Caddyfile </dev/null
mv ".$name.part" "downloads/$name"
'@
$publish.Replace('__NAME__',$name).Replace('__HASH__',$hash) | ssh.exe @options $Target "tr -d '\r' | bash -s"
if ($LASTEXITCODE) { throw 'Server setup failed' }
$url = "https://$domain/downloads/$name"
$temp = [IO.Path]::GetTempFileName()
try {
    curl.exe --fail --silent --show-error --retry 4 --retry-connrefused --output $temp $url
    if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $temp).Hash -ne $hash) {
        throw 'Download verification failed. Do not share the link yet.'
    }
    # Only announce a release after fetching the exact public package.
    scp.exe @options $manifest "${Target}:mapwalker/.$name.txt.part"
    if ($LASTEXITCODE) { throw 'Update manifest upload failed' }
    ssh.exe @options $Target "cd ~/mapwalker && chmod 644 .$name.txt.part && mv .$name.txt.part downloads/latest.txt"
    if ($LASTEXITCODE) { throw 'Update manifest activation failed' }
    curl.exe --fail --silent --show-error --retry 3 --output $temp "https://$domain/downloads/latest.txt"
    if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $temp).Hash -ne (Get-FileHash -LiteralPath $manifest).Hash) {
        throw 'Public update manifest verification failed'
    }
    Write-Output "Verified download: $url"
} finally {
    Remove-Item -LiteralPath $temp
}
