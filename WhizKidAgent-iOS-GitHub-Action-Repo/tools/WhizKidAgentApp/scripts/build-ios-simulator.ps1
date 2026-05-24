$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "build-ios-cloud.ps1") -Profile ios-simulator
