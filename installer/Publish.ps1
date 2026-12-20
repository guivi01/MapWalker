# Run from PowerShell on the build machine. Publishes only the selected MSI.
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '1.1.2',
    [Parameter(Mandatory)][string]$Key,
    [Parameter(Mandatory)][string]$Target,
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
$name = "MapWalker-$Version-x64.msi"
$file = (Resolve-Path -LiteralPath "$PSScriptRoot/../build/dist/$name").Path
$hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
$options = @('-i', $Key, '-o', 'IdentitiesOnly=yes', '-o', 'StrictHostKeyChecking=yes')
$preflight = @'
set -eu
cd ~/mapwalker
test -f compose.yaml && test -f Caddyfile || exit 1
sudo -n docker compose config --quiet
if ! grep -Fq '# MapWalker MSI downloads' Caddyfile; then
    test ! -e compose.override.yaml || { echo "Existing override needs manual review"; exit 1; }
    test "$(grep -c '^    handle {$' Caddyfile)" = 1 || exit 1
fi
'@
$preflight.Replace("`r","") | ssh.exe @options $Target "tr -d '\r' | bash -s"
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
sudo docker compose up -d --no-deps https </dev/null
mv ".$name.part" "downloads/$name"
'@
$publish.Replace('__NAME__',$name).Replace('__HASH__',$hash) | ssh.exe @options $Target "tr -d '\r' | bash -s"
if ($LASTEXITCODE) { throw 'Server setup failed' }
$url = "https://mapwalker.guivi.one/downloads/$name"
$temp = [IO.Path]::GetTempFileName()
try {
    curl.exe --fail --silent --show-error --retry 4 --retry-connrefused --output $temp $url
    if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $temp).Hash -ne $hash) {
        throw 'Download verification failed. Do not share the link yet.'
    }
    Write-Output "Verified download: $url"
} finally {
    Remove-Item -LiteralPath $temp
}
