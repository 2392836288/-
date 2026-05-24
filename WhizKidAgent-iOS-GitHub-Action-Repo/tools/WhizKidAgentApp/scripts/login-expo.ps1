$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")

Push-Location $Root
try {
  npx eas-cli login
  npx eas-cli whoami
} finally {
  Pop-Location
}
