param([switch]$Test)
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'native\build-native.ps1') -Test:$Test
