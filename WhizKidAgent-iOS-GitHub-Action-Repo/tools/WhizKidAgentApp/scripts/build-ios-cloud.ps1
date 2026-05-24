param(
  [ValidateSet("ios-internal", "ios-store", "ios-simulator")]
  [string]$Profile = "ios-internal"
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")

Push-Location $Root
try {
  npx eas-cli build --platform ios --profile $Profile
} finally {
  Pop-Location
}
