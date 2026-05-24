param(
  [string]$JavaHome = "C:\Program Files\Microsoft\jdk-17.0.19.10-hotspot"
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
$SdkRoot = Join-Path $Root ".toolchains\android-sdk"
$Version = (Get-Content (Join-Path $Root "package.json") -Raw | ConvertFrom-Json).version
$ApkVersioned = Join-Path $Root "dist\WhizKidAgent-android-$Version.apk"
$ApkLatest = Join-Path $Root "dist\WhizKidAgent-android.apk"

if (-not (Test-Path (Join-Path $JavaHome "bin\java.exe"))) {
  throw "Java not found: $JavaHome"
}
if (-not (Test-Path (Join-Path $SdkRoot "platform-tools\adb.exe"))) {
  throw "Android SDK not found: $SdkRoot"
}

$env:JAVA_HOME = $JavaHome
$env:ANDROID_HOME = $SdkRoot
$env:ANDROID_SDK_ROOT = $SdkRoot
$env:Path = "$JavaHome\bin;$SdkRoot\cmdline-tools\latest\bin;$SdkRoot\platform-tools;$env:Path"

Push-Location $Root
try {
  $env:CI = "1"
  $manifest = Join-Path $Root "android\app\src\main\AndroidManifest.xml"
  $networkDir = Join-Path $Root "android\app\src\main\res\xml"
  $networkConfig = Join-Path $networkDir "network_security_config.xml"
  New-Item -ItemType Directory -Force $networkDir | Out-Null
  @"
<?xml version="1.0" encoding="utf-8"?>
<network-security-config>
  <base-config cleartextTrafficPermitted="false" />
  <domain-config cleartextTrafficPermitted="false">
    <domain includeSubdomains="true">api.whizkid.online</domain>
    <domain includeSubdomains="true">www.whizkid.online</domain>
    <domain includeSubdomains="true">whizkid.online</domain>
  </domain-config>
</network-security-config>
"@ | Set-Content -Path $networkConfig -Encoding UTF8
  $xml = Get-Content $manifest -Raw
  if ($xml -match 'android:usesCleartextTraffic="[^"]*"') {
    $xml = $xml -replace 'android:usesCleartextTraffic="[^"]*"', 'android:usesCleartextTraffic="false"'
  } else {
    $xml = $xml -replace "<application ", "<application android:usesCleartextTraffic=`"false`" "
  }
  if ($xml -match 'android:networkSecurityConfig="[^"]*"') {
    $xml = $xml -replace 'android:networkSecurityConfig="[^"]*"', 'android:networkSecurityConfig="@xml/network_security_config"'
  } else {
    $xml = $xml -replace "<application ", "<application android:networkSecurityConfig=`"@xml/network_security_config`" "
  }
  if ($xml -match 'android:allowBackup="[^"]*"') {
    $xml = $xml -replace 'android:allowBackup="[^"]*"', 'android:allowBackup="false"'
  } else {
    $xml = $xml -replace "<application ", "<application android:allowBackup=`"false`" "
  }
  if ($xml -match 'android:fullBackupContent="[^"]*"') {
    $xml = $xml -replace 'android:fullBackupContent="[^"]*"', 'android:fullBackupContent="false"'
  } else {
    $xml = $xml -replace "<application ", "<application android:fullBackupContent=`"false`" "
  }
  Set-Content -Path $manifest -Value $xml -Encoding UTF8

  Push-Location android
  try {
    $gradleArgs = @(
      ":app:assembleRelease",
      "-Pandroid.enableMinifyInReleaseBuilds=true",
      "-Pandroid.enableShrinkResourcesInReleaseBuilds=true",
      "--no-daemon"
    )
    .\gradlew.bat @gradleArgs
  } finally {
    Pop-Location
  }

  New-Item -ItemType Directory -Force (Split-Path $ApkLatest -Parent) | Out-Null
  Copy-Item "android\app\build\outputs\apk\release\app-release.apk" $ApkVersioned -Force
  Copy-Item $ApkVersioned $ApkLatest -Force

  $apksigner = Join-Path $SdkRoot "build-tools\36.0.0\apksigner.bat"
  & $apksigner verify --verbose $ApkVersioned
  Get-FileHash $ApkVersioned -Algorithm SHA256
  Get-Item $ApkVersioned
  Get-Item $ApkLatest
} finally {
  Pop-Location
}
