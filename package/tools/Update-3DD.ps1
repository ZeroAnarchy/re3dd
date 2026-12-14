param([string]$GamePath, [switch]$Quiet)
# Use the same transaction, game discovery and compatibility checks as the full installer.
$ErrorActionPreference = 'Stop'
$installer = Join-Path $PSScriptRoot 'Install-3DD.ps1'
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) {
  Write-Host 'Unpack the complete 3DD update archive first. / Сначала распакуйте весь архив обновления 3DD.' -ForegroundColor Red
  if (-not $Quiet) { [void](Read-Host 'Enter') }
  exit 1
}
& $installer -GamePath $GamePath -Quiet:$Quiet -Update
exit $LASTEXITCODE
