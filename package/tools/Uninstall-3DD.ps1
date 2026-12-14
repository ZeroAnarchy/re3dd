param([string]$GamePath, [switch]$Quiet)
# The manifest contains only distributed files. Never recurse into user content or follow
# directory links. The game files, saves, screenshots, voice packs and player videos stay.
$ErrorActionPreference = 'Stop'
$isRu = (Get-UICulture).TwoLetterISOLanguageName -in @('ru','uk','be','kk')
$lock = $null
function L([string]$en,[string]$ru) { if ($isRu) { $ru } else { $en } }
function Finish([int]$code) {
  if ($lock) { $lock.Dispose() }
  if (-not $Quiet) { [void](Read-Host (L 'Press Enter to close this window' 'Нажмите Enter, чтобы закрыть окно')) }
  exit $code
}
function Get-Digest([string]$path) {
  $sha = [Security.Cryptography.SHA256]::Create()
  $f = [IO.File]::OpenRead($path)
  try { return [BitConverter]::ToString($sha.ComputeHash($f)).Replace('-','') } finally { $f.Dispose(); $sha.Dispose() }
}
function Assert-Plain([string]$path) {
  while ($path.Length -gt $GamePath.Length -and $checked.Add($path)) {
    try {
      if ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) { throw "Link under the game folder. $path" }
    } catch [IO.FileNotFoundException] { } catch [IO.DirectoryNotFoundException] { }
    $path=[IO.Path]::GetDirectoryName($path)
  }
}
function Remove-IfEmpty([string]$dir) {
  if ([IO.Directory]::Exists($dir) -and -not [IO.Directory]::GetFileSystemEntries($dir).Length) { [IO.Directory]::Delete($dir) }
}
try {
  if (-not $GamePath) { $GamePath = [IO.Path]::GetDirectoryName($PSScriptRoot) }
  $GamePath = (Resolve-Path -LiteralPath $GamePath).ProviderPath.TrimEnd('\')
  $modDir="$GamePath\3DD-Mod"
  $list="$modDir\installed-files.sha256"
  $checked = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
  Assert-Plain $list
  if (-not [IO.File]::Exists("$GamePath\ResidentEvil3.exe") -or -not [IO.File]::Exists($list)) {
    throw (L 'The game or installed 3DD files could not be found.' 'Не удалось найти игру или установленные файлы 3DD.')
  }
  if ([IO.Directory]::Exists("$modDir\pending-160") -or [IO.File]::Exists("$modDir\setup-160.lock")) {
    throw (L 'Finish the pending install or update before removing 3DD.' 'Перед удалением 3DD завершите установку или обновление.')
  }
  $parent = [IO.Path]::GetDirectoryName($GamePath)
  $running = @(Get-Process -Name ResidentEvil3,RE3_MERCE,RE3Launcher,4249120_Launcher -ErrorAction SilentlyContinue | Where-Object {
    $_.Path -and ($_.Path.StartsWith("$GamePath\",[StringComparison]::OrdinalIgnoreCase) -or $_.Path -eq "$parent\4249120_Launcher.exe")
  })
  if ($running.Count) { throw (L 'Close the game and launcher first.' 'Сначала закройте игру и лаунчер.') }
  Write-Host "Resident Evil 3DD Mod — $GamePath" -ForegroundColor Cyan
  if (-not $Quiet -and (Read-Host (L 'Remove 3DD and leave your saves? (Y/N)' 'Удалить 3DD, сохранив прогресс игры? (Y/N)')) -notmatch '^\s*[YyДд]') { Finish 0 }
  try {
    $lock = [IO.FileStream]::new("$modDir\setup-160.lock",[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None,1024,[IO.FileOptions]::DeleteOnClose)
  } catch {
    if ($Quiet -or [IO.File]::Exists("$modDir\setup-160.lock") -or ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw }
    $child=Start-Process powershell.exe -Verb RunAs -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',('"'+$PSCommandPath+'"'),'-GamePath',('"'+$GamePath+'"')) -Wait -PassThru
    exit $child.ExitCode
  }
  $rx = '^(?:d3d9\.dll|pilot\.ini|ui-raw16\.txt|(?:model-pack|ui-pack|pack)\\[a-z0-9_+.-]+(?:\\[a-z0-9_+.-]+)*|3DD-Movies\\README-movies\.(?:en|ru)\.txt|3DD-Voice\\(?:README-voice\.(?:en|ru)\.txt|clips\.tsv|speakers\.ini))$'
  $owned=@{}
  $dirs=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
  foreach ($line in [IO.File]::ReadAllLines($list)) {
    if (-not $line.Trim()) { continue }
    $entry=$line.Split([char]9)
    $name=$entry[2]
    if ($entry.Count -ne 3 -or $entry[0] -notmatch '^[0-9A-F]{64}$' -or $entry[1] -notmatch '^\d{1,12}$' -or
        $name -notmatch $rx -or $name -match '\.(?:\\|$)' -or $owned.ContainsKey($name)) { throw "Invalid manifest $list" }
    $dst="$GamePath\$name"
    Assert-Plain $dst
    $owned[$name]=$entry[0]
    $dir=[IO.Path]::GetDirectoryName($dst)
    while ($dir.Length -gt $GamePath.Length -and $dirs.Add($dir)) { $dir=[IO.Path]::GetDirectoryName($dir) }
  }
  foreach ($name in 'pilot.ini','d3d9.dll','ui-raw16.txt','model-pack\actors.txt') {
    if (-not $owned.ContainsKey($name)) { throw "Incomplete manifest $list" }
  }
  $meta='version.txt','README.txt','ПРОЧТИ.txt','bio3.ini.original','d3d9.dll.original','pilot.ini.original','Uninstall-3DD.ps1','Uninstall.cmd','installed-files.sha256'
  foreach ($name in $meta) { Assert-Plain "$modDir\$name" }
  Assert-Plain "$GamePath\bio3.ini"
  if ([IO.File]::Exists("$GamePath\d3d9.dll") -and (Get-Digest "$GamePath\d3d9.dll") -ne $owned['d3d9.dll']) {
    throw (L 'The current d3d9.dll is different from 3DD. Move the custom DLL out of this folder and retry.' 'Текущая d3d9.dll отличается от версии 3DD. Переместите стороннюю DLL в другое место и повторите удаление.')
  }
  $bio="$GamePath\bio3.ini"
  if ([IO.File]::Exists($bio) -and [IO.File]::Exists("$modDir\bio3.ini.original")) {
    $enc=[Text.Encoding]::GetEncoding(28591)
    $orig=$enc.GetString([IO.File]::ReadAllBytes("$modDir\bio3.ini.original"))
    $new=$enc.GetString([IO.File]::ReadAllBytes($bio))
    $rx='(?ims)^(?:\xEF\xBB\xBF)?[ \t]*\[Fullscreen\][ \t]*\r?$.*?(?=^[ \t]*\[|\z)'
    $orig=[regex]::Match($orig,$rx).Value
    $section=[regex]::Match($new,$rx)
    $text=$section.Value
    foreach ($key in 'Width','Height') {
      $pattern="(?im)^([ \t]*$key[ \t]*=[ \t]*)(\d+)"
      $m=[regex]::Match($orig,$pattern)
      if ($m.Success) { $text=[regex]::Replace($text,$pattern,('$'+'{1}'+$m.Groups[2].Value)) }
    }
    $new=$new.Remove($section.Index,$section.Length).Insert($section.Index,$text)
    [IO.File]::WriteAllBytes($bio,$enc.GetBytes($new))
  }
  Write-Host (L 'Removing 3DD...' 'Удаляем 3DD…')
  foreach ($name in $owned.Keys) {
    $dst="$GamePath\$name"
    if (-not [IO.File]::Exists($dst)) { continue }
    if ($name -eq '3DD-Voice\speakers.ini' -and (Get-Digest $dst) -ne $owned[$name]) { continue }
    [IO.File]::Delete($dst)
  }
  foreach ($dir in ($dirs | Sort-Object Length -Descending)) { Remove-IfEmpty $dir }
  # Only known diagnostic files. Player-created screenshots live in a separate folder.
  foreach ($name in 'runtime.log','runtime.previous.log','native-pose.json','native-pose-R1011A.json','dq-failed-pose.json') {
    $p="$GamePath\$name"
    if ([IO.File]::Exists($p)) { Assert-Plain $p; [IO.File]::Delete($p) }
  }
  foreach ($pair in @(@('captures','frame-*.tga'),@('crash-dumps','re3-*.dmp'),@('ui-probes','*.tga'),@('pose-sequences','*.json'))) {
    $dir="$GamePath\$($pair[0])"
    if ([IO.Directory]::Exists($dir)) {
      Assert-Plain $dir
      foreach ($p in [IO.Directory]::GetFiles($dir,$pair[1])) { Assert-Plain $p; [IO.File]::Delete($p) }
      Remove-IfEmpty $dir
    }
  }
  foreach ($name in 'd3d9.dll','pilot.ini') {
    if ([IO.File]::Exists("$modDir\$name.original")) { [IO.File]::Copy("$modDir\$name.original","$GamePath\$name") }
  }
  Set-Location -LiteralPath $GamePath
  [Environment]::CurrentDirectory=$GamePath
  foreach ($name in $meta) { [IO.File]::Delete("$modDir\$name") }
  $lock.Dispose()
  Remove-IfEmpty $modDir
  Write-Host (L '3DD removed. Game and saves kept.' '3DD удалена. Игра и сохранения остались на месте.') -ForegroundColor Green
  Finish 0
} catch { Write-Host $_.Exception.Message -ForegroundColor Red; Finish 1 }
