$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
$Manifest = Join-Path $Root "android\app\src\main\AndroidManifest.xml"
$NetworkDir = Join-Path $Root "android\app\src\main\res\xml"
$NetworkConfig = Join-Path $NetworkDir "network_security_config.xml"

if (-not (Test-Path $Manifest)) {
  throw "AndroidManifest.xml not found. Run expo prebuild first."
}

New-Item -ItemType Directory -Force $NetworkDir | Out-Null
@"
<?xml version="1.0" encoding="utf-8"?>
<network-security-config>
  <base-config cleartextTrafficPermitted="true" />
  <domain-config cleartextTrafficPermitted="true">
    <domain includeSubdomains="true">api.whizkid.online</domain>
    <domain includeSubdomains="true">www.whizkid.online</domain>
    <domain includeSubdomains="true">whizkid.online</domain>
  </domain-config>
</network-security-config>
"@ | Set-Content -Path $NetworkConfig -Encoding UTF8

$xml = Get-Content $Manifest -Raw
if ($xml -notmatch "usesCleartextTraffic") {
  $xml = $xml -replace "<application ", "<application android:usesCleartextTraffic=`"true`" android:networkSecurityConfig=`"@xml/network_security_config`" "
  Set-Content -Path $Manifest -Value $xml -Encoding UTF8
}

Write-Output "Android cleartext network config ready."
