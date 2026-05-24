param(
  [string]$RemoteUrl = "",
  [string]$Branch = "codex/whizkid-agent-ios-unsigned"
)

$ErrorActionPreference = "Stop"
$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..\..")

Push-Location $RepoRoot
try {
  if (-not (Test-Path ".git")) {
    throw "Current directory is not a Git repository: $RepoRoot"
  }

  $origin = git remote get-url origin 2>$null
  if (-not $origin -and -not $RemoteUrl) {
    throw "No origin remote found. Pass a GitHub remote URL, for example: scripts\prepare-ios-github-action.ps1 -RemoteUrl https://github.com/your-name/your-repo.git"
  }
  if ($RemoteUrl) {
    if ($origin) {
      git remote set-url origin $RemoteUrl
    } else {
      git remote add origin $RemoteUrl
    }
  }

  git switch -C $Branch

  $paths = @(
    ".github/workflows/whizkid-agent-ios-unsigned.yml",
    "tools/WhizKidAgentApp/App.js",
    "tools/WhizKidAgentApp/NativeApp.js",
    "tools/WhizKidAgentApp/app.json",
    "tools/WhizKidAgentApp/babel.config.js",
    "tools/WhizKidAgentApp/eas.json",
    "tools/WhizKidAgentApp/index.js",
    "tools/WhizKidAgentApp/jsconfig.json",
    "tools/WhizKidAgentApp/package.json",
    "tools/WhizKidAgentApp/package-lock.json",
    "tools/WhizKidAgentApp/README.md",
    "tools/WhizKidAgentApp/assets",
    "tools/WhizKidAgentApp/docs",
    "tools/WhizKidAgentApp/scripts",
    "tools/WhizKidAgentApp/src"
  )

  git add -- $paths

  $staged = git diff --cached --name-only
  if (-not $staged) {
    Write-Host "No iOS build files need to be committed."
  } else {
    git commit -m "Add WhizKid Agent unsigned iOS IPA workflow"
  }

  git push -u origin $Branch

  Write-Host ""
  Write-Host "Pushed to GitHub branch: $Branch"
  Write-Host "Next: open GitHub -> Actions -> WhizKid Agent iOS Unsigned IPA -> Run workflow."
  Write-Host "After it finishes, download WhizKidAgent-iOS-unsigned-ipa and sign it with QuanNengQian."
} finally {
  Pop-Location
}
